#include "guest_task.hpp"
#include "debug_workspace.hpp"
#include "character_picker.hpp"
#include "emu98/sd_catalog.hpp"
#include "workbench.hpp"
#include "program_language.hpp"
#include "resource_library.hpp"
#include "storage_dialog.hpp"
#include "emu98/program_source.hpp"
#include "emu98/program_archive.hpp"
#include <QAction>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QScopeGuard>
#include <QStatusBar>
#include <QStyle>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace emu98::desktop {
namespace {
using Bytes = std::vector<u8>;
enum class Place : u8 { untitled, local, main, flash, sd };
constexpr std::size_t max_source = 1024 * 1024;
QString editor_title() {
    return ui("Program editor");
}
QString file_types(bool allow_python) {
    if (!allow_python)
        return QStringLiteral("CASIO BASIC (*.g1m *.G1M *.bas *.BAS)");
    return QStringLiteral("CASIO BASIC / Python (*.g1m *.G1M *.bas *.BAS *.py *.PY)");
}
QString base(const QString& name) {
    return name.section('/', -1);
}
bool is_script(const QString& path) {
    return path.endsWith(".py", Qt::CaseInsensitive);
}
bool is_text(const QString& path) {
    return is_script(path) || path.endsWith(".bas", Qt::CaseInsensitive);
}
std::vector<std::u16string> card_path(const QString& path) {
    std::vector<std::u16string> result;
    for (const auto& part : path.split('/'))
        result.push_back(part.toStdU16String());
    return result;
}
StorageFile read_local(const QString& path) {
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly))
        throw Fault(in.errorString().toStdString());
    const auto bytes = in.read(qint64(max_source + 1));
    if (in.error() != QFileDevice::NoError)
        throw Fault(in.errorString().toStdString());
    if (bytes.size() > qsizetype(max_source))
        throw Fault(ui("Program file is too large.").toStdString());
    return {base(path).toStdString(), Bytes(bytes.begin(), bytes.end())};
}
std::optional<StorageFile> read_guest(Session& session, Place place, const QString& path) {
    const auto name = base(path).toStdString();
    if (place == Place::main) {
        const auto files = session.machine().main_memory_files();
        for (auto& file : files)
            if (file.name == name && main_memory_path(file).category == "PROGRAM")
                return file;
    } else if (place == Place::flash) {
        const auto listing = session.storage_catalog();
        for (const auto& file : listing.entries) {
            if (file.name.empty())
                continue;
            const auto full = file.directory.empty() ? file.name : file.directory + "/" + file.name;
            if (QString::fromStdString(full).compare(path, Qt::CaseInsensitive) != 0)
                continue;
            if (file.size > max_source)
                throw Fault(ui("Program file is too large.").toStdString());
            return StorageFile{file.name, session.export_storage(full)};
        }
    } else if (place == Place::sd) {
        const auto* card = session.machine().sd();
        if (!card)
            return {};
        auto entries = read_sd_catalog(*card);
        const auto parts = card_path(path);
        const auto* siblings = &entries;
        for (const auto& part : parts) {
            const auto it = std::ranges::find(*siblings, part, &SdDirectoryEntry::name);
            if (it == siblings->end())
                return {};
            if (it->directory) {
                siblings = &it->children;
                continue;
            }
            if (it->size > max_source)
                throw Fault(ui("Program file is too large.").toStdString());
            Bytes result;
            stream_sd_file(*card, parts, u32(it->size), [&](std::span<const u8> chunk) {
                result.insert(result.end(), chunk.begin(), chunk.end());
            });
            return StorageFile{name, std::move(result)};
        }
    }
    return {};
}
void write_guest(Session& session, Place place, const QString& path, StorageFile file,
                 const std::optional<StorageFile>& old) {
    const std::array batch{std::move(file)};
    if (place == Place::main) {
        session.import_main_programs(batch, {},
                                     old ? ProgramConflict::replace : ProgramConflict::reject);
    } else if (place == Place::flash) {
        std::vector<std::string> overwrite;
        if (old)
            overwrite.push_back(old->name);
        session.import_storage(batch,
                               path.contains('/') ? path.left(path.lastIndexOf('/')).toStdString()
                                                  : std::string{},
                               {}, overwrite);
    } else if (place == Place::sd && old) {
        const std::array edits{SdEditRequest{SdEdit::replace_file,
                                             card_path(path),
                                             {},
                                             batch.front().data,
                                             u32(old->data.size()),
                                             false}};
        session.edit_sd(edits);
    } else
        throw Fault("Storage copy source changed; refresh storage");
}
QString source_text(const Bytes& bytes) {
    auto view =
        QByteArrayView(reinterpret_cast<const char*>(bytes.data()), qsizetype(bytes.size()));
    if (!view.isValidUtf8() || view.contains('\0'))
        throw Fault(ui("Open a UTF-8 or ASCII text file.").toStdString());
    return QString::fromUtf8(view)
        .replace(QStringLiteral("\r\n"), QStringLiteral("\n"))
        .replace('\r', '\n');
}
Bytes as_bytes(QString text, const Bytes& original) {
    const auto raw =
        QByteArrayView(reinterpret_cast<const char*>(original.data()), qsizetype(original.size()));
    if (raw.contains("\r\n"))
        text.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
    if (raw.startsWith("\xef\xbb\xbf"))
        text.prepend(QChar::ByteOrderMark);
    const auto bytes = text.toUtf8();
    if (bytes.size() > qsizetype(max_source))
        throw Fault(ui("Program file is too large.").toStdString());
    return {bytes.begin(), bytes.end()};
}
} // namespace

class ProgramEditor final : public QMainWindow {
  public:
    explicit ProgramEditor(CalculatorWindow& owner)
        : QMainWindow(&owner, Qt::Window), owner_(owner) {
        setObjectName(QStringLiteral("program-editor-window"));
        resize(900, 620);
        auto* bar = addToolBar(editor_title());
        bar->setMovable(false);
        bar->setIconSize(QSize(20, 20));
        bar->setToolButtonStyle(Qt::ToolButtonIconOnly);
        const auto tool = [&](const char* id, const char* key, ToolIcon icon,
                              const QKeySequence& shortcut, auto fn) {
            const auto title = ui(key);
            auto* action = caption(bar->addAction(editor_icon(bar->palette(), icon), title), key);
            action->setObjectName(QString::fromLatin1(id));
            action->setShortcut(shortcut);
            if (!shortcut.isEmpty())
                action->setToolTip(title + QStringLiteral("  (") +
                                   shortcut.toString(QKeySequence::NativeText) + ")");
            connect(action, &QAction::triggered, this, [this, fn] { guard(fn); });
            return action;
        };
        auto* fresh = tool("program-new", "New…", ToolIcon::create, QKeySequence::New,
                           [this] { new_program(python_); });
        auto* menu = new QMenu(bar);
        menu->addAction("CASIO BASIC", this, [this] { new_program(false); });
        new_python_ = menu->addAction("CASIO Python", this, [this] { new_program(true); });
        fresh->setMenu(menu);
        if (auto* button = qobject_cast<QToolButton*>(bar->widgetForAction(fresh)))
            button->setPopupMode(QToolButton::MenuButtonPopup);
        tool("program-open", "Open…", ToolIcon::open, QKeySequence::Open, [this] {
            const auto path = QFileDialog::getOpenFileName(
                this, editor_title(), file_dialog_directory(), file_types(python_allowed()));
            if (!path.isEmpty())
                load(path, {}, 0);
        });
        tool("program-save", "Save", ToolIcon::save, QKeySequence::Save, [this] { save(false); });
        tool("program-save-as", "Save as…", ToolIcon::save_as, QKeySequence::SaveAs,
             [this] { save(true); });
        tool("program-external", "Open in external editor", ToolIcon::external, {},
             [this] { editor_->open_external(python_ ? ".py" : ".bas"); });
        bar->addSeparator();
        tool("program-undo", "Undo", ToolIcon::undo, QKeySequence::Undo,
             [this] { editor_->undo(); });
        tool("program-redo", "Redo", ToolIcon::redo, QKeySequence::Redo,
             [this] { editor_->redo(); });
        tool("program-find", "Find…", ToolIcon::find, QKeySequence::Find, [this] {
            const auto word =
                QInputDialog::getText(this, ui("Find…"), ui("Find in source"), QLineEdit::Normal,
                                      editor_->textCursor().selectedText());
            if (word.isEmpty())
                return;
            if (!editor_->find(word)) {
                editor_->moveCursor(QTextCursor::Start);
                editor_->find(word);
            }
        });
        tool("program-goto", "Go to line…", ToolIcon::go_to, QKeySequence("Ctrl+G"), [this] {
            bool ok = false;
            const int row = QInputDialog::getInt(this, ui("Go to line…"), ui("Line"),
                                                 editor_->textCursor().blockNumber() + 1, 1,
                                                 editor_->blockCount(), 1, &ok);
            if (ok)
                editor_->jump(row);
        });
        bar->addSeparator();
        upload_ = tool("program-send", "Send to calculator", ToolIcon::upload,
                       QKeySequence("Ctrl+Return"), [this] { deploy(); });
        debug_ = tool("program-debug", "Start debugging", ToolIcon::run, QKeySequence("F5"),
                      [this] { start_debug(); });
        auto* toggleAction = caption(new QAction(this), "Toggle breakpoint");
        toggleAction->setObjectName(QStringLiteral("program-breakpoint"));
        toggleAction->setShortcut(QKeySequence("F9"));
        addAction(toggleAction);
        connect(toggleAction, &QAction::triggered, this,
                [this] { guard([this] { toggle(editor_->textCursor().blockNumber() + 1); }); });
        const auto stepping = [&](const char* id, const char* key, ToolIcon icon, const char* keys,
                                  BasicStep op) {
            steps_ << tool(id, key, icon, QKeySequence(QString::fromLatin1(keys)),
                           [this, op] { step(op); });
        };
        stepping("program-over", "Step over", ToolIcon::over, "F10", BasicStep::over);
        stepping("program-into", "Step into", ToolIcon::into, "F11", BasicStep::into);
        stepping("program-out", "Step out", ToolIcon::out, "Shift+F11", BasicStep::out);
        stop_ = tool("program-stop", "Stop debugging", ToolIcon::stop, QKeySequence("Shift+F5"),
                     [this] { detach(); });
        bar->addSeparator();
        tool("program-preferences", "Editor colors", ToolIcon::settings, {},
             [this] { owner_.preferences(true); });
        tool("program-help", "User manual", ToolIcon::help, QKeySequence("F1"), [this] {
            owner_.show_manual(python_ ? QStringLiteral("casio-python")
                                       : QStringLiteral("casio-basic"));
        });
        for (auto* action : {upload_, debug_})
            if (auto* b = qobject_cast<QToolButton*>(bar->widgetForAction(action)))
                b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        auto* body = new QWidget;
        setCentralWidget(body);
        auto* layout = new QVBoxLayout(body);
        layout->setContentsMargins(6, 4, 6, 4);
        auto* header = new QHBoxLayout;
        layout->addLayout(header);
        mode_ = new QComboBox;
        mode_->setObjectName(QStringLiteral("program-language"));
        mode_->addItem("CASIO BASIC");
        header->addWidget(mode_);
        name_ = new QLineEdit;
        name_->setObjectName(QStringLiteral("program-name"));
        placeholder(name_, "Program name");
        header->addWidget(name_, 1);
        location_ = new QLabel;
        location_->setTextFormat(Qt::PlainText);
        header->addWidget(location_);
        strip_ = new QWidget;
        layout->addWidget(strip_);
        strip_layout_ = new QHBoxLayout(strip_);
        strip_layout_->setContentsMargins(0, 0, 0, 0);
        strip_layout_->setSpacing(3);
        editor_ = new CodeEditor(this);
        editor_->setObjectName(QStringLiteral("program-source"));
        editor_->setLineWrapMode(QPlainTextEdit::NoWrap);
        editor_->setTabStopDistance(4 * QFontMetricsF(editor_->font()).horizontalAdvance(' '));
        highlight_ = new programs::Highlight(editor_);
        layout->addWidget(editor_, 1);
        position_ = new QLabel;
        statusBar()->addPermanentWidget(position_);
        message_ = new QLabel;
        message_->setTextFormat(Qt::PlainText);
        statusBar()->addWidget(message_, 1);
        connect(mode_, &QComboBox::activated, this, [this](int index) {
            mode_->setCurrentIndex(python_ ? 1 : 0);
            if (index != (python_ ? 1 : 0))
                new_program(index == 1);
        });
        connect(editor_, &QPlainTextEdit::cursorPositionChanged, this,
                [this] { update_position(); });
        connect(editor_, &QPlainTextEdit::textChanged, this, [this] {
            if (loading_)
                return;
            mark_dirty();
            diagnose_.start(220);
        });
        connect(name_, &QLineEdit::textEdited, this, [this] {
            update_title();
            mark_dirty();
        });
        diagnose_.setSingleShot(true);
        connect(&diagnose_, &QTimer::timeout, this, [this] { diagnose(); });
        connect(&poll_, &QTimer::timeout, this, [this] {
            if (isVisible() && !busy_)
                guard([this] { observe(); });
        });
        poll_.start(180);
        const bool python = is_cg100_family(owner_.observation().profile.id);
        assign(python, Place::untitled, {}, {}, python ? "main.py" : "MAIN", {}, 0);
    }
    void open(const QString& path, const QString& source, int line) {
        show();
        raise();
        activateWindow();
        observe();
        if (!path.isEmpty())
            guard([&] { load(path, source, line); });
        editor_->setFocus();
    }

  protected:
    void changeEvent(QEvent* event) override {
        QMainWindow::changeEvent(event);
        if (event->type() != QEvent::LanguageChange || !centralWidget())
            return;
        retranslate_children(this);
        for (auto* a : findChildren<QAction*>())
            if (!a->shortcut().isEmpty())
                a->setToolTip(a->text() + "  (" + a->shortcut().toString(QKeySequence::NativeText) +
                              ")");
        update_title();
        update_position();
        set_message({});
        diagnose();
    }
    void closeEvent(QCloseEvent* event) override {
        if (busy_ || !discard()) {
            event->ignore();
            return;
        }
        editor_->detach_external();
        setObjectName({});
        deleteLater();
        event->accept();
    }

  private:
    CalculatorWindow& owner_;
    CodeEditor* editor_;
    programs::Highlight* highlight_;
    QComboBox* mode_;
    QLineEdit* name_;
    QWidget* strip_;
    QHBoxLayout* strip_layout_;
    QLabel *location_, *position_, *message_;
    QAction *upload_, *debug_, *stop_, *new_python_;
    QList<QAction*> steps_;
    bool python_ = false, loading_ = false, busy_ = false, armed_ = false;
    int current_ = 0;
    bool completed_ = false;
    Place place_ = Place::untitled;
    QString path_, rom_, saved_text_, saved_name_;
    StorageFile original_;
    std::unique_ptr<QTemporaryDir> modules_;
    QString language_path() const {
        if (place_ == Place::local)
            return path_;
        if (place_ != Place::flash || !modules_ || !modules_->isValid())
            return {};
        const auto name = base(path_);
        if (!module_name(name))
            return modules_->filePath("untitled.py");
        return modules_->filePath(name);
    }
    static bool module_name(const QString& name) {
        static const QRegularExpression valid(R"(^[A-Za-z_][A-Za-z0-9_]*\.[Pp][Yy]$)");
        static const QRegularExpression reserved(R"(^(?:CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])\.)",
                                                 QRegularExpression::CaseInsensitiveOption);
        return valid.match(name).hasMatch() && !reserved.match(name).hasMatch();
    }
    std::size_t record_ = 0;
    QList<int> points_;
    QMap<QString, CodeHint> values_;
    QTimer diagnose_, poll_;
    template <class F> void guard(F&& fn) {
        try {
            fn();
        } catch (const std::exception& e) {
            if (const auto* error = dynamic_cast<const SourceError*>(&e))
                editor_->jump(int(error->line));
            QMessageBox::warning(this, editor_title(), localized_error(e.what()));
        }
    }
    bool dirty() const {
        return editor_->toPlainText() != saved_text_ || name_->text() != saved_name_;
    }
    void mark_dirty() {
        setWindowModified(dirty());
        if (armed_)
            editor_->set_breakpoints(points_);
    }
    void update_position() {
        const auto c = editor_->textCursor();
        position_->setText(
            ui("Line %1, column %2").arg(c.blockNumber() + 1).arg(c.positionInBlock() + 1));
    }
    bool discard() {
        if (!dirty())
            return true;
        const auto result = QMessageBox::question(
            this, editor_title(), ui("Save changes to %1?").arg(name_->text()),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (result == QMessageBox::Discard)
            return true;
        if (result != QMessageBox::Save)
            return false;
        bool done = false;
        guard([&] { done = save(false); });
        return done;
    }
    bool python_allowed() const {
        return can_edit_python(owner_.observation());
    }
    void require_language(bool python) const {
        if (python && !python_allowed())
            throw Fault("This ROM has no recognized MicroPython interpreter.");
    }
    void new_program(bool python) {
        require_language(python);
        if (discard())
            assign(python, Place::untitled, {}, {}, python ? "main.py" : "MAIN", {}, 0);
    }
    void set_message(const QString& text) {
        message_->setText(text);
        message_->setToolTip(text);
    }
    void configure_language() {
        CodeLanguage lang;
        lang.id = python_ ? "casio-python" : "casio-basic";
        if (python_) {
            lang.path = language_path();
            lang.open_definition = [this](const QString& file, int line) {
                guard([&] {
                    if (place_ == Place::flash && modules_ &&
                        QFileInfo(file).absolutePath() == modules_->path())
                        load("@flash/" + path_.left(path_.lastIndexOf('/') + 1) +
                                 QFileInfo(file).fileName(),
                             {}, line);
                    else if (place_ == Place::local)
                        load(file, {}, line);
                });
            };
        }
        if (!python_ && owner_.observation().loaded)
            lang.glyphs = owner_.runtime_.call(
                [](Session& session) { return ProgramFont(session.machine().flash_image()); });
        lang.comment = python_ ? "#" : "'";
        if (python_)
            lang.opens_block = [](const QString& prefix) {
                return prefix.section('#', 0, 0).trimmed().endsWith(':');
            };
        lang.sensitivity = python_ ? Qt::CaseSensitive : Qt::CaseInsensitive;
        lang.folds = [this](const auto& lines) { return programs::fold_ranges(lines, python_); };
        lang.breakpoint = [this](int line) { guard([&] { toggle(line); }); };
        lang.documentation = [this](const QString& word) {
            return programs::describe(word, python_);
        };
        lang.hover = [this](const QTextCursor& c) {
            const auto word = programs::word_at(c);
            auto hint = programs::describe(word, python_);
            if (values_.contains(word)) {
                if (hint.signature.startsWith("def ") || hint.signature.startsWith("class "))
                    return hint;
                return values_.value(word);
            }
            return hint;
        };
        editor_->configure(std::move(lang));
        highlight_->set_python(python_);
        while (auto* item = strip_layout_->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        const QStringList keys =
            python_ ? QStringList{"π", "√", "²", "×", "÷",     "≠",     "≤",
                                  "≥", "[", "]", ":", "print", "range", "casioplot"}
                    : QStringList{"→", "◢", "⇒", "≠", "≤",     "≥",    "π",    "√",
                                  "²", "×", "÷", "θ", "List ", "Mat ", "Prog "};
        const QStringList snippets = python_ ? QStringList{"math.pi", "math.sqrt(",
                                                           "**2",     "*",
                                                           "/",       "!=",
                                                           "<=",      ">=",
                                                           "[",       "]",
                                                           ":",       "print(",
                                                           "range(",  "from casioplot import *"}
                                             : keys;
        for (int i = 0; i < keys.size(); ++i) {
            auto* b = new QToolButton;
            b->setText(keys[i].trimmed());
            b->setToolTip(snippets[i]);
            b->setObjectName(QStringLiteral("insert-") + keys[i].trimmed());
            b->setFocusPolicy(Qt::NoFocus);
            strip_layout_->addWidget(b);
            connect(b, &QToolButton::clicked, this, [this, s = snippets[i]] {
                editor_->insertPlainText(s);
                editor_->setFocus();
            });
        }
        if (!python_) {
            auto* chars = new QToolButton;
            chars->setObjectName(QStringLiteral("program-characters"));
            chars->setText(QStringLiteral("Ω…"));
            chars->setToolTip(ui("Character set"));
            chars->setFocusPolicy(Qt::NoFocus);
            strip_layout_->addWidget(chars);
            connect(chars, &QToolButton::clicked, this, [this] {
                const auto word = pick_character(this, editor_->glyphs());
                if (!word.isEmpty()) {
                    editor_->snap_selection();
                    editor_->insertPlainText(word);
                }
                editor_->setFocus();
            });
        }
        strip_layout_->addStretch();
        auto* list = new QComboBox;
        list->setObjectName(QStringLiteral("program-command"));
        list->setEditable(true);
        list->setInsertPolicy(QComboBox::NoInsert);
        list->addItems(programs::vocabulary(python_));
        list->setCurrentIndex(-1);
        placeholder(list->lineEdit(), "Insert command…");
        list->setMinimumWidth(130);
        list->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        strip_layout_->addWidget(list);
        connect(list, &QComboBox::textActivated, this, [this, list](const QString& word) {
            editor_->insertPlainText(word);
            list->setCurrentIndex(-1);
            editor_->setFocus();
        });
    }
    void update_title() {
        const QString prefix = place_ == Place::main    ? ui("Main memory")
                               : place_ == Place::flash ? ui("Storage memory")
                               : place_ == Place::sd    ? ui("SD card")
                                                        : QString{};
        location_->setToolTip(path_);
        location_->setText(prefix.isEmpty() ? base(path_) : prefix + " / " + base(path_));
        setWindowTitle(name_->text() + "[*] - " + editor_title() + " - Emu98");
        setWindowModified(dirty());
    }
    void assign(bool python, Place place, const QString& path, StorageFile file,
                const QString& name, const QString& text, std::size_t record) {
        loading_ = true;
        editor_->detach_external();
        diagnose_.stop();
        armed_ = false;
        current_ = 0;
        points_.clear();
        values_.clear();
        python_ = python;
        place_ = place;
        path_ = path;
        original_ = std::move(file);
        record_ = record;
        debug_text_.clear();
        debug_name_.clear();
        rom_ = owner_.source_;
        saved_name_ = name;
        saved_text_ = text;
        mode_->setCurrentIndex(python ? 1 : 0);
        name_->setMaxLength(python ? 255 : 8);
        name_->setText(name);
        name_->setReadOnly(place != Place::untitled && (place != Place::local || !is_text(path)));
        configure_language();
        editor_->setPlainText(text);
        editor_->set_breakpoints({});
        editor_->set_diagnostic(0, {});
        set_message({});
        loading_ = false;
        update_title();
        update_position();
        observe();
        diagnose();
    }
    void diagnose() {
        int line = 0;
        QString message;
        if (!python_) {
            try {
                (void)basic_code(editor_->toPlainText().toStdString());
            } catch (const SourceError& e) {
                line = int(e.line);
                message = localized_error(e.what());
            }
        } else {
            // Only report unambiguous bracket errors. The guest compiler owns Python syntax.
            QList<QPair<QChar, int>> stack;
            const QString left = "([{", right = ")]}";
            QChar quote;
            bool triple = false;
            for (auto b = editor_->document()->begin(); b.isValid() && !line; b = b.next()) {
                const auto s = b.text();
                for (qsizetype i = 0; i < s.size(); ++i) {
                    const auto ch = s[i];
                    const bool run = s.size() - i >= 3 && s[i + 1] == ch && s[i + 2] == ch;
                    if (!quote.isNull()) {
                        if (ch == '\\') {
                            ++i;
                            continue;
                        }
                        if (ch == quote && (!triple || run)) {
                            quote = QChar{};
                            if (triple)
                                i += 2;
                        }
                    } else if (ch == '#')
                        break;
                    else if (ch == '\'' || ch == '"') {
                        quote = ch;
                        triple = run;
                        if (run)
                            i += 2;
                    } else if (left.contains(ch))
                        stack.append({ch, b.blockNumber() + 1});
                    else if (right.contains(ch) &&
                             (stack.isEmpty() ||
                              stack.takeLast().first != left.at(right.indexOf(ch)))) {
                        line = b.blockNumber() + 1;
                        break;
                    }
                }
            }
            if (!line && !stack.isEmpty())
                line = stack.last().second;
            if (line)
                message = ui("Mismatched brackets.");
        }
        editor_->set_diagnostic(line, message);
        if (line)
            set_message(ui("Line %1").arg(line) + "  " + message);
        else if (!armed_)
            set_message({});
    }
    bool blocked() const {
        return busy_ || owner_.serial_connected() || !owner_.playing_.empty() ||
               owner_.storage_dialog_active_ || owner_.import_future_ ||
               owner_.storage_panel_->busy();
    }
    template <class F> auto guest(F fn, const QString& message = {}) {
        const auto observed = owner_.observation();
        if (blocked() || !observed.loaded || observed.examination_mode)
            throw Fault(ui("Calculator storage is unavailable.").toStdString());
        busy_ = true;
        owner_.storage_busy(true, editor_title());
        setEnabled(false);
        const auto reset = qScopeGuard([&] {
            setEnabled(true);
            owner_.storage_busy(false);
            busy_ = false;
        });
        auto task = owner_.runtime_.submit(std::move(fn));
        return wait_for_guest(&owner_, task, editor_title(),
                              message.isEmpty() ? ui("Accessing calculator storage…") : message);
    }
    void load(const QString& requested, const QString& text, int line) {
        require_language(is_script(requested));
        Place place = Place::local;
        QString path = requested;
        if (path.startsWith("@ram/")) {
            place = Place::main;
            path.remove(0, 5);
        } else if (path.startsWith("@flash/")) {
            place = Place::flash;
            path.remove(0, 7);
        } else if (path.startsWith("@sd/")) {
            place = Place::sd;
            path.remove(0, 4);
        } else if (!QFileInfo(path).isAbsolute())
            place = is_script(path) ? Place::flash : Place::main;
        if (path == path_ && place == place_ && rom_ == owner_.source_ && line > 0 &&
            (text.isEmpty() || text == saved_text_)) {
            if (!dirty())
                sync(true);
            editor_->jump(line);
            return;
        }
        if (!discard())
            return;
        StorageFile file;
        if (place == Place::local)
            file = read_local(path);
        else if (place == Place::flash && !text.isEmpty() && is_script(path))
            file = {base(path).toStdString(), as_bytes(text, {})};
        else if (place == Place::flash && is_script(path)) {
            // Take one read-only catalog and batched exports. Neither the language
            // server nor a definition jump has access to writable guest media.
            auto bundle = guest([path](Session& s) {
                auto primary = read_guest(s, Place::flash, path);
                if (!primary)
                    throw Fault("Storage copy source changed; refresh storage");
                auto listing = s.storage_catalog();
                std::vector<StorageFile> siblings;
                std::vector<std::string> names;
                const auto flush = [&] {
                    if (names.empty())
                        return;
                    auto files = s.export_storage_batch(names);
                    for (auto& f : files)
                        siblings.push_back(std::move(f));
                    names.clear();
                };
                const auto folder = path.left(path.lastIndexOf('/') + 1);
                const auto directory =
                    path.contains('/') ? path.left(path.lastIndexOf('/')) : QString{};
                const auto primary_name = base(path);
                std::size_t total = 0;
                for (const auto& entry : listing.entries) {
                    const auto name = QString::fromStdString(entry.name);
                    if (directory.compare(QString::fromStdString(entry.directory),
                                          Qt::CaseInsensitive) != 0 ||
                        entry.size > max_source || !module_name(name) ||
                        name.compare(primary_name, Qt::CaseInsensitive) == 0)
                        continue;
                    if (names.size() == Session::export_file_limit ||
                        total + entry.size > Session::export_byte_limit) {
                        flush();
                        total = 0;
                    }
                    names.push_back((folder + name).toStdString());
                    total += entry.size;
                }
                flush();
                return std::pair{std::move(*primary), std::move(siblings)};
            });
            file = std::move(bundle.first);
            auto folder = std::make_unique<QTemporaryDir>();
            if (folder->isValid())
                for (const auto& entry : bundle.second) {
                    const auto name = base(QString::fromStdString(entry.name));
                    if (!module_name(name))
                        continue;
                    QFile module(folder->filePath(name));
                    if (module.open(QIODevice::NewOnly | QIODevice::WriteOnly))
                        module.write(reinterpret_cast<const char*>(entry.data.data()),
                                     qint64(entry.data.size()));
                }
            modules_ = std::move(folder);
        } else {
            auto got = guest([=](Session& s) { return read_guest(s, place, path); });
            if (!got)
                throw Fault("Storage copy source changed; refresh storage");
            file = std::move(*got);
        }
        if (is_text(path)) {
            auto source = source_text(file.data);
            auto name =
                is_script(path) ? base(path) : QFileInfo(path).completeBaseName().left(8).toUpper();
            assign(is_script(path), place, path, std::move(file), name, source, 0);
        } else {
            auto entries = open_basic_archive(file.data);
            std::size_t record = 0;
            if (entries.size() > 1) {
                QStringList names;
                for (const auto& e : entries)
                    names << QString::number(names.size() + 1) + ".  " +
                                 QString::fromStdString(e.name);
                bool ok = false;
                const auto selected = QInputDialog::getItem(this, editor_title(), ui("Program"),
                                                            names, 0, false, &ok);
                if (!ok)
                    return;
                record = std::size_t(names.indexOf(selected));
            }
            const auto& entry = entries.at(record);
            assign(false, place, path, std::move(file), QString::fromStdString(entry.name),
                   QString::fromStdString(entry.source), record);
        }
        if (line > 0)
            editor_->jump(line);
        if (place == Place::main || place == Place::flash) {
            sync(true);
            observe();
        }
    }
    StorageFile output(bool plain, bool whole) const {
        const auto text = editor_->toPlainText();
        if (plain)
            return {name_->text().toStdString(),
                    as_bytes(text, is_text(path_) ? original_.data : Bytes{})};
        if (whole && !path_.isEmpty() && !is_text(path_))
            return edit_basic_archive(original_, record_, text.toStdString());
        return make_basic_program(name_->text().toStdString(), text.toStdString());
    }
    void write(Place place, const QString& path, const StorageFile& file,
               const std::optional<StorageFile>& expected) {
        guest([=](Session& s) {
            const auto old = read_guest(s, place, path);
            if (bool(old) != bool(expected) ||
                (old && old->data != expected->data &&
                 (!is_script(path) || source_text(old->data) != source_text(expected->data))))
                throw Fault("Storage copy source changed; refresh storage");
            if (!old || old->data != file.data)
                write_guest(s, place, path, file, old);
        });
        owner_.storage_panel_->invalidate();
        owner_.memory_->clear();
    }
    bool save(bool as) {
        QString path = path_;
        // CG program records are readable, but native main-memory writes
        // require a different protocol from the monochrome models.
        as = as || place_ == Place::untitled ||
             (place_ == Place::main && owner_.observation().profile.color_lcd);
        if (as) {
            auto initial = place_ == Place::local
                               ? path_
                               : QDir(file_dialog_directory())
                                     .filePath(name_->text() + (python_ ? "" : ".g1m"));
            QFileDialog dialog(this, ui("Save as…"), initial,
                               python_ ? "Python (*.py)" : "CASIO BASIC (*.g1m);;BASIC (*.bas)");
            dialog.setAcceptMode(QFileDialog::AcceptSave);
            dialog.setDefaultSuffix(python_ ? "py" : "g1m");
            connect(&dialog, &QFileDialog::filterSelected, this, [&dialog](const QString& filter) {
                dialog.setDefaultSuffix(filter.contains("*.bas")  ? "bas"
                                        : filter.contains("*.py") ? "py"
                                                                  : "g1m");
            });
            if (!dialog.exec())
                return false;
            path = dialog.selectedFiles().first();
            if (python_ ? !is_script(path)
                        : !(path.endsWith(".bas", Qt::CaseInsensitive) ||
                            path.endsWith(".g1m", Qt::CaseInsensitive)))
                throw Fault(ui("Choose a matching program file extension.").toStdString());
        }
        const auto target = as ? Place::local : place_;
        auto file = output(is_text(path), true);
        file.name = base(path).toStdString();
        if (target == Place::local) {
            if (!as && read_local(path).data != original_.data)
                throw Fault(ui("The file has changed. Reopen it or use Save as.").toStdString());
            QSaveFile out(path);
            if (!out.open(QIODevice::WriteOnly) ||
                out.write(reinterpret_cast<const char*>(file.data.data()),
                          qint64(file.data.size())) != qint64(file.data.size()) ||
                !out.commit())
                throw Fault(out.errorString().toStdString());
        } else {
            check_rom();
            if (file.data != original_.data) {
                if (armed_) {
                    if (QMessageBox::question(this, editor_title(),
                                              ui("Stop debugging to update the program?")) !=
                        QMessageBox::Yes)
                        return false;
                    detach(false);
                }
                write(target, path, file, original_);
            }
        }
        if (is_text(path))
            record_ = 0;
        path_ = path;
        place_ = target;
        original_ = std::move(file);
        if (python_ && as) {
            name_->setText(base(path));
            editor_->set_source_path(language_path());
        }
        saved_name_ = name_->text();
        saved_text_ = editor_->toPlainText();
        name_->setReadOnly(place_ != Place::local || !is_text(path_));
        update_title();
        set_message(ui("Saved."));
        return true;
    }
    void check_rom() const {
        require_language(python_);
        if (place_ != Place::untitled && place_ != Place::local && rom_ != owner_.source_)
            throw Fault("Storage copy source changed; refresh storage");
    }
    QString debug_text_, debug_name_;
    bool matches() const {
        return name_->text() == debug_name_ && editor_->toPlainText() == debug_text_;
    }
    bool deploy() {
        check_rom();
        QString filename = name_->text() + (python_ ? "" : ".g1m");
        if (python_ && (!is_script(filename) || filename.size() < 4 || filename.contains('/') ||
                        filename.contains('\\')))
            throw Fault("Select a Python script.");
        const auto dest = python_ ? Place::flash : Place::main;
        const auto profile = owner_.observation().profile;
        if (python_ && place_ == Place::flash && is_cg100_family(profile.id))
            filename = path_;
        const bool same = place_ == dest && filename == path_;
        if (!python_ && profile.color_lcd) {
            if (!same || dirty() || is_cg100_family(profile.id))
                throw Fault("Main memory import is unavailable on this calculator");
            const auto old = guest([=](Session& s) { return read_guest(s, dest, filename); });
            if (!old || old->data != original_.data)
                throw Fault("Storage copy source changed; refresh storage");
            return true;
        }
        const auto file = output(python_, false);
        if (armed_ && !matches()) {
            if (QMessageBox::question(this, editor_title(),
                                      ui("Stop debugging to update the program?")) !=
                QMessageBox::Yes)
                return false;
            detach(false);
        }
        if (armed_ && matches())
            return true;
        auto old = guest([=](Session& s) { return read_guest(s, dest, filename); });
        if (old && (old->data == file.data ||
                    (python_ && source_text(old->data) == editor_->toPlainText())))
            return true;
        if (same && (!old || (old->data != original_.data &&
                              (!python_ || source_text(old->data) != saved_text_))))
            throw Fault("Storage copy source changed; refresh storage");
        if (!same && old &&
            QMessageBox::question(
                this, editor_title(), ui("Replace %1 on the calculator?").arg(filename),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return false;
        write(dest, filename, file, old);
        if (same) {
            original_ = file;
            saved_text_ = editor_->toPlainText();
            saved_name_ = name_->text();
            update_title();
        }
        set_message(ui("Sent to calculator."));
        return true;
    }
    static void basic_point(Machine& m, const std::string& program, int line, bool set) {
        for (const auto& p : m.debug_basic_programs()) {
            if (p.name != program)
                continue;
            for (const auto& st : p.statements)
                if (st.breakable && st.line == u32(line)) {
                    if (set)
                        m.debug_basic_break(program, st.offset);
                    else
                        m.debug_basic_remove(program, st.offset);
                    if (set)
                        return;
                }
            if (!set)
                return;
        }
        throw Fault(ui("Choose an executable BASIC line.").toStdString());
    }
    void toggle(int line) {
        const bool set = !points_.contains(line);
        if (armed_ && matches() && !blocked()) {
            const auto program = name_->text().toStdString();
            owner_.runtime_.call([&](Session& s) {
                auto& m = s.machine();
                if (!python_)
                    basic_point(m, program, line, set);
                else if (set)
                    m.debug_python_break(u32(line));
                else
                    m.debug_python_remove(u32(line));
            });
        }
        if (set)
            points_ << line;
        else
            points_.removeAll(line);
        editor_->set_breakpoints(points_, matches() ? current_ : 0);
    }
    bool nested_cg_script() const {
        // The native Python app lists scripts only in the storage root.
        return python_ && place_ == Place::flash && path_.contains('/') &&
               owner_.observation().profile.color_lcd;
    }
    void start_debug() {
        if (blocked() || nested_cg_script())
            return;
        check_rom();
        if (armed_ && matches() && current_ && !completed_) {
            step(BasicStep::resume);
            return;
        }
        if (armed_ && completed_)
            detach(false);
        if (!deploy())
            return;
        const auto source = editor_->toPlainText();
        const auto name = name_->text();
        const bool py = python_;
        std::vector<u32> lines;
        for (auto line : points_)
            lines.push_back(u32(line));
        owner_.set_running(false);
        const bool paused = guest(
            [=](Session& s) {
                const auto text = source.toStdString();
                s.launch_program(name.toStdString(),
                                 py ? std::optional<std::string_view>(text) : std::nullopt, lines);
                return s.machine().at_breakpoint();
            },
            ui("Starting the program on the calculator…"));
        armed_ = true;
        completed_ = false;
        rom_ = owner_.source_;
        debug_text_ = source;
        debug_name_ = name;
        if (python_)
            owner_.python_layout();
        else
            owner_.basic_layout();
        set_message({});
        if (paused) {
            owner_.refresh();
            sync(false);
        } else
            owner_.set_running(true);
        observe();
    }
    void step(BasicStep op) {
        if (!armed_ || !matches() || blocked())
            return;
        owner_.runtime_.call([&](Session& s) {
            if (python_)
                s.machine().debug_python_step(op);
            else
                s.machine().debug_basic_step(op);
        });
        current_ = 0;
        values_.clear();
        editor_->set_breakpoints(points_);
        set_message({});
        owner_.set_running(true);
    }
    void detach(bool refresh_storage = true) {
        if (armed_ && !blocked()) {
            owner_.set_running(false);
            guest([py = python_](Session& s) { s.stop_program(py); },
                  ui("Stopping the program on the calculator…"));
            armed_ = false;
            completed_ = false;
            values_.clear();
            current_ = 0;
            editor_->set_breakpoints(points_);
            set_message({});
            owner_.refresh();
            if (refresh_storage)
                owner_.storage_panel_->request_refresh();
        }
    }
    void sync(bool attach) {
        if (!owner_.observation().loaded || blocked() || rom_ != owner_.source_ ||
            nested_cg_script())
            return;
        const auto program = name_->text().toStdString();
        const bool py = python_;
        struct State {
            bool active = false, completed = false;
            int line = 0;
            QList<int> points;
            QMap<QString, QString> variables;
            std::vector<PythonVariable> python_variables;
            QString error;
        };
        auto state = owner_.runtime_.call([&](Session& s) {
            State result;
            auto& m = s.machine();
            if (py) {
                const auto p = m.debug_python_inspection();
                if (!p.enabled || p.file != program)
                    return result;
                result.active = true;
                for (auto line : p.breakpoints)
                    result.points << int(line);
                if (p.stopped) {
                    result.line = int(p.line);
                    result.completed = p.completed;
                    result.python_variables = p.variables;
                    result.error = QString::fromStdString(p.exception);
                }
            } else {
                const auto b = m.debug_basic_inspection();
                if (!b.enabled)
                    return result;
                result.active = true;
                result.completed = b.completion.has_value();
                if (b.location && b.location->program == program) {
                    result.line = int(b.location->line);
                    for (const auto& v : inspect_basic_scalars(m))
                        if (v.value)
                            result.variables.insert(QString(QChar::fromLatin1(v.name)),
                                                    QString::fromStdString(*v.value));
                }
                for (const auto& item : m.debug_basic_programs())
                    if (item.name == program)
                        for (const auto& p : b.breakpoints)
                            if (p.program == program)
                                for (const auto& st : item.statements)
                                    if (st.offset == p.offset)
                                        result.points << int(st.line);
            }
            return result;
        });
        armed_ = state.active;
        if (armed_ && attach) {
            debug_name_ = name_->text();
            debug_text_ = editor_->toPlainText();
        }
        if (armed_)
            points_ = state.points;
        values_.clear();
        for (auto it = state.variables.cbegin(); it != state.variables.cend(); ++it)
            values_.insert(it.key(),
                           CodeHint{it.key() + " = " + it.value(), ui("Current value"), {}, true});
        for (const auto& v : state.python_variables) {
            const auto name = QString::fromStdString(v.name);
            if (!v.local() && values_.contains(name))
                continue;
            const auto type = v.type.empty() ? QString{} : ": " + QString::fromStdString(v.type);
            values_.insert(name, CodeHint{name + type + " = " + QString::fromStdString(v.value),
                                          ui("Current value") + "  " + python_scope_name(v, true),
                                          {},
                                          true});
        }
        if (state.line && current_ != state.line) {
            editor_->jump(state.line);
            set_message(state.error.isEmpty() ? ui("Line %1").arg(state.line) : state.error);
        }
        current_ = state.line;
        completed_ = state.completed;
        editor_->set_breakpoints(points_, current_);
    }
    void observe() {
        const auto obs = owner_.observation();
        const bool allow_python = can_edit_python(obs);
        new_python_->setVisible(allow_python);
        if (allow_python && mode_->count() == 1)
            mode_->addItem("CASIO Python");
        else if (!allow_python && mode_->count() == 2)
            mode_->removeItem(1);
        // Preserve unsaved local source across ROM switches. An incompatible
        // machine must never silently relabel Python as BASIC or receive it.
        mode_->setCurrentIndex(python_ ? (allow_python ? 1 : -1) : 0);
        const bool ok =
            obs.loaded && (!python_ || allow_python) && !blocked() && !obs.examination_mode;
        if (armed_ && (!obs.loaded || rom_ != owner_.source_)) {
            armed_ = false;
            current_ = 0;
            values_.clear();
            editor_->set_breakpoints(points_);
        }
        if (armed_ && ok && !obs.running && matches()) {
            try {
                sync(false);
            } catch (const std::exception& e) {
                armed_ = false;
                current_ = 0;
                set_message(localized_error(e.what()));
            }
        } else if (armed_ && current_ && (obs.running || !matches())) {
            current_ = 0;
            values_.clear();
            editor_->set_breakpoints(points_);
        }
        for (auto* a : steps_)
            a->setEnabled(ok && armed_ && current_ && !obs.running && matches() &&
                          (!completed_ || a == steps_.at(1)));
        stop_->setEnabled(ok && armed_);
        upload_->setEnabled(ok && (python_ || !obs.profile.color_lcd));
        const bool can_debug =
            python_ ? obs.python_available && !nested_cg_script()
                    : !obs.profile.color_lcd ||
                          (!is_cg100_family(obs.profile.id) && place_ == Place::main && !dirty());
        debug_->setEnabled(ok && can_debug && !(armed_ && obs.running && matches()));
        const auto label =
            armed_ && matches() && current_ && !completed_ ? ui("Continue") : ui("Start debugging");
        if (debug_->text() != label) {
            debug_->setText(label);
            debug_->setToolTip(label + "  (F5)");
        }
    }
};
void CalculatorWindow::open_program_editor(const QString& path, const QString& text, int line) {
    auto* window = dynamic_cast<ProgramEditor*>(
        findChild<QMainWindow*>("program-editor-window", Qt::FindDirectChildrenOnly));
    if (!window)
        window = new ProgramEditor(*this);
    window->open(path, text, line);
}
bool CalculatorWindow::close_program_editor() {
    auto* window = findChild<QMainWindow*>("program-editor-window", Qt::FindDirectChildrenOnly);
    return !window || !window->isVisible() || window->close();
}
} // namespace emu98::desktop

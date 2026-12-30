#include "desktop_shell.hpp"
#include "guest_task.hpp"
#include "editor_find.hpp"
#include "validated_input.hpp"
#include "debug_workspace.hpp"
#include "python_project.hpp"
#include "import_conflicts.hpp"
#include "character_picker.hpp"
#include "emu98/sd_catalog.hpp"
#include "workbench.hpp"
#include "program_language.hpp"
#include "macro_editor.hpp"
#include "resource_library.hpp"
#include "storage_dialog.hpp"
#include "emu98/program_source.hpp"
#include "emu98/program_archive.hpp"
#include <QAction>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDialogButtonBox>
#include <QTreeWidget>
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
using python_project::max_source;
using python_project::module_name;
using python_project::read_local;

QString editor_title() {
    return ui("Program editor");
}
QString file_types(bool allow_python) {
    if (!allow_python)
        return QStringLiteral(
            "Casio BASIC / e98 BASIC (*.g1m *.G1M *.bas *.BAS *.e98bas *.E98BAS)");
    return QStringLiteral("Casio BASIC / MicroPython / e98 BASIC (*.g1m *.G1M *.bas *.BAS *.py "
                          "*.PY *.e98bas *.E98BAS)");
}
QString base(const QString& name) {
    return name.section('/', -1);
}
QString basic_name(const QString& path) {
    const auto stem = QFileInfo(path).completeBaseName().toUpper();
    // Keep both the descriptive prefix and a trailing revision or sequence
    // number. The proposed calculator name remains editable before transfer.
    return stem.size() > 8 ? stem.left(4) + stem.right(4) : stem;
}
bool is_script(const QString& path) {
    return path.endsWith(".py", Qt::CaseInsensitive);
}
bool is_text(const QString& path) {
    return is_script(path) || path.endsWith(".bas", Qt::CaseInsensitive) ||
           path.endsWith(".e98bas", Qt::CaseInsensitive);
}
std::vector<std::u16string> card_path(const QString& path) {
    std::vector<std::u16string> result;
    for (const auto& part : path.split('/'))
        result.push_back(part.toStdU16String());
    return result;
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
        if (old && old->name != batch.front().name)
            session.rename_main_program(*old, batch.front());
        else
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
// Python imports refer to fixed module names. Use the same command links as
// file-copy conflicts, with no rename/copy option that would break imports.
class ProjectDialog final : public QDialog {
  public:
    QTreeWidget* files;
    ProjectDialog(QWidget& parent, const QString& title, const QString& action, bool pick)
        : QDialog(&parent), files(choice_files(this, !pick)) {
        setWindowTitle(title);
        setObjectName(pick ? "python-module-picker" : "python-transfer");
        auto* layout = new QVBoxLayout(this);
        files->setRootIsDecorated(false);
        layout->addWidget(files, 1);
        auto* apply = choice_link(layout, "python-accept", QStyle::SP_ArrowRight, action);
        connect(apply, &QPushButton::clicked, this, &QDialog::accept);
        auto* cancel = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
        connect(cancel, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addWidget(cancel);
        if (pick)
            connect(files, &QTreeWidget::itemActivated, this, &QDialog::accept);
        else
            cancel->button(QDialogButtonBox::Cancel)->setFocus();
        size_desktop_window(*this, {430, 240}, {590, 300});
    }
    QTreeWidgetItem* add(const QString& name, const QString& origin, qulonglong size,
                         const QString& action = {}) {
        const auto source = QDir::toNativeSeparators(origin);
        auto* row = new QTreeWidgetItem(files, {name, source, display_size(size), action});
        row->setToolTip(0, name);
        row->setToolTip(1, source);
        return row;
    }
};
QString pick_module(QWidget& parent, const QString& name, const QStringList& matches) {
    ProjectDialog dialog(parent, ui("Multiple files match %1.").arg(name), ui("Use this file"),
                         true);
    for (const auto& path : matches) {
        const QFileInfo info(path);
        auto* row = dialog.add(info.fileName(), path, qulonglong(info.size()));
        if (info.fileName() == name)
            dialog.files->setCurrentItem(row);
    }
    if (!dialog.files->currentItem())
        dialog.files->setCurrentItem(dialog.files->topLevelItem(0));
    if (dialog.exec() != QDialog::Accepted)
        return {};
    return matches.value(dialog.files->indexOfTopLevelItem(dialog.files->currentItem()));
}
bool confirm_project(QWidget& parent, const QString& entry, const python_project::Project& project,
                     const python_project::Files& flash) {
    ProjectDialog dialog(parent, entry, ui("Send to calculator"), false);
    const auto show = [&](const QString& key) {
        const auto it = project.constFind(key);
        const auto& doc = it.value();
        const auto old = flash.constFind(key);
        const bool added = old == flash.cend();
        const bool same = !added && old->data == doc.file.data;
        const auto name = QString::fromStdString(added ? doc.file.name : old->name);
        const auto action = added ? ui("Add") : same ? ui("Unchanged") : ui("Replace");
        const auto source = same                 ? ui("Storage memory")
                            : doc.path.isEmpty() ? editor_title()
                                                 : doc.path;
        dialog.add(name, source, doc.file.data.size(), action);
    };
    const auto first = entry.toCaseFolded();
    show(first);
    for (auto it = project.cbegin(); it != project.cend(); ++it)
        if (it.key() != first)
            show(it.key());
    return dialog.exec() == QDialog::Accepted;
}
Bytes as_bytes(QString text, const Bytes& original) {
    const auto raw =
        QByteArrayView(reinterpret_cast<const char*>(original.data()), qsizetype(original.size()));
    // Match VS Code's text buffer builder: each CRLF is one line break,
    // bare CR counts with CRLF, and LF wins ties.
    const auto cr = raw.count('\r');
    const auto lf = raw.count('\n') - raw.count("\r\n");
    bool windows_eol = cr > lf;
#ifdef Q_OS_WIN
    if (!cr && !lf)
        windows_eol = true;
#endif
    if (windows_eol)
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
        size_desktop_window(*this, {580, 380}, {900, 620});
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
                           [this] { script_ ? new_script() : new_program(python_); });
        auto* menu = new QMenu(bar);
        menu->addAction("Casio BASIC", this, [this] { new_program(false); });
        new_python_ = menu->addAction("MicroPython", this, [this] { new_program(true); });
        menu->addAction("e98 BASIC", this, [this] { new_script(); });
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
        tool("program-external", "Open in external editor", ToolIcon::external, {}, [this] {
            editor_->open_external(script_ ? ".e98bas" : python_ ? ".py" : ".bas", name_->text());
            update_title();
        });
        bar->addSeparator();
        tool("program-undo", "Undo", ToolIcon::undo, QKeySequence::Undo,
             [this] { editor_->undo(); });
        tool("program-redo", "Redo", ToolIcon::redo, QKeySequence::Redo,
             [this] { editor_->redo(); });
        tool("program-find", "Find…", ToolIcon::find, QKeySequence::Find,
             [this] { find_->open(false); });
        const auto find_action = [this](const char* id, const char* title, const char* key,
                                        auto fn) {
            auto* action = caption(new QAction(this), title);
            action->setObjectName(id);
            action->setShortcut(QKeySequence(QString::fromLatin1(key)));
            addAction(action);
            connect(action, &QAction::triggered, this, fn);
        };
        find_action("program-replace", "Replace with", "Ctrl+H", [this] { find_->open(true); });
        find_action("program-next", "Next match", "F3", [this] { find_->navigate(false); });
        find_action("program-previous", "Previous match", "Shift+F3",
                    [this] { find_->navigate(true); });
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
        debug_ =
            tool("program-debug", "Start debugging", ToolIcon::run, QKeySequence("F5"), [this] {
                if (!script_) {
                    start_debug();
                    return;
                }
                if (editor_->sync_external())
                    owner_.run_script(editor_->toPlainText(), test_);
            });
        auto* toggleAction = caption(new QAction(this), "Toggle breakpoint");
        toggleAction->setObjectName(QStringLiteral("program-breakpoint"));
        toggleAction->setShortcut(QKeySequence("F9"));
        addAction(toggleAction);
        connect(toggleAction, &QAction::triggered, this,
                [this] { guard([this] { toggle(editor_->textCursor().blockNumber() + 1); }); });
        auto* edit = caption(new QAction(this), "Edit breakpoint…");
        edit->setObjectName("program-edit-breakpoint");
        edit->setShortcut(QKeySequence("Shift+F9"));
        addAction(edit);
        connect(edit, &QAction::triggered, this,
                [this] { editor_->edit_breakpoint(editor_->textCursor().blockNumber() + 1); });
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
        tool("program-preferences", "Editor", ToolIcon::settings, {}, [this] {
            owner_.preferences(script_ ? "e98-basic" : python_ ? "casio-python" : "casio-basic");
        });
        tool("program-help", "User manual", ToolIcon::help, QKeySequence("F1"), [this] {
            owner_.show_manual(script_   ? QStringLiteral("e98-basic")
                               : python_ ? QStringLiteral("casio-python")
                                         : QStringLiteral("casio-basic"),
                               editor_->manual_symbol());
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
        mode_->addItem("Casio BASIC");
        mode_->addItem("e98 BASIC");
        header->addWidget(mode_);
        name_ = new QLineEdit;
        name_->setObjectName(QStringLiteral("program-name"));
        placeholder(name_, "Program name");
        auto* name_warning = input_warning(name_);
        connect(name_, &QLineEdit::textChanged, this, [this, name_warning] {
            show_input_warning(name_, name_warning, program_name_error());
        });
        header->addWidget(name_, 1);
        location_ = new QLabel;
        location_->setTextFormat(Qt::PlainText);
        location_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        location_->setWordWrap(true);
        location_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        header->addWidget(location_, 2);
        strip_ = new QWidget;
        strip_->setObjectName("program-key-strip");
        layout->addWidget(strip_);
        strip_layout_ = new QHBoxLayout(strip_);
        strip_layout_->setContentsMargins(0, 0, 0, 0);
        strip_layout_->setSpacing(3);
        editor_ = new CodeEditor(this);
        find_ = new EditorFind(editor_);
        editor_->setObjectName(QStringLiteral("program-source"));
        editor_->install_wrap_action(bar);
        editor_->setTabStopDistance(4 * QFontMetricsF(editor_->font()).horizontalAdvance(' '));
        layout->addWidget(editor_, 1);
        position_ = new QLabel;
        statusBar()->addPermanentWidget(position_);
        message_ = new QLabel;
        message_->setTextFormat(Qt::PlainText);
        statusBar()->addWidget(message_, 1);
        connect(mode_, &QComboBox::activated, this, [this](int index) {
            const int current = mode_index();
            mode_->setCurrentIndex(current);
            if (index != current)
                guard(
                    [&] { index == mode_->count() - 1 ? new_script() : new_program(index == 1); });
        });
        connect(editor_, &QPlainTextEdit::cursorPositionChanged, this,
                [this] { update_position(); });
        connect(editor_, &QPlainTextEdit::textChanged, this, [this] {
            if (loading_)
                return;
            const auto moved = editor_->breakpoint_conditions();
            if (moved != points_) {
                points_ = moved;
                remember_points();
            }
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
        assign(false, Place::untitled, {}, {}, "MAIN", {}, 0);
    }
    void open(const QString& path, const QString& source, int line) {
        show();
        raise();
        activateWindow();
        observe();
        if (!path.isEmpty())
            guard([&] { load(path, source, line); });
        else if (!source.isEmpty() && !busy_ && discard()) {
            modules_.reset();
            assign(true, Place::untitled, {}, {}, "example.py", {}, 0);
            editor_->setPlainText(source);
            update_title();
        }
        editor_->setFocus();
    }

    void open_script(const QString& path, const QString& text, int line, bool test) {
        show();
        raise();
        activateWindow();
        if (!busy_)
            guard([&] { load_script(path, text, line, test); });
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
    EditorFind* find_;
    CodeEditor* editor_;
    QSyntaxHighlighter* highlight_ = nullptr;
    QComboBox* mode_;
    QLineEdit* name_;
    QWidget* strip_;
    QHBoxLayout* strip_layout_;
    QLabel *location_, *position_, *message_;
    QAction *upload_, *debug_, *stop_, *new_python_;
    QList<QAction*> steps_;
    bool script_ = false, test_ = false;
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
    std::size_t record_ = 0;
    EditorBreakpoints points_;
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
        if (armed_ && current_)
            editor_->set_breakpoints(points_);
    }
    void update_position() {
        const auto c = editor_->textCursor();
        position_->setText(
            ui("Line %1, column %2").arg(c.blockNumber() + 1).arg(c.positionInBlock() + 1));
    }
    bool discard() {
        // Modal save prompts process timer events. Do not switch to a stopped
        // dependency while answering a prompt about the unsaved entry file.
        const bool polling = poll_.isActive();
        poll_.stop();
        const auto resume = qScopeGuard([&] {
            if (polling)
                poll_.start();
        });
        restore_entry();
        if (!editor_->sync_external(true))
            return false;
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
        const auto obs = owner_.observation();
        return !obs.loaded || obs.python_available;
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
    int mode_index() const {
        return script_ ? mode_->count() - 1 : python_ ? 1 : 0;
    }
    void new_script() {
        load_script({}, {}, 0, false);
    }
    void load_script(const QString& reference, const QString& text, int line, bool test) {
        const auto path = resource_path(reference);
        const bool built_in = !path.isEmpty() && (reference.startsWith("data:built-in/") ||
                                                  QFileInfo(path).absoluteDir() ==
                                                      QDir(resource_directory("macro", true)));
        if (!path.isEmpty() && script_ && path == path_ && line > 0 && dirty()) {
            editor_->jump(line);
            return;
        }
        if (!discard())
            return;
        const bool local = !path.isEmpty() && !built_in;
        StorageFile file;
        if (reference.startsWith("data:")) {
            const auto bytes = read_resource(reference, max_source);
            file = StorageFile{base(path).toStdString(), {bytes.begin(), bytes.end()}};
        } else if (local || built_in)
            file = read_local(path);
        const auto name = path.isEmpty() ? QStringLiteral("script.e98bas") : base(path);
        const auto source = path.isEmpty() ? QString{} : python_project::text(file.data);
        modules_.reset();
        assign(false, local ? Place::local : Place::untitled, local ? path : QString{},
               std::move(file), name, source, 0, true, test);
        // A library preview may predate a save in discard(). Read an existing
        // document once from disk and use supplied source only for new buffers.
        if (path.isEmpty() && !text.isEmpty())
            editor_->setPlainText(text);
        if (line > 0)
            editor_->jump(line);
    }
    void set_message(const QString& text) {
        message_->setText(text);
        message_->setToolTip(text);
    }
    std::optional<std::string> glyph_rom_;
    std::optional<std::string> glyph_rom() const {
        if (!owner_.observation().loaded)
            return std::nullopt;
        return owner_.rom_identity_.sha256;
    }
    bool graph_modules_ = true;
    bool graph_modules_available() const {
        return !owner_.observation().loaded ||
               owner_.rom_identity_.board == BoardVariant::graph35e2;
    }
    void configure_language() {
        delete highlight_;
        highlight_ = nullptr;
        if (script_) {
            glyph_rom_ = glyph_rom();
            const auto obs = owner_.observation();
            std::span<const KeyBinding> bindings;
            if (obs.loaded)
                bindings = key_bindings(owner_.rom_identity_.board == BoardVariant::fd10_pro
                                            ? "fx-fd10-pro"
                                            : obs.profile.id);
            editor_->configure(macros::editor_language(editor_, bindings));
            highlight_ = new macros::Highlighter(editor_);
            strip_->hide();
            return;
        }
        CodeLanguage lang;
        lang.id = python_ ? "casio-python" : "casio-basic";
        if (python_) {
            graph_modules_ = graph_modules_available();
            lang.graph_modules = graph_modules_;
            lang.path = language_path();
            lang.open_definition = [this](const QString& file, int line) {
                guard([&] {
                    if (place_ == Place::flash && modules_ &&
                        QFileInfo(file).absolutePath() == modules_->path())
                        load("@flash/" + QFileInfo(file).fileName(), {}, line);
                    else if (place_ == Place::local)
                        load(file, {}, line);
                });
            };
        }
        glyph_rom_ = python_ ? std::nullopt : glyph_rom();
        if (glyph_rom_)
            lang.glyphs = owner_.runtime_.call(
                [](Session& session) { return ProgramFont(session.machine().flash_image()); });
        lang.comment = python_ ? "#" : "'";
        if (python_)
            lang.opens_block = [this](const QString& prefix) {
                if (!prefix.contains(':'))
                    return false;
                QString quote;
                const auto current = editor_->textCursor().block();
                for (auto row = editor_->document()->begin(); row != current; row = row.next())
                    programs::python_header(row.text(), quote);
                return programs::python_header(prefix, quote);
            };
        lang.sensitivity = python_ ? Qt::CaseSensitive : Qt::CaseInsensitive;
        lang.folds = [this](const auto& lines) { return programs::fold_ranges(lines, python_); };
        lang.breakpoint = [this](int line) { guard([&] { toggle(line); }); };
        lang.edit_breakpoint = [this](int line, SourceCondition condition) {
            guard([&] { change_point(line, true, condition); });
        };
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
        auto* highlight = new programs::Highlight(editor_);
        highlight->set_python(python_);
        highlight_ = highlight;
        while (auto* item = strip_layout_->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        strip_->setVisible(!python_);
        if (python_)
            return;
        const QStringList keys{"→", "◢", "⇒", "≠", "≤",     "≥",    "π",    "√",
                               "²", "×", "÷", "θ", "List ", "Mat ", "Prog "};
        for (int i = 0; i < keys.size(); ++i) {
            auto* b = new QToolButton;
            b->setText(keys[i].trimmed());
            b->setAccessibleName(b->text());
            if (keys[i].size() == 1 && editor_->glyphs().available()) {
                const auto token = basic_tokens_in(keys[i].toStdString());
                if (token.size() == 1) {
                    const auto pixels = editor_->glyphs().columns(token.front().code);
                    if (!pixels.empty()) {
                        b->setIcon(program_glyph(pixels, b->palette(), 2));
                        b->setIconSize(QSize(12, 16));
                    }
                }
            }
            b->setToolTip(keys[i]);
            b->setObjectName(QStringLiteral("insert-") + keys[i].trimmed());
            b->setFocusPolicy(Qt::NoFocus);
            strip_layout_->addWidget(b);
            connect(b, &QToolButton::clicked, this, [this, s = keys[i]] {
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
        const auto external = editor_->external_path();
        const QString location = !external.isEmpty() ? QDir::toNativeSeparators(external)
                                 : prefix.isEmpty()  ? QDir::toNativeSeparators(path_)
                                                     : prefix + " / " + path_;
        location_->setText(location);
        location_->setToolTip(location);
        setWindowTitle(name_->text() + "[*] - " + editor_title() + " - Emu98");
        setWindowModified(dirty());
    }
    void assign(bool python, Place place, const QString& path, StorageFile file,
                const QString& name, const QString& text, std::size_t record, bool script = false,
                bool test = false) {
        loading_ = true;
        find_->dismiss();
        editor_->detach_external();
        diagnose_.stop();
        armed_ = false;
        current_ = 0;
        points_.clear();
        values_.clear();
        project_.clear();
        pinned_.reset();
        python_ = python;
        script_ = script;
        test_ = test;
        upload_->setVisible(!script);
        stop_->setVisible(!script);
        for (auto* a : steps_)
            a->setVisible(!script);
        for (const auto* id : {"program-breakpoint", "program-edit-breakpoint"})
            findChild<QAction*>(id)->setEnabled(!script);
        place_ = place;
        path_ = path;
        original_ = std::move(file);
        record_ = record;
        debug_text_.clear();
        debug_name_.clear();
        rom_ = owner_.source_;
        saved_name_ = name;
        saved_text_ = text;
        mode_->setCurrentIndex(mode_index());
        name_->setMaxLength(255);
        name_->setText(name);
        name_->setReadOnly(python && place != Place::untitled && place != Place::local);
        configure_language();
        editor_->setPlainText(text);
        if (!script && !path.isEmpty()) {
            points_ = document_points_.value(current_point_key());
            points_.erase(points_.upperBound(editor_->blockCount()), points_.end());
        }
        editor_->set_breakpoints(points_);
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
        if (script_) {
            try {
                (void)macros::compile(editor_->toPlainText(), {}, nullptr, false);
            } catch (const macros::Diagnostic& e) {
                line = std::max(1, e.line);
                message = QString::fromUtf8(e.what());
            }
        } else if (!python_) {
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
            set_message(script_ ? message : ui("Line %1").arg(line) + "  " + message);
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
        if (requested.endsWith(".e98bas", Qt::CaseInsensitive)) {
            load_script(requested, text, line, false);
            return;
        }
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
        if (armed_ && python_ && matches() && is_script(path) && line > 0 &&
            (place == Place::local || place == Place::flash) && rom_ == owner_.source_ &&
            open_debug_document(place, path, line))
            return;
        if (path == path_ && place == place_ && rom_ == owner_.source_ && line > 0 &&
            (text.isEmpty() || text == saved_text_)) {
            if (!dirty())
                sync(true);
            editor_->jump(line);
            return;
        }
        if (!discard())
            return;
        modules_.reset();
        StorageFile file;
        if (place == Place::local)
            file = read_local(path);
        else if (place == Place::flash && !text.isEmpty() && is_script(path))
            file = {base(path).toStdString(), as_bytes(text, {})};
        else if (place == Place::flash && is_script(path)) {
            // Keep the analyzer's read-only sibling directory separate from the guest disk.
            auto files = guest([](Session& s) { return python_project::installed(s); });
            const auto key = path.toCaseFolded();
            if (files.contains(key))
                file = files.take(key);
            else {
                auto got = guest([path](Session& s) { return read_guest(s, Place::flash, path); });
                if (!got)
                    throw Fault("Storage copy source changed; refresh storage");
                file = std::move(*got);
            }
            cache_modules(files);
        } else {
            auto got = guest([=](Session& s) { return read_guest(s, place, path); });
            if (!got)
                throw Fault("Storage copy source changed; refresh storage");
            file = std::move(*got);
        }
        if (is_text(path)) {
            auto source = python_project::text(file.data);
            auto name = is_script(path) ? base(path) : basic_name(path);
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
            return edit_basic_archive(original_, record_, text.toStdString(),
                                      name_->text().toStdString());
        return make_basic_program(name_->text().toStdString(), text.toStdString());
    }
    void write(Place place, const QString& path, const StorageFile& file,
               const std::optional<StorageFile>& expected) {
        guest([=](Session& s) {
            const auto old = read_guest(s, place, path);
            if (bool(old) != bool(expected) ||
                (old && old->data != expected->data &&
                 (!is_script(path) ||
                  python_project::text(old->data) != python_project::text(expected->data))))
                throw Fault("Storage copy source changed; refresh storage");
            if (!old || old->data != file.data)
                write_guest(s, place, path, file, old);
        });
        owner_.storage_panel_->invalidate();
        owner_.memory_->clear();
    }
    bool save(bool as) {
        if (!editor_->sync_external())
            return false;
        QString path = path_;
        const bool renamed =
            place_ == Place::local && is_text(path_) && name_->text() != saved_name_;
        as = as || place_ == Place::untitled || renamed;
        if (as) {
            auto initial = place_ == Place::local
                               ? path_
                               : QDir(file_dialog_directory())
                                     .filePath(name_->text() + (python_ ? "" : ".g1m"));
            if (script_) {
                if (const auto error = program_name_error(); !error.isEmpty())
                    throw Fault(error.toStdString());
                auto filename = name_->text();
                if (!filename.endsWith(".e98bas", Qt::CaseInsensitive))
                    filename += ".e98bas";
                const auto dir = place_ == Place::local ? QFileInfo(path_).dir()
                                                        : QDir(resource_directory("macro"));
                if (!dir.mkpath("."))
                    throw Fault("Cannot create personalization resource");
                initial = dir.filePath(filename);
            } else if (renamed) {
                auto filename = QFileInfo(name_->text()).fileName();
                if (filename.isEmpty() || filename == "." || filename == "..")
                    throw Fault(ui("Choose a matching program file extension.").toStdString());
                if (python_ && !is_script(filename))
                    filename += ".py";
                if (!python_ && !filename.endsWith(".bas", Qt::CaseInsensitive))
                    filename += ".bas";
                initial = QFileInfo(path_).dir().filePath(filename);
            }
            QFileDialog dialog(this, ui("Save as…"), initial,
                               script_   ? "e98 BASIC (*.e98bas)"
                               : python_ ? "MicroPython (*.py)"
                                         : "Casio BASIC (*.g1m);;BASIC (*.bas)");
            dialog.setAcceptMode(QFileDialog::AcceptSave);
            if (!python_ && initial.endsWith(".bas", Qt::CaseInsensitive))
                dialog.selectNameFilter("BASIC (*.bas)");
            dialog.setDefaultSuffix(script_                                         ? "e98bas"
                                    : python_                                       ? "py"
                                    : initial.endsWith(".bas", Qt::CaseInsensitive) ? "bas"
                                                                                    : "g1m");
            connect(&dialog, &QFileDialog::filterSelected, this,
                    [this, &dialog, initial](const QString& filter) {
                        if (filter.contains("*.g1m") &&
                            initial.endsWith(".bas", Qt::CaseInsensitive) &&
                            QFileInfo(dialog.selectedFiles().value(0)).fileName() == base(initial))
                            dialog.selectFile(name_->text() + ".g1m");
                        dialog.setDefaultSuffix(filter.contains("*.e98bas") ? "e98bas"
                                                : filter.contains("*.bas")  ? "bas"
                                                : filter.contains("*.py")   ? "py"
                                                                            : "g1m");
                    });
            if (!dialog.exec())
                return false;
            path = dialog.selectedFiles().first();
            if (script_ && QFileInfo(path).absoluteDir() == QDir(resource_directory("macro", true)))
                throw Fault("Cannot create personalization resource");
            if (script_ && QFileInfo(path).absoluteDir() == QDir(resource_directory("macro")) &&
                !resource_filename_allowed("macro", QFileInfo(path).completeBaseName()))
                throw Fault(ui("Invalid name").toStdString());
            if (script_   ? !path.endsWith(".e98bas", Qt::CaseInsensitive)
                : python_ ? !is_script(path)
                          : !(path.endsWith(".bas", Qt::CaseInsensitive) ||
                              path.endsWith(".g1m", Qt::CaseInsensitive)))
                throw Fault(ui("Choose a matching program file extension.").toStdString());
        }
        const auto target = as ? Place::local : place_;
        if (!is_text(path))
            if (const auto error = program_name_error(); !error.isEmpty())
                throw Fault(error.toStdString());
        auto file = output(is_text(path), true);
        const bool rename_main = target == Place::main && name_->text() != saved_name_;
        file.name = rename_main ? name_->text().toStdString() + ".g1m" : base(path).toStdString();
        if (target == Place::local) {
            if (!as && read_local(path).data != original_.data)
                throw Fault(ui("The file has changed. Reopen it or use Save as.").toStdString());
            if (script_) {
                if (file.data.size() > std::size_t(macros::max_bytes))
                    throw Fault(ui("Program file is too large.").toStdString());
                write_resource(path, QByteArray(reinterpret_cast<const char*>(file.data.data()),
                                                qsizetype(file.data.size())));
            } else {
                QSaveFile out(path);
                if (!out.open(QIODevice::WriteOnly) ||
                    out.write(reinterpret_cast<const char*>(file.data.data()),
                              qint64(file.data.size())) != qint64(file.data.size()) ||
                    !out.commit())
                    throw Fault(out.errorString().toStdString());
            }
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
                if (rename_main)
                    path = QString::fromStdString(file.name);
            }
        }
        if (is_text(path))
            record_ = 0;
        path_ = path;
        place_ = target;
        original_ = std::move(file);
        if (is_text(path) && as) {
            name_->setText(python_ || script_ ? base(path) : basic_name(path));
            if (python_)
                editor_->set_source_path(language_path());
        }
        saved_name_ = name_->text();
        saved_text_ = editor_->toPlainText();
        name_->setReadOnly(python_ && place_ != Place::local);
        update_title();
        remember_points();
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
    python_project::Project project_;
    QMap<QString, EditorBreakpoints> document_points_;
    // The entry editor can hold unsaved text, including a never-saved program.
    // Imported modules use the exact deployed source while stepping.
    struct Entry {
        Place place;
        QString path, name, text, saved_name, saved_text;
        StorageFile original;
        EditorBreakpoints points;
        int position;
    };
    std::optional<Entry> entry_;
    std::optional<std::pair<u64, std::size_t>> pinned_;
    auto frame_key() const {
        return std::pair{owner_.observation().cpu.cycles,
                         owner_.debug_workspace_->python_frame_depth()};
    }
    QString point_key(Place place, const QString& path) const {
        if (place == Place::local)
            return QFileInfo(path).absoluteFilePath();
        return rom_ + QChar::Null + QString::number(int(place)) + "/" + path.toCaseFolded();
    }
    QString current_point_key() const {
        auto key = point_key(place_, path_);
        // A G1M file can hold several BASIC programs. A breakpoint in one
        // record must never move into another record in the same archive.
        if (!python_ && !is_text(path_)) {
            key.append(QChar::Null);
            key += QString::number(qulonglong(record_)) + "/" + saved_name_;
        }
        return key;
    }
    void remember_points() {
        if (!script_ && !path_.isEmpty()) {
            const auto key = current_point_key();
            if (points_.isEmpty())
                document_points_.remove(key);
            else
                document_points_.insert(key, points_);
        }
    }
    void cache_modules(const python_project::Files& files) {
        auto folder = std::make_unique<QTemporaryDir>();
        if (folder->isValid())
            for (const auto& entry : files) {
                const auto name = QString::fromStdString(entry.name);
                if (!module_name(name))
                    continue;
                QFile module(folder->filePath(name));
                if (module.open(QIODevice::NewOnly | QIODevice::WriteOnly))
                    module.write(reinterpret_cast<const char*>(entry.data.data()),
                                 qint64(entry.data.size()));
            }
        modules_ = std::move(folder);
        if (python_ && place_ == Place::flash)
            editor_->set_source_path(language_path());
    }
    void display(Entry view) {
        loading_ = true;
        find_->dismiss();
        // A dependency is a temporary, read-only view. Keep the entry's working
        // copy alive until we restore the editable entry and can sync it again.
        diagnose_.stop();
        place_ = view.place;
        path_ = std::move(view.path);
        saved_name_ = std::move(view.saved_name);
        saved_text_ = std::move(view.saved_text);
        original_ = std::move(view.original);
        debug_name_ = view.name;
        debug_text_ = view.text;
        name_->setText(view.name);
        name_->setReadOnly(entry_ || (place_ != Place::untitled && place_ != Place::local));
        editor_->setReadOnly(bool(entry_));
        strip_->setEnabled(!entry_);
        for (const auto* id : {"program-external", "program-save", "program-save-as"})
            findChild<QAction*>(QString::fromLatin1(id))->setEnabled(!entry_);
        editor_->set_source_path(language_path());
        editor_->setPlainText(view.text);
        auto cursor = editor_->textCursor();
        cursor.setPosition(view.position);
        editor_->setTextCursor(cursor);
        current_ = 0;
        values_.clear();
        points_ = path_.isEmpty() ? std::move(view.points)
                                  : document_points_.value(point_key(place_, path_));
        editor_->set_breakpoints(points_);
        editor_->set_diagnostic(0, {});
        loading_ = false;
        update_title();
        update_position();
    }
    void restore_entry() {
        pinned_.reset();
        if (!entry_)
            return;
        auto view = std::move(*entry_);
        entry_.reset();
        display(std::move(view));
    }
    void show_script(const QString& file, const QString& source) {
        if (file == name_->text())
            return;
        if (entry_ && entry_->name == file) {
            restore_entry();
            return;
        }
        if (!entry_)
            entry_.emplace(Entry{place_, path_, name_->text(), editor_->toPlainText(), saved_name_,
                                 saved_text_, original_, points_,
                                 editor_->textCursor().position()});
        const auto doc = project_.constFind(file.toCaseFolded());
        const bool local = doc != project_.cend() && !doc->path.isEmpty();
        display({local ? Place::local : Place::flash,
                 local ? doc->path : file,
                 file,
                 source,
                 file,
                 source,
                 doc != project_.cend() ? doc->file : StorageFile{},
                 {},
                 0});
    }
    bool open_debug_document(Place place, const QString& path, int line) {
        // A definition jump at a breakpoint stays visible until the next stop.
        const auto doc = project_.constFind(base(path).toCaseFolded());
        if (doc == project_.cend() ||
            (place == Place::local ? path != doc->path : !doc->path.isEmpty()))
            return false;
        show_script(QString::fromStdString(doc->file.name), doc->source);
        pinned_ = frame_key();
        sync(false);
        editor_->jump(line);
        return true;
    }
    bool deploy_python(const StorageFile& file, bool same) {
        const auto flash = guest([](Session& s) { return python_project::installed(s); });
        const auto project =
            python_project::collect(file, place_ == Place::local ? path_ : QString{}, flash,
                                    [this](const QString& name, const QStringList& paths) {
                                        return pick_module(*this, name, paths);
                                    });
        if (project.isEmpty())
            return false;
        std::vector<SdEditRequest> edits;
        bool replace = false;
        for (auto it = project.cbegin(); it != project.cend(); ++it) {
            const auto old = flash.constFind(it.key());
            const bool exists = old != flash.cend();
            const auto& next = it->file;
            if (exists && old->data == next.data)
                continue;
            const bool original = same && next.name == file.name;
            if (original && (!exists || (old->data != original_.data &&
                                         python_project::text(old->data) != saved_text_)))
                throw Fault("Storage copy source changed; refresh storage");
            const auto name = QString::fromStdString(exists ? old->name : next.name);
            if (exists && !original)
                replace = true;
            edits.push_back({exists ? SdEdit::replace_file : SdEdit::import_file,
                             {name.toStdU16String()},
                             {},
                             next.data,
                             exists ? std::optional<u32>(u32(old->data.size())) : std::nullopt,
                             false});
        }
        if (!edits.empty()) {
            if ((project.size() > 1 || replace) &&
                !confirm_project(*this, QString::fromStdString(file.name), project, flash))
                return false;
            guest([flash, project, changes = std::move(edits)](Session& s) {
                // Revalidate the bytes, including unchanged dependencies, after any prompt.
                const auto now = python_project::installed(s);
                for (auto it = project.cbegin(); it != project.cend(); ++it) {
                    const auto before = flash.constFind(it.key());
                    const auto after = now.constFind(it.key());
                    if ((before == flash.cend()) != (after == now.cend()) ||
                        (before != flash.cend() && before->data != after->data))
                        throw Fault("Storage copy source changed; refresh storage");
                }
                // One transactional volume edit. A failed import leaves the old project intact.
                s.edit_giii_usb_storage(changes);
            });
            owner_.storage_panel_->invalidate();
            owner_.memory_->clear();
        }
        project_ = project;
        return true;
    }
    QString program_name_error() const {
        const auto name = name_->text();
        if (name.trimmed().isEmpty())
            return ui("Invalid name");
        if (script_) {
            if (name.contains('/') || name.contains('\\') || name == "." || name == "..")
                return ui("Invalid name");
        } else if (python_) {
            if (!is_script(name) || name.size() < 4 || name.contains('/') || name.contains('\\'))
                return ui("Select a Python script.");
        } else {
            try {
                (void)detail::native_program_name(name.toStdString());
            } catch (const Fault& e) {
                return localized_error(e.what());
            }
        }
        return {};
    }
    bool deploy() {
        if (!editor_->sync_external())
            return false;
        check_rom();
        const QString filename = name_->text() + (python_ ? "" : ".g1m");
        if (const auto error = program_name_error(); !error.isEmpty())
            throw Fault(error.toStdString());
        const auto dest = python_ ? Place::flash : Place::main;
        const auto file = output(python_, false);
        const bool same = place_ == dest && filename == path_;
        if (armed_ && !matches()) {
            if (QMessageBox::question(this, editor_title(),
                                      ui("Stop debugging to update the program?")) !=
                QMessageBox::Yes)
                return false;
            detach(false);
        }
        if (armed_ && matches())
            return true;
        if (python_) {
            if (!deploy_python(file, same))
                return false;
        } else {
            auto old = guest([=](Session& s) { return read_guest(s, dest, filename); });
            if (old && old->data == file.data)
                return true;
            if (same && (!old || old->data != original_.data))
                throw Fault("Storage copy source changed; refresh storage");
            if (!same && old &&
                QMessageBox::question(
                    this, editor_title(), ui("Replace %1 on the calculator?").arg(filename),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return false;
            write(dest, filename, file, old);
        }
        if (same) {
            original_ = file;
            saved_text_ = editor_->toPlainText();
            saved_name_ = name_->text();
            update_title();
        }
        set_message(ui("Sent to calculator."));
        return true;
    }
    static void basic_point(Machine& m, const std::string& program, int line, bool set,
                            const SourceCondition& condition) {
        for (const auto& p : m.debug_basic_programs()) {
            if (p.name != program)
                continue;
            for (const auto& st : p.statements)
                if (st.breakable && st.line == u32(line)) {
                    if (set)
                        m.debug_basic_break(program, st.offset, condition);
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
        change_point(line, !points_.contains(line), {});
    }
    void change_point(int line, bool set, const SourceCondition& condition) {
        if (armed_ && matches() && !blocked()) {
            const auto program = name_->text().toStdString();
            owner_.runtime_.call([&](Session& s) {
                auto& m = s.machine();
                if (!python_)
                    basic_point(m, program, line, set, condition);
                else if (set)
                    m.debug_python_break(u32(line), program, condition);
                else
                    m.debug_python_remove(u32(line), program);
            });
        }
        if (set)
            points_.insert(line, condition);
        else
            points_.remove(line);
        remember_points();
        editor_->set_breakpoints(points_, matches() && !pinned_ ? current_ : 0);
    }
    void start_debug() {
        if (blocked())
            return;
        check_rom();
        if (armed_ && matches() && current_ && !completed_) {
            step(BasicStep::resume);
            return;
        }
        if (armed_ && completed_)
            detach(false);
        else if (entry_)
            restore_entry();
        if (!deploy())
            return;
        const auto source = editor_->toPlainText();
        const auto name = name_->text();
        const bool py = python_;
        std::vector<u32> lines;
        SourceConditions filters;
        for (auto it = points_.cbegin(); it != points_.cend(); ++it) {
            lines.push_back(u32(it.key()));
            if (!it.value().expression.empty())
                filters.emplace(u32(it.key()), it.value());
        }
        std::vector<PythonScript> modules;
        if (py) {
            for (const auto& doc : std::as_const(project_)) {
                const auto file = QString::fromStdString(doc.file.name);
                if (file.compare(name, Qt::CaseInsensitive) == 0)
                    continue;
                PythonScript script{doc.file.name, doc.source.toStdString(), {}};
                const auto key = doc.path.isEmpty() ? point_key(Place::flash, file)
                                                    : point_key(Place::local, doc.path);
                const auto points = document_points_.value(key);
                const auto rows = doc.source.count('\n') + 1;
                for (auto it = points.cbegin(); it != points.cend(); ++it) {
                    if (it.key() > rows)
                        continue;
                    script.breakpoints.push_back(u32(it.key()));
                    if (!it.value().expression.empty())
                        script.conditions.emplace(u32(it.key()), it.value());
                }
                modules.push_back(std::move(script));
            }
        }
        owner_.set_running(false);
        const bool paused = guest(
            [=](Session& s) {
                const auto text = source.toStdString();
                s.launch_program(name.toStdString(),
                                 py ? std::optional<std::string_view>(text) : std::nullopt, lines,
                                 filters);
                auto& m = s.machine();
                bool module_break = false;
                for (const auto& module : modules) {
                    m.debug_python_module(module.file, module.source);
                    for (auto line : module.breakpoints) {
                        m.debug_python_break(line, module.file,
                                             module.conditions.contains(line)
                                                 ? module.conditions.at(line)
                                                 : SourceCondition{});
                        module_break = true;
                    }
                }
                if (module_break && lines.empty())
                    m.debug_python_step(BasicStep::resume);
                return m.at_breakpoint();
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
        pinned_.reset();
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
            restore_entry();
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
    static EditorBreakpoints script_points(const PythonScript& script) {
        EditorBreakpoints points;
        for (auto line : script.breakpoints) {
            SourceCondition filter;
            if (auto it = script.conditions.find(line); it != script.conditions.end())
                filter = {it->second.expression, it->second.hit_count};
            points.insert(int(line), filter);
        }
        return points;
    }
    void sync(bool attach) {
        if (!owner_.observation().loaded || blocked() || rom_ != owner_.source_)
            return;
        const auto program = name_->text().toStdString();
        const bool py = python_;
        const auto depth = py ? owner_.debug_workspace_->python_frame_depth() : 0;
        if (py && pinned_ && *pinned_ != frame_key())
            pinned_.reset();
        struct State {
            bool active = false, completed = false;
            QString file, source;
            std::vector<PythonScript> modules;
            int line = 0;
            EditorBreakpoints points;
            QMap<QString, QString> variables;
            std::vector<PythonVariable> python_variables;
            QString error;
        };
        auto state = owner_.runtime_.call([&](Session& s) {
            State result;
            auto& m = s.machine();
            if (py) {
                auto p = m.debug_python_inspection(depth);
                if (!p.enabled || (p.file != program && (attach || !armed_)))
                    return result;
                const auto* shown = static_cast<const PythonScript*>(&p);
                if (p.file != program) {
                    const auto current = std::ranges::find(p.modules, program, &PythonScript::file);
                    if (current == p.modules.end())
                        return result;
                    if (pinned_ || !p.stopped)
                        shown = &*current;
                }
                result.active = true;
                result.file = QString::fromStdString(shown->file);
                result.source = QString::fromStdString(shown->source);
                result.points = script_points(*shown);
                if (attach)
                    result.modules = std::move(p.modules);
                if (p.stopped) {
                    result.line = int(p.line);
                    result.completed = p.completed;
                    result.python_variables = p.variables;
                    result.error = QString::fromStdString(p.exception);
                    if (shown->conditions.contains(p.line) &&
                        shown->conditions.at(p.line).failed(m.cpu.cycles))
                        result.error = ui("Cannot evaluate breakpoint condition.");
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
                                    if (st.offset == p.offset) {
                                        result.points.insert(int(st.line), {p.condition.expression,
                                                                            p.condition.hit_count});
                                        if (p.condition.failed(m.cpu.cycles))
                                            result.error =
                                                ui("Cannot evaluate breakpoint condition.");
                                    }
            }
            return result;
        });
        armed_ = state.active;
        if (!armed_)
            restore_entry();
        if (armed_ && py) {
            if (attach && project_.isEmpty()) {
                python_project::Files files;
                for (const auto& module : state.modules) {
                    const auto name = QString::fromStdString(module.file);
                    const auto key = name.toCaseFolded();
                    StorageFile file{module.file, {module.source.begin(), module.source.end()}};
                    files.insert(key, file);
                    project_.insert(key,
                                    {std::move(file), QString::fromStdString(module.source), {}});
                    document_points_.insert(point_key(Place::flash, name), script_points(module));
                }
                if (place_ == Place::flash && !modules_)
                    cache_modules(files);
                project_.insert(name_->text().toCaseFolded(), {original_, state.source, {}});
            }
            if (state.file != name_->text())
                show_script(state.file, state.source);
        }
        if (armed_ && attach) {
            debug_name_ = name_->text();
            debug_text_ = editor_->toPlainText();
        }
        if (armed_) {
            points_ = state.points;
            remember_points();
        }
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
        if (pinned_)
            values_.clear();
        if (!pinned_ && state.line && current_ != state.line) {
            editor_->jump(state.line);
            set_message(state.error.isEmpty() ? ui("Line %1").arg(state.line) : state.error);
        }
        current_ = state.line;
        completed_ = state.completed;
        editor_->set_breakpoints(points_, pinned_ ? 0 : current_);
    }
    void observe() {
        const auto obs = owner_.observation();
        const bool allow_python = !obs.loaded || obs.python_available;
        if (python_ ? graph_modules_ != graph_modules_available() : glyph_rom_ != glyph_rom())
            configure_language();
        new_python_->setVisible(allow_python);
        if ((allow_python || python_) && mode_->count() == 2)
            mode_->insertItem(1, "MicroPython");
        else if (!allow_python && !python_ && mode_->count() == 3)
            mode_->removeItem(1);
        // Preserve unsaved local source across ROM switches. An incompatible
        // machine must never silently relabel Python as BASIC or receive it.
        mode_->setCurrentIndex(mode_index());
        const bool ok =
            obs.loaded && (!python_ || allow_python) && !blocked() && !obs.examination_mode;
        if (armed_ && (!obs.loaded || rom_ != owner_.source_)) {
            restore_entry();
            armed_ = false;
            current_ = 0;
            values_.clear();
            editor_->set_breakpoints(points_);
        }
        if (armed_ && ok && !obs.running && matches()) {
            try {
                sync(false);
            } catch (const std::exception& e) {
                restore_entry();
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
        upload_->setEnabled(!script_ && ok);
        debug_->setEnabled(ok && !(armed_ && obs.running && matches()));
        const auto label = script_                                          ? ui("Run")
                           : armed_ && matches() && current_ && !completed_ ? ui("Continue")
                                                                            : ui("Start debugging");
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
void CalculatorWindow::edit_script(const QString& path, const QString& text, int line, bool test) {
    auto* window = dynamic_cast<ProgramEditor*>(
        findChild<QMainWindow*>("program-editor-window", Qt::FindDirectChildrenOnly));
    if (!window)
        window = new ProgramEditor(*this);
    window->open_script(path, text, line, test);
}
bool CalculatorWindow::close_program_editor() {
    auto* window = findChild<QMainWindow*>("program-editor-window", Qt::FindDirectChildrenOnly);
    return !window || !window->isVisible() || window->close();
}
} // namespace emu98::desktop

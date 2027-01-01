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
#include "lua_editor.hpp"
#include "resource_library.hpp"
#include "storage_dialog.hpp"
#include "emu98/program_source.hpp"
#include "emu98/program_archive.hpp"
#include <QAction>
#include <QAbstractButton>
#include <QCloseEvent>
#include <QComboBox>
#include <QApplication>
#include <QClipboard>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QPainter>
#include <QPlainTextDocumentLayout>
#include <QScrollBar>
#include <QShortcut>
#include <QSplitter>
#include <QTabBar>
#include <QMouseEvent>
#include <algorithm>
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
            "Casio BASIC / Lua (*.g1m *.G1M *.g2m *.G2M *.bas *.BAS *.lua *.LUA)");
    return QStringLiteral("Casio BASIC / MicroPython / Lua (*.g1m *.G1M *.g2m *.G2M *.bas *.BAS "
                          "*.py *.PY *.lua *.LUA)");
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
bool is_python(const QString& path) {
    return path.endsWith(".py", Qt::CaseInsensitive);
}
bool is_bundle(const QString& path) {
    return path.endsWith(".g1m", Qt::CaseInsensitive) || path.endsWith(".g2m", Qt::CaseInsensitive);
}
bool is_text(const QString& path) {
    return is_python(path) || path.endsWith(".bas", Qt::CaseInsensitive) ||
           path.endsWith(".lua", Qt::CaseInsensitive);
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
// Reserve the normal tab width and scroll horizontally instead of
// compressing every filename to two letters as more tabs are opened.
class DocumentTabs final : public QTabBar {
  public:
    DocumentTabs() {
        setObjectName("program-tabs");
        setDocumentMode(true);
        setMovable(true);
        setExpanding(false);
        setUsesScrollButtons(true);
        setElideMode(Qt::ElideMiddle);
        setDrawBase(false);
        setStyleSheet(
            "QTabBar::tab { background: palette(window); color: palette(window-text); "
            "border-top: 2px solid transparent; border-right: 1px solid palette(midlight); "
            "padding: 5px 7px 6px 10px; }"
            "QTabBar::tab:hover { background: palette(alternate-base); }"
            "QTabBar::tab:selected { background: palette(base); color: palette(text); "
            "border-top-color: palette(highlight); }");
    }
    class Close final : public QAbstractButton {
      public:
        explicit Close(DocumentTabs* tabs) : QAbstractButton(tabs) {
            setFixedSize(18, 18);
            setFocusPolicy(Qt::NoFocus);
            setAttribute(Qt::WA_Hover);
            setAccessibleName(ui("Close"));
            connect(this, &QAbstractButton::clicked, tabs, [this, tabs] {
                for (int i = 0; i < tabs->count(); ++i)
                    if (tabs->tabButton(i, RightSide) == this) {
                        tabs->tabCloseRequested(i);
                        break;
                    }
            });
        }
        bool dirty = false;
        void paintEvent(QPaintEvent*) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const auto fg = palette().text().color();
            p.setPen(Qt::NoPen);
            if (underMouse()) {
                auto bg = fg;
                bg.setAlpha(isDown() ? 55 : 26);
                p.setBrush(bg);
                p.drawRoundedRect(rect(), 3, 3);
            }
            if (dirty && !underMouse()) {
                p.setBrush(fg);
                p.drawEllipse(QPointF(9, 9), 4, 4);
            } else {
                p.setPen(QPen(fg, 1.2, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(5, 5, 13, 13);
                p.drawLine(5, 13, 13, 5);
            }
        }
    };
    void mark(int index, bool dirty) {
        auto* close = static_cast<Close*>(tabButton(index, RightSide));
        if (!close) {
            close = new Close(this);
            setTabButton(index, RightSide, close);
        }
        close->dirty = dirty;
        close->setToolTip(ui("Close"));
        close->update();
    }

  protected:
    QSize tabSizeHint(int index) const override {
        auto size = QTabBar::tabSizeHint(index);
        size.setWidth(std::min(260, size.width()));
        return size;
    }
    QSize minimumTabSizeHint(int index) const override {
        return tabSizeHint(index);
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::MiddleButton) {
            const int i = tabAt(event->position().toPoint());
            if (i >= 0)
                tabCloseRequested(i);
            return;
        }
        QTabBar::mouseReleaseEvent(event);
    }
};
} // namespace

class ProgramEditor final : public QMainWindow {
  public:
    explicit ProgramEditor(CalculatorWindow& owner)
        : QMainWindow(&owner, Qt::Window), owner_(owner) {
        setObjectName(QStringLiteral("program-editor-window"));
        size_desktop_window(*this, {640, 420}, {990, 665});
        setAcceptDrops(true);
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
        auto* fresh = tool("program-new", "New…", ToolIcon::create, QKeySequence::New, [this] {
            active_->script ? new_script() : new_program(active_->python);
        });
        auto* menu = new QMenu(bar);
        menu->addAction("Casio BASIC", this, [this] { new_program(false); });
        new_python_ = menu->addAction("MicroPython", this, [this] { new_program(true); });
        menu->addAction("Lua", this, [this] { new_script(); });
        fresh->setMenu(menu);
        if (auto* button = qobject_cast<QToolButton*>(bar->widgetForAction(fresh)))
            button->setPopupMode(QToolButton::MenuButtonPopup);
        tool("program-open", "Open…", ToolIcon::open, QKeySequence::Open, [this] {
            const auto paths = QFileDialog::getOpenFileNames(
                this, editor_title(), file_dialog_directory(), file_types(python_allowed()));
            for (const auto& path : paths)
                guard([&] { load(path, {}, 0); });
        });
        tool("program-save", "Save", ToolIcon::save, QKeySequence::Save, [this] { save(false); });
        tool("program-save-as", "Save as…", ToolIcon::save_as, QKeySequence::SaveAs,
             [this] { save(true); });
        tool("program-external", "Open in external editor", ToolIcon::external, {}, [this] {
            editor_->open_external(active_->script   ? ".lua"
                                   : active_->python ? ".py"
                                                     : ".bas",
                                   name_->text());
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
        editor_ = new CodeEditor(this);
        editor_->install_wrap_action(bar);
        bar->addSeparator();
        upload_ = tool("program-send", "Send to calculator", ToolIcon::upload,
                       QKeySequence("Ctrl+Return"), [this] { deploy(); });
        debug_ =
            tool("program-debug", "Start debugging", ToolIcon::run, QKeySequence("F5"), [this] {
                if (!active_->script) {
                    start_debug();
                    return;
                }
                if (editor_->sync_external())
                    owner_.run_script(editor_->toPlainText(), active_->isolated);
            });
        script_sessions_ = new QMenu(bar);
        for (const bool isolated : {false, true}) {
            auto* run = caption(new QAction(script_sessions_),
                                isolated ? "Run in isolated session" : "Run in current session");
            run->setObjectName(isolated ? "program-run-isolated" : "program-run-current");
            run->setCheckable(true);
            script_sessions_->addAction(run);
            connect(run, &QAction::triggered, this, [this, isolated] {
                active_->isolated = isolated;
                update_script_actions();
                debug_->trigger();
            });
        }
        debug_button_ = qobject_cast<QToolButton*>(bar->widgetForAction(debug_));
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
            owner_.preferences(active_->script   ? "lua"
                               : active_->python ? "casio-python"
                                                 : "casio-basic");
        });
        tool("program-help", "User manual", ToolIcon::help, QKeySequence("F1"), [this] {
            owner_.show_manual(active_->script   ? QStringLiteral("lua")
                               : active_->python ? QStringLiteral("casio-python")
                                                 : QStringLiteral("casio-basic"),
                               editor_->manual_symbol());
        });
        for (auto* action : {upload_, debug_})
            if (auto* b = qobject_cast<QToolButton*>(bar->widgetForAction(action)))
                b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        auto* panes = new QSplitter;
        setCentralWidget(panes);
        panes->setChildrenCollapsible(false);
        tree_ = new QTreeWidget;
        tree_->setObjectName("program-bundle");
        tree_->setHeaderHidden(true);
        tree_->setIndentation(16);
        tree_->setMinimumWidth(110);
        tree_->setUniformRowHeights(true);
        panes->addWidget(tree_);
        auto* body = new QWidget;
        panes->addWidget(body);
        panes->setStretchFactor(1, 1);
        panes->setSizes({184, 800});
        tree_->hide();
        auto* layout = new QVBoxLayout(body);
        layout->setContentsMargins(4, 0, 4, 4);
        layout->setSpacing(4);
        tabs_ = new DocumentTabs;
        tabs_->setSelectionBehaviorOnRemove(QTabBar::SelectPreviousTab);
        tabs_->setContextMenuPolicy(Qt::CustomContextMenu);
        layout->addWidget(tabs_);
        connect(tabs_, &QTabBar::customContextMenuRequested, this, [this](const QPoint& pos) {
            const int index = tabs_->tabAt(pos);
            if (index < 0)
                return;
            const auto path = tabs_->tabToolTip(index);
            QMenu actions;
            auto* copy = actions.addAction(ui("Copy path"));
            copy->setEnabled(!path.isEmpty());
            auto* close_tab = actions.addAction(ui("Close"));
            const auto* chosen = actions.exec(tabs_->mapToGlobal(pos));
            if (chosen == copy)
                QApplication::clipboard()->setText(path);
            else if (chosen == close_tab)
                close_document(index);
        });
        connect(tabs_, &QTabBar::tabMoved, this,
                [this](int from, int to) { documents_.move(from, to); });
        connect(tabs_, &QTabBar::currentChanged, this, [this](int index) {
            if (index >= 0 && !busy_)
                guard([&] { activate(index); });
        });
        connect(tabs_, &QTabBar::tabCloseRequested, this, &ProgramEditor::close_document);
        const auto bind = [this](const QKeySequence& sequence, auto fn) {
            connect(new QShortcut(sequence, this), &QShortcut::activated, this, fn);
        };
        bind(QKeySequence::Close, [this] { close_document(tabs_->currentIndex()); });
        for (const auto direction : {1, -1}) {
            const auto cycle = [this, direction] {
                const int n = tabs_->count();
                if (n > 1)
                    tabs_->setCurrentIndex((tabs_->currentIndex() + n + direction) % n);
            };
            bind(QKeySequence(direction == 1 ? "Ctrl+PgDown" : "Ctrl+PgUp"), cycle);
            bind(QKeySequence(direction == 1 ? "Ctrl+Tab" : "Ctrl+Shift+Tab"), cycle);
        }
        connect(tree_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item) {
            if (item && item->parent())
                guard(
                    [&] { select_record(std::size_t(item->data(0, Qt::UserRole).toULongLong())); });
        });
        location_ = new QLineEdit;
        location_->setObjectName("program-path");
        location_->setReadOnly(true);
        location_->setFrame(false);
        location_->setStyleSheet("QLineEdit { background: transparent; padding: 0 6px; }");
        location_->setFocusPolicy(Qt::ClickFocus);
        location_->setAcceptDrops(false);
        layout->addWidget(location_);
        auto* header = new QHBoxLayout;
        layout->addLayout(header);
        mode_ = new QComboBox;
        mode_->setObjectName(QStringLiteral("program-language"));
        mode_->addItem("Casio BASIC");
        mode_->addItem("Lua");
        header->addWidget(mode_);
        name_ = new QLineEdit;
        name_->setObjectName(QStringLiteral("program-name"));
        placeholder(name_, "Program name");
        auto* name_warning = input_warning(name_);
        connect(name_, &QLineEdit::textChanged, this, [this, name_warning] {
            show_input_warning(name_, name_warning, program_name_error());
        });
        header->addWidget(name_, 1);
        name_->setAcceptDrops(false);
        strip_ = new QWidget;
        strip_->setObjectName("program-key-strip");
        layout->addWidget(strip_);
        strip_layout_ = new QHBoxLayout(strip_);
        strip_layout_->setContentsMargins(0, 0, 0, 0);
        strip_layout_->setSpacing(3);
        find_ = new EditorFind(editor_);
        editor_->viewport()->installEventFilter(this);
        editor_->setObjectName(QStringLiteral("program-source"));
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
            if (loading_ || !active_)
                return;
            const auto moved = editor_->breakpoint_conditions();
            if (moved != active_->points) {
                active_->points = moved;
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
            if (active_ && isVisible() && !busy_)
                guard([this] { observe(); });
        });
        poll_.start(180);
    }
    void open(const QString& path, const QString& source, int line) {
        show();
        raise();
        activateWindow();
        if (!busy_) {
            guard([&] {
                if (path.startsWith("untitled:") || (path.isEmpty() && !source.isEmpty())) {
                    if (path == "untitled:lua")
                        new_script();
                    else if (path == "untitled:casio-basic")
                        new_program(false);
                    else
                        // Manual examples can be read and saved even when the
                        // attached calculator cannot run MicroPython.
                        assign(true, Place::untitled, {}, {}, "example.py", {}, 0);
                    editor_->setPlainText(source);
                    editor_->jump(line);
                } else if (!path.isEmpty()) {
                    load(path, source, line);
                }
            });
        }
        if (!active_)
            new_program(false);
        observe();
        editor_->setFocus();
    }

    void open_script(const QString& path, const QString& text, int line, bool isolated) {
        show();
        raise();
        activateWindow();
        if (!busy_)
            guard([&] { load_script(path, text, line, isolated); });
        if (!active_)
            new_script();
        editor_->setFocus();
    }

  protected:
    bool eventFilter(QObject* object, QEvent* event) override {
        // Qt's default text drop would insert the file:// URI even for
        // unsupported files. Keep ordinary text and intra-editor drags native.
        if (editor_ && object == editor_->viewport() &&
            (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove ||
             event->type() == QEvent::Drop)) {
            auto* drop = static_cast<QDropEvent*>(event);
            if (drop->mimeData()->hasUrls()) {
                handle_drop(drop);
                return true;
            }
        }
        return QMainWindow::eventFilter(object, event);
    }
    void dragEnterEvent(QDragEnterEvent* event) override {
        handle_drop(event);
    }
    void dropEvent(QDropEvent* event) override {
        handle_drop(event);
    }
    void handle_drop(QDropEvent* event) {
        event->ignore();
        if (busy_ || !event->possibleActions().testFlag(Qt::CopyAction))
            return;
        QStringList paths;
        for (const auto& url : event->mimeData()->urls()) {
            const auto path = url.toLocalFile();
            if ((!is_text(path) && !is_bundle(path)) || !QFileInfo(path).isFile())
                return;
            paths << path;
        }
        if (paths.isEmpty())
            return;
        event->setDropAction(Qt::CopyAction);
        event->accept();
        if (event->type() == QEvent::Drop)
            for (const auto& path : paths)
                guard([&] { load(path, {}, 0); });
    }
    void changeEvent(QEvent* event) override {
        QMainWindow::changeEvent(event);
        if (event->type() != QEvent::LanguageChange || !active_)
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
        if (busy_) {
            event->ignore();
            return;
        }
        const int selected = tabs_->currentIndex();
        for (int step = 0; step < tabs_->count(); ++step) {
            const int index = (selected + step) % tabs_->count();
            if (step > 0 && !documents_.at(index)->dirty &&
                documents_.at(index)->external.path.isEmpty())
                continue;
            tabs_->setCurrentIndex(index);
            if (!discard()) {
                event->ignore();
                return;
            }
        }
        editor_->detach_external();
        setObjectName({});
        deleteLater();
        event->accept();
    }

  private:
    CalculatorWindow& owner_;
    EditorFind* find_;
    CodeEditor* editor_ = nullptr;
    QSyntaxHighlighter* highlight_ = nullptr;
    QComboBox* mode_;
    QLineEdit* name_;
    QWidget* strip_;
    QHBoxLayout* strip_layout_;
    QLineEdit* location_;
    QLabel *position_, *message_;
    QMenu* script_sessions_;
    QToolButton* debug_button_;
    DocumentTabs* tabs_;
    QTreeWidget* tree_;
    QAction *upload_, *debug_, *stop_, *new_python_;
    QList<QAction*> steps_;
    bool loading_ = false, busy_ = false;
    struct Document {
        QTextDocument* text = nullptr;
        QTextCursor cursor;
        int left = 0, top = 0;
        CodeEditor::WorkingCopy external;
        bool script = false, isolated = false, python = false, dirty = false, armed = false;
        int current = 0;
        bool completed = false;
        Place place = Place::untitled;
        QString path, rom, saved_text, saved_name, name, debug_text, debug_name;
        StorageFile original;
        std::unique_ptr<QTemporaryDir> modules;
        std::size_t record = 0;
        EditorBreakpoints points;
        QMap<QString, CodeHint> values;
        python_project::Project project;
    };
    QList<std::shared_ptr<Document>> documents_;
    Document* active_ = nullptr;
    QString language_path() const {
        if (active_->place == Place::local)
            return active_->path;
        if (active_->place != Place::flash || !active_->modules || !active_->modules->isValid())
            return {};
        const auto name = base(active_->path);
        if (!module_name(name))
            return active_->modules->filePath("untitled.py");
        return active_->modules->filePath(name);
    }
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
        return editor_->toPlainText() != active_->saved_text ||
               name_->text() != active_->saved_name;
    }
    void mark_dirty() {
        const bool changed = dirty();
        if (active_->dirty != changed) {
            active_->dirty = changed;
            refresh_tabs();
        }
        setWindowModified(changed);
        if (active_->armed && active_->current)
            editor_->set_breakpoints(active_->points);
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
        assign(python, Place::untitled, {}, {}, python ? "main.py" : "MAIN", {}, 0);
    }
    int mode_index() const {
        return active_->script ? mode_->count() - 1 : active_->python ? 1 : 0;
    }
    void new_script() {
        load_script({}, {}, 0, false);
    }
    void load_script(const QString& reference, const QString& text, int line, bool isolated) {
        const auto path = resource_path(reference);
        const bool built_in = !path.isEmpty() && (reference.startsWith("data:built-in/") ||
                                                  QFileInfo(path).absoluteDir() ==
                                                      QDir(resource_directory("script", true)));
        if (!path.isEmpty() && !built_in && focus_document(Place::local, path, 0, line)) {
            active_->isolated = isolated;
            update_script_actions();
            return;
        }
        const bool local = !path.isEmpty() && !built_in;
        StorageFile file;
        if (reference.startsWith("data:")) {
            const auto bytes = read_resource(reference, max_source);
            file = StorageFile{base(path).toStdString(), {bytes.begin(), bytes.end()}};
        } else if (local || built_in)
            file = read_local(path);
        const auto name = path.isEmpty() ? QStringLiteral("script.lua") : base(path);
        const auto source = path.isEmpty() ? QString{} : python_project::text(file.data);
        assign(false, local ? Place::local : Place::untitled, local ? path : QString{},
               std::move(file), name, source, 0, true, isolated);
        // Never replace a tab with a cached preview from the library.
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
        if (active_->script) {
            glyph_rom_ = glyph_rom();
            editor_->configure(lua::editor_language(language_path()));
            highlight_ = new lua::Highlighter(editor_);
            strip_->hide();
            return;
        }
        CodeLanguage lang;
        lang.id = active_->python ? "casio-python" : "casio-basic";
        if (active_->python) {
            graph_modules_ = graph_modules_available();
            lang.graph_modules = graph_modules_;
            lang.path = language_path();
            lang.open_definition = [this](const QString& file, int line) {
                guard([&] {
                    if (active_->place == Place::flash && active_->modules &&
                        QFileInfo(file).absolutePath() == active_->modules->path())
                        load("@flash/" + QFileInfo(file).fileName(), {}, line);
                    else if (active_->place == Place::local)
                        load(file, {}, line);
                });
            };
        }
        glyph_rom_ = active_->python ? std::nullopt : glyph_rom();
        if (glyph_rom_)
            lang.glyphs = owner_.runtime_.call(
                [](Session& session) { return ProgramFont(session.machine().flash_image()); });
        lang.comment = active_->python ? "#" : "'";
        if (active_->python)
            lang.opens_block = [this](const QString& prefix) {
                if (!prefix.contains(':'))
                    return false;
                QString quote;
                const auto current = editor_->textCursor().block();
                for (auto row = editor_->document()->begin(); row != current; row = row.next())
                    programs::python_header(row.text(), quote);
                return programs::python_header(prefix, quote);
            };
        lang.sensitivity = active_->python ? Qt::CaseSensitive : Qt::CaseInsensitive;
        lang.folds = [this](const auto& lines) {
            return programs::fold_ranges(lines, active_->python);
        };
        lang.breakpoint = [this](int line) { guard([&] { toggle(line); }); };
        lang.edit_breakpoint = [this](int line, SourceCondition condition) {
            guard([&] { change_point(line, true, condition); });
        };
        lang.documentation = [this](const QString& word) {
            return programs::describe(word, active_->python);
        };
        lang.hover = [this](const QTextCursor& c) {
            const auto word = programs::word_at(c);
            auto hint = programs::describe(word, active_->python);
            if (active_->values.contains(word)) {
                if (hint.signature.startsWith("def ") || hint.signature.startsWith("class "))
                    return hint;
                return active_->values.value(word);
            }
            return hint;
        };
        editor_->configure(std::move(lang));
        auto* highlight = new programs::Highlight(editor_);
        highlight->set_python(active_->python);
        highlight_ = highlight;
        while (auto* item = strip_layout_->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        strip_->setVisible(!active_->python);
        if (active_->python)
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
                auto* input = editor_->insertion_target();
                input->snap_selection();
                input->insertPlainText(s);
                input->setFocus();
            });
        }
        if (!active_->python) {
            auto* chars = new QToolButton;
            chars->setObjectName(QStringLiteral("program-characters"));
            chars->setText(QStringLiteral("Ω…"));
            chars->setToolTip(ui("Character set"));
            chars->setFocusPolicy(Qt::NoFocus);
            strip_layout_->addWidget(chars);
            connect(chars, &QToolButton::clicked, this, [this] {
                const auto word = pick_character(this, editor_->glyphs());
                auto* input = editor_->insertion_target();
                if (!word.isEmpty()) {
                    input->snap_selection();
                    input->insertPlainText(word);
                }
                input->setFocus();
            });
        }
        strip_layout_->addStretch();
        auto* list = new QComboBox;
        list->setObjectName(QStringLiteral("program-command"));
        list->setEditable(true);
        list->setInsertPolicy(QComboBox::NoInsert);
        list->addItems(programs::vocabulary(active_->python));
        list->setCurrentIndex(-1);
        placeholder(list->lineEdit(), "Insert command…");
        list->setMinimumWidth(130);
        list->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        strip_layout_->addWidget(list);
        connect(list, &QComboBox::textActivated, this, [this, list](const QString& word) {
            auto* input = editor_->insertion_target();
            input->snap_selection();
            input->insertPlainText(word);
            list->setCurrentIndex(-1);
            input->setFocus();
        });
    }
    static bool same_file(const Document& doc, Place place, const QString& path,
                          const QString& rom) {
        if (doc.place != place || place == Place::untitled)
            return false;
        if (place == Place::local)
            return QFileInfo(doc.path) == QFileInfo(path);
        return doc.rom == rom &&
               doc.path.compare(path, place == Place::main ? Qt::CaseSensitive
                                                           : Qt::CaseInsensitive) == 0;
    }

    static QString location(const Document& doc) {
        if (doc.place == Place::local)
            return QDir::toNativeSeparators(doc.path);
        const QString prefix = doc.place == Place::main    ? ui("Main memory")
                               : doc.place == Place::flash ? ui("Storage memory")
                               : doc.place == Place::sd    ? ui("SD card")
                                                           : QString{};
        return prefix.isEmpty() ? QString{} : prefix + " / " + doc.path;
    }
    static QString title(const Document& doc) {
        if (doc.place == Place::untitled || is_bundle(doc.path))
            return doc.name;
        return base(doc.path);
    }
    static QIcon tab_icon(bool python = false, bool script = false) {
        // File-type colors stay recognizable at the tab bar's 16 px size.
        QPixmap image(48, 48);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.scale(3, 3);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        if (script) {
            p.setBrush(QColor("#4874d3"));
            p.drawEllipse(QRectF(1, 3, 12, 12));
            p.drawEllipse(QRectF(11, 0, 4, 4));
            p.setBrush(Qt::white);
            p.drawEllipse(QRectF(6.4, 4.3, 4, 4));
        } else if (python) {
            for (int i = 0; i < 2; ++i) {
                p.setBrush(i ? QColor("#f4bf36") : QColor("#397caf"));
                p.drawRoundedRect(QRectF(4, 0, 8, 7.6), 2, 2);
                p.drawRoundedRect(QRectF(.3, 4, 5, 8), 2, 2);
                p.setBrush(Qt::white);
                p.drawEllipse(QRectF(5.5, 1.4, 1.5, 1.5));
                p.translate(16, 16);
                p.rotate(180);
            }
        } else {
            p.setBrush(QColor("#227d70"));
            p.drawRoundedRect(QRectF(2, 1, 12, 14), 1.5, 1.5);
            p.setBrush(Qt::white);
            p.drawRect(QRectF(4, 3, 8, 3));
            for (int x : {4, 7, 10})
                for (int y : {8, 11})
                    p.drawRect(QRectF(x, y, 2, 2));
        }
        p.end();
        return QIcon(image);
    }
    void refresh_tabs() {
        // Distinguish colliding base names with just the shortest directory
        // suffix that identifies each file. Full paths are selectable below.
        QStringList names, parents;
        for (const auto& doc : documents_) {
            names << title(*doc);
            const auto path = QDir::fromNativeSeparators(location(*doc));
            parents << (is_bundle(doc->path) ? path : path.section('/', 0, -2));
        }
        for (int i = 0; i < documents_.size(); ++i) {
            const auto& doc = *documents_.at(i);
            QString label = names[i];
            int depth = 0, duplicate = 1;
            for (int j = 0; j < names.size(); ++j) {
                if (i == j || names[j].compare(names[i], Qt::CaseInsensitive) != 0)
                    continue;
                if (parents[i] == parents[j]) {
                    if (j < i)
                        ++duplicate;
                    continue;
                }
                int parts = 1;
                while (parts <= parents[i].count('/') &&
                       parents[i].section('/', -parts) == parents[j].section('/', -parts))
                    ++parts;
                depth = std::max(depth, parts);
            }
            if (duplicate > 1)
                label += " (" + QString::number(duplicate) + ")";
            if (depth && !parents[i].isEmpty())
                label += "   " + QDir::toNativeSeparators(parents[i].section('/', -depth));
            tabs_->setTabText(i, label.replace('&', "&&"));
            tabs_->setTabToolTip(i, location(doc));
            tabs_->setTabIcon(i, tab_icon(doc.python, doc.script));
            tabs_->mark(i, doc.dirty);
        }
    }
    void update_title() {
        active_->name = name_->text();
        active_->dirty = dirty();
        refresh_tabs();
        auto path = location(*active_);
        const auto external = editor_->external_path();
        if (path.isEmpty() && !external.isEmpty())
            path = QDir::toNativeSeparators(external);
        if (location_->text() != path) {
            location_->setText(path);
            location_->setCursorPosition(int(path.size()));
        }
        location_->setToolTip(path);
        location_->setVisible(!path.isEmpty());
        setWindowTitle(title(*active_) + "[*] - " + editor_title() + " - Emu98");
        setWindowModified(active_->dirty);
    }
    void update_script_actions() {
        debug_->setMenu(active_->script ? script_sessions_ : nullptr);
        if (debug_button_)
            debug_button_->setPopupMode(active_->script ? QToolButton::MenuButtonPopup
                                                        : QToolButton::DelayedPopup);
        const auto actions = script_sessions_->actions();
        actions[0]->setChecked(!active_->isolated);
        actions[1]->setChecked(active_->isolated);
    }
    void refresh_bundle() {
        const bool show = is_bundle(active_->path) && active_->place != Place::main;
        tree_->setVisible(show);
        if (!show)
            return;
        const QSignalBlocker block(tree_);
        const auto programs = open_basic_archive(active_->original.data);
        auto* top = tree_->topLevelItem(0);
        if (!top || top->toolTip(0) != location(*active_) ||
            top->childCount() != int(programs.size())) {
            tree_->clear();
            top = new QTreeWidgetItem(tree_, QStringList{base(active_->path)});
            top->setToolTip(0, location(*active_));
            top->setIcon(0, style()->standardIcon(QStyle::SP_DirOpenIcon));
            top->setFlags(Qt::ItemIsEnabled);
            top->setExpanded(true);
            const auto icon = tab_icon();
            for (std::size_t index = 0; index < programs.size(); ++index) {
                auto* item = new QTreeWidgetItem(top);
                item->setData(0, Qt::UserRole, qulonglong(index));
                item->setIcon(0, icon);
            }
        }
        for (std::size_t index = 0; index < programs.size(); ++index)
            top->child(int(index))->setText(0, QString::fromStdString(programs[index].name));
        tree_->setCurrentItem(top->child(int(active_->record)));
    }
    bool focus_document(Place place, const QString& path, std::optional<std::size_t> record,
                        int line) {
        // Reopening the current bundle should keep its selected record.
        const auto start = std::max(0, tabs_->currentIndex());
        for (int offset = 0; offset < documents_.size(); ++offset) {
            const int i = (start + offset) % int(documents_.size());
            const auto& doc = *documents_.at(i);
            if (!same_file(doc, place, path, owner_.source_) || (record && *record != doc.record))
                continue;
            // The tab may already be selected, in which case currentChanged
            // is not emitted. Activate the matching document before a jump.
            {
                const QSignalBlocker block(tabs_);
                tabs_->setCurrentIndex(i);
            }
            activate(i);
            if (line > 0) {
                if (!doc.script && !dirty())
                    sync(true);
                editor_->jump(line);
            }
            return true;
        }
        return false;
    }
    void select_record(std::size_t record) {
        if (record == active_->record || focus_document(active_->place, active_->path, record, 0))
            return;
        const auto programs = open_basic_archive(active_->original.data);
        const auto& p = programs.at(record);
        assign(false, active_->place, active_->path, active_->original,
               QString::fromStdString(p.name), QString::fromStdString(p.source), record);
    }
    void close_document(int index) {
        if (busy_ || index < 0 || index >= tabs_->count())
            return;
        if (tabs_->count() == 1) {
            close();
            return;
        }
        const int selected = tabs_->currentIndex();
        tabs_->setCurrentIndex(index);
        if (!discard())
            return;
        // Switch away before releasing the document, its undo stack, the
        // external working directory and the analysis workspace.
        const int next = selected != index ? selected : index == 0 ? 1 : index - 1;
        tabs_->setCurrentIndex(next);
        const QSignalBlocker block(tabs_);
        auto closed = documents_.takeAt(index);
        tabs_->removeTab(index);
        closed->text->deleteLater();
        refresh_tabs();
    }
    void activate(int index) {
        auto* doc = documents_.at(index).get();
        if (doc == active_)
            return;
        if (active_) {
            restore_entry();
            remember_points();
            active_->name = name_->text();
            active_->dirty = dirty();
            active_->cursor = editor_->textCursor();
            active_->top = editor_->verticalScrollBar()->value();
            active_->left = editor_->horizontalScrollBar()->value();
            active_->external = editor_->suspend_external();
        }
        loading_ = true;
        find_->dismiss();
        diagnose_.stop();
        delete editor_->findChild<QFrame*>("breakpoint-widget");
        delete highlight_;
        highlight_ = nullptr;
        active_ = doc;
        editor_->setDocument(doc->text);
        upload_->setVisible(!active_->script);
        stop_->setVisible(!active_->script);
        for (auto* a : steps_)
            a->setVisible(!active_->script);
        for (const auto* id : {"program-breakpoint", "program-edit-breakpoint"})
            findChild<QAction*>(id)->setEnabled(!active_->script);
        update_script_actions();
        name_->setMaxLength(255);
        name_->setText(doc->name);
        name_->setReadOnly(active_->python && active_->place != Place::untitled &&
                           active_->place != Place::local);
        configure_language();
        if (!doc->cursor.isNull())
            editor_->setTextCursor(doc->cursor);
        if (!active_->script && !active_->path.isEmpty()) {
            active_->points = document_points_.value(current_point_key());
            active_->points.erase(active_->points.upperBound(editor_->blockCount()),
                                  active_->points.end());
        }
        editor_->set_breakpoints(active_->points);
        editor_->set_diagnostic(0, {});
        set_message({});
        refresh_bundle();
        loading_ = false;
        editor_->resume_external(std::move(doc->external));
        update_title();
        update_position();
        observe();
        diagnose();
        editor_->horizontalScrollBar()->setValue(doc->left);
        editor_->verticalScrollBar()->setValue(doc->top);
        editor_->setFocus();
    }
    void assign(bool python, Place place, const QString& path, StorageFile file,
                const QString& name, const QString& text, std::size_t record, bool script = false,
                bool isolated = false) {
        auto doc = std::make_shared<Document>();
        doc->text = new QTextDocument(this);
        doc->text->setDocumentLayout(new QPlainTextDocumentLayout(doc->text));
        doc->text->setPlainText(text);
        doc->python = python;
        doc->script = script;
        doc->isolated = isolated;
        doc->place = place;
        doc->path = path;
        doc->original = std::move(file);
        doc->record = record;
        doc->rom = owner_.source_;
        doc->name = doc->saved_name = name;
        doc->saved_text = text;
        documents_.append(doc);
        const QSignalBlocker block(tabs_);
        const int index = tabs_->addTab(name);
        tabs_->setCurrentIndex(index);
        activate(index);
    }
    void diagnose() {
        int line = 0;
        QString message;
        if (active_->script) {
            // Lua diagnostics come from the language server, just like Python.
            return;
        }
        if (!active_->python) {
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
        else if (!active_->armed)
            set_message({});
    }
    bool blocked() const {
        return busy_ || owner_.serial_connected() || owner_.script_running() ||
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
        if (requested.endsWith(".lua", Qt::CaseInsensitive)) {
            load_script(requested, text, line, false);
            return;
        }
        require_language(is_python(requested));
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
            place = is_python(path) ? Place::flash : Place::main;
        if (active_ && active_->armed && active_->python && matches() && is_python(path) &&
            line > 0 && (place == Place::local || place == Place::flash) &&
            active_->rom == owner_.source_ && open_debug_document(place, path, line))
            return;
        if (focus_document(place, path, std::nullopt, line))
            return;
        std::optional<python_project::Files> siblings;
        StorageFile file;
        if (place == Place::local)
            file = read_local(path);
        else if (place == Place::flash && !text.isEmpty() && is_python(path))
            file = {base(path).toStdString(), as_bytes(text, {})};
        else if (place == Place::flash && is_python(path)) {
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
            siblings = std::move(files);
        } else {
            auto got = guest([=](Session& s) { return read_guest(s, place, path); });
            if (!got)
                throw Fault("Storage copy source changed; refresh storage");
            file = std::move(*got);
        }
        if (is_text(path)) {
            auto source = python_project::text(file.data);
            auto name = is_python(path) ? base(path) : basic_name(path);
            assign(is_python(path), place, path, std::move(file), name, source, 0);
        } else {
            const auto entries = open_basic_archive(file.data);
            const auto& entry = entries.front();
            assign(false, place, path, std::move(file), QString::fromStdString(entry.name),
                   QString::fromStdString(entry.source), 0);
        }
        if (siblings)
            cache_modules(*siblings);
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
                    as_bytes(text, is_text(active_->path) ? active_->original.data : Bytes{})};
        if (whole && !active_->path.isEmpty() && !is_text(active_->path))
            return edit_basic_archive(active_->original, active_->record, text.toStdString(),
                                      name_->text().toStdString());
        return make_basic_program(name_->text().toStdString(), text.toStdString());
    }
    void write(Place place, const QString& path, const StorageFile& file,
               const std::optional<StorageFile>& expected) {
        guest([=](Session& s) {
            const auto old = read_guest(s, place, path);
            if (bool(old) != bool(expected) ||
                (old && old->data != expected->data &&
                 (!is_python(path) ||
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
        QString path = active_->path;
        const bool renamed = active_->place == Place::local && is_text(active_->path) &&
                             name_->text() != active_->saved_name;
        as = as || active_->place == Place::untitled || renamed;
        if (as) {
            auto initial = active_->place == Place::local
                               ? active_->path
                               : QDir(file_dialog_directory())
                                     .filePath(name_->text() + (active_->python ? "" : ".g1m"));
            if (active_->script) {
                if (const auto error = program_name_error(); !error.isEmpty())
                    throw Fault(error.toStdString());
                auto filename = name_->text();
                if (!filename.endsWith(".lua", Qt::CaseInsensitive))
                    filename += ".lua";
                const auto dir = active_->place == Place::local
                                     ? QFileInfo(active_->path).dir()
                                     : QDir(resource_directory("script"));
                if (!dir.mkpath("."))
                    throw Fault("Cannot create personalization resource");
                initial = dir.filePath(filename);
            } else if (renamed) {
                auto filename = QFileInfo(name_->text()).fileName();
                if (filename.isEmpty() || filename == "." || filename == "..")
                    throw Fault(ui("Choose a matching program file extension.").toStdString());
                if (active_->python && !is_python(filename))
                    filename += ".py";
                if (!active_->python && !filename.endsWith(".bas", Qt::CaseInsensitive))
                    filename += ".bas";
                initial = QFileInfo(active_->path).dir().filePath(filename);
            }
            QFileDialog dialog(this, ui("Save as…"), initial,
                               active_->script ? "Lua (*.lua)"
                               : active_->python
                                   ? "MicroPython (*.py)"
                                   : "Casio BASIC (*.g1m);;Casio BASIC (*.g2m);;BASIC (*.bas)");
            dialog.setAcceptMode(QFileDialog::AcceptSave);
            if (!active_->python && !active_->script) {
                if (initial.endsWith(".bas", Qt::CaseInsensitive))
                    dialog.selectNameFilter("BASIC (*.bas)");
                if (initial.endsWith(".g2m", Qt::CaseInsensitive))
                    dialog.selectNameFilter("Casio BASIC (*.g2m)");
            }
            const auto suffix = [](const QString& filter) {
                return filter.section("*.", 1).section(')', 0, 0);
            };
            dialog.setDefaultSuffix(suffix(dialog.selectedNameFilter()));
            connect(&dialog, &QFileDialog::filterSelected, this,
                    [&dialog, suffix](const QString& filter) {
                        const auto ext = suffix(filter);
                        const auto selected = dialog.selectedFiles().value(0);
                        const auto file = QFileInfo(selected);
                        if (is_bundle(selected) || selected.endsWith(".bas", Qt::CaseInsensitive))
                            dialog.selectFile(file.completeBaseName() + "." + ext);
                        dialog.setDefaultSuffix(ext);
                    });
            if (!dialog.exec())
                return false;
            path = dialog.selectedFiles().first();
            if (active_->script &&
                QFileInfo(path).absoluteDir() == QDir(resource_directory("script", true)))
                throw Fault("Cannot create personalization resource");
            if (active_->script &&
                QFileInfo(path).absoluteDir() == QDir(resource_directory("script")) &&
                !resource_filename_allowed("script", QFileInfo(path).completeBaseName()))
                throw Fault(ui("Enter a file name without a folder path.").toStdString());
            if (active_->script ? !path.endsWith(".lua", Qt::CaseInsensitive)
                : active_->python
                    ? !is_python(path)
                    : !(path.endsWith(".bas", Qt::CaseInsensitive) || is_bundle(path)))
                throw Fault(ui("Choose a matching program file extension.").toStdString());
        }
        const auto target = as ? Place::local : active_->place;
        if (!is_text(path))
            if (const auto error = program_name_error(); !error.isEmpty())
                throw Fault(error.toStdString());
        for (const auto& doc : documents_) {
            if (doc.get() == active_ || !same_file(*doc, target, path, active_->rom))
                continue;
            if (!is_bundle(path) || !same_file(*doc, active_->place, active_->path, active_->rom) ||
                doc->record == active_->record)
                throw Fault(ui("This file is already open in another tab.").toStdString());
        }
        auto file = output(is_text(path), true);
        if (as && is_bundle(path)) {
            const bool g2 = path.endsWith(".g2m", Qt::CaseInsensitive);
            if (!g2 && file.data[8] == u8(~0x62)) {
                const auto records = inspect_g1m_records(file.data);
                if (std::ranges::any_of(records, [](const auto& r) {
                        return r.type == 4 || r.name.starts_with("VCT_");
                    }))
                    throw Fault(
                        ui("This archive contains G2M data. Save as a .g2m file.").toStdString());
            }
            file.data[8] = u8(~(g2 ? 0x62 : 0x31));
            file.data[21] = u8(g2);
        }
        const bool rename_main = target == Place::main && name_->text() != active_->saved_name;
        file.name = rename_main ? name_->text().toStdString() + ".g1m" : base(path).toStdString();
        if (target == Place::local) {
            if (!as && read_local(path).data != active_->original.data)
                throw Fault(ui("The file has changed. Reopen it or use Save as.").toStdString());
            if (active_->script) {
                if (file.data.size() > max_source)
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
            if (file.data != active_->original.data) {
                if (active_->armed) {
                    if (QMessageBox::question(this, editor_title(),
                                              ui("Stop debugging to update the program?")) !=
                        QMessageBox::Yes)
                        return false;
                    detach(false);
                }
                write(target, path, file, active_->original);
                if (rename_main)
                    path = QString::fromStdString(file.name);
            }
        }
        if (is_text(path))
            active_->record = 0;
        active_->path = path;
        active_->place = target;
        active_->original = std::move(file);
        // Siblings own independent drafts but share the same archive baseline.
        // A later save must patch the latest bundle, never the stale original.
        if (is_bundle(path))
            for (const auto& doc : documents_)
                if (doc.get() != active_ && same_file(*doc, target, path, active_->rom))
                    doc->original = active_->original;
        if (is_text(path) && as) {
            name_->setText(active_->python || active_->script ? base(path) : basic_name(path));
            if (active_->python || active_->script)
                editor_->set_source_path(language_path());
        }
        active_->saved_name = name_->text();
        active_->saved_text = editor_->toPlainText();
        name_->setReadOnly(active_->python && active_->place != Place::local);
        update_title();
        refresh_bundle();
        remember_points();
        set_message(ui("Saved."));
        return true;
    }
    void check_rom() const {
        require_language(active_->python);
        if (active_->place != Place::untitled && active_->place != Place::local &&
            active_->rom != owner_.source_)
            throw Fault("Storage copy source changed; refresh storage");
    }
    bool matches() const {
        return name_->text() == active_->debug_name &&
               editor_->toPlainText() == active_->debug_text;
    }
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
        return active_->rom + QChar::Null + QString::number(int(place)) + "/" + path.toCaseFolded();
    }
    QString current_point_key() const {
        auto key = point_key(active_->place, active_->path);
        // A G1M file can hold several BASIC programs. A breakpoint in one
        // record must never move into another record in the same archive.
        if (!active_->python && !is_text(active_->path)) {
            key.append(QChar::Null);
            key += QString::number(qulonglong(active_->record)) + "/" + active_->saved_name;
        }
        return key;
    }
    void remember_points() {
        if (!active_->script && !active_->path.isEmpty()) {
            const auto key = current_point_key();
            if (active_->points.isEmpty())
                document_points_.remove(key);
            else
                document_points_.insert(key, active_->points);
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
        active_->modules = std::move(folder);
        if (active_->python && active_->place == Place::flash)
            editor_->set_source_path(language_path());
    }
    void display(Entry view) {
        loading_ = true;
        find_->dismiss();
        // A dependency is a temporary, read-only view. Keep the entry's working
        // copy alive until we restore the editable entry and can sync it again.
        diagnose_.stop();
        active_->place = view.place;
        active_->path = std::move(view.path);
        active_->saved_name = std::move(view.saved_name);
        active_->saved_text = std::move(view.saved_text);
        active_->original = std::move(view.original);
        active_->debug_name = view.name;
        active_->debug_text = view.text;
        name_->setText(view.name);
        name_->setReadOnly(entry_ ||
                           (active_->place != Place::untitled && active_->place != Place::local));
        editor_->setReadOnly(bool(entry_));
        strip_->setEnabled(!entry_);
        for (const auto* id : {"program-external", "program-save", "program-save-as"})
            findChild<QAction*>(QString::fromLatin1(id))->setEnabled(!entry_);
        editor_->set_source_path(language_path());
        editor_->setPlainText(view.text);
        auto cursor = editor_->textCursor();
        cursor.setPosition(view.position);
        editor_->setTextCursor(cursor);
        active_->current = 0;
        active_->values.clear();
        active_->points = active_->path.isEmpty()
                              ? std::move(view.points)
                              : document_points_.value(point_key(active_->place, active_->path));
        editor_->set_breakpoints(active_->points);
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
            entry_.emplace(Entry{active_->place, active_->path, name_->text(),
                                 editor_->toPlainText(), active_->saved_name, active_->saved_text,
                                 active_->original, active_->points,
                                 editor_->textCursor().position()});
        const auto doc = active_->project.constFind(file.toCaseFolded());
        const bool local = doc != active_->project.cend() && !doc->path.isEmpty();
        display({local ? Place::local : Place::flash,
                 local ? doc->path : file,
                 file,
                 source,
                 file,
                 source,
                 doc != active_->project.cend() ? doc->file : StorageFile{},
                 {},
                 0});
    }
    bool open_debug_document(Place place, const QString& path, int line) {
        // A definition jump at a breakpoint stays visible until the next stop.
        const auto doc = active_->project.constFind(base(path).toCaseFolded());
        if (doc == active_->project.cend() ||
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
        const auto project = python_project::collect(
            file, active_->place == Place::local ? active_->path : QString{}, flash,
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
            if (original && (!exists || (old->data != active_->original.data &&
                                         python_project::text(old->data) != active_->saved_text)))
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
        active_->project = project;
        return true;
    }
    QString program_name_error() const {
        const auto name = name_->text();
        if (name.trimmed().isEmpty())
            return ui("Enter a program name.");
        if (active_->python || active_->script) {
            if (name.contains('/') || name.contains('\\') || name == "." || name == "..")
                return ui("Enter a file name without a folder path.");
            if (active_->python && (!is_python(name) || name.size() < 4))
                return ui("Enter a file name ending in .py.");
        } else {
            try {
                (void)detail::native_program_name(name.toStdString());
            } catch (const Fault&) {
                return ui("Use up to 8 printable ASCII characters or the calculator minus sign.");
            }
        }
        return {};
    }
    bool deploy() {
        if (!editor_->sync_external())
            return false;
        check_rom();
        const QString filename = name_->text() + (active_->python ? "" : ".g1m");
        if (const auto error = program_name_error(); !error.isEmpty())
            throw Fault(error.toStdString());
        const auto dest = active_->python ? Place::flash : Place::main;
        const auto file = output(active_->python, false);
        const bool same = active_->place == dest && filename == active_->path;
        if (active_->armed && !matches()) {
            if (QMessageBox::question(this, editor_title(),
                                      ui("Stop debugging to update the program?")) !=
                QMessageBox::Yes)
                return false;
            detach(false);
        }
        if (active_->armed && matches())
            return true;
        if (active_->python) {
            if (!deploy_python(file, same))
                return false;
        } else {
            auto old = guest([=](Session& s) { return read_guest(s, dest, filename); });
            if (old && old->data == file.data)
                return true;
            if (same && (!old || old->data != active_->original.data))
                throw Fault("Storage copy source changed; refresh storage");
            if (!same && old &&
                QMessageBox::question(
                    this, editor_title(), ui("Replace %1 on the calculator?").arg(filename),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return false;
            write(dest, filename, file, old);
        }
        if (same) {
            active_->original = file;
            active_->saved_text = editor_->toPlainText();
            active_->saved_name = name_->text();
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
        change_point(line, !active_->points.contains(line), {});
    }
    void change_point(int line, bool set, const SourceCondition& condition) {
        if (active_->armed && matches() && !blocked()) {
            const auto program = name_->text().toStdString();
            owner_.runtime_.call([&](Session& s) {
                auto& m = s.machine();
                if (!active_->python)
                    basic_point(m, program, line, set, condition);
                else if (set)
                    m.debug_python_break(u32(line), program, condition);
                else
                    m.debug_python_remove(u32(line), program);
            });
        }
        if (set)
            active_->points.insert(line, condition);
        else
            active_->points.remove(line);
        remember_points();
        editor_->set_breakpoints(active_->points, matches() && !pinned_ ? active_->current : 0);
    }
    void start_debug() {
        if (blocked())
            return;
        check_rom();
        if (active_->armed && matches() && active_->current && !active_->completed) {
            step(BasicStep::resume);
            return;
        }
        if (active_->armed && active_->completed)
            detach(false);
        else if (entry_)
            restore_entry();
        if (!deploy())
            return;
        const auto source = editor_->toPlainText();
        const auto name = name_->text();
        const bool py = active_->python;
        std::vector<u32> lines;
        SourceConditions filters;
        for (auto it = active_->points.cbegin(); it != active_->points.cend(); ++it) {
            lines.push_back(u32(it.key()));
            if (!it.value().expression.empty())
                filters.emplace(u32(it.key()), it.value());
        }
        std::vector<PythonScript> modules;
        if (py) {
            for (const auto& doc : std::as_const(active_->project)) {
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
        active_->armed = true;
        active_->completed = false;
        active_->rom = owner_.source_;
        active_->debug_text = source;
        active_->debug_name = name;
        if (active_->python)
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
        if (!active_->armed || !matches() || blocked())
            return;
        owner_.runtime_.call([&](Session& s) {
            if (active_->python)
                s.machine().debug_python_step(op);
            else
                s.machine().debug_basic_step(op);
        });
        active_->current = 0;
        pinned_.reset();
        active_->values.clear();
        editor_->set_breakpoints(active_->points);
        set_message({});
        owner_.set_running(true);
    }
    void detach(bool refresh_storage = true) {
        if (active_->armed && !blocked()) {
            owner_.set_running(false);
            guest([py = active_->python](Session& s) { s.stop_program(py); },
                  ui("Stopping the program on the calculator…"));
            restore_entry();
            active_->armed = false;
            active_->completed = false;
            active_->values.clear();
            active_->current = 0;
            editor_->set_breakpoints(active_->points);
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
        if (!owner_.observation().loaded || blocked() || active_->rom != owner_.source_)
            return;
        const auto program = name_->text().toStdString();
        const bool py = active_->python;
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
                if (!p.enabled || (p.file != program && (attach || !active_->armed)))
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
        active_->armed = state.active;
        if (!active_->armed)
            restore_entry();
        if (active_->armed && py) {
            if (attach && active_->project.isEmpty()) {
                python_project::Files files;
                for (const auto& module : state.modules) {
                    const auto name = QString::fromStdString(module.file);
                    const auto key = name.toCaseFolded();
                    StorageFile file{module.file, {module.source.begin(), module.source.end()}};
                    files.insert(key, file);
                    active_->project.insert(
                        key, {std::move(file), QString::fromStdString(module.source), {}});
                    document_points_.insert(point_key(Place::flash, name), script_points(module));
                }
                if (active_->place == Place::flash && !active_->modules)
                    cache_modules(files);
                active_->project.insert(name_->text().toCaseFolded(),
                                        {active_->original, state.source, {}});
            }
            if (state.file != name_->text())
                show_script(state.file, state.source);
        }
        if (active_->armed && attach) {
            active_->debug_name = name_->text();
            active_->debug_text = editor_->toPlainText();
        }
        if (active_->armed) {
            active_->points = state.points;
            remember_points();
        }
        active_->values.clear();
        for (auto it = state.variables.cbegin(); it != state.variables.cend(); ++it)
            active_->values.insert(
                it.key(), CodeHint{it.key() + " = " + it.value(), ui("Current value"), {}, true});
        for (const auto& v : state.python_variables) {
            const auto name = QString::fromStdString(v.name);
            if (!v.local() && active_->values.contains(name))
                continue;
            const auto type = v.type.empty() ? QString{} : ": " + QString::fromStdString(v.type);
            active_->values.insert(name,
                                   CodeHint{name + type + " = " + QString::fromStdString(v.value),
                                            ui("Current value") + "  " + python_scope_name(v, true),
                                            {},
                                            true});
        }
        if (pinned_)
            active_->values.clear();
        if (!pinned_ && state.line && active_->current != state.line) {
            editor_->jump(state.line);
            set_message(state.error.isEmpty() ? ui("Line %1").arg(state.line) : state.error);
        }
        active_->current = state.line;
        active_->completed = state.completed;
        editor_->set_breakpoints(active_->points, pinned_ ? 0 : active_->current);
    }
    void observe() {
        const auto obs = owner_.observation();
        const bool allow_python = !obs.loaded || obs.python_available;
        if (active_->python ? graph_modules_ != graph_modules_available()
                            : glyph_rom_ != glyph_rom())
            configure_language();
        new_python_->setVisible(allow_python);
        if ((allow_python || active_->python) && mode_->count() == 2)
            mode_->insertItem(1, "MicroPython");
        else if (!allow_python && !active_->python && mode_->count() == 3)
            mode_->removeItem(1);
        // Preserve unsaved local source across ROM switches. An incompatible
        // machine must never silently relabel Python as BASIC or receive it.
        mode_->setCurrentIndex(mode_index());
        const bool ok =
            obs.loaded && (!active_->python || allow_python) && !blocked() && !obs.examination_mode;
        if (active_->armed && (!obs.loaded || active_->rom != owner_.source_)) {
            restore_entry();
            active_->armed = false;
            active_->current = 0;
            active_->values.clear();
            editor_->set_breakpoints(active_->points);
        }
        if (active_->armed && ok && !obs.running && matches()) {
            try {
                sync(false);
            } catch (const std::exception& e) {
                restore_entry();
                active_->armed = false;
                active_->current = 0;
                set_message(localized_error(e.what()));
            }
        } else if (active_->armed && active_->current && (obs.running || !matches())) {
            active_->current = 0;
            active_->values.clear();
            editor_->set_breakpoints(active_->points);
        }
        for (auto* a : steps_)
            a->setEnabled(ok && active_->armed && active_->current && !obs.running && matches() &&
                          (!active_->completed || a == steps_.at(1)));
        stop_->setEnabled(ok && active_->armed);
        upload_->setEnabled(!active_->script && ok);
        debug_->setEnabled(ok && !(active_->armed && obs.running && matches()));
        const auto label = active_->script ? ui("Execute")
                           : active_->armed && matches() && active_->current && !active_->completed
                               ? ui("Continue")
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
void CalculatorWindow::edit_script(const QString& path, const QString& text, int line,
                                   bool isolated) {
    auto* window = dynamic_cast<ProgramEditor*>(
        findChild<QMainWindow*>("program-editor-window", Qt::FindDirectChildrenOnly));
    if (!window)
        window = new ProgramEditor(*this);
    window->open_script(path, text, line, isolated);
}
bool CalculatorWindow::close_program_editor() {
    auto* window = findChild<QMainWindow*>("program-editor-window", Qt::FindDirectChildrenOnly);
    return !window || !window->isVisible() || window->close();
}
} // namespace emu98::desktop

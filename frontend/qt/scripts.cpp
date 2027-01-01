#include "validated_input.hpp"
#include "desktop_shell.hpp"
#include "editor_tools.hpp"
#include "workbench.hpp"
#include "faceplate.hpp"
#include <QToolButton>
#include <QHBoxLayout>
#include "localization.hpp"
#include "resource_library.hpp"
#include "storage_dialog.hpp"
#include "lua_editor.hpp"
#include "emu98/automation.hpp"
#include <QScreen>
#include <QDockWidget>
#include <QComboBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSplitter>
#include "debug_workspace.hpp"
#include "manual.hpp"
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QListWidget>
#include <QHeaderView>
#include <QLabel>
#include <QScopedValueRollback>
#include <QTabWidget>
#include <QToolBar>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QStyleOption>
#include <QStyledItemDelegate>
#include <QMouseEvent>
#include <QScrollBar>
#include <QSettings>
#include <QStyle>
#include <QPlainTextEdit>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

namespace emu98::desktop {
namespace {
constexpr std::size_t max_events = 8192;
const auto category = QStringLiteral("script");
const auto recent_key = QStringLiteral("script/recent");
QIcon script_icon(const QPalette& palette, bool record = false) {
    QPixmap image(32, 32);
    image.fill(Qt::transparent);
    image.setDevicePixelRatio(2);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    if (record) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(211, 54, 61));
        painter.drawEllipse(2, 2, 12, 12);
    } else {
        painter.setPen(palette.color(QPalette::WindowText));
        painter.drawRoundedRect(QRectF(0.5, 2.5, 15, 11), 2, 2);
        for (int row : {5, 8})
            for (int x : {3, 6, 9, 12})
                painter.drawLine(x, row, x + 1, row);
        painter.drawLine(4, 11, 12, 11);
    }
    return QIcon(image);
}
const auto os_error = QStringLiteral("data:built-in/script/02-os-error.lua");
const auto os_error_sh3 = QStringLiteral("data:built-in/script/02-os-error-sh3.lua");
QStringList builtins(CpuArchitecture architecture) {
    auto files = resource_files(category, true);
    files.removeAll(architecture == CpuArchitecture::sh3 ? os_error : os_error_sh3);
    return files;
}
QString script_title(const QString& path) {
    if (path == os_error || path == os_error_sh3)
        return ui("OS ERROR mode");
    if (path == QStringLiteral("data:built-in/script/01-examination.lua"))
        return ui("Examination mode");
    if (path == QStringLiteral("data:built-in/script/03-diagnostic.lua"))
        return ui("Diagnostic mode");
    if (path == QStringLiteral("data:built-in/script/04-self-test.lua"))
        return ui("Self-test mode");
    if (path == QStringLiteral("data:built-in/script/05-reset.lua"))
        return ui("RESET ALL");
    return QFileInfo(path).completeBaseName();
}
} // namespace

void CalculatorWindow::update_activity() {
    const bool recording_gif = gif_.has_value();
    if (record_indicator_) {
        record_indicator_->setVisible(recording_keys_);
        gif_indicator_->setVisible(recording_gif);
        recording_space_->setVisible((recording_keys_ || recording_gif));
    }
    set_taskbar_busy(*this, recording_keys_ || recording_gif || script_running());
    QStringList parts;
    if (recording_keys_)
        parts << QStringLiteral("● ") + ui("Recording keys");
    if (recording_gif)
        parts << QStringLiteral("● ") + ui("Recording GIF");
    if (script_running())
        parts << QStringLiteral("▶ ") + ui("Executing script");
    if (observation().loaded)
        parts << (source_.isEmpty() ? ui("Virtual calculator") : QFileInfo(source_).fileName());
    parts << QStringLiteral("Emu98");
    const auto title = parts.join(QStringLiteral(" - "));
    if (windowTitle() != title)
        setWindowTitle(title);
}

struct CalculatorWindow::ScriptPanel {
    QDockWidget* dock = nullptr;
    CodeEditor* source = nullptr;
    QPlainTextEdit* output = nullptr;
    QComboBox* mode = nullptr;
    QPushButton *run = nullptr, *pause = nullptr, *stop = nullptr;
    QLabel *status = nullptr, *line = nullptr;
    std::shared_ptr<ScriptControl> control;
    std::future<ScriptResult> future;
    bool resume = false, isolated = false;
    unsigned current_line = 0;
    QString path;
    void controls(bool busy) {
        mode->setEnabled(!busy);
        run->setEnabled(!busy && !source->document()->isEmpty());
        pause->setEnabled(busy);
        stop->setEnabled(busy);
        pause->setText(ui("Pause"));
    }
};
void CalculatorWindow::build_script_menu(QMenu* menu) {
    auto* toolbar = findChild<QToolBar*>(QStringLiteral("emulation-toolbar"));
    auto* space = new QWidget(toolbar);
    space->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    recording_space_ = toolbar->addWidget(space);
    recording_space_->setVisible(false);
    const auto indicator = [this, toolbar](const QString& id, const QString& name,
                                           const QString& tip, auto action) {
        auto* button = new QToolButton(toolbar);
        button->setObjectName(id);
        button->setText(name);
        button->setIcon(script_icon(palette(), true));
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setToolTip(tip);
        button->setAccessibleName(tip);
        button->setFocusPolicy(Qt::NoFocus);
        button->setAutoRaise(true);
        connect(button, &QToolButton::clicked, this, action);
        auto* item = toolbar->addWidget(button);
        item->setVisible(false);
        return item;
    };
    record_indicator_ = indicator(QStringLiteral("script-record-stop"), ui("Recording keys"),
                                  ui("Stop and save script…"), [this] {
                                      if (recording_keys_)
                                          toggle_record_keys();
                                  });
    gif_indicator_ = indicator(QStringLiteral("gif-record-stop"), ui("Recording GIF"),
                               ui("Stop GIF recording"), [this] {
                                   if (gif_)
                                       stop_gif();
                               });
    menu->setObjectName(QStringLiteral("script-menu"));
    menu->setIcon(script_icon(palette()));
    auto* divider = menu->addSeparator();
    record_keys_ = menu->addAction(ui("Record keys"), this, [this] { toggle_record_keys(); });
    record_keys_->setObjectName(QStringLiteral("record-script"));
    auto* manage = menu->addAction(ui("Manage Lua scripts…"), this, [this] { manage_scripts(); });
    manage->setObjectName(QStringLiteral("manage-scripts"));
    connect(menu, &QMenu::aboutToShow, this, [this, menu, divider, manage] {
        const bool available = observation().loaded && !storage_dialog_active_ && !import_future_ &&
                               !serial_connected();
        for (auto* old : menu->actions()) {
            if (old == divider)
                break;
            menu->removeAction(old);
            old->deleteLater();
        }
        const auto files = builtins(observation().profile.architecture) + resource_files(category);
        const auto icon = style()->standardIcon(QStyle::SP_MediaPlay);
        QStringList valid;
        const auto recent_paths = QSettings().value(recent_key).toStringList();
        for (const auto& path : recent_paths) {
            if (!files.contains(path))
                continue;
            try {
                valid.append(path);
                if (valid.size() > 5)
                    continue;
                auto* recent = new QAction(
                    icon, script_title(path).replace(QLatin1Char('&'), QStringLiteral("&&")), menu);
                recent->setEnabled(available && !recording_keys_ && !script_running());
                connect(recent, &QAction::triggered, this, [this, path] {
                    execute_script(path, {}, scripts_->mode->currentIndex() == 1);
                });
                menu->insertAction(divider, recent);
            } catch (const std::exception&) {
                continue;
            }
        }
        if (valid != recent_paths)
            QSettings().setValue(recent_key, valid);
        divider->setVisible(menu->actions().front() != divider);
        record_keys_->setIcon(recording_keys_ ? style()->standardIcon(QStyle::SP_DialogSaveButton)
                                              : script_icon(palette(), true));
        record_keys_->setEnabled(recording_keys_ || (available && !script_running()));
        record_keys_->setText(recording_keys_ ? ui("Stop and save script…") : ui("Record keys"));
    });
}
void CalculatorWindow::record_key(const std::string& key, bool down) {
    // An AC/ON startup chord leaves a native confirmation on the screen.
    // Resume automatic media reads after the user answers the calculator.
    if (!down && held_.empty() && !script_running())
        storage_panel_->setProperty("script-active", false);
    if (!recording_keys_ || recording_full_)
        return;
    // Reserve a release for each recorded contact. Never save half a chord.
    if (down && recording_.size() + held_.size() >= max_events) {
        for (const auto& contact : held_)
            if (contact.first != key)
                recording_.push_back({0, contact.first, false});
        recording_full_ = true;
        note(ui("Recording is full. Stop recording to save the script."));
        return;
    }
    const auto state = observation();
    const auto now = state.cpu.cycles;
    const auto delay = recording_.empty() || now < last_event_cycle_
                           ? 0
                           : (now - last_event_cycle_) / (state.profile.model_ips / 1000);
    recording_.push_back({delay, key, down});
    if (auto* button = findChild<QToolButton*>("script-record-stop")) {
        const auto key_text = QString::fromStdString(key);
        const bool short_press = !down && recording_.size() >= 2 &&
                                 recording_[recording_.size() - 2].down &&
                                 recording_[recording_.size() - 2].key == key && delay <= 200;
        button->setText(down          ? ui("Press %1").arg(key_text)
                        : short_press ? ui("Tap %1").arg(key_text)
                                      : ui("Release %1").arg(key_text));
        button->setToolTip(ui("Stop and save script…") + QStringLiteral("  ") + button->text());
    }
    last_event_cycle_ = now;
    if (recording_.size() == max_events - 128)
        note(ui("%1 events remaining.").arg(128));
    if (recording_.size() == max_events) {
        recording_full_ = true;
        note(ui("Recording is full. Stop recording to save the script."));
    }
}

namespace {
QString quoted_key(const std::string& key) {
    const auto json =
        QJsonDocument(QJsonArray{QString::fromStdString(key)}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(json.mid(1, json.size() - 2));
}
QString recorded_source(const auto& events) {
    QString source;
    u64 skip = 0;
    for (std::size_t i = 0; i < events.size(); ++i) {
        const auto& e = events[i];
        auto gap = e.delay_ms > skip ? e.delay_ms - skip : 0;
        skip = 0;
        while (gap) {
            const auto part = std::min<u64>(gap, 600000);
            source += "wait(" + QString::number(qulonglong(part)) + ")\n";
            gap -= part;
        }
        auto key = quoted_key(e.key);
        if (e.down && i + 1 < events.size() && !events[i + 1].down && events[i + 1].key == e.key) {
            const auto ms = events[++i].delay_ms;
            if (ms <= 200) {
                source += "tap " + key + "\n";
                skip = ms < 182 ? 182 - ms : 0;
            } else if (ms <= 600000)
                source += "hold(" + key + ", " + QString::number(qulonglong(ms)) + ")\n";
            else {
                --i;
                source += "down " + key + "\n";
            }
        } else
            source += (e.down ? "down " : "up ") + key + "\n";
    }
    return source;
}
} // namespace
void CalculatorWindow::toggle_record_keys() {
    release_inputs();
    if (!recording_keys_) {
        if (!observation().loaded || serial_connected() || import_future_ || storage_dialog_active_)
            return;
        recording_.clear();
        recording_full_ = false;
        if (!observation().running)
            set_running(true);
        recording_keys_ = true;
        if (auto* button = findChild<QToolButton*>("script-record-stop")) {
            button->setText(ui("Recording keys"));
            button->setToolTip(ui("Stop and save script…"));
        }
        update_activity();
        note(ui("Recording keys…"));
        return;
    }
    (void)finish_recording(false);
}

bool CalculatorWindow::finish_recording(bool leaving) {
    if (!recording_keys_)
        return true;
    const auto finish = [this] {
        recording_keys_ = false;
        update_activity();
        recording_full_ = false;
        recording_.clear();
        return true;
    };
    const auto bytes = recorded_source(recording_).toUtf8();
    if (bytes.isEmpty()) {
        if (!leaving)
            note(ui("No keys recorded."));
        return finish();
    }
    if (leaving) {
        const auto choice = QMessageBox::question(
            this, ui("Lua scripts"), ui("Save the recorded script?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel)
            return false;
        if (choice == QMessageBox::Discard)
            return finish();
    }
    for (;;) {
        const auto name =
            input_name(this, ui("Stop and save script…"), ui("Name"), {}, nullptr,
                       [](const QString& text) {
                           return resource_filename_allowed(category, text.trimmed())
                                      ? QString{}
                                      : ui("Enter a file name without a folder path.");
                       })
                .trimmed();
        if (name.isEmpty()) {
            if (!leaving &&
                QMessageBox::question(this, ui("Lua scripts"), ui("Discard the recording?"),
                                      QMessageBox::Discard | QMessageBox::Cancel,
                                      QMessageBox::Cancel) == QMessageBox::Discard)
                return finish();
            return false;
        }
        try {
            const auto path = new_resource_path(category, name);
            write_resource(path, bytes);
            last_script_ = path;
            note(ui("Script saved."));
            return finish();
        } catch (const std::exception& e) {
            QMessageBox::warning(this, ui("Lua scripts"), localized_error(e.what()));
        }
    }
}

namespace {
class KeypadShade final : public QWidget {
  public:
    explicit KeypadShade(QWidget* body) : QWidget(body) {
        setObjectName(QStringLiteral("script-keypad-shade"));
        setAttribute(Qt::WA_NoMousePropagation);
        body->installEventFilter(this);
        if (auto* face = dynamic_cast<Faceplate*>(body))
            face->shade_legends(true);
        place();
        show();
        raise();
    }
    bool eventFilter(QObject* sender, QEvent* event) override {
        if (sender == parentWidget() &&
            (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest))
            QTimer::singleShot(0, this, [this] { place(); });
        return false;
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        // Trace the edge of the actual caps, including the direction pad.
        p.setPen(QPen(QColor(0, 0, 0, 110), 1.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(overlay_shade);
        p.drawPath(keys_);
        const auto message =
            ui("View progress or stop execution in the Lua scripts pane on the right.");
        auto font = p.font();
        font.setWeight(QFont::Normal);
        const int size = std::clamp(QFontMetrics(font, this).height() * 4 / 5, 10,
                                    std::max(10, logicalDpiY() / 7));
        font.setPixelSize(size);
        const int line_width = QFontMetrics(font, this).horizontalAdvance(message);
        if (line_width > width() - 20)
            font.setPixelSize(std::max(8, size * std::max(1, width() - 20) / line_width));
        p.setFont(font);
        const auto label = p.fontMetrics().boundingRect(message);
        QRect notice(QPoint(), QSize(std::min(width(), label.width() + 16), label.height() + 6));
        notice.moveCenter(rect().center());
        p.setBrush(QColor(16, 17, 19, 228));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(notice, 4, 4);
        p.setPen(Qt::white);
        p.drawText(notice, Qt::AlignCenter | Qt::TextSingleLine,
                   p.fontMetrics().elidedText(message, Qt::ElideRight, notice.width() - 8));
    }

  private:
    QPainterPath keys_;
    void place() {
        QPainterPath keys;
        if (auto* face = dynamic_cast<Faceplate*>(parentWidget())) {
            keys = face->keypad_caps();
        } else {
            for (auto* button : parentWidget()->findChildren<QPushButton*>())
                if (!button->isHidden())
                    keys.addRect(QRect(button->mapTo(parentWidget(), QPoint()), button->size()));
        }
        const auto bounds = keys.boundingRect().toAlignedRect().intersected(parentWidget()->rect());
        keys_ = keys.translated(-bounds.topLeft());
        setGeometry(bounds);
        update();
    }
};
} // namespace
namespace {
CodeEditor* script_view(QWidget* parent, const char* name) {
    auto* view = new CodeEditor(parent);
    view->setObjectName(QString::fromLatin1(name));
    view->configure(lua::editor_language());
    view->setReadOnly(true);
    view->set_word_wrap(true);
    new lua::Highlighter(view);
    return view;
}
QComboBox* session_choice(QWidget* parent) {
    auto* choice = new QComboBox(parent);
    choice->setObjectName("script-session");
    choice->addItems({ui("Current session"), ui("Isolated session")});
    return choice;
}
QString load_script_source(const QString& path) {
    const auto bytes = read_resource(path, script_size_limit);
    if (!bytes.isValidUtf8() || bytes.contains('\0'))
        throw Fault("Expected UTF-8 source");
    return QString::fromUtf8(bytes);
}
} // namespace
bool CalculatorWindow::script_running() const {
    return scripts_ && scripts_->control;
}
bool CalculatorWindow::script_locked() const {
    return script_running() && !scripts_->isolated && lock_script_keys_;
}
void CalculatorWindow::build_script_panel(QDockWidget* dock) {
    scripts_ = std::make_shared<ScriptPanel>();
    auto& panel = *scripts_;
    panel.dock = dock;
    dock->toggleViewAction()->setIcon(editor_icon(palette(), ToolIcon::run));
    auto* body = new QWidget(dock);
    auto* page = new QVBoxLayout(body);
    auto* row = new QHBoxLayout;
    page->addLayout(row);
    auto* manage = new QToolButton(body);
    manage->setIcon(editor_icon(palette(), ToolIcon::open));
    manage->setToolTip(ui("Manage Lua scripts…"));
    row->addWidget(manage);
    auto* create = new QToolButton(body);
    create->setIcon(editor_icon(palette(), ToolIcon::create));
    create->setObjectName("script-new");
    create->setToolTip(ui("New…"));
    row->addWidget(create);
    auto* edit = new QToolButton(body);
    edit->setIcon(editor_icon(palette(), ToolIcon::program));
    edit->setToolTip(ui("Editor"));
    row->addWidget(edit);
    panel.mode = session_choice(body);
    row->addWidget(panel.mode, 1);
    auto* split = new QSplitter(Qt::Vertical, body);
    panel.source = script_view(split, "script-source");
    panel.output = new QPlainTextEdit(split);
    panel.output->setObjectName("script-output");
    panel.output->setReadOnly(true);
    split->addWidget(panel.source);
    split->addWidget(panel.output);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 1);
    page->addWidget(split, 1);
    auto* state = new QHBoxLayout;
    panel.status = new QLabel(body);
    panel.status->setObjectName("script-status");
    state->addWidget(panel.status, 1);
    panel.line = new QLabel(body);
    state->addWidget(panel.line);
    page->addLayout(state);
    auto* controls = new QHBoxLayout;
    panel.run = new QPushButton(editor_icon(palette(), ToolIcon::run), ui("Execute"), body);
    panel.run->setObjectName("script-execute");
    panel.pause = new QPushButton(style()->standardIcon(QStyle::SP_MediaPause), ui("Pause"), body);
    panel.pause->setObjectName("script-pause");
    panel.stop = new QPushButton(editor_icon(palette(), ToolIcon::stop), ui("Stop"), body);
    panel.stop->setObjectName("script-stop");
    for (auto* b : {panel.run, panel.pause, panel.stop})
        controls->addWidget(b);
    page->addLayout(controls);
    panel.controls(false);
    connect(manage, &QToolButton::clicked, this, [this] { manage_scripts(); });
    connect(create, &QToolButton::clicked, this,
            [this] { edit_script({}, {}, 1, scripts_->mode->currentIndex() == 1); });
    connect(edit, &QToolButton::clicked, this, [this] {
        auto& p = *scripts_;
        edit_script(p.path, p.source->toPlainText(), int(std::max(1u, p.current_line)),
                    p.mode->currentIndex() == 1);
    });
    connect(panel.run, &QPushButton::clicked, this, [this] {
        const auto path = scripts_->path;
        execute_script(path, scripts_->source->toPlainText(), scripts_->mode->currentIndex() == 1);
    });
    connect(panel.pause, &QPushButton::clicked, this, [this] {
        auto& p = *scripts_;
        if (!p.control)
            return;
        const bool pause = !p.control->paused;
        p.control->pause(pause);
        p.pause->setText(pause ? ui("Resume") : ui("Pause"));
        p.status->setText(pause ? ui("Paused") : ui("Running"));
    });
    connect(panel.stop, &QPushButton::clicked, this, [this] {
        if (script_running())
            scripts_->control->stop();
    });
    dock->setWidget(body);
}
void CalculatorWindow::run_script(const QString& text, bool isolated) {
    execute_script({}, text, isolated);
}
void CalculatorWindow::execute_script(const QString& path, const QString& text, bool isolated) {
    if (script_running() || !observation().loaded || recording_keys_ || import_future_ ||
        storage_dialog_active_ || serial_connected())
        return;
    auto& p = *scripts_;
    try {
        const auto source = text.isEmpty() && !path.isEmpty() ? load_script_source(path) : text;
        if (source.trimmed().isEmpty())
            return;
        if (!isolated && path.startsWith("data:built-in/")) {
            const auto warning =
                path == os_error || path == os_error_sh3
                    ? ui("Keep virtual flash, discard volatile RAM, and restart?")
                : path.endsWith("/04-self-test.lua") || path.endsWith("/05-reset.lua")
                    ? ui("This script may erase calculator data. Continue?")
                    : QString{};
            if (!warning.isEmpty() && QMessageBox::warning(this, script_title(path), warning,
                                                           QMessageBox::Yes | QMessageBox::No,
                                                           QMessageBox::No) != QMessageBox::Yes)
                return;
        }
        if (!path.isEmpty()) {
            last_script_ = path;
            QSettings settings;
            auto recent = settings.value(recent_key).toStringList();
            recent.removeAll(path);
            recent.prepend(path);
            settings.setValue(recent_key, recent.mid(0, 32));
        }
        p.path = path;
        p.isolated = isolated;
        p.mode->setCurrentIndex(isolated ? 1 : 0);
        p.current_line = 0;
        p.line->clear();
        p.source->setPlainText(source);
        p.output->clear();
        p.source->setToolTip(path.isEmpty() ? QString{} : resource_path(path));
        p.status->setText(ui("Running"));
        p.controls(true);
        if (p.dock->isHidden()) {
            p.dock->setFloating(true);
            const auto area = screen()->availableGeometry();
            p.dock->resize(QSize(420, 480).boundedTo(area.size()));
            const auto frame = frameGeometry();
            const int x = frame.right() + p.dock->width() + 8 < area.right()
                              ? frame.right() + 8
                              : frame.left() - p.dock->width() - 8;
            p.dock->move(
                std::max(area.left(), x),
                std::max(area.top(), std::min(frame.top(), area.bottom() - p.dock->height())));
            p.dock->show();
        }
        p.dock->raise();
        p.resume = !isolated && observation().running;
        if (!isolated) {
            release_inputs();
            runtime_.pause();
        }
        p.control = std::make_shared<ScriptControl>();
        storage_panel_->setProperty("script-active", true);
        if (script_locked())
            if (auto* body = calculator_->findChild<QWidget*>("calculator-body"))
                keypad_shade_ = new KeypadShade(body);
        p.future = std::async(
            std::launch::async, [this, control = p.control, utf8 = source.toStdString(), isolated] {
                return execute_lua([this](const SessionOperation& op) { runtime_.call(op); }, utf8,
                                   isolated, *control);
            });
        update_activity();
    } catch (const std::exception& error) {
        stop_script();
        p.controls(false);
        p.status->setText(ui("Failed"));
        p.output->setPlainText(localized_error(error.what()));
    }
}
void CalculatorWindow::stop_script() {
    if (!script_running())
        return;
    auto& p = *scripts_;
    p.control->stop();
    p.resume = false;
    if (p.future.valid())
        p.future.wait();
    poll_script();
}
void CalculatorWindow::poll_script() {
    using namespace std::chrono_literals;
    if (!script_running())
        return;
    auto& p = *scripts_;
    const bool done = !p.future.valid() || p.future.wait_for(0ms) == std::future_status::ready;
    ScriptResult result;
    if (done && p.future.valid()) {
        try {
            result = p.future.get();
        } catch (const std::exception& e) {
            result.error = e.what();
        }
    }
    const unsigned line = done ? result.line : p.control->line.load();
    if (line != p.current_line) {
        p.current_line = line;
        p.line->setText(ui("Line %1").arg(line));
        p.source->set_breakpoints({}, int(line));
        if (line > 0) {
            const auto block = p.source->document()->findBlockByNumber(int(line) - 1);
            if (block.isValid()) {
                p.source->setTextCursor(QTextCursor(block));
                p.source->ensureCursorVisible();
            }
        }
    }
    auto output = QString::fromStdString(done ? result.output : p.control->output());
    if (done && !result.error.empty() && !result.cancelled)
        output += QString::fromStdString(result.error);
    if (output != p.output->toPlainText())
        p.output->setPlainText(output);
    if (!done)
        return;
    p.control.reset();
    p.controls(false);
    p.status->setText(result.success     ? ui("Completed")
                      : result.cancelled ? ui("Stopped")
                                         : ui("Failed"));
    if (keypad_shade_) {
        if (auto* face = dynamic_cast<Faceplate*>(keypad_shade_->parentWidget()))
            face->shade_legends(false);
        keypad_shade_->hide();
        keypad_shade_->deleteLater();
        keypad_shade_ = nullptr;
    }
    storage_panel_->setProperty("script-active", false);
    if (!p.isolated)
        storage_panel_->invalidate();
    update_activity();
    if (p.resume && !observation().breakpoint)
        set_running(true);
}
void CalculatorWindow::manage_scripts() {
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("script-manager"));
    dialog.setWindowTitle(ui("Manage Lua scripts") + QStringLiteral(" - Emu98"));
    dialog.setWindowFlag(Qt::WindowMaximizeButtonHint);
    dialog.setSizeGripEnabled(true);
    size_desktop_window(dialog, {670, 420}, {940, 640});
    auto* outer = new QHBoxLayout(&dialog);
    auto* left = new QVBoxLayout;
    outer->addLayout(left);
    auto* list = new QListWidget(&dialog);
    list->setObjectName(QStringLiteral("script-list"));
    list->setMinimumWidth(210);
    left->addWidget(list, 1);
    auto* actions = new QHBoxLayout;
    auto* transfer = new QHBoxLayout;
    left->addLayout(actions);
    left->addLayout(transfer);
    auto button = [&](QHBoxLayout* group, const QString& text) {
        auto* result = new QPushButton(text, &dialog);
        result->setAutoDefault(false);
        group->addWidget(result);
        return result;
    };
    auto* create = button(actions, ui("New…"));
    auto* rename = button(actions, ui("Rename…"));
    auto* save_as = button(actions, ui("Save As…"));
    save_as->setObjectName("script-save-as");
    auto* remove = button(actions, ui("Delete"));
    auto* import_button = button(transfer, ui("Import…"));
    auto* folder = button(transfer, ui("Open script directory"));
    auto* right = new QVBoxLayout;
    outer->addLayout(right, 1);
    auto* preview = script_view(&dialog, "script-preview");
    right->addWidget(preview, 1);
    auto* bottom = new QHBoxLayout;
    right->addLayout(bottom);
    auto* edit = new QToolButton(&dialog);
    edit->setObjectName("script-edit");
    edit->setText(ui("Edit"));
    edit->setIcon(editor_icon(palette(), ToolIcon::program));
    edit->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    edit->setPopupMode(QToolButton::MenuButtonPopup);
    auto* choices = new QMenu(edit);
    edit->setMenu(choices);
    bottom->addWidget(edit);
    bottom->addStretch();
    auto* mode = session_choice(&dialog);
    mode->setCurrentIndex(scripts_->mode->currentIndex());
    bottom->addWidget(mode);
    auto* run = button(bottom, ui("Execute"));
    run->setIcon(editor_icon(palette(), ToolIcon::run));
    run->setObjectName("script-execute");
    edit->setFixedHeight(run->sizeHint().height());
    auto* close = button(bottom, ui("Close"));
    connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
    QString path, chosen, source;
    int edit_line = 0;
    bool new_script = false;
    const auto load = [&] {
        const bool user = path.startsWith("data:user/");
        rename->setEnabled(user);
        remove->setEnabled(user);
        edit->setVisible(user);
        source.clear();
        preview->clear();
        run->setEnabled(false);
        save_as->setEnabled(false);
        if (path.isEmpty())
            return;
        try {
            source = load_script_source(path);
            preview->setPlainText(source);
            save_as->setEnabled(true);
            run->setEnabled(observation().loaded && !recording_keys_ && !script_running() &&
                            !serial_connected() && !storage_dialog_active_ && !import_future_ &&
                            !source.trimmed().isEmpty());
        } catch (const std::exception& e) {
            preview->setPlainText(localized_error(e.what()));
        }
    };
    const auto reload = [&](const QString& select) {
        const QSignalBlocker block(list);
        list->clear();
        QListWidgetItem* current = nullptr;
        for (bool builtin : {true, false}) {
            auto* heading = new QListWidgetItem(builtin ? ui("Built-in") : ui("User"), list);
            heading->setFlags(Qt::NoItemFlags);
            auto font = heading->font();
            font.setBold(true);
            heading->setFont(font);
            for (const auto& file : (builtin ? builtins(observation().profile.architecture)
                                             : resource_files(category))) {
                const auto title = script_title(file);
                auto* item = new QListWidgetItem(title, list);
                item->setData(Qt::UserRole, file);
                if (!current || file == select)
                    current = item;
            }
        }
        list->setCurrentItem(current);
        path = current ? current->data(Qt::UserRole).toString() : QString{};
        load();
    };
    connect(list, &QListWidget::currentItemChanged, &dialog, [&](QListWidgetItem* current) {
        if (!current)
            return;
        path = current->data(Qt::UserRole).toString();
        load();
    });
    connect(list, &QListWidget::itemDoubleClicked, run, [run](QListWidgetItem* item) {
        if (item && item->isSelected() && item->flags().testFlag(Qt::ItemIsSelectable))
            run->click();
    });
    const auto handle = [&](QPushButton* control, auto fn) {
        connect(control, &QPushButton::clicked, &dialog, [&, fn] {
            try {
                fn();
            } catch (const std::exception& e) {
                QMessageBox::warning(&dialog, ui("Lua scripts"), localized_error(e.what()));
            }
        });
    };
    const auto ask_name = [&](const QString& initial) {
        return input_name(&dialog, ui("Lua scripts"), ui("Name"), initial, nullptr,
                          [&](const QString& name) {
                              return !resource_filename_allowed(category, name.trimmed())
                                         ? ui("Enter a file name without a folder path.")
                                         : QString{};
                          })
            .trimmed();
    };
    handle(create, [&] {
        new_script = true;
        edit_line = 1;
        dialog.accept();
    });
    const auto internal = [&] {
        edit_line = preview->textCursor().blockNumber() + 1;
        dialog.accept();
    };
    connect(edit, &QToolButton::clicked, &dialog, internal);
    choices->addAction(edit->icon(), ui("Program editor"), &dialog, internal);
    choices->addAction(
        editor_icon(palette(), ToolIcon::external), ui("External editor"), &dialog, [&] {
            if (open_external_editor(resource_path(path), preview->textCursor().blockNumber() + 1))
                dialog.accept();
        });
    handle(save_as, [&] {
        const auto name = ask_name({});
        if (name.isEmpty())
            return;
        const auto target = new_resource_path(category, name);
        write_resource(target, source.toUtf8());
        reload(target);
    });
    const auto replace_recent = [&](const QString& target) {
        QSettings settings;
        auto recent = settings.value(recent_key).toStringList();
        const auto index = recent.indexOf(path);
        if (index >= 0) {
            if (target.isEmpty())
                recent.removeAt(index);
            else
                recent[index] = target;
            recent.removeDuplicates();
            settings.setValue(recent_key, recent);
        }
        if (last_script_ == path)
            last_script_ = target;
    };
    handle(rename, [&] {
        const auto name = ask_name(QFileInfo(path).completeBaseName());
        if (!name.isEmpty()) {
            const auto renamed = rename_resource_file(path, name);
            replace_recent(renamed);
            reload(renamed);
        }
    });
    handle(remove, [&] {
        if (QMessageBox::question(
                &dialog, ui("Delete"), ui("Delete %1?").arg(QFileInfo(path).fileName()),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
            trash_resource(path);
            replace_recent({});
            reload({});
        }
    });
    handle(import_button, [&] {
        const auto file = QFileDialog::getOpenFileName(&dialog, ui("Import…"),
                                                       file_dialog_directory(), ui("Lua (*.lua)"));
        if (!file.isEmpty()) {
            (void)load_script_source(file);
            reload(import_resource_file(file, category));
        }
    });
    handle(folder, [] { open_resource_directory(category); });
    handle(run, [&] {
        chosen = path;
        dialog.accept();
    });
    reload(last_script_.isEmpty() ? QSettings().value(recent_key).toStringList().value(0)
                                  : last_script_);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const bool isolated = mode->currentIndex() == 1;
    if (edit_line) {
        if (!new_script)
            last_script_ = path;
        edit_script(new_script ? QString{} : path, {}, edit_line, isolated);
    } else if (!chosen.isEmpty())
        execute_script(chosen, source, isolated);
}
} // namespace emu98::desktop

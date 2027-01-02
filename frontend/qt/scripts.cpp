#include <QApplication>
#include <QActionGroup>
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
#include <QWindow>
#include <QStackedWidget>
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
#include "app_settings.hpp"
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
        const auto blue = palette.color(QPalette::Window).lightness() < 128 ? QColor(105, 162, 255)
                                                                            : QColor(0, 0, 128);
        painter.setPen(Qt::NoPen);
        painter.setBrush(blue);
        painter.drawEllipse(QRectF(0, 2, 14, 14));
        painter.drawEllipse(QRectF(12, 0, 4, 4));
        painter.setBrush(palette.color(QPalette::Window));
        painter.drawEllipse(QRectF(8, 4, 3.5, 3.5));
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
class ScriptList final : public QListWidget {
  public:
    using QListWidget::QListWidget;

  protected:
    void changeEvent(QEvent* event) override {
        QListWidget::changeEvent(event);
        if (event->type() != QEvent::LanguageChange)
            return;
        for (int i = 0; i < count(); ++i) {
            auto* row = item(i);
            const auto path = row->data(Qt::UserRole).toString();
            if (path.isEmpty())
                row->setText(i == 0 ? ui("Built-in") : ui("User"));
            else if (path.startsWith("data:built-in/"))
                row->setText(script_title(path));
        }
    }
};
} // namespace

void CalculatorWindow::update_activity() {
    const bool recording_gif = gif_.has_value();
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
    QToolButton *run = nullptr, *record = nullptr;
    QPushButton *pause = nullptr, *stop = nullptr;
    QLabel *status = nullptr, *line = nullptr;
    std::shared_ptr<ScriptControl> control;
    std::future<ScriptResult> future;
    bool resume = false, isolated = false;
    unsigned current_line = 0;
    QString path, saved_source;
    QTimer* preview = nullptr;
    void controls(bool busy) {
        record->setEnabled(!busy);
        run->setEnabled(!busy && !source->document()->isEmpty());
        pause->setEnabled(busy);
        stop->setEnabled(busy);
        caption(pause, "Pause");
    }
};
void CalculatorWindow::build_script_menu(QMenu* menu) {
    menu->setObjectName(QStringLiteral("script-menu"));
    menu->setIcon(script_icon(palette()));
    auto* divider = menu->addSeparator();
    record_keys_ = menu->addAction(ui("Record keyboard macro as script"), this,
                                   [this] { toggle_record_keys(); });
    record_keys_->setObjectName(QStringLiteral("record-script"));
    auto* manage = caption(menu->addAction(QString{}, this, [this] { manage_scripts(); }),
                           "Manage Lua scripts…");
    manage->setObjectName(QStringLiteral("manage-scripts"));
    connect(menu, &QMenu::aboutToShow, this, [this, menu, divider] {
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
        const auto recent_paths = AppSettings().value(recent_key).toStringList();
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
                connect(recent, &QAction::triggered, this,
                        [this, path] { execute_script(path, {}, scripts_->isolated); });
                menu->insertAction(divider, recent);
            } catch (const std::exception&) {
                continue;
            }
        }
        if (valid != recent_paths)
            AppSettings().setValue(recent_key, valid);
        divider->setVisible(menu->actions().front() != divider);
        record_keys_->setIcon(recording_keys_ ? style()->standardIcon(QStyle::SP_DialogSaveButton)
                                              : script_icon(palette(), true));
        record_keys_->setEnabled(recording_keys_ || (available && !script_running()));
        record_keys_->setText(recording_keys_ ? ui("Stop and save script…")
                                              : ui("Record keyboard macro as script"));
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
    const auto key_text = QString::fromStdString(key);
    const bool short_press = !down && recording_.size() >= 2 &&
                             recording_[recording_.size() - 2].down &&
                             recording_[recording_.size() - 2].key == key && delay <= 200;
    scripts_->status->setText(down          ? ui("Press %1").arg(key_text)
                              : short_press ? ui("Tap %1").arg(key_text)
                                            : ui("Release %1").arg(key_text));
    scripts_->line->setText(QString::number(qulonglong(recording_.size())));
    if (!scripts_->preview->isActive())
        scripts_->preview->start();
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
QString recorded_source(const auto& events, u64 tap_ms) {
    QString source;
    u64 skip = 0;
    for (std::size_t i = 0; i < events.size(); ++i) {
        const auto& e = events[i];
        auto gap = e.delay_ms > skip ? e.delay_ms - skip : 0;
        skip = 0;
        if (gap)
            source += "wait(duration.ms(" + QString::number(qulonglong(gap)) + "))\n";
        auto key = quoted_key(e.key);
        if (e.down && i + 1 < events.size() && !events[i + 1].down && events[i + 1].key == e.key) {
            const auto ms = events[++i].delay_ms;
            if (ms <= 200) {
                source += "tap " + key + "\n";
                skip = ms < tap_ms ? tap_ms - ms : 0;
            } else
                source +=
                    "hold(" + key + ", duration.ms(" + QString::number(qulonglong(ms)) + "))\n";
        } else
            source += (e.down ? "press " : "release ") + key + "\n";
    }
    return source;
}
} // namespace
void CalculatorWindow::show_recording_dock(QDockWidget* dock) {
    if (dock->isHidden()) {
        const int column = dock == gif_dock_ ? 310 : 440;
        const int base = width() - centralWidget()->width() + 400;
        if (!isMaximized() && !isFullScreen()) {
            const auto area = screen()->availableGeometry();
            const int frame = frameGeometry().width() - width();
            const auto target = std::min(area.width() - frame, base + column);
            if (width() < target) {
                resize(target, height());
                if (frameGeometry().right() > area.right())
                    move(std::max(area.left(), area.right() + 1 - frameGeometry().width()), y());
            }
        }
        dock->setFloating(false);
        addDockWidget(Qt::RightDockWidgetArea, dock);
        dock->show();
        resizeDocks({dock},
                    {std::max(dock->minimumSizeHint().width(), std::min(column, width() - 320))},
                    Qt::Horizontal);
    }
    dock->raise();
}
void CalculatorWindow::toggle_record_keys() {
    if (script_running())
        return;
    release_inputs();
    if (!recording_keys_) {
        if (!observation().loaded || serial_connected() || import_future_ || storage_dialog_active_)
            return;
        recording_.clear();
        recording_full_ = false;
        if (!observation().running)
            set_running(true);
        recording_keys_ = true;
        auto& panel = *scripts_;
        panel.status->setText(ui("Recording keys"));
        panel.line->clear();
        panel.run->setEnabled(false);
        panel.record->setIcon(editor_icon(palette(), ToolIcon::stop));
        hint(panel.record, "Stop and save script…");
        panel.output->clear();
        panel.saved_source = panel.source->toPlainText();
        panel.source->set_preview_text({});
        panel.source->setToolTip({});
        panel.output->hide();
        show_recording_dock(panel.dock);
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
        scripts_->preview->stop();
        scripts_->source->set_preview_text(scripts_->saved_source);
        scripts_->saved_source.clear();
        scripts_->source->setToolTip(scripts_->path.isEmpty() ? QString{}
                                                              : resource_path(scripts_->path));
        scripts_->output->show();
        scripts_->record->setIcon(script_icon(palette(), true));
        hint(scripts_->record, "Record keyboard macro as script");
        scripts_->controls(false);
        scripts_->status->clear();
        scripts_->line->clear();
        update_activity();
        recording_full_ = false;
        recording_.clear();
        return true;
    };
    const auto profile = observation().profile;
    const auto bytes =
        recorded_source(recording_,
                        (profile.tap_cycles() * 1000 + profile.model_ips - 1) / profile.model_ips)
            .toUtf8();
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
            scripts_->path = path;
            scripts_->saved_source = QString::fromUtf8(bytes);
            scripts_->current_line = 0;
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
    auto language = lua::editor_language();
    language.preview_color = [](Ink role) { return ink(role, "lua"); };
    view->configure(std::move(language));
    view->setReadOnly(true);
    view->set_word_wrap(true);
    new lua::Highlighter(view);
    return view;
}
QToolButton* execution_button(QWidget* parent, bool isolated) {
    auto* run = new QToolButton(parent);
    run->setObjectName("script-execute");
    caption(run, "Execute");
    run->setIcon(editor_icon(parent->palette(), ToolIcon::run));
    run->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    run->setPopupMode(QToolButton::MenuButtonPopup);
    auto* menu = new QMenu(run);
    auto* group = new QActionGroup(menu);
    run->setMenu(menu);
    const auto option = [run, menu, group, isolated](bool copy) {
        auto* action = caption(menu->addAction(QString{}),
                               copy ? "Run in isolated session" : "Run in current session");
        action->setObjectName(copy ? "script-isolated" : "script-current");
        action->setActionGroup(group);
        action->setCheckable(true);
        action->setChecked(copy == isolated);
        if (action->isChecked())
            run->setToolTip(action->text());
        QObject::connect(action, &QAction::triggered, run, [run, action] {
            run->setToolTip(action->text());
            run->click();
        });
    };
    option(false);
    option(true);
    return run;
}
bool use_copy(QToolButton* run) {
    return run->findChild<QAction*>("script-isolated")->isChecked();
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

    auto* body = new QWidget(dock);
    auto* page = new QVBoxLayout(body);
    auto* row = new QHBoxLayout;
    page->addLayout(row);
    auto* manage = new QToolButton(body);
    manage->setIcon(editor_icon(palette(), ToolIcon::open));
    hint(manage, "Manage Lua scripts…");
    row->addWidget(manage);
    auto* create = new QToolButton(body);
    create->setIcon(editor_icon(palette(), ToolIcon::create));
    create->setObjectName("script-new");
    hint(create, "New…");
    row->addWidget(create);
    auto* edit = new QToolButton(body);
    edit->setIcon(editor_icon(palette(), ToolIcon::program));
    hint(edit, "Editor");
    row->addWidget(edit);
    row->addStretch();
    panel.record = new QToolButton(body);
    panel.record->setObjectName("script-record");
    panel.record->setIcon(script_icon(palette(), true));
    hint(panel.record, "Record keyboard macro as script");
    for (auto* tool : {manage, create, edit, panel.record})
        tool->setAutoRaise(true);
    row->addWidget(panel.record);
    connect(panel.record, &QToolButton::clicked, this, [this] { toggle_record_keys(); });
    auto* split = new QSplitter(Qt::Vertical, body);
    panel.source = script_view(split, "script-source");
    panel.preview = new QTimer(body);
    panel.preview->setSingleShot(true);
    panel.preview->setInterval(100);
    connect(panel.preview, &QTimer::timeout, body, [this] {
        const auto profile = observation().profile;
        const auto tap_ms =
            (profile.tap_cycles() * 1000 + profile.model_ips - 1) / profile.model_ips;
        scripts_->source->set_preview_text(recorded_source(recording_, tap_ms));
        scripts_->source->moveCursor(QTextCursor::End);
    });
    panel.output = new QPlainTextEdit(split);
    panel.output->setObjectName("script-output");
    panel.output->setReadOnly(true);
    panel.output->setFont(panel.source->font());
    placeholder(panel.output, "Output");
    split->setChildrenCollapsible(false);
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
    panel.run = execution_button(body, false);
    panel.pause = new QPushButton(style()->standardIcon(QStyle::SP_MediaPause), ui("Pause"), body);
    caption(panel.pause, "Pause");
    panel.pause->setObjectName("script-pause");
    panel.stop = new QPushButton(editor_icon(palette(), ToolIcon::stop), ui("Stop"), body);
    caption(panel.stop, "Stop");
    panel.stop->setObjectName("script-stop");
    const int height = std::max(panel.run->sizeHint().height(), panel.stop->sizeHint().height());
    panel.run->setFixedHeight(height);
    controls->addWidget(panel.run);
    for (auto* b : {panel.pause, panel.stop})
        controls->addWidget(b);
    page->addLayout(controls);
    panel.controls(false);
    connect(manage, &QToolButton::clicked, this, [this] { manage_scripts(); });
    connect(create, &QToolButton::clicked, this,
            [this] { edit_script({}, {}, 1, scripts_->isolated); });
    connect(edit, &QToolButton::clicked, this, [this] {
        auto& p = *scripts_;
        edit_script(recording_keys_ ? QString{} : p.path, p.source->toPlainText(),
                    recording_keys_ ? 1 : int(std::max(1u, p.current_line)), p.isolated);
    });
    connect(panel.run, &QToolButton::clicked, this, [this] {
        const auto path = scripts_->path;
        execute_script(path, scripts_->source->toPlainText(), use_copy(scripts_->run));
    });
    connect(panel.pause, &QPushButton::clicked, this, [this] {
        auto& p = *scripts_;
        if (!p.control)
            return;
        const bool pause = !p.control->paused;
        p.control->pause(pause);
        caption(p.pause, pause ? "Resume" : "Pause");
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
        if (!path.isEmpty()) {
            last_script_ = path;
            AppSettings settings;
            auto recent = settings.value(recent_key).toStringList();
            recent.removeAll(path);
            recent.prepend(path);
            settings.setValue(recent_key, recent.mid(0, 32));
        }
        p.path = path;
        p.isolated = isolated;
        auto* action = p.run->findChild<QAction*>(isolated ? "script-isolated" : "script-current");
        action->setChecked(true);
        p.run->setToolTip(action->text());
        p.current_line = 0;
        p.line->clear();
        p.source->set_preview_text(source);
        p.output->clear();
        p.source->setToolTip(path.isEmpty() ? QString{} : resource_path(path));
        p.status->setText(ui("Running"));
        p.controls(true);
        show_recording_dock(p.dock);
        p.resume = !isolated && observation().running;
        if (!isolated) {
            release_inputs();
            runtime_.pause();
        }
        p.control = std::make_shared<ScriptControl>();
        p.control->interactive = true;
        const AppSettings options;
        const auto limit = [&](const char* key, u64 fallback, u64 maximum) -> u64 {
            bool ok = false;
            const auto value = options.value(QString::fromLatin1(key)).toULongLong(&ok);
            return ok && value && value <= maximum ? value : fallback;
        };
        auto& limits = p.control->limits;
        limits.cycles = limit("script/max-cycles", limits.cycles, 1000000000000000ULL);
        limits.instructions =
            limit("script/max-instructions", limits.instructions, 1000000000000000ULL);
        limits.memory_bytes = limit("script/max-memory-mib", 16, 1024) * 1048576;
        limits.output_bytes = limit("script/max-output-kib", 64, 16384) * 1024;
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
    auto* prompt = findChild<QMessageBox*>("script-dialog", Qt::FindDirectChildrenOnly);
    if (!done && !prompt) {
        if (auto request = p.control->take_dialog()) {
            auto* box = new QMessageBox(this);
            box->setAttribute(Qt::WA_DeleteOnClose);
            box->setObjectName("script-dialog");
            box->setTextFormat(Qt::PlainText);
            box->setWindowTitle(request->title.empty() ? ui("Lua scripts")
                                                       : QString::fromStdString(request->title));
            box->setText(p.path.startsWith("data:built-in/")
                             ? ui(request->text.c_str())
                             : QString::fromStdString(request->text));
            box->setIcon(request->confirm ? QMessageBox::Question : QMessageBox::Information);
            box->setStandardButtons(request->confirm ? QMessageBox::Yes | QMessageBox::No
                                                     : QMessageBox::Ok);
            box->setDefaultButton(request->confirm ? QMessageBox::No : QMessageBox::Ok);
            connect(box, &QMessageBox::finished, box, [control = p.control](int answer) {
                control->reply(answer == QMessageBox::Yes);
            });
            box->open();
        }
    }
    if (done && prompt)
        prompt->reject();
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
    if (auto* existing = findChild<QDialog*>("script-manager"); existing && existing->isVisible()) {
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName(QStringLiteral("script-manager"));
    caption(dialog, "Manage Lua scripts");
    dialog->setWindowFlag(Qt::WindowMaximizeButtonHint);
    dialog->setSizeGripEnabled(true);
    size_desktop_window(*dialog, {670, 420}, {940, 640});
    auto* outer = new QHBoxLayout(dialog);
    auto* left = new QVBoxLayout;
    outer->addLayout(left);
    auto* list = new ScriptList(dialog);
    list->setObjectName(QStringLiteral("script-list"));
    list->setMinimumWidth(210);
    left->addWidget(list, 1);
    auto* actions = new QHBoxLayout;
    auto* transfer = new QHBoxLayout;
    left->addLayout(actions);
    left->addLayout(transfer);
    auto button = [&](QHBoxLayout* group, const char* text) {
        auto* result = caption(new QPushButton(dialog), text);
        result->setAutoDefault(false);
        group->addWidget(result);
        return result;
    };
    auto* create = button(actions, "New…");
    auto* rename = button(actions, "Rename…");
    auto* save_as = button(actions, "Save As…");
    save_as->setObjectName("script-save-as");
    auto* remove = button(actions, "Delete");
    auto* import_button = button(transfer, "Import…");
    auto* folder = button(transfer, "Open directory");
    auto* right = new QVBoxLayout;
    outer->addLayout(right, 1);
    auto* preview = script_view(dialog, "script-preview");
    right->addWidget(preview, 1);
    auto* bottom = new QHBoxLayout;
    right->addLayout(bottom);
    auto* edit = new QToolButton(dialog);
    edit->setObjectName("script-edit");
    caption(edit, "Edit");
    edit->setIcon(editor_icon(palette(), ToolIcon::program));
    edit->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    edit->setPopupMode(QToolButton::MenuButtonPopup);
    auto* choices = new QMenu(edit);
    edit->setMenu(choices);
    bottom->addWidget(edit);
    bottom->addStretch();
    auto* run = execution_button(dialog, scripts_->isolated);
    bottom->addWidget(run);
    auto* close = button(bottom, "Close");
    connect(close, &QPushButton::clicked, dialog, &QDialog::reject);
    for (auto* item : {create, rename, remove, save_as, folder, import_button, close})
        item->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    const int height = std::max(close->sizeHint().height(), run->sizeHint().height());
    edit->setFixedHeight(height);
    run->setFixedHeight(height);
    close->setFixedHeight(height);
    const auto selected = [list] {
        return list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString{};
    };
    const auto load = [=, this] {
        const auto path = selected();
        const bool user = path.startsWith("data:user/");
        rename->setEnabled(user);
        remove->setEnabled(user);
        edit->setVisible(user);

        run->setEnabled(false);
        save_as->setEnabled(false);
        if (path.isEmpty()) {
            preview->clear();
            return;
        }
        try {
            const auto source = load_script_source(path);
            preview->set_preview_text(source);
            save_as->setEnabled(true);
            run->setEnabled(observation().loaded && !recording_keys_ && !script_running() &&
                            !serial_connected() && !storage_dialog_active_ && !import_future_ &&
                            !source.trimmed().isEmpty());
        } catch (const std::exception& e) {
            preview->setPlainText(localized_error(e.what()));
        }
    };
    const auto reload = [=, this](const QString& select) {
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
        load();
    };
    connect(list, &QListWidget::currentItemChanged, dialog, load);
    connect(list, &QListWidget::itemDoubleClicked, run, [run](QListWidgetItem* item) {
        if (item && item->isSelected() && item->flags().testFlag(Qt::ItemIsSelectable))
            run->click();
    });
    const auto handle = [&](QPushButton* control, auto fn) {
        connect(control, &QPushButton::clicked, dialog, [dialog, fn] {
            try {
                fn();
            } catch (const std::exception& e) {
                QMessageBox::warning(dialog, ui("Lua scripts"), localized_error(e.what()));
            }
        });
    };
    const auto ask_name = [dialog](const QString& initial) {
        return input_name(dialog, ui("Lua scripts"), ui("Name"), initial, nullptr,
                          [&](const QString& name) {
                              return !resource_filename_allowed(category, name.trimmed())
                                         ? ui("Enter a file name without a folder path.")
                                         : QString{};
                          })
            .trimmed();
    };
    handle(create, [this, run] { edit_script({}, {}, 1, use_copy(run)); });
    const auto internal = [=, this] {
        last_script_ = selected();
        edit_script(last_script_, {}, preview->textCursor().blockNumber() + 1, use_copy(run));
    };
    connect(edit, &QToolButton::clicked, dialog, internal);
    caption(choices->addAction(edit->icon(), QString{}, dialog, internal), "Program editor");
    caption(choices->addAction(editor_icon(palette(), ToolIcon::external), QString{}, dialog,
                               [preview, selected] {
                                   open_external_editor(resource_path(selected()),
                                                        preview->textCursor().blockNumber() + 1);
                               }),
            "External editor");
    handle(save_as, [=] {
        const auto name = ask_name({});
        if (name.isEmpty())
            return;
        const auto target = new_resource_path(category, name);
        write_resource(target, preview->toPlainText().toUtf8());
        reload(target);
    });
    const auto replace_recent = [this, selected](const QString& target) {
        const auto path = selected();
        AppSettings settings;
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
    handle(rename, [=] {
        const auto path = selected();
        const auto name = ask_name(QFileInfo(path).completeBaseName());
        if (!name.isEmpty()) {
            const auto renamed = rename_resource_file(path, name);
            replace_recent(renamed);
            reload(renamed);
        }
    });
    handle(remove, [=] {
        const auto path = selected();
        if (QMessageBox::question(
                dialog, ui("Delete"), ui("Delete %1?").arg(QFileInfo(path).fileName()),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
            trash_resource(path);
            replace_recent({});
            reload({});
        }
    });
    handle(import_button, [=] {
        const auto file = QFileDialog::getOpenFileName(dialog, ui("Import…"),
                                                       file_dialog_directory(), ui("Lua (*.lua)"));
        if (!file.isEmpty()) {
            (void)load_script_source(file);
            reload(import_resource_file(file, category));
        }
    });
    handle(folder, [] { open_resource_directory(category); });
    connect(run, &QToolButton::clicked, dialog, [=, this] {
        const auto path = selected();
        const auto copy = use_copy(run);
        dialog->accept();
        execute_script(path, {}, copy);
    });
    connect(qApp, &QApplication::focusWindowChanged, dialog, [=](QWindow* window) {
        if (window && window == dialog->windowHandle())
            reload(selected());
    });
    reload(last_script_.isEmpty() ? AppSettings().value(recent_key).toStringList().value(0)
                                  : last_script_);
    dialog->setMinimumWidth(std::max(dialog->minimumWidth(), outer->minimumSize().width()));
    dialog->show();
}
} // namespace emu98::desktop

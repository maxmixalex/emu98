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
#include "macro_script.hpp"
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
constexpr std::size_t max_events = macros::max_events;
macros::Context context(const RuntimeObservation& guest) {
    if (!guest.loaded)
        return {};
    const auto& p = guest.profile;
    const auto series = p.id == giii_sh4a_research.id                           ? "GIII"
                        : p.id == fx_sh3_boot.id || p.id == fx_sh3_slim_boot.id ? "G"
                                                                                : "GII";
    return {guest.lcd_enabled && !guest.deep_standby, QString::fromLatin1(series)};
}
const auto category = QStringLiteral("macro");
const auto recent_key = QStringLiteral("macro/recent");
QIcon macro_icon(const QPalette& palette, bool record = false) {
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
QString operation_label(const macros::Step& step) {
    using macros::Op;
    const auto keys =
        step.keys.join(step.op == Op::tap ? QStringLiteral(" → ") : QStringLiteral(" + "));
    switch (step.op) {
    case Op::test:
        return step.keys.join(QLatin1Char(' '));
    case Op::wait:
        return ui("Wait %1 ms").arg(step.milliseconds);
    case Op::tap:
        return ui("Tap %1").arg(keys);
    case Op::hold:
        return ui("Hold %1 for %2 ms").arg(keys).arg(step.milliseconds);
    }
    return {};
}
// Boot preparation belongs to the host. These two distributed recipes use
// different physical keys and require a confirmed cold restart. An imported
// or user copy has no special privileges, regardless of its filename.
const auto os_error = QStringLiteral("data:built-in/macro/02-os-error.e98bas");
const auto os_error_sh3 = QStringLiteral("data:built-in/macro/02-os-error-sh3.e98bas");
QStringList builtins(CpuArchitecture architecture) {
    auto files = resource_files(category, true);
    files.removeAll(architecture == CpuArchitecture::sh3 ? os_error : os_error_sh3);
    return files;
}
QString macro_title(const QString& path) {
    if (path == os_error || path == os_error_sh3)
        return ui("OS ERROR mode");
    if (path == QStringLiteral("data:built-in/macro/01-examination.e98bas"))
        return ui("Examination mode");
    if (path == QStringLiteral("data:built-in/macro/03-diagnostic.e98bas"))
        return ui("Diagnostic mode");
    if (path == QStringLiteral("data:built-in/macro/04-self-test.e98bas"))
        return ui("Self-test mode");
    if (path == QStringLiteral("data:built-in/macro/05-reset.e98bas"))
        return ui("RESET ALL");
    return QFileInfo(path).completeBaseName();
}
} // namespace

CalculatorWindow::MacroRecipe CalculatorWindow::read_macro(const QString& path,
                                                           const QString& source) const {
    const auto info = context(observation());
    const auto script =
        source.isNull() ? macros::source(read_resource(path, macros::max_bytes)) : source;
    macros::check(!macros::is_test(script), 0, ui("Open tests in the program editor."));
    auto program = macros::compile(script, info, nullptr, false);
    const auto bindings = key_bindings(
        rom_identity_.board == BoardVariant::fd10_pro ? "fx-fd10-pro" : observation().profile.id);
    MacroRecipe result;
    result.title = path.isEmpty() ? QStringLiteral("e98 BASIC") : macro_title(path);
    for (const auto& stmt : program.code)
        result.operations << (stmt.action ? operation_label(*stmt.action) : QString{});
    result.advance = [this, program = std::move(program), cursor = macros::Cursor{},
                      bindings]() mutable {
        MacroBatch batch;
        // Fetch only to the next delay, or at most one short run of taps.
        // Stop before any control transfer after a tap. A later Calc.IsOn
        // must observe the actual resulting power state.
        const auto device = context(observation());
        for (int n = 0; n < 64 && batch.events.size() < 64; ++n) {
            if (!batch.events.empty() && !cursor.can_queue_tap_or_wait(program))
                break;
            const auto step = cursor.next(program, device);
            if (!step)
                break;
            for (const auto& key : step->keys) {
                const auto name = key.toStdString();
                macros::check(std::ranges::find(bindings, name, &KeyBinding::name) !=
                                  bindings.end(),
                              step->line, ui("Unknown key %1").arg(key));
                batch.events.push_back({0, name, true, step->op == macros::Op::tap, step->line});
            }
            if (step->op == macros::Op::hold || step->op == macros::Op::wait) {
                batch.events.push_back({u64(step->milliseconds), {}, false, false, step->line});
                if (step->op == macros::Op::hold)
                    for (const auto& key : step->keys)
                        batch.events.push_back({0, key.toStdString(), false, false, step->line});
                if (step->milliseconds)
                    break;
            }
        }
        batch.factory = cursor.factory;
        return batch;
    };
    return result;
}

void CalculatorWindow::update_activity() {
    const bool recording_gif = gif_.has_value();
    if (macro_indicator_) {
        macro_indicator_->setVisible(recording_keys_);
        gif_indicator_->setVisible(recording_gif);
        recording_space_->setVisible((recording_keys_ || recording_gif) && !playback_);
    }
    set_taskbar_busy(*this, recording_keys_ || recording_gif || playback_);
    QStringList parts;
    if (recording_keys_)
        parts << QStringLiteral("● ") + ui("Recording macro");
    if (recording_gif)
        parts << QStringLiteral("● ") + ui("Recording GIF");
    if (playback_)
        parts << QStringLiteral("▶ ") + ui("Macro playback");
    if (observation().loaded)
        parts << (source_.isEmpty() ? ui("Virtual calculator") : QFileInfo(source_).fileName());
    parts << QStringLiteral("Emu98");
    const auto title = parts.join(QStringLiteral(" - "));
    if (windowTitle() != title)
        setWindowTitle(title);
}

void CalculatorWindow::build_keyboard_menu(QMenu* menu) {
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
        button->setIcon(macro_icon(palette(), true));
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
    macro_indicator_ = indicator(QStringLiteral("macro-record-stop"), ui("Recording macro"),
                                 ui("Stop and save macro…"), [this] {
                                     if (recording_keys_)
                                         toggle_record_keys();
                                 });
    gif_indicator_ = indicator(QStringLiteral("gif-record-stop"), ui("Recording GIF"),
                               ui("Stop GIF recording"), [this] {
                                   if (gif_)
                                       stop_gif();
                               });
    menu->setObjectName(QStringLiteral("keyboard-menu"));
    menu->setIcon(macro_icon(palette()));
    auto* divider = menu->addSeparator();
    record_keys_ =
        menu->addAction(ui("Record keyboard macro"), this, [this] { toggle_record_keys(); });
    record_keys_->setObjectName(QStringLiteral("record-macro"));
    play_keys_ = menu->addAction(ui("Play keyboard macro…"), this, [this] {
        if (playing_.empty())
            manage_macros(true);
        else
            release_inputs();
    });
    play_keys_->setObjectName(QStringLiteral("play-macro"));
    auto* manage =
        menu->addAction(ui("Manage keyboard macros…"), this, [this] { manage_macros(false); });
    manage->setObjectName(QStringLiteral("manage-macros"));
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
                    icon, macro_title(path).replace(QLatin1Char('&'), QStringLiteral("&&")), menu);
                recent->setEnabled(available && !recording_keys_ && playing_.empty());
                connect(recent, &QAction::triggered, this, [this, path] { start_macro(path); });
                menu->insertAction(divider, recent);
            } catch (const std::exception&) {
                continue;
            }
        }
        if (valid != recent_paths)
            QSettings().setValue(recent_key, valid);
        divider->setVisible(menu->actions().front() != divider);
        record_keys_->setIcon(recording_keys_ ? style()->standardIcon(QStyle::SP_DialogSaveButton)
                                              : macro_icon(palette(), true));
        play_keys_->setIcon(playing_.empty() ? icon : style()->standardIcon(QStyle::SP_MediaStop));
        record_keys_->setEnabled(recording_keys_ || (available && playing_.empty()));
        record_keys_->setText(recording_keys_ ? ui("Stop and save macro…")
                                              : ui("Record keyboard macro"));
        play_keys_->setEnabled(available && !recording_keys_);
        play_keys_->setText(playing_.empty() ? ui("Play keyboard macro…") : ui("Stop playback"));
        manage->setText(ui("Manage keyboard macros…"));
    });
}

void CalculatorWindow::record_key(const std::string& key, bool down) {
    // An AC/ON startup chord leaves a native confirmation on the screen.
    // Resume automatic media reads after the user answers the calculator.
    if (!down && held_.empty() && playing_.empty())
        storage_panel_->setProperty("macro-active", false);
    if (!recording_keys_ || recording_full_)
        return;
    // Reserve a release for each recorded contact. Never save half a chord.
    if (down && recording_.size() + held_.size() >= max_events) {
        for (const auto& contact : held_)
            if (contact.first != key)
                recording_.push_back({0, contact.first, false});
        recording_full_ = true;
        note(ui("Macro recording limit reached. Use Stop and save macro to keep the recording."));
        return;
    }
    const auto state = observation();
    const auto now = state.cpu.cycles;
    const auto delay = recording_.empty() || now < last_event_cycle_
                           ? 0
                           : (now - last_event_cycle_) / (state.profile.model_ips / 1000);
    recording_.push_back({delay, key, down});
    if (auto* button = findChild<QToolButton*>("macro-record-stop")) {
        const auto key_text = QString::fromStdString(key);
        button->setText(QStringLiteral("%1  %2 %3")
                            .arg(recording_.size())
                            .arg(down ? QStringLiteral("↓") : QStringLiteral("↑"), key_text));
        button->setToolTip(ui("Stop and save macro…") + QStringLiteral("  ") + button->text());
    }
    last_event_cycle_ = now;
    if (recording_.size() == max_events - 128)
        note(ui("%1 macro events remaining.").arg(128));
    if (recording_.size() == max_events) {
        recording_full_ = true;
        note(ui("Macro recording limit reached. Use Stop and save macro to keep the recording."));
    }
}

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
        if (auto* button = findChild<QToolButton*>("macro-record-stop")) {
            button->setText(ui("Recording macro"));
            button->setToolTip(ui("Stop and save macro…"));
        }
        update_activity();
        note(ui("Recording keyboard macro…"));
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
    const auto bytes = macros::recorded(recording_).toUtf8();
    if (bytes.isEmpty()) {
        if (!leaving)
            note(ui("No keys recorded."));
        return finish();
    }
    if (leaving) {
        const auto choice = QMessageBox::question(
            this, ui("Keyboard macros"), ui("Save the recorded macro?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel)
            return false;
        if (choice == QMessageBox::Discard)
            return finish();
    }
    for (;;) {
        const auto name = input_name(this, ui("Stop and save macro…"), ui("Name")).trimmed();
        if (name.isEmpty()) {
            if (!leaving &&
                QMessageBox::question(this, ui("Keyboard macros"), ui("Discard the recording?"),
                                      QMessageBox::Discard | QMessageBox::Cancel,
                                      QMessageBox::Cancel) == QMessageBox::Discard)
                return finish();
            return false;
        }
        try {
            const auto path = new_resource_path(category, name);
            (void)macros::compile(macros::source(bytes), context(observation()), nullptr, false);
            write_resource(path, bytes);
            last_macro_ = path;
            note(ui("Macro saved."));
            return finish();
        } catch (const std::exception& e) {
            QMessageBox::warning(this, ui("Keyboard macros"), localized_error(e.what()));
        }
    }
}

namespace {
class KeypadShade final : public QWidget {
  public:
    explicit KeypadShade(QWidget* body) : QWidget(body) {
        setObjectName(QStringLiteral("macro-keypad-shade"));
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
        const auto message = ui("Check progress or stop keyboard macro playback at the top right.");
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
// Retain the complete label for accessibility and the tooltip. In a narrow
// calculator layout give the stop button priority over the source line.
class PlaybackLabel final : public QLabel {
  public:
    using QLabel::QLabel;
    QString compact;
    QSize minimumSizeHint() const override {
        return {0, QLabel::minimumSizeHint().height()};
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setPen(palette().color(QPalette::WindowText));
        const int width = contentsRect().width();
        const auto label = fontMetrics().horizontalAdvance(text()) > width && !compact.isEmpty()
                               ? compact
                               : text();
        p.drawText(contentsRect(), Qt::AlignRight | Qt::AlignVCenter | Qt::TextSingleLine,
                   fontMetrics().elidedText(label, Qt::ElideRight, width));
    }
};
} // namespace
void CalculatorWindow::show_playback(const QString& title) {
    if (playback_locked())
        if (auto* body = calculator_->findChild<QWidget*>(QStringLiteral("calculator-body")))
            keypad_shade_ = new KeypadShade(body);
    auto* toolbar = findChild<QToolBar*>(QStringLiteral("emulation-toolbar"));
    playback_ = new QWidget(toolbar);
    playback_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    playback_->setObjectName(QStringLiteral("macro-playback"));
    playback_->setToolTip(title);
    auto* row = new QHBoxLayout(playback_);
    row->setContentsMargins(4, 0, 0, 0);
    playback_label_ = new PlaybackLabel(playback_);
    playback_label_->setObjectName(QStringLiteral("macro-step"));
    playback_label_->setTextFormat(Qt::PlainText);
    auto font = playback_label_->font();
    font.setStyleStrategy(QFont::PreferNoShaping); // Keep C/O in AC/ON distinct.
    playback_label_->setFont(font);
    row->addWidget(playback_label_, 1);
    auto* stop = new QToolButton(playback_);
    stop->setObjectName(QStringLiteral("macro-stop"));
    stop->setToolTip(ui("Stop playback"));
    stop->setAccessibleName(ui("Stop playback"));
    stop->setFocusPolicy(Qt::NoFocus);
    stop->setAutoRaise(true);
    stop->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    connect(stop, &QToolButton::clicked, this, [this] { release_inputs(); });
    row->addWidget(stop);
    update_playback(playing_.front().step);
    playback_action_ = toolbar->insertWidget(recording_space_, playback_);
    update_activity();
    playback_->show();
}
void CalculatorWindow::update_playback(int line) {
    if (playback_label_) {
        const auto text = playback_recipe_.operations.value(line - 1) + QStringLiteral("    ") +
                          ui("Line %1").arg(line);
        if (playback_label_->text() != text) {
            // A chord plus its duration and line can exceed the available
            // width. Shorten just that case, keeping the complete tooltip.
            QStringList chord;
            for (const auto& event : playing_)
                if (event.step == line && event.down && !event.tap)
                    chord << QString::fromStdString(event.key);
            auto& compact = static_cast<PlaybackLabel*>(playback_label_)->compact;
            compact = chord.isEmpty() ? QString{}
                                      : ui("Press %1").arg(chord.join('+')) +
                                            QStringLiteral("    ") + ui("Line %1").arg(line);
            playback_label_->setText(text);
            playback_label_->setToolTip(text);
        }
    }
}
void CalculatorWindow::close_playback() {
    playing_.clear();
    playback_recipe_ = {};
    tap_steps_.clear();
    playback_label_ = nullptr;
    if (playback_action_) {
        playback_->hide();
        playback_action_->setVisible(false);
        playback_action_->deleteLater();
    }
    playback_action_ = nullptr;
    if (playback_) {
        playback_ = nullptr;
        update_activity();
    }
    if (keypad_shade_) {
        if (auto* face = dynamic_cast<Faceplate*>(keypad_shade_->parentWidget()))
            face->shade_legends(false);
        keypad_shade_->hide();
        keypad_shade_->deleteLater();
    }
    keypad_shade_ = nullptr;
}

void CalculatorWindow::run_script(const QString& text, bool test) {
    if (test || macros::is_test(text)) {
        debug_workspace_->run_test(text);
        return;
    }
    if (!text.trimmed().isEmpty())
        start_macro({}, text);
}
void CalculatorWindow::start_macro(const QString& path, const QString& source) {
    if (!playing_.empty() || !observation().loaded || import_future_ || storage_dialog_active_ ||
        serial_connected() || recording_keys_)
        return;
    try {
        auto recipe = read_macro(path, source);
        auto first = recipe.advance();
        if (first.events.empty()) {
            note(ui("Skipped"));
            return;
        }
        if (first.factory) {
            if (QMessageBox::warning(
                    this, recipe.title, ui("Factory self-test erases calculator data. Continue?"),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return;
            recipe.confirmed = true;
        }
        if (path == os_error || path == os_error_sh3) {
            if (QMessageBox::question(this, recipe.title,
                                      ui("Keep virtual flash, discard volatile RAM, and restart?"),
                                      QMessageBox::Yes | QMessageBox::No,
                                      QMessageBox::No) != QMessageBox::Yes)
                return;
            set_running(false);
            runtime_.call([](Session& session) {
                session.restart();
                session.machine().enable_gpio_keys();
            });
            storage_panel_->invalidate();
        }
        release_inputs();
        if (!path.isEmpty()) {
            last_macro_ = path;
            QSettings settings;
            auto recent = settings.value(recent_key).toStringList();
            recent.removeAll(path);
            recent.prepend(path);
            settings.setValue(recent_key, recent.mid(0, 32));
        }
        storage_panel_->setProperty("macro-active", true);
        playing_ = std::move(first.events);
        play_index_ = 0;
        playback_recipe_ = std::move(recipe);
        show_playback(playback_recipe_.title);
        const auto state = observation();
        next_event_cycle_ =
            state.cpu.cycles + playing_.front().delay_ms * (state.profile.model_ips / 1000);
        play_next();
        if (!state.running) {
            set_running(true);
            if (!observation().running)
                release_inputs();
        }
    } catch (const std::exception& e) {
        if (!playing_.empty())
            release_inputs();
        report_error(localized_error(e.what()));
    }
}

void CalculatorWindow::play_next() {
    if (playing_.empty() || handling_macro_)
        return;
    QScopedValueRollback guard(handling_macro_, true);
    try {
        int active_tap = -1;
        if (!tap_steps_.empty()) {
            const auto pending =
                runtime_.call([](Session& s) { return s.machine().keypad_taps_pending(); });
            if (pending)
                active_tap = tap_steps_[tap_steps_.size() - std::min(pending, tap_steps_.size())];
            else
                tap_steps_.clear();
        }
        const bool startup_chord = held_.size() > 1 && held_.contains("AC/ON");
        // At a delay boundary advance immediately, but yield to Qt after
        // dispatching one batch. A long sequence of taps stays cancellable.
        for (int pass = 0; pass < 2; ++pass) {
            if (play_index_ == playing_.size()) {
                if (active_tap >= 0) {
                    update_playback(active_tap);
                    return;
                }
                auto next = playback_recipe_.advance();
                if (next.events.empty()) {
                    close_playback();
                    storage_panel_->setProperty("macro-active", startup_chord && held_.empty());
                    return;
                }
                if (next.factory && !playback_recipe_.confirmed) {
                    const auto answer = QMessageBox::warning(
                        this, playback_recipe_.title,
                        ui("Factory self-test erases calculator data. Continue?"),
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
                    if (answer != QMessageBox::Yes || playing_.empty()) {
                        release_inputs();
                        return;
                    }
                    playback_recipe_.confirmed = true;
                }
                playing_ = std::move(next.events);
                play_index_ = 0;
                const auto state = observation();
                next_event_cycle_ =
                    state.cpu.cycles + playing_.front().delay_ms * (state.profile.model_ips / 1000);
            }
            update_playback(active_tap >= 0 ? active_tap : playing_[play_index_].step);
            if (observation().cpu.cycles < next_event_cycle_)
                return;
            Macro batch;
            do {
                const auto& event = playing_[play_index_++];
                if (event.key.empty())
                    continue;
                if (event.tap) {
                    tap_steps_.push_back(event.step);
                    if (active_tap < 0)
                        active_tap = event.step;
                } else {
                    if (event.down) {
                        if (++held_[event.key] != 1)
                            continue;
                        if (event.key == "SHIFT")
                            shift_pending_ = !shift_pending_;
                        else {
                            const auto light =
                                rom_identity_.board == BoardVariant::fd10_pro ? "ALPHA" : "OPTN";
                            if (observation().profile.id != fx_sh3_slim_boot.id &&
                                event.key == light && (shift_pending_ || held_.contains("SHIFT")))
                                toggle_backlight();
                            shift_pending_ = false;
                        }
                    } else {
                        auto it = held_.find(event.key);
                        if (it == held_.end() || --it->second)
                            continue;
                        held_.erase(it);
                    }
                }
                batch.push_back(event);
            } while (play_index_ < playing_.size() && !playing_[play_index_].delay_ms);
            if (!batch.empty())
                runtime_.call([batch = std::move(batch)](Session& session) {
                    for (const auto& event : batch)
                        session.machine().key(event.key, event.tap    ? "tap"
                                                         : event.down ? "down"
                                                                      : "up");
                });
            if (play_index_ < playing_.size()) {
                update_playback(active_tap >= 0 ? active_tap : playing_[play_index_].step);
                const auto state = observation();
                next_event_cycle_ = state.cpu.cycles + playing_[play_index_].delay_ms *
                                                           (state.profile.model_ips / 1000);
                return;
            }
            if (active_tap >= 0) {
                update_playback(active_tap);
                return;
            }
        }
    } catch (const std::exception& e) {
        release_inputs();
        report_error(localized_error(e.what()));
    }
}

namespace {
// Windows draws a themed border on each highlighted cell. Draw one
// selection panel for the row and leave the indentation entirely unpainted.
constexpr int key_list_role = Qt::UserRole + 18;
constexpr int key_start_role = key_list_role + 1;
constexpr int branch_width = 18;
int branch_offset(QModelIndex index) {
    int x = 0;
    while (index.parent().isValid()) {
        x += branch_width;
        index = index.parent();
    }
    return x;
}
class MacroPreview final : public QTreeWidget {
  public:
    explicit MacroPreview(QWidget* parent) : QTreeWidget(parent) {
        setIndentation(0);
        setRootIsDecorated(false);
        setMouseTracking(true);
        connect(verticalScrollBar(), &QScrollBar::valueChanged, this,
                [this] { hover_ = QModelIndex(); });
    }
    bool sync_keys(const QString& skin) {
        const auto path = QSettings().value("macro/skin-keys", false).toBool() ? skin : QString{};
        if (path == key_skin_)
            return false;
        key_skin_ = path;
        caps_.clear();
        if (!path.isEmpty())
            caps_ = skin_key_images(this);
        if (!caps_.isEmpty()) {
            const auto height = std::max(22, fontMetrics().height() + 5);
            for (auto it = caps_.begin(); it != caps_.end(); ++it) {
                it.value() = it.value().scaledToHeight(qRound(height * devicePixelRatioF()),
                                                       Qt::SmoothTransformation);
                it.value().setDevicePixelRatio(devicePixelRatioF());
            }
        }
        return true;
    }
    int row_height() const {
        return caps_.isEmpty() ? 0 : std::max(22, fontMetrics().height() + 5) + 4;
    }

  protected:
    void mouseMoveEvent(QMouseEvent* event) override {
        const auto index = indexAt(event->position().toPoint()).siblingAtColumn(0);
        if (index != hover_) {
            hover_ = index;
            viewport()->update();
        }
        QTreeWidget::mouseMoveEvent(event);
    }
    bool viewportEvent(QEvent* event) override {
        if (event->type() == QEvent::Leave && hover_.isValid()) {
            hover_ = QModelIndex();
            viewport()->update();
        }
        return QTreeWidget::viewportEvent(event);
    }
    void drawRow(QPainter* painter, const QStyleOptionViewItem& option,
                 const QModelIndex& index) const override {
        auto row = option;
        const bool selected = selectionModel()->isSelected(index);
        const bool hovered = index == hover_;
        row.rect.setLeft(0);
        row.rect.setWidth(viewport()->width());
        painter->save();
        painter->setClipRect(row.rect, Qt::IntersectClip);
        // The operation colours carry meaning. Tint the base instead of changing
        // the ink, including on styles that normally use an opaque selection.
        const bool heading = model()->hasChildren(index);
        const auto& pal = row.palette;
        painter->fillRect(row.rect, heading ? pal.alternateBase() : pal.base());
        if (heading && pal.alternateBase() == pal.base()) {
            auto shade = pal.text().color();
            shade.setAlpha(16);
            painter->fillRect(row.rect, shade);
        }
        if (selected || hovered) {
            auto tint = pal.highlight().color();
            tint.setAlpha(selected ? 57 : 24);
            painter->fillRect(row.rect, tint);
            if (selected) {
                tint.setAlpha(101);
                painter->setPen(tint);
                painter->drawRect(row.rect.adjusted(0, 0, -1, -1));
            }
        }
        const auto normal = pal.text().color();
        for (int col = 1; col < 3; ++col) {
            const auto cell = index.siblingAtColumn(col);
            QRect rect(header()->sectionViewportPosition(col), row.rect.top(), columnWidth(col),
                       row.rect.height());
            painter->save();
            painter->setClipRect(rect, Qt::IntersectClip);
            const auto foreground = cell.data(Qt::ForegroundRole);
            painter->setPen(foreground.isValid() ? foreground.value<QBrush>().color() : normal);
            const auto font_data = cell.data(Qt::FontRole);
            painter->setFont(font_data.isValid() ? font_data.value<QFont>() : font());
            if (col != 2)
                painter->drawText(rect, Qt::AlignCenter, cell.data().toString());
            else
                draw_operation(painter, rect, cell);
            painter->restore();
        }
        painter->restore();
    }
    void draw_operation(QPainter* p, QRect r, const QModelIndex& cell) const {
        const auto node = cell.siblingAtColumn(0);
        int x = r.x() + branch_offset(cell) + 2;
        if (model()->hasChildren(node)) {
            QStyleOption opt;
            opt.initFrom(this);
            opt.state = QStyle::State_Children | QStyle::State_Enabled | QStyle::State_Item;
            opt.state.setFlag(QStyle::State_Open, isExpanded(node));
            opt.rect = QRect(x, r.center().y() - branch_width / 2, branch_width, branch_width);
            style()->drawPrimitive(QStyle::PE_IndicatorBranch, &opt, p, this);
        }
        x += branch_width;
        const auto icon = cell.data(Qt::DecorationRole).value<QIcon>();
        if (!icon.isNull()) {
            const int extent = style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, this);
            icon.paint(p, QRect(x, r.y(), extent, r.height()));
            x += extent + 4;
        }
        const auto text = cell.data().toString();
        const auto names = cell.data(key_list_role).toStringList();
        const auto draw_text = [&](const QString& part) {
            if (part.isEmpty())
                return;
            const int width = p->fontMetrics().horizontalAdvance(part);
            p->drawText(QRect(x, r.y(), width + 3, r.height()),
                        Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, part);
            x += width;
        };
        qsizetype from = 0;
        if (!caps_.isEmpty()) {
            qsizetype start = cell.data(key_start_role).toInt();
            for (const auto& name : names) {
                const auto pos = text.indexOf(name, start);
                if (pos < 0)
                    break;
                start = pos + name.size();
                auto it = caps_.constFind(name);
                if (it == caps_.cend())
                    continue;
                draw_text(text.mid(from, pos - from));
                const auto size = it->deviceIndependentSize();
                p->drawImage(QPointF(x, r.top() + (r.height() - size.height()) / 2), *it);
                x += qRound(size.width());
                from = start;
            }
        }
        draw_text(text.mid(from));
    }
    void mousePressEvent(QMouseEvent* event) override {
        const auto pos = event->position().toPoint();
        const auto index = indexAt(pos);
        if (event->button() == Qt::LeftButton && index.column() == 2) {
            const auto node = index.siblingAtColumn(0);
            const int x = pos.x() - visualRect(index).left() - branch_offset(index);
            if (x >= 0 && x < branch_width + 4 && model()->hasChildren(node)) {
                setExpanded(node, !isExpanded(node));
                event->accept();
                return;
            }
        }
        QTreeWidget::mousePressEvent(event);
    }

  private:
    QPersistentModelIndex hover_;
    QString key_skin_;
    QHash<QString, QImage> caps_;
};
void preview_line(QTreeWidgetItem* row, int line, const QString& source,
                  const macros::PreviewLine& info) {
    auto* table = row->treeWidget();
    row->setData(0, Qt::UserRole, line);
    row->setTextAlignment(0, Qt::AlignCenter);
    row->setTextAlignment(1, Qt::AlignCenter);
    const auto comment = source.indexOf(QLatin1Char(39));
    const auto suffix = comment < 0 ? QString{} : source.mid(comment).trimmed();
    const auto annotate = [&](const QString& text) {
        row->setText(
            2, text + (text.isEmpty() || suffix.isEmpty() ? QString{} : QStringLiteral("    ")) +
                   suffix);
        row->setToolTip(2, row->text(2).toHtmlEscaped());
    };
    const auto muted = table->palette().color(QPalette::PlaceholderText);
    if (!info.active)
        row->setText(1, ui("Skipped"));
    if (info.executions > 0)
        row->setText(1, QString::number(qulonglong(info.first_ms)));
    const auto times =
        info.executions > 1 ? QStringLiteral("  × %1").arg(info.executions) : QString{};
    if (!info.step) {
        annotate(info.heading + times);
        if (info.heading.isEmpty() || !info.active)
            row->setForeground(2, muted);
        else {
            auto font = table->font();
            font.setBold(true);
            row->setFont(2, font);
        }
        return;
    }
    const auto& step = *info.step;
    using macros::Op;
    auto description = operation_label(step);
    auto symbol = QStyle::SP_MessageBoxWarning;
    const bool dark = table->palette().color(QPalette::Base).lightness() < 128;
    QColor color = dark ? QColor(0xffc287) : QColor(0x994412);
    switch (step.op) {
    case Op::test:
        symbol = QStyle::SP_DialogApplyButton;
        break;
    case Op::wait:
        if (!info.heading.isEmpty())
            description = info.heading;
        symbol = QStyle::SP_MediaPause;
        break;
    case Op::tap:
        symbol = QStyle::SP_MediaPlay;
        color = dark ? QColor(0x63dcb3) : QColor(0x136948);
        break;
    case Op::hold:
        if (!info.heading.isEmpty())
            description = info.heading;
        symbol = QStyle::SP_MediaPause;
        color = dark ? QColor(0x88c5ff) : QColor(0x19599c);
        break;
    }
    annotate(description + times);
    if (!step.keys.isEmpty()) {
        const auto sequence =
            step.keys.join(step.op == Op::tap ? QStringLiteral(" → ") : QStringLiteral(" + "));
        const auto start = description.indexOf(sequence);
        if (start >= 0) {
            row->setData(2, key_list_role, step.keys);
            row->setData(2, key_start_role, int(start));
        }
    }
    row->setIcon(2, table->style()->standardIcon(symbol));
    row->setForeground(2, info.active ? color : muted);
}
} // namespace

void CalculatorWindow::manage_macros(bool play) {
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("macro-manager"));
    dialog.setWindowTitle(ui("Keyboard macros") + QStringLiteral(" - Emu98"));
    dialog.setWindowFlag(Qt::WindowMaximizeButtonHint);
    dialog.setSizeGripEnabled(true);
    size_desktop_window(dialog, {670, 420}, {940, 640});
    auto* outer = new QHBoxLayout(&dialog);
    auto* left = new QVBoxLayout;
    outer->addLayout(left);
    auto* list = new QListWidget(&dialog);
    list->setObjectName(QStringLiteral("macro-list"));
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
    auto* remove = button(actions, ui("Delete"));
    auto* import_button = button(transfer, ui("Import…"));
    auto* folder = button(transfer, ui("Open macro directory"));
    auto* right = new QVBoxLayout;
    outer->addLayout(right, 1);
    auto* preview = new MacroPreview(&dialog);
    right->addWidget(preview, 1);
    preview->setObjectName(QStringLiteral("macro-preview"));
    // Some typefaces substitute the C/O in AC/ON with a percent ligature.
    auto operation_font = preview->font();
    operation_font.setStyleStrategy(QFont::PreferNoShaping);
    preview->setFont(operation_font);
    preview->sync_keys(current_skin_path());
    preview->setHeaderLabels({ui("Line"), ui("Time (ms)"), ui("Operation")});
    preview->setColumnHidden(0, true);
    preview->setTreePosition(2);
    preview->setExpandsOnDoubleClick(false);
    preview->setUniformRowHeights(true);
    preview->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    preview->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    preview->setToolTip(ui("Double-click an operation to edit its source line."));
    auto* bottom = new QHBoxLayout;
    right->addLayout(bottom);
    auto* status = new QLabel(&dialog);
    status->setWordWrap(true);
    status->setTextFormat(Qt::PlainText);
    status->setObjectName(QStringLiteral("macro-status"));
    bottom->addWidget(status, 1);
    auto* edit = button(bottom, ui("Editor"));
    edit->setObjectName(QStringLiteral("macro-edit"));
    auto* copy = button(bottom, ui("Copy"));
    auto* run = button(bottom, ui("Play"));
    run->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    run->setDefault(play);
    QString path, chosen;
    QString source;
    int edit_line = 0;
    bool new_script = false;
    constexpr int fold_role = Qt::UserRole + 1;
    connect(preview, &QTreeWidget::itemCollapsed, &dialog, [&](QTreeWidgetItem* row) {
        if (row->childCount())
            folded_macro_rows_[path].insert(row->data(0, fold_role).toString());
    });
    connect(preview, &QTreeWidget::itemExpanded, &dialog, [&](QTreeWidgetItem* row) {
        auto it = folded_macro_rows_.find(path);
        if (it != folded_macro_rows_.end() && it->remove(row->data(0, fold_role).toString()) &&
            it->isEmpty())
            folded_macro_rows_.erase(it);
    });
    const auto load = [&] {
        const bool user = path.startsWith(QStringLiteral("data:user/"));
        rename->setEnabled(user);
        remove->setEnabled(user);
        const QSignalBlocker blockPreview(preview);
        preview->clear();
        run->setEnabled(false);
        copy->setEnabled(false);
        edit->setEnabled(false);
        source.clear();
        try {
            source = macros::source(read_resource(path, macros::max_bytes));
            edit->setEnabled(true);
            copy->setEnabled(true);
            const auto guest = observation();
            std::vector<macros::PreviewLine> lines;
            const auto program = macros::compile(source, context(guest), &lines);
            const auto parts = source.split('\n');
            std::vector<QTreeWidgetItem*> rows(lines.size());
            for (std::size_t i = 0; i < lines.size(); ++i) {
                if (parts.at(qsizetype(i)).trimmed().isEmpty())
                    continue;
                const int parent = program.code[i].parent;
                auto* row = parent < 0 ? new QTreeWidgetItem(preview)
                                       : new QTreeWidgetItem(rows.at(std::size_t(parent)));
                rows[i] = row;
                if (preview->row_height())
                    row->setSizeHint(2, QSize(0, preview->row_height()));
                preview_line(row, int(i) + 1, parts.at(qsizetype(i)), lines[i]);
            }
            // Keep folds across edits that move blocks to different source lines.
            const auto folded = folded_macro_rows_.value(path);
            QHash<QString, int> occurrences;
            for (auto* row : rows) {
                if (!row || !row->childCount())
                    continue;
                const int line = row->data(0, Qt::UserRole).toInt() - 1;
                const auto header = macros::code_part(parts.at(line)).toUpper();
                const auto id = header + QLatin1Char('\n') + QString::number(++occurrences[header]);
                row->setData(0, fold_role, id);
                row->setExpanded(!folded.contains(id));
            }
            u64 elapsed = 0;
            int taps = 0;
            const auto bindings = key_bindings(
                rom_identity_.board == BoardVariant::fd10_pro ? "fx-fd10-pro" : guest.profile.id);
            for (const auto& step : program.steps) {
                elapsed += u64(step.milliseconds);
                taps += int(step.op == macros::Op::tap);
                if (step.op == macros::Op::test)
                    continue;
                for (const auto& key : step.keys)
                    if (guest.loaded && std::ranges::find(bindings, key.toStdString(),
                                                          &KeyBinding::name) == bindings.end())
                        throw macros::Diagnostic(step.line, ui("Unknown key %1").arg(key));
            }
            const bool test = macros::is_test(source);
            run->setText(test ? ui("Run test") : ui("Play"));
            if (program.truncated)
                status->setText(
                    ui("Preview limited to the first %1 operations.").arg(program.steps.size()));
            else if (test)
                status->setText(QStringLiteral("e98 BASIC"));
            else if (taps)
                status->setText(
                    ui("%1 taps").arg(taps) +
                    (elapsed ? QStringLiteral("  +  ") + ui("%1 ms").arg(qulonglong(elapsed))
                             : QString{}));
            else
                status->setText(
                    ui("%1 operations, %2 ms").arg(program.steps.size()).arg(qulonglong(elapsed)));
            run->setEnabled(guest.loaded && !recording_keys_ && playing_.empty() &&
                            !serial_connected() && !storage_dialog_active_ && !import_future_);
        } catch (const std::exception& e) {
            status->setText(localized_error(e.what()));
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
                auto title = QFileInfo(file).completeBaseName();
                if (builtin) {
                    try {
                        title = macro_title(file);
                    } catch (const std::exception&) {
                        title = ui("Invalid keyboard macro");
                    }
                }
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
                QMessageBox::warning(&dialog, ui("Keyboard macros"), localized_error(e.what()));
            }
        });
    };
    const auto ask_name = [&](const QString& initial) {
        return input_name(&dialog, ui("Keyboard macros"), ui("Name"), initial, nullptr,
                          [&](const QString& name) {
                              return !resource_filename_allowed(category, name.trimmed())
                                         ? ui("Invalid name")
                                         : QString{};
                          })
            .trimmed();
    };
    handle(create, [&] {
        new_script = true;
        edit_line = 1;
        dialog.accept();
    });
    handle(edit, [&] {
        edit_line = 1;
        dialog.accept();
    });
    connect(preview, &QTreeWidget::itemDoubleClicked, &dialog, [&](QTreeWidgetItem* item) {
        edit_line = item->data(0, Qt::UserRole).toInt();
        dialog.accept();
    });
    handle(copy, [&] {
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
        auto folded = folded_macro_rows_.take(path);
        if (!target.isEmpty() && !folded.isEmpty())
            folded_macro_rows_.insert(target, std::move(folded));
        if (last_macro_ == path)
            last_macro_ = target;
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
        const auto file = QFileDialog::getOpenFileName(
            &dialog, ui("Import…"), file_dialog_directory(), ui("Keyboard macro (*.e98bas)"));
        if (!file.isEmpty()) {
            (void)macros::compile(macros::source(read_resource(file, macros::max_bytes)),
                                  context(observation()));
            reload(import_resource_file(file, category));
        }
    });
    handle(folder, [] { open_resource_directory(category); });
    handle(run, [&] {
        chosen = path;
        dialog.accept();
    });
    reload(last_macro_.isEmpty() ? QSettings().value(recent_key).toStringList().value(0)
                                 : last_macro_);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (edit_line) {
        if (!new_script)
            last_macro_ = path;
        edit_script(new_script ? QString{} : path, {}, edit_line,
                    !new_script && macros::is_test(source));
    } else if (macros::is_test(source))
        run_script(source, true);
    else
        start_macro(chosen);
}
} // namespace emu98::desktop

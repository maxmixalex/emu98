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
#include "macro_editor.hpp"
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
constexpr u64 max_delay = macros::max_delay;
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
const auto os_error = QStringLiteral("data:built-in/macro/02-os-error.e98macro");
const auto os_error_sh3 = QStringLiteral("data:built-in/macro/02-os-error-sh3.e98macro");
QStringList builtins(CpuArchitecture architecture) {
    auto files = resource_files(category, true);
    files.removeAll(architecture == CpuArchitecture::sh3 ? os_error : os_error_sh3);
    return files;
}
QString macro_title(const QString& path) {
    if (path == os_error || path == os_error_sh3)
        return ui("OS ERROR mode");
    if (path == QStringLiteral("data:built-in/macro/01-examination.e98macro"))
        return ui("Examination mode");
    if (path == QStringLiteral("data:built-in/macro/03-diagnostic.e98macro"))
        return ui("Diagnostic mode");
    if (path == QStringLiteral("data:built-in/macro/04-self-test.e98macro"))
        return ui("Self-test mode");
    if (path == QStringLiteral("data:built-in/macro/05-reset.e98macro"))
        return ui("RESET ALL");
    return QFileInfo(path).completeBaseName();
}
} // namespace

CalculatorWindow::MacroRecipe CalculatorWindow::read_macro(const QString& path) const {
    const auto info = context(observation());
    auto program = macros::compile(macros::source(read_resource(path, macros::max_bytes)), info,
                                   nullptr, false);
    const auto bindings = key_bindings(
        rom_identity_.board == BoardVariant::fd10_pro ? "fx-fd10-pro" : observation().profile.id);
    MacroRecipe result;
    result.title = macro_title(path);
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
        for (const auto& path : QSettings().value(recent_key).toStringList().mid(0, 5)) {
            if (!files.contains(path))
                continue;
            try {
                auto* recent = new QAction(
                    icon, macro_title(path).replace(QLatin1Char('&'), QStringLiteral("&&")), menu);
                recent->setEnabled(available && !recording_keys_ && playing_.empty());
                connect(recent, &QAction::triggered, this, [this, path] { start_macro(path); });
                menu->insertAction(divider, recent);
            } catch (const std::exception&) {
                continue;
            }
        }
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
    recording_.push_back({std::min(delay, max_delay), key, down});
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

void CalculatorWindow::start_macro(const QString& path) {
    if (!playing_.empty() || !observation().loaded || import_future_ || storage_dialog_active_ ||
        serial_connected() || recording_keys_)
        return;
    try {
        auto recipe = read_macro(path);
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
        last_macro_ = path;
        QSettings settings;
        auto recent = settings.value(recent_key).toStringList();
        recent.removeAll(path);
        recent.prepend(path);
        settings.setValue(recent_key, recent.mid(0, 5));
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
class MacroDialog final : public QDialog {
  public:
    using QDialog::QDialog;
    std::function<bool()> may_leave;
    void reject() override {
        if (!may_leave || may_leave())
            QDialog::reject();
    }
};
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
        for (int col = 0; col < 3; ++col) {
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
    row->setText(0, QString::number(line));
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
    MacroDialog dialog(this);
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
    auto* tabs = new QTabWidget(&dialog);
    right->addWidget(tabs, 1);
    auto* preview = new MacroPreview(tabs);
    preview->setObjectName(QStringLiteral("macro-preview"));
    // Some typefaces substitute the C/O in AC/ON with a percent ligature.
    auto operation_font = preview->font();
    operation_font.setStyleStrategy(QFont::PreferNoShaping);
    preview->setFont(operation_font);
    preview->sync_keys(current_skin_path());
    preview->setHeaderLabels({ui("Line"), ui("Time (ms)"), ui("Operation")});
    preview->setTreePosition(2);
    preview->setExpandsOnDoubleClick(false);
    preview->setUniformRowHeights(true);
    preview->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    preview->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    preview->setToolTip(ui("Double-click an operation to edit its source line."));
    tabs->addTab(preview, ui("Preview"));
    auto* page = new QWidget(tabs);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* tools = new QToolBar(page);
    tools->setObjectName(QStringLiteral("macro-toolbar"));
    tools->setToolButtonStyle(Qt::ToolButtonIconOnly);
    tools->setIconSize(QSize(20, 20));
    layout->addWidget(tools);
    const auto action = [&](const QString& name, ToolIcon icon, const QString& label,
                            const QKeySequence& shortcut) {
        auto* item = tools->addAction(editor_icon(tools->palette(), icon), label);
        item->setObjectName(name);
        item->setShortcut(shortcut);
        item->setToolTip(label + QStringLiteral("  ") +
                         shortcut.toString(QKeySequence::NativeText));
        return item;
    };
    auto* save =
        action(QStringLiteral("macro-save"), ToolIcon::save, ui("Save"), QKeySequence::Save);
    auto* copy = action(QStringLiteral("macro-save-as"), ToolIcon::save_as, ui("Save as…"),
                        QKeySequence(QStringLiteral("Ctrl+Shift+S")));
    tools->addSeparator();
    auto* undo =
        action(QStringLiteral("macro-undo"), ToolIcon::undo, ui("Undo"), QKeySequence::Undo);
    auto* redo =
        action(QStringLiteral("macro-redo"), ToolIcon::redo, ui("Redo"), QKeySequence::Redo);
    tools->addSeparator();
    auto* jump = action(QStringLiteral("macro-go-to"), ToolIcon::go_to, ui("Go to line…"),
                        QKeySequence(QStringLiteral("Ctrl+G")));
    const auto bindings = key_bindings(
        rom_identity_.board == BoardVariant::fd10_pro ? "fx-fd10-pro" : observation().profile.id);
    auto* editor = new macros::Editor(page, bindings);
    tools->addSeparator();
    auto* external = tools->addAction(editor_icon(tools->palette(), ToolIcon::external),
                                      ui("Open in external editor"));
    external->setObjectName(QStringLiteral("macro-external"));
    auto* preferencesAction =
        action(QStringLiteral("macro-preferences"), ToolIcon::settings, ui("Editor"), {});
    connect(preferencesAction, &QAction::triggered, &dialog,
            [this] { preferences(QStringLiteral("e98macro")); });
    auto* help_action = action(QStringLiteral("macro-help"), ToolIcon::help,
                               ui("Language reference"), QKeySequence(Qt::Key_F1));
    connect(help_action, &QAction::triggered, &dialog,
            [&dialog] { desktop::show_manual(&dialog, QStringLiteral("e98macro")); });
    connect(external, &QAction::triggered, &dialog, [=] {
        if (editor->isReadOnly())
            copy->trigger();
        if (!editor->isReadOnly())
            editor->open_external(QStringLiteral(".e98macro"));
    });
    editor->setObjectName(QStringLiteral("macro-editor"));
    layout->addWidget(editor, 1);
    auto* footer = new QHBoxLayout;
    footer->setContentsMargins(6, 2, 8, 2);
    auto* signature = new QLabel(page);
    signature->setTextFormat(Qt::PlainText);
    signature->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    footer->addWidget(signature, 1);
    auto* position = new QLabel(page);
    position->setObjectName(QStringLiteral("macro-position"));
    footer->addWidget(position);
    layout->addLayout(footer);
    connect(undo, &QAction::triggered, editor, &QPlainTextEdit::undo);
    connect(redo, &QAction::triggered, editor, &QPlainTextEdit::redo);
    connect(editor, &QPlainTextEdit::undoAvailable, undo, &QAction::setEnabled);
    connect(editor, &QPlainTextEdit::redoAvailable, redo, &QAction::setEnabled);
    tabs->addTab(page, ui("Editor"));
    auto* bottom = new QHBoxLayout;
    right->addLayout(bottom);
    auto* status = new QLabel(&dialog);
    status->setWordWrap(true);
    status->setTextFormat(Qt::PlainText);
    status->setObjectName(QStringLiteral("macro-status"));
    bottom->addWidget(status, 1);
    auto* run = button(bottom, ui("Play"));
    run->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    run->setDefault(play);
    QString path, chosen;
    QTimer timer(&dialog);
    timer.setSingleShot(true);
    std::vector<QTreeWidgetItem*> rows;
    // QTextBlock follows edits before the block. Keep it across hidden
    // validations, which clear the view without immediately rebuilding it.
    QList<QTextBlock> row_blocks, collapsed;
    const auto remember_folds = [&] {
        if (rows.empty())
            return;
        collapsed.clear();
        for (qsizetype i = 0; i < row_blocks.size(); ++i) {
            auto* row = rows.at(std::size_t(i));
            if (row->childCount() && !row->isExpanded() && row_blocks[i].isValid())
                collapsed.append(row_blocks[i]);
        }
    };
    const auto render_rows = [&](const std::vector<macros::PreviewLine>* lines) {
        const auto& structure = editor->structure();
        if (structure.empty())
            return;
        // Retain a line index even for collapsed branches. The nth *visible*
        // row does not identify the nth source line.
        rows.reserve(structure.size());
        auto block = editor->document()->firstBlock();
        for (std::size_t i = 0; i < structure.size(); ++i, block = block.next()) {
            // Qt creates an extra empty block for the final newline. Leave
            // interior blank lines and comments in their source positions.
            if (i + 1 == structure.size() && block.length() == 1)
                break;
            const auto parent = structure[i].parent;
            auto* row = parent < 0 ? new QTreeWidgetItem(preview)
                                   : new QTreeWidgetItem(rows.at(std::size_t(parent)));
            if (preview->row_height())
                row->setSizeHint(2, QSize(0, preview->row_height()));
            rows.push_back(row);
            row_blocks.append(block);
            if (lines) {
                preview_line(row, int(i) + 1, block.text(), lines->at(i));
            } else {
                row->setText(0, QString::number(int(i) + 1));
                row->setTextAlignment(0, Qt::AlignCenter);
                row->setText(2, block.text());
            }
        }
        QSet<int> folded;
        for (const auto& line : std::as_const(collapsed))
            if (line.isValid())
                folded.insert(line.blockNumber());
        for (qsizetype i = 0; i < row_blocks.size(); ++i)
            if (auto* item = rows.at(std::size_t(i)); item->childCount())
                item->setExpanded(!folded.contains(int(i)));
    };
    const auto refresh_preview = [&](bool render = true) {
        timer.stop();
        run->setEnabled(false);
        save->setEnabled(false);
        remember_folds();
        row_blocks.clear();
        rows.clear();
        preview->clear();
        status->clear();
        editor->structure();
        editor->set_diagnostic(0, {});
        try {
            const auto guest = observation();
            const auto script = editor->toPlainText();
            std::vector<macros::PreviewLine> lines;
            const auto program = macros::compile(script, context(guest), render ? &lines : nullptr);
            u64 elapsed = 0;
            int taps = 0;
            QString missing;
            int error_line = 0;
            for (const auto& step : program.steps) {
                elapsed += u64(step.milliseconds);
                taps += int(step.op == macros::Op::tap);
                for (const auto& key : step.keys)
                    if (missing.isEmpty() &&
                        std::ranges::find(bindings, key.toStdString(), &KeyBinding::name) ==
                            bindings.end()) {
                        missing = key;
                        error_line = step.line;
                    }
            }
            if (render)
                render_rows(&lines);
            if (!missing.isEmpty()) {
                const auto message = ui("Line %1").arg(error_line) + QStringLiteral("  ") +
                                     ui("Unknown key %1").arg(missing);
                status->setText(message);
                editor->set_diagnostic(error_line, message);
            } else if (program.truncated)
                status->setText(
                    ui("Preview limited to the first %1 operations.").arg(program.steps.size()));
            else if (taps) {
                auto summary = ui("%1 taps").arg(taps);
                if (elapsed)
                    summary += QStringLiteral("  +  ") + ui("%1 ms").arg(qulonglong(elapsed));
                status->setText(summary);
            } else
                status->setText(
                    ui("%1 operations, %2 ms").arg(program.steps.size()).arg(qulonglong(elapsed)));
            save->setEnabled(!editor->isReadOnly() && editor->document()->isModified());
            run->setEnabled(guest.loaded && missing.isEmpty() && !recording_keys_ &&
                            playing_.empty() && !serial_connected() && !storage_dialog_active_ &&
                            !import_future_);
        } catch (const std::exception& e) {
            const auto message = localized_error(e.what());
            status->setText(message);
            if (const auto* error = dynamic_cast<const macros::Diagnostic*>(&e))
                editor->set_diagnostic(error->line, message);
            // Never present a partial execution timeline after a compile error.
            if (render)
                render_rows(nullptr);
        }
    };
    const auto update_line = [&] {
        const auto cursor = editor->textCursor();
        position->setText(
            (editor->isReadOnly() ? ui("Read-only") + QStringLiteral("    ") : QString{}) +
            ui("Line") +
            QStringLiteral(" %1 / %2    ").arg(cursor.blockNumber() + 1).arg(editor->blockCount()) +
            ui("Column") + QStringLiteral(" %1").arg(cursor.positionInBlock() + 1));
        const auto help =
            cursor.block().text().trimmed().startsWith(QStringLiteral("CALL "), Qt::CaseInsensitive)
                ? editor->signature()
                : QString{};
        signature->setText(help);
        signature->setToolTip(help.toHtmlEscaped());
    };
    const auto load = [&] {
        const bool user = path.startsWith(QStringLiteral("data:user/"));
        rename->setEnabled(user);
        remove->setEnabled(user);
        collapsed.clear();
        row_blocks.clear();
        editor->detach_external();
        editor->setReadOnly(!user);
        undo->setEnabled(false);
        redo->setEnabled(false);
        try {
            editor->setPlainText(macros::source(read_resource(path, macros::max_bytes)));
            refresh_preview();
        } catch (const std::exception& e) {
            editor->setPlainText({});
            refresh_preview();
            status->setText(localized_error(e.what()));
        }
        update_line();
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
    auto write = [&](const QString& target, const QString& script) {
        const auto bytes = script.toUtf8();
        macros::check(bytes.size() <= macros::max_bytes);
        (void)macros::compile(script, context(observation()));
        write_resource(target, bytes);
        editor->document()->setModified(false);
        refresh_preview();
    };
    auto commit = [&] {
        if (!editor->sync_external())
            return false;
        try {
            write(path, editor->toPlainText());
            return true;
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog, ui("Keyboard macros"), localized_error(e.what()));
            return false;
        }
    };
    dialog.may_leave = [&] {
        if (!editor->sync_external(true))
            return false;
        if (!editor->document()->isModified())
            return true;
        const auto choice =
            QMessageBox::question(&dialog, ui("Keyboard macros"),
                                  ui("Save changes to %1?").arg(QFileInfo(path).fileName()),
                                  QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        return choice == QMessageBox::Discard || (choice == QMessageBox::Save && commit());
    };
    // Validate edits after typing stops, defer creating hidden table items.
    connect(&timer, &QTimer::timeout, &dialog, [&] {
        refresh_preview(tabs->currentIndex() == 0);
        update_line();
    });
    connect(editor, &QPlainTextEdit::cursorPositionChanged, &dialog, update_line);
    connect(editor, &QPlainTextEdit::textChanged, &dialog, [&] {
        run->setEnabled(false);
        save->setEnabled(!editor->isReadOnly() && editor->document()->isModified());
        timer.start(100);
    });
    connect(save, &QAction::triggered, &dialog, commit);
    connect(jump, &QAction::triggered, &dialog, [&] {
        bool ok = false;
        const auto n = QInputDialog::getInt(&dialog, ui("Go to line…"), ui("Line"),
                                            editor->textCursor().blockNumber() + 1, 1,
                                            editor->blockCount(), 1, &ok);
        if (ok)
            editor->jump(n);
    });
    connect(tabs, &QTabWidget::currentChanged, &dialog, [&](int index) {
        if (index == 0) {
            // The editor toolbar can change the skin or preview setting while
            // this tab is hidden. Rebuild row heights with the new keycaps.
            if (preview->sync_keys(current_skin_path()) || timer.isActive() ||
                !preview->topLevelItemCount())
                refresh_preview();
            const auto index_in_source = std::size_t(editor->textCursor().blockNumber());
            if (index_in_source < rows.size()) {
                auto* target = rows[index_in_source];
                for (auto* parent = target->parent(); parent; parent = parent->parent())
                    parent->setExpanded(true);
                preview->setCurrentItem(target);
                preview->scrollToItem(target);
            } else
                preview->setCurrentItem(nullptr);
        } else if (const auto* row = preview->currentItem()) {
            const int line = row->text(0).toInt();
            if (line != editor->textCursor().blockNumber() + 1)
                editor->jump(line);
            else
                editor->setFocus();
        }
        if (index == 1)
            update_line();
    });
    connect(preview, &QTreeWidget::itemDoubleClicked, &dialog, [&](QTreeWidgetItem* item) {
        preview->setCurrentItem(item);
        tabs->setCurrentIndex(1);
    });
    connect(list, &QListWidget::currentItemChanged, &dialog,
            [&](QListWidgetItem* current, QListWidgetItem* previous) {
                if (!current || !dialog.may_leave()) {
                    const QSignalBlocker block(list);
                    list->setCurrentItem(previous);
                    return;
                }
                path = current->data(Qt::UserRole).toString();
                load();
            });
    connect(list, &QListWidget::itemDoubleClicked, run, [run](QListWidgetItem* item) {
        if (item && item->isSelected() && item->flags().testFlag(Qt::ItemIsSelectable))
            run->click();
    });
    const auto checked_action = [&](auto fn, bool needs_check = true) {
        return [&, fn, needs_check] {
            try {
                if (!needs_check || dialog.may_leave())
                    fn();
            } catch (const std::exception& e) {
                QMessageBox::warning(&dialog, ui("Keyboard macros"), localized_error(e.what()));
            }
        };
    };
    const auto handle = [&](QPushButton* control, auto fn, bool needs_check = true) {
        connect(control, &QPushButton::clicked, &dialog, checked_action(fn, needs_check));
    };
    const auto ask_name = [&](const QString& initial = QString{}) {
        return input_name(&dialog, ui("Keyboard macros"), ui("Name"), initial, nullptr,
                          [&](const QString& name) {
                              return !initial.isEmpty() &&
                                             !resource_filename_allowed(category, name.trimmed())
                                         ? ui("Invalid name")
                                         : QString{};
                          })
            .trimmed();
    };
    const auto create_file = [&](const QString& script) {
        const auto name = ask_name();
        if (name.isEmpty())
            return;
        const auto target = new_resource_path(category, name);
        write(target, script);
        reload(target);
        tabs->setCurrentIndex(1);
        editor->setFocus();
    };
    handle(create, [&] { create_file(QStringLiteral("TAP EXE\n")); });
    connect(copy, &QAction::triggered, &dialog,
            checked_action(
                [&] {
                    if (editor->sync_external())
                        create_file(editor->toPlainText());
                },
                false));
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
            &dialog, ui("Import…"), file_dialog_directory(), ui("Keyboard macro (*.e98macro)"));
        if (!file.isEmpty()) {
            (void)macros::compile(macros::source(read_resource(file, macros::max_bytes)),
                                  context(observation()));
            reload(import_resource_file(file, category));
        }
    });
    handle(folder, [] { open_resource_directory(category); }, false);
    handle(
        run,
        [&] {
            if (!editor->sync_external() || (editor->document()->isModified() && !commit()))
                return;
            chosen = path;
            dialog.accept();
        },
        false);
    reload(last_macro_.isEmpty() ? QSettings().value(recent_key).toStringList().value(0)
                                 : last_macro_);
    if (dialog.exec() == QDialog::Accepted)
        start_macro(chosen);
}
} // namespace emu98::desktop

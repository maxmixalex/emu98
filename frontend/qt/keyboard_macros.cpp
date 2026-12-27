#include "workbench.hpp"
#include "faceplate.hpp"
#include <QToolButton>
#include <QHBoxLayout>
#include "localization.hpp"
#include "resource_library.hpp"
#include "storage_dialog.hpp"
#include "macro_script.hpp"
#include "macro_editor.hpp"
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QListWidget>
#include <QHeaderView>
#include <QLabel>
#include <QScreen>
#include <QTabWidget>
#include <QToolBar>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QSettings>
#include <QStyle>
#include <QPlainTextEdit>
#include <QPainter>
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
    return {!guest.loaded || (guest.lcd_enabled && !guest.deep_standby),
            guest.loaded && guest.profile.architecture == CpuArchitecture::sh3,
            guest.profile.id == giii_sh4a_research.id};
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
    case Op::press:
        return ui("Press %1").arg(keys);
    case Op::release:
        return ui("Release %1").arg(keys);
    case Op::hold:
        return ui("Hold %1 for %2 ms").arg(keys).arg(step.milliseconds);
    case Op::restart:
        return ui("Restart and discard volatile RAM");
    }
    return {};
}
} // namespace

CalculatorWindow::MacroRecipe CalculatorWindow::read_macro(const QString& path) const {
    const auto program = macros::compile(macros::source(read_resource(path, macros::max_bytes)),
                                         context(observation()));
    MacroRecipe result;
    result.title = path.startsWith(QStringLiteral("data:built-in/")) && !program.name.isEmpty()
                       ? ui(program.name.toUtf8().constData())
                       : QFileInfo(path).completeBaseName();
    result.factory = program.factory;
    for (const auto& step : program.steps) {
        if (step.op == macros::Op::restart) {
            result.restart = true;
            continue;
        }
        const int index = int(result.operations.size());
        result.operations << ui("Line %1 — %2").arg(step.line).arg(operation_label(step));
        if (step.op == macros::Op::wait) {
            result.events.push_back({u64(step.milliseconds), {}, false, false, index});
            continue;
        }
        for (const auto& key : step.keys)
            result.events.push_back({0, key.toStdString(), step.op != macros::Op::release,
                                     step.op == macros::Op::tap, index});
        if (step.op == macros::Op::hold) {
            result.events.push_back({u64(step.milliseconds), {}, false, false, index});
            for (const auto& key : step.keys)
                result.events.push_back({0, key.toStdString(), false, false, index});
        }
    }
    return result;
}

void CalculatorWindow::build_keyboard_menu(QMenu* menu) {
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
        const auto files = resource_files(category, true) + resource_files(category);
        const auto icon = style()->standardIcon(QStyle::SP_MediaPlay);
        for (const auto& path : QSettings().value(recent_key).toStringList().mid(0, 5)) {
            if (!files.contains(path))
                continue;
            try {
                auto* recent = new QAction(
                    icon, read_macro(path).title.replace(QLatin1Char('&'), QStringLiteral("&&")),
                    menu);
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
    if (!recording_keys_)
        return;
    if (recording_.size() >= max_events) {
        recording_keys_ = false;
        recording_.clear();
        note(ui("Macro recording limit reached."));
        return;
    }
    const auto state = observation();
    const auto now = state.cpu.cycles;
    const auto delay = recording_.empty() || now < last_event_cycle_
                           ? 0
                           : (now - last_event_cycle_) / (state.profile.model_ips / 1000);
    recording_.push_back({std::min(delay, max_delay), key, down});
    last_event_cycle_ = now;
}

void CalculatorWindow::toggle_record_keys() {
    release_inputs();
    if (!recording_keys_) {
        if (!observation().loaded || serial_connected() || import_future_ || storage_dialog_active_)
            return;
        recording_.clear();
        if (!observation().running)
            set_running(true);
        recording_keys_ = true;
        note(ui("Recording keyboard macro…"));
        return;
    }
    recording_keys_ = false;
    if (recording_.empty()) {
        note(ui("No keys recorded."));
        return;
    }
    QByteArray bytes;
    for (const auto& event : recording_) {
        if (event.delay_ms)
            bytes += "WAIT " + QByteArray::number(qulonglong(event.delay_ms)) + '\n';
        bytes += event.down ? "PRESS " : "RELEASE ";
        bytes += QByteArray::fromStdString(event.key) + '\n';
    }
    for (;;) {
        const auto name =
            QInputDialog::getText(this, ui("Stop and save macro…"), ui("Name")).trimmed();
        if (name.isEmpty())
            return;
        try {
            const auto path = new_resource_path(category, name);
            write_resource(path, bytes);
            last_macro_ = path;
            note(ui("Macro saved."));
            return;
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
        place();
        show();
        raise();
    }
    bool eventFilter(QObject* sender, QEvent* event) override {
        if (sender == parentWidget() &&
            (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest))
            place();
        return false;
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        if (shade_.isNull())
            p.fillRect(rect(), tint_);
        else
            p.drawPixmap(0, 0, shade_);
    }

  private:
    QPixmap shade_;
    const QColor tint_{0, 0, 0, 158};
    void place() {
        if (auto* face = dynamic_cast<Faceplate*>(parentWidget())) {
            setGeometry(face->keypad_region());
            shade_ = face->keypad_shade(tint_);
            update();
        } else {
            QRect keys;
            for (auto* key : parentWidget()->findChildren<QPushButton*>())
                keys = keys.united(key->geometry());
            setGeometry(keys.adjusted(-6, -6, 6, 6));
        }
    }
};
} // namespace
void CalculatorWindow::show_playback(const QString& title) {
    if (playback_locked())
        if (auto* body = calculator_->findChild<QWidget*>(QStringLiteral("calculator-body")))
            keypad_shade_ = new KeypadShade(body);
    playback_ = new QWidget(this, Qt::Tool | Qt::WindowTitleHint | Qt::CustomizeWindowHint |
                                      Qt::WindowDoesNotAcceptFocus);
    playback_->setAttribute(Qt::WA_ShowWithoutActivating);
    playback_->setObjectName(QStringLiteral("macro-playback"));
    playback_->setWindowTitle(title + QStringLiteral(" - Emu98"));
    auto* row = new QHBoxLayout(playback_);
    row->setContentsMargins(10, 5, 5, 5);
    playback_label_ = new QLabel(playback_);
    playback_label_->setObjectName(QStringLiteral("macro-step"));
    playback_label_->setTextFormat(Qt::PlainText);
    playback_label_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    row->addWidget(playback_label_, 1);
    auto* stop = new QToolButton(playback_);
    stop->setObjectName(QStringLiteral("macro-stop"));
    stop->setToolTip(ui("Stop playback"));
    stop->setAccessibleName(ui("Stop playback"));
    stop->setFocusPolicy(Qt::NoFocus);
    stop->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    connect(stop, &QToolButton::clicked, this, [this] { release_inputs(); });
    row->addWidget(stop);
    const auto area = screen()->availableGeometry();
    const int width = std::min(440, area.width());
    const int height = playback_->sizeHint().height();
    playback_->resize(width, height);
    const auto location =
        mapToGlobal(QPoint(this->width() / 2 - width / 2, this->height() - height - 28));
    playback_->move(
        std::clamp(location.x(), area.left(), area.right() - width + 1),
        std::clamp(location.y(), area.top(), std::max(area.top(), area.bottom() - height - 8)));
    playback_->show();
    update_playback(0);
}
void CalculatorWindow::update_playback(int step) {
    if (!playback_label_ || step < 0 || step >= playback_steps_.size())
        return;
    const auto text = QStringLiteral("%1 / %2    %3")
                          .arg(step + 1)
                          .arg(playback_steps_.size())
                          .arg(playback_steps_[step]);
    playback_label_->setText(
        playback_label_->fontMetrics().elidedText(text, Qt::ElideRight, playback_label_->width()));
    playback_label_->setToolTip(text.toHtmlEscaped());
}
void CalculatorWindow::close_playback() {
    playing_.clear();
    playback_steps_.clear();
    tap_steps_.clear();
    playback_label_ = nullptr;
    for (auto* widget : {playback_, keypad_shade_}) {
        if (!widget)
            continue;
        widget->hide();
        widget->deleteLater();
    }
    playback_ = nullptr;
    keypad_shade_ = nullptr;
}

void CalculatorWindow::start_macro(const QString& path) {
    if (!playing_.empty() || !observation().loaded || import_future_ || storage_dialog_active_ ||
        serial_connected() || recording_keys_)
        return;
    try {
        auto recipe = read_macro(path);
        const auto bindings =
            key_bindings(rom_identity_.board == BoardVariant::fd10_pro ? "fx-fd10-pro"
                                                                       : observation().profile.id);
        for (const auto& event : recipe.events) {
            if (!event.key.empty() &&
                std::ranges::find(bindings, event.key, &KeyBinding::name) == bindings.end())
                throw Fault("unknown key: " + event.key);
        }
        if (recipe.factory &&
            QMessageBox::warning(
                this, recipe.title, ui("Factory self-test erases calculator data. Continue?"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        if (recipe.restart) {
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
        playing_ = std::move(recipe.events);
        play_index_ = 0;
        playback_steps_ = std::move(recipe.operations);
        show_playback(recipe.title);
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
    if (playing_.empty())
        return;
    const bool due = observation().cpu.cycles >= next_event_cycle_;
    if (!due && tap_steps_.empty())
        return;
    try {
        // TAP requests are queued in the calculator. Track the actual queue
        // head without breaking a chord apart or adding a UI tick per tap.
        int active_tap = -1;
        if (!tap_steps_.empty()) {
            const auto pending =
                runtime_.call([](Session& s) { return s.machine().keypad_taps_pending(); });
            if (pending)
                active_tap = tap_steps_[tap_steps_.size() - std::min(pending, tap_steps_.size())];
            else
                tap_steps_.clear();
        }
        if (play_index_ == playing_.size()) {
            if (active_tap >= 0)
                update_playback(active_tap);
            else {
                close_playback();
                storage_panel_->setProperty("macro-active", false);
            }
            return;
        }
        if (!due) {
            update_playback(active_tap >= 0 ? active_tap : playing_[play_index_].step);
            return;
        }
        // Make every zero-delay chord one owner-thread transaction. A
        // sleeping CPU must not observe AC/ON before the other contacts.
        const bool startup_chord = held_.size() > 1 && held_.contains("AC/ON");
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
                    if (event.key == "SHIFT") {
                        shift_pending_ = !shift_pending_;
                    } else {
                        const auto light =
                            rom_identity_.board == BoardVariant::fd10_pro ? "ALPHA" : "OPTN";
                        if (event.key == light && (shift_pending_ || held_.contains("SHIFT")))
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
        if (play_index_ == playing_.size()) {
            if (active_tap >= 0) {
                update_playback(active_tap);
                return;
            }
            close_playback();
            storage_panel_->setProperty("macro-active", startup_chord && held_.empty());
            return;
        }
        update_playback(active_tap >= 0 ? active_tap : playing_[play_index_].step);
        const auto state = observation();
        next_event_cycle_ =
            state.cpu.cycles + playing_[play_index_].delay_ms * (state.profile.model_ips / 1000);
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
enum class ToolIcon : u8 { save, save_as, undo, redo, go_to };
QIcon editor_icon(const QPalette& palette, ToolIcon kind) {
    QPixmap image(40, 40);
    image.fill(Qt::transparent);
    image.setDevicePixelRatio(2);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const auto ink = palette.color(QPalette::WindowText);
    const auto accent = palette.color(QPalette::Highlight);
    p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (kind) {
    case ToolIcon::save:
    case ToolIcon::save_as:
        p.drawPolygon(QPolygonF{{3, 3}, {14, 3}, {17, 6}, {17, 17}, {3, 17}});
        p.drawRect(QRectF(6, 3, 6, 5));
        p.drawRect(QRectF(6, 12, 8, 5));
        if (kind == ToolIcon::save_as) {
            p.setPen(QPen(palette.color(QPalette::Window), 6));
            p.drawLine(11, 17, 17, 11);
            p.setPen(QPen(accent, 3));
            p.drawLine(11, 17, 17, 11);
        }
        break;
    case ToolIcon::undo:
    case ToolIcon::redo:
        if (kind == ToolIcon::redo) {
            p.translate(20, 0);
            p.scale(-1, 1);
        }
        p.drawPolyline(QPolygonF{{7, 3}, {3, 7}, {7, 11}});
        p.drawLine(3, 7, 12, 7);
        p.drawArc(QRect(7, 7, 10, 10), 90 * 16, -180 * 16);
        p.drawLine(12, 17, 8, 17);
        break;
    case ToolIcon::go_to:
        for (int y : {4, 10, 16})
            p.drawLine(10, y, 17, y);
        p.setPen(QPen(accent, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{3, 7}, {6, 10}, {3, 13}});
        break;
    }
    return QIcon(image);
}

void preview_line(QTreeWidgetItem* row, int line, const QString& source,
                  const macros::PreviewLine& info) {
    auto* table = row->treeWidget();
    row->setText(0, QString::number(line));
    row->setTextAlignment(0, Qt::AlignCenter);
    row->setTextAlignment(1, Qt::AlignCenter);
    const auto comment =
        macros::is_comment(source.simplified()) ? 0 : source.indexOf(QLatin1Char('\''));
    const auto suffix = comment < 0 ? QString{} : source.mid(comment).trimmed();
    const auto annotate = [&](const QString& text) {
        row->setText(
            2, text + (text.isEmpty() || suffix.isEmpty() ? QString{} : QStringLiteral("    ")) +
                   suffix);
        row->setToolTip(2, source.toHtmlEscaped());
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
    case Op::press:
        symbol = QStyle::SP_ArrowDown;
        color = dark ? QColor(0x88c5ff) : QColor(0x19599c);
        break;
    case Op::release:
        symbol = QStyle::SP_ArrowUp;
        color = dark ? QColor(0xdeb7ff) : QColor(0x764794);
        break;
    case Op::hold:
        if (!info.heading.isEmpty())
            description = info.heading;
        symbol = QStyle::SP_MediaPause;
        color = dark ? QColor(0x88c5ff) : QColor(0x19599c);
        break;
    case Op::restart:
        break;
    }
    annotate(description + times);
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
    dialog.resize(QSize(940, 640).boundedTo(
        (screen()->availableGeometry().size() - QSize(48, 64)).expandedTo(QSize(400, 300))));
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
    auto* preview = new QTreeWidget(tabs);
    preview->setObjectName(QStringLiteral("macro-preview"));
    // Some typefaces substitute the C/O in AC/ON with a percent ligature.
    auto operation_font = preview->font();
    operation_font.setStyleStrategy(QFont::PreferNoShaping);
    preview->setFont(operation_font);
    preview->setHeaderLabels({ui("Line"), ui("Time (ms)"), ui("Operation")});
    preview->setRootIsDecorated(true);
    preview->setTreePosition(2);
    preview->setIndentation(18);
    preview->setExpandsOnDoubleClick(false);
    preview->setAlternatingRowColors(true);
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
    auto* external = tools->addAction(style()->standardIcon(QStyle::SP_ArrowForward),
                                      ui("Open in external editor"));
    external->setObjectName(QStringLiteral("macro-external"));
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
            rows.push_back(row);
            if (lines) {
                preview_line(row, int(i) + 1, block.text(), lines->at(i));
            } else {
                row->setText(0, QString::number(int(i) + 1));
                row->setTextAlignment(0, Qt::AlignCenter);
                row->setText(2, block.text());
            }
        }
        preview->expandAll();
    };
    const auto refresh_preview = [&](bool render = true) {
        timer.stop();
        run->setEnabled(false);
        save->setEnabled(false);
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
            QString missing;
            int error_line = 0;
            for (const auto& step : program.steps) {
                elapsed += u64(step.milliseconds);
                for (const auto& key : step.keys)
                    if (missing.isEmpty() &&
                        std::ranges::find(bindings, key.toStdString(), &KeyBinding::name) ==
                            bindings.end()) {
                        missing = key;
                        error_line = step.line;
                    }
            }
            if (render) {
                if (editor->isReadOnly() && !program.name.isEmpty())
                    lines.front().heading =
                        ui("Name") + QStringLiteral("  ") + ui(program.name.toUtf8().constData());
                render_rows(&lines);
            }
            if (!missing.isEmpty()) {
                const auto message =
                    ui("Line %1 — %2").arg(error_line).arg(ui("Unknown key %1").arg(missing));
                status->setText(message);
                editor->set_diagnostic(error_line, message);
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
            for (const auto& file : resource_files(category, builtin)) {
                auto title = QFileInfo(file).completeBaseName();
                if (builtin) {
                    try {
                        title = read_macro(file).title;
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
        try {
            write(path, editor->toPlainText());
            return true;
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog, ui("Keyboard macros"), localized_error(e.what()));
            return false;
        }
    };
    dialog.may_leave = [&] {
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
            if (timer.isActive() || !preview->topLevelItemCount())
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
        return QInputDialog::getText(&dialog, ui("Keyboard macros"), ui("Name"), QLineEdit::Normal,
                                     initial)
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
            checked_action([&] { create_file(editor->toPlainText()); }, false));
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
            (void)read_macro(file);
            reload(import_resource_file(file, category));
        }
    });
    handle(folder, [] { open_resource_directory(category); }, false);
    handle(
        run,
        [&] {
            if (editor->document()->isModified() && !commit())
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

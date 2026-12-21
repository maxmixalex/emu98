#include "workbench.hpp"
#include "localization.hpp"
#include "resource_library.hpp"
#include "storage_dialog.hpp"
#include "emu98/keymap.hpp"
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTreeWidget>
#include <QSettings>
#include <QSplitter>
#include <QStyle>
#include <QPlainTextEdit>
#include <QPainter>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>
#include <set>

namespace emu98::desktop {
namespace {
constexpr std::size_t max_events = 4096;
constexpr u64 max_delay = 600000;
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
} // namespace

CalculatorWindow::MacroRecipe CalculatorWindow::read_macro(const QString& path) const {
    const auto root = QJsonDocument::fromJson(read_resource(path, 1024 * 1024)).object();
    const int version = root.value(QStringLiteral("version")).toInt();
    const auto guest = observation();
    const bool giii = guest.profile.id == giii_sh4a_research.id;
    const bool awake = !guest.loaded || (guest.lcd_enabled && !guest.deep_standby);
    MacroRecipe result;
    result.title = QFileInfo(path).completeBaseName();
    auto sequence = QStringLiteral("events");
    if (version == 2) {
        const auto variant = giii ? QStringLiteral("giii")
                             : guest.loaded && guest.profile.architecture == CpuArchitecture::sh3
                                 ? QStringLiteral("sh3")
                                 : sequence;
        if (root.contains(variant))
            sequence = variant;
        result.restart = root.value(QStringLiteral("restart")).toBool();
        result.factory = giii && root.value(QStringLiteral("factory_giii")).toBool();
        const auto label = root.value(QStringLiteral("name")).toString();
        if (path.startsWith(QStringLiteral("data:built-in/")) && !label.isEmpty())
            result.title = ui(label.toUtf8().constData());
    }
    const auto events = root.value(sequence).toArray();
    if (root.value(QStringLiteral("format")).toString() != QStringLiteral("e98macro") ||
        (version != 1 && version != 2) || events.isEmpty() || events.size() > qsizetype(max_events))
        throw Fault("Invalid keyboard macro");
    std::set<std::string> held;
    const auto keys = key_bindings(gii_sh4a.id);
    const auto fd = key_bindings("fx-fd10-pro");
    for (const auto value : events) {
        const auto event = value.toObject();
        const bool tap = version == 2 && event.value(QStringLiteral("tap")).toBool();
        const auto state = event.value(QStringLiteral("down"));
        const auto key = event.value(QStringLiteral("key")).toString().toStdString();
        const int delay = event.value(QStringLiteral("delay_ms")).toInt(-1);
        const int awake_delay = version == 2 && event.contains(QStringLiteral("awake_delay_ms"))
                                    ? event.value(QStringLiteral("awake_delay_ms")).toInt(-1)
                                    : delay;
        if (delay < 0 || u64(delay) > max_delay || awake_delay < 0 ||
            u64(awake_delay) > max_delay ||
            (std::ranges::find(keys, key, &KeyBinding::name) == keys.end() &&
             std::ranges::find(fd, key, &KeyBinding::name) == fd.end()) ||
            (tap ? !state.isUndefined() || held.contains(key)
                 : !state.isBool() ||
                       !(state.toBool() ? held.insert(key).second : held.erase(key) == 1)))
            throw Fault("Invalid keyboard macro");
        if (version == 2 && event.value(QStringLiteral("if_awake")).toBool()) {
            if (!tap)
                throw Fault("Invalid keyboard macro");
            if (!awake)
                continue;
        }
        result.events.push_back(
            {u64(awake ? awake_delay : delay), key, state.toBool() || tap, tap});
    }
    if (!held.empty() || result.events.empty())
        throw Fault("Invalid keyboard macro");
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
    manage->setIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));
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
    QJsonArray events;
    for (const auto& event : recording_)
        events.append(QJsonObject{{QStringLiteral("delay_ms"), int(event.delay_ms)},
                                  {QStringLiteral("key"), QString::fromStdString(event.key)},
                                  {QStringLiteral("down"), event.down}});
    const auto bytes =
        QJsonDocument(QJsonObject{{QStringLiteral("format"), QStringLiteral("e98macro")},
                                  {QStringLiteral("version"), 1},
                                  {QStringLiteral("events"), events}})
            .toJson(QJsonDocument::Compact);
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
            if (std::ranges::find(bindings, event.key, &KeyBinding::name) == bindings.end())
                throw Fault("Invalid keyboard macro");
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
        playing_ = std::move(recipe.events);
        play_index_ = 0;
        const auto state = observation();
        next_event_cycle_ =
            state.cpu.cycles + playing_.front().delay_ms * (state.profile.model_ips / 1000);
        play_next();
        if (!state.running)
            set_running(true);
    } catch (const std::exception& e) {
        report_error(localized_error(e.what()));
    }
}

void CalculatorWindow::play_next() {
    // Use guest cycles, so speed changes and slow hosts do not shorten a
    // hold. Dispatch a chord together, never collapse a late release and
    // the next timed press into one batch.
    while (!playing_.empty() && observation().cpu.cycles >= next_event_cycle_) {
        const auto event = playing_[play_index_++];
        if (event.tap) {
            // The machine releases taps after the required scan periods.
            // Holding AC across standby can immediately wake a GII again.
            runtime_.call([key = event.key](Session& session) { session.machine().key(key); });
        } else if (event.down)
            press(event.key);
        else
            release(event.key);
        if (play_index_ >= playing_.size()) {
            playing_.clear();
            return;
        }
        const auto state = observation();
        next_event_cycle_ =
            state.cpu.cycles + playing_[play_index_].delay_ms * (state.profile.model_ips / 1000);
    }
}

void CalculatorWindow::manage_macros(bool play) {
    QDialog dialog(this);
    dialog.setWindowTitle(play ? ui("Play keyboard macro…") : ui("Keyboard macros"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* split = new QSplitter(&dialog);
    auto* list = new QTreeWidget(split);
    list->setObjectName(QStringLiteral("macro-list"));
    list->setHeaderHidden(true);
    auto* preview = new QPlainTextEdit(split);
    preview->setObjectName(QStringLiteral("macro-preview"));
    preview->setReadOnly(true);
    // Some fonts shape the C/O in AC/ON into a single care-of glyph.
    auto font = preview->font();
    font.setStyleStrategy(QFont::PreferNoShaping);
    preview->setFont(font);
    split->setStretchFactor(1, 1);
    layout->addWidget(split);
    auto* actions = new QHBoxLayout;
    layout->addLayout(actions);
    const auto selected = [list] {
        return list->currentItem() ? list->currentItem()->data(0, Qt::UserRole).toString()
                                   : QString{};
    };
    const auto reload = [&](const QString& select) {
        list->clear();
        QTreeWidgetItem* current = nullptr;
        for (bool builtin : {true, false}) {
            auto* group = new QTreeWidgetItem(list, {builtin ? ui("Built-in") : ui("User")});
            group->setFlags(Qt::ItemIsEnabled);
            auto heading = group->font(0);
            heading.setBold(true);
            group->setFont(0, heading);
            for (const auto& path : resource_files(category, builtin)) {
                auto title = QFileInfo(path).completeBaseName();
                if (builtin) {
                    try {
                        title = read_macro(path).title;
                    } catch (const std::exception&) {
                        title = ui("Invalid keyboard macro");
                    }
                }
                auto* row = new QTreeWidgetItem(group, {title});
                row->setData(0, Qt::UserRole, path);
                if (!current || path == select)
                    current = row;
            }
            group->setExpanded(true);
        }
        list->setCurrentItem(current);
    };
    const auto button = [&](const QString& text, auto callback) {
        auto* btn = new QPushButton(text, &dialog);
        actions->addWidget(btn);
        connect(btn, &QPushButton::clicked, &dialog, [&, callback] {
            try {
                callback();
            } catch (const std::exception& e) {
                QMessageBox::warning(&dialog, ui("Keyboard macros"), localized_error(e.what()));
            }
        });
        return btn;
    };
    QString chosen;
    auto* run = button(ui("Play"), [&] {
        chosen = selected();
        dialog.accept();
    });
    run->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    connect(list, &QTreeWidget::itemDoubleClicked, run, [run](QTreeWidgetItem* item) {
        if (item->parent())
            run->click();
    });
    QPushButton *rename = nullptr, *remove = nullptr;
    if (!play) {
        button(ui("Import…"), [&] {
            const auto path = QFileDialog::getOpenFileName(
                &dialog, ui("Import…"), file_dialog_directory(), ui("Keyboard macro (*.e98macro)"));
            if (path.isEmpty())
                return;
            (void)read_macro(path);
            reload(import_resource_file(path, category));
        });
        rename = button(ui("Rename…"), [&] {
            const auto path = selected();
            if (path.isEmpty())
                return;
            const auto name =
                QInputDialog::getText(&dialog, ui("Rename…"), ui("Name"), QLineEdit::Normal,
                                      QFileInfo(path).completeBaseName())
                    .trimmed();
            if (!name.isEmpty())
                reload(rename_resource_file(path, name));
        });
        remove = button(ui("Delete"), [&] {
            const auto path = selected();
            if (!path.isEmpty() &&
                QMessageBox::question(&dialog, ui("Delete"),
                                      ui("Delete %1?").arg(QFileInfo(path).fileName())) ==
                    QMessageBox::Yes) {
                trash_resource(path);
                reload({});
            }
        });
        button(ui("Open macro directory"), [] { open_resource_directory(category); });
    }
    button(ui("Close"), [&] { dialog.reject(); });
    connect(list, &QTreeWidget::currentItemChanged, &dialog, [&] {
        const auto path = selected();
        if (rename) {
            const bool editable = path.startsWith(QStringLiteral("data:user/"));
            rename->setEnabled(editable);
            remove->setEnabled(editable);
        }
        run->setEnabled(false);
        preview->clear();
        if (path.isEmpty())
            return;
        try {
            const auto recipe = read_macro(path);
            QStringList lines{recipe.title, QString{}};
            if (recipe.restart)
                lines << ui("Restart and discard volatile RAM");
            if (recipe.factory)
                lines << ui("Factory self-test erases calculator data. Continue?");
            const auto bindings = key_bindings(rom_identity_.board == BoardVariant::fd10_pro
                                                   ? "fx-fd10-pro"
                                                   : observation().profile.id);
            bool compatible = observation().loaded;
            for (const auto& event : recipe.events) {
                if (event.delay_ms)
                    lines << ui("Wait %1 ms").arg(event.delay_ms);
                lines << (event.tap    ? ui("Tap %1")
                          : event.down ? ui("Press %1")
                                       : ui("Release %1"))
                             .arg(QString::fromStdString(event.key));
                if (std::ranges::find(bindings, event.key, &KeyBinding::name) == bindings.end())
                    compatible = false;
            }
            preview->setPlainText(lines.join(QLatin1Char('\n')));
            run->setEnabled(compatible && !recording_keys_ && playing_.empty() &&
                            !serial_connected() && !storage_dialog_active_ && !import_future_);
        } catch (const std::exception& e) {
            preview->setPlainText(localized_error(e.what()));
        }
    });
    reload(last_macro_.isEmpty() ? QSettings().value(recent_key).toStringList().value(0)
                                 : last_macro_);
    dialog.resize(dialog.sizeHint().expandedTo(QSize(740, 460)));
    split->setSizes({260, 480});
    if (dialog.exec() == QDialog::Accepted)
        start_macro(chosen);
}
} // namespace emu98::desktop

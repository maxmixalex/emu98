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
#include <QListWidget>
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
enum Chord : u8 { exam, recovery, diagnostic, self_test, reset_all, clear_user };
} // namespace

CalculatorWindow::Macro CalculatorWindow::read_macro(const QString& path) {
    const auto root = QJsonDocument::fromJson(read_resource(path, 1024 * 1024)).object();
    const auto events = root.value(QStringLiteral("events")).toArray();
    if (root.value(QStringLiteral("format")).toString() != QStringLiteral("e98macro") ||
        root.value(QStringLiteral("version")).toInt() != 1 || events.isEmpty() ||
        events.size() > qsizetype(max_events))
        throw Fault("Invalid keyboard macro");
    Macro result;
    std::set<std::string> held;
    const auto keys = key_bindings(gii_sh4a.id);
    const auto fd = key_bindings("fx-fd10-pro");
    for (const auto value : events) {
        const auto event = value.toObject();
        const int delay = event.value(QStringLiteral("delay_ms")).toInt(-1);
        const auto key = event.value(QStringLiteral("key")).toString().toStdString();
        const auto state = event.value(QStringLiteral("down"));
        if (delay < 0 || u64(delay) > max_delay || !state.isBool() ||
            (std::ranges::find(keys, key, &KeyBinding::name) == keys.end() &&
             std::ranges::find(fd, key, &KeyBinding::name) == fd.end()) ||
            !(state.toBool() ? held.insert(key).second : held.erase(key) == 1))
            throw Fault("Invalid keyboard macro");
        result.push_back({u64(delay), key, state.toBool()});
    }
    if (!held.empty())
        throw Fault("Invalid keyboard macro");
    return result;
}

void CalculatorWindow::build_keyboard_menu(QMenu* menu) {
    menu->setObjectName(QStringLiteral("keyboard-menu"));
    auto* chords = menu->addMenu(ui("Key combinations"));
    const char* names[] = {"Examination mode", "OS ERROR mode", "Diagnostic mode",
                           "Self-test mode",   "RESET ALL",     "Clear user name"};
    for (int mode = exam; mode <= clear_user; ++mode)
        chords->addAction(ui(names[mode]), this, [this, mode] { key_chord(mode); });
    menu->addSeparator();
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
    connect(menu, &QMenu::aboutToShow, this, [this, chords, manage] {
        const bool available = observation().loaded && !storage_dialog_active_ && !import_future_ &&
                               !serial_connected();
        // The surveying keyboard lacks COS and EXP and has a different SYSTEM menu.
        chords->setEnabled(available && rom_identity_.board != BoardVariant::fd10_pro &&
                           !recording_keys_ && playing_.empty());
        chords->setTitle(ui("Key combinations"));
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
            note(ui("Macro saved."));
            return;
        } catch (const std::exception& e) {
            QMessageBox::warning(this, ui("Keyboard macros"), localized_error(e.what()));
        }
    }
}

void CalculatorWindow::play_macro(Macro events) {
    if (events.empty() || !observation().loaded || import_future_ || storage_dialog_active_ ||
        serial_connected() || recording_keys_)
        return;
    const auto bindings = key_bindings(
        rom_identity_.board == BoardVariant::fd10_pro ? "fx-fd10-pro" : observation().profile.id);
    for (const auto& event : events) {
        if (!(event.tap && event.key == "G") &&
            std::ranges::find(bindings, event.key, &KeyBinding::name) == bindings.end()) {
            report_error(ui("Invalid keyboard macro"));
            return;
        }
    }
    release_inputs();
    playing_ = std::move(events);
    play_index_ = 0;
    const auto state = observation();
    next_event_cycle_ =
        state.cpu.cycles + playing_.front().delay_ms * (state.profile.model_ips / 1000);
    play_next();
    if (!state.running)
        set_running(true);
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

void CalculatorWindow::key_chord(int mode) {
    const auto state = observation();
    if (!state.loaded || import_future_ || storage_dialog_active_ || serial_connected() ||
        recording_keys_)
        return;
    const bool giii = state.profile.id == giii_sh4a_research.id;
    Macro events;
    u64 wait = 0;
    const auto chord = [&](std::initializer_list<const char*> keys, u64 duration, u64 after) {
        for (const char* key : keys) {
            events.push_back({wait, key, true});
            wait = 0;
        }
        wait = duration;
        for (const char* key : keys) {
            events.push_back({wait, key, false});
            wait = 0;
        }
        wait = after;
    };
    const auto tap = [&](const char* key, u64 after = 800) {
        events.push_back({wait, key, true, true});
        wait = after;
    };
    if (mode == recovery) {
        if (QMessageBox::question(this, ui("OS ERROR mode"),
                                  ui("Keep virtual flash, discard volatile RAM, and restart?")) !=
            QMessageBox::Yes)
            return;
        set_running(false);
        try {
            runtime_.call([](Session& session) {
                session.restart();
                session.machine().enable_gpio_keys();
            });
            storage_panel_->invalidate();
        } catch (const std::exception& e) {
            report_error(localized_error(e.what()));
            return;
        }
        if (state.profile.architecture == CpuArchitecture::sh4a)
            chord({"OPTN", "EXP", "AC/ON"}, 2200, 0);
        else {
            chord({"F2", "4", "AC/ON"}, 3500, 400);
            tap("9");
            tap("*");
        }
    } else if (mode == clear_user) {
        // Open SYSTEM > Version > User Name, clear the edit buffer and
        // leave EXE (commit) or EXIT (cancel) to the user.
        if (!state.lcd_enabled || state.deep_standby)
            tap("AC/ON", 1800);
        tap("MENU");
        tap("G");
        tap("F4");
        tap("F1");
        tap("AC/ON");
    } else {
        if (mode == self_test && giii &&
            QMessageBox::warning(this, ui("Self-test mode"),
                                 ui("Factory self-test erases calculator data. Continue?"),
                                 QMessageBox::Yes | QMessageBox::No,
                                 QMessageBox::No) != QMessageBox::Yes)
            return;
        if (state.lcd_enabled && !state.deep_standby) {
            tap("SHIFT", 600);
            tap("AC/ON", 2450);
        }
        if (mode == exam)
            chord({"COS", "7", "AC/ON"}, 1300, 0);
        if (mode == reset_all)
            chord({"1", "3", "AC/ON"}, 1300, 0);
        if (mode == diagnostic || mode == self_test) {
            chord({"OPTN", "EXP", "AC/ON"}, 1300, 900);
            if (mode == diagnostic)
                tap("F1");
            else if (giii) {
                tap("F1");
                tap("9");
                tap("3");
            } else {
                tap("5");
                tap("9");
                tap("6");
                tap("3");
            }
        }
    }
    play_macro(std::move(events));
}

void CalculatorWindow::manage_macros(bool play) {
    QDialog dialog(this);
    dialog.setWindowTitle(play ? ui("Play keyboard macro…") : ui("Keyboard macros"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* list = new QListWidget(&dialog);
    layout->addWidget(list);
    auto* actions = new QHBoxLayout;
    layout->addLayout(actions);
    const auto selected = [list] {
        return list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString{};
    };
    const auto reload = [list](const QString& select) {
        list->clear();
        for (const auto& path : resource_files(category)) {
            auto* row = new QListWidgetItem(QFileInfo(path).completeBaseName(), list);
            row->setData(Qt::UserRole, path);
            if (path == select)
                list->setCurrentItem(row);
        }
        if (!list->currentItem())
            list->setCurrentRow(0);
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
    Macro events;
    auto* run = button(ui("Play"), [&] {
        if (selected().isEmpty())
            return;
        events = read_macro(selected());
        dialog.accept();
    });
    run->setEnabled(observation().loaded && !recording_keys_ && playing_.empty() &&
                    !serial_connected() && !storage_dialog_active_ && !import_future_);
    connect(list, &QListWidget::itemDoubleClicked, run, &QPushButton::click);
    if (!play) {
        button(ui("Import…"), [&] {
            const auto path = QFileDialog::getOpenFileName(
                &dialog, ui("Import…"), file_dialog_directory(), ui("Keyboard macro (*.e98macro)"));
            if (path.isEmpty())
                return;
            (void)read_macro(path);
            reload(import_resource_file(path, category));
        });
        button(ui("Rename…"), [&] {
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
        button(ui("Delete"), [&] {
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
    reload({});
    dialog.resize(dialog.sizeHint().expandedTo(QSize(400, 320)));
    if (dialog.exec() == QDialog::Accepted)
        play_macro(std::move(events));
}
} // namespace emu98::desktop

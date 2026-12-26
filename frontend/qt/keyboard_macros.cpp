#include "workbench.hpp"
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
} // namespace

CalculatorWindow::MacroRecipe CalculatorWindow::read_macro(const QString& path) const {
    const auto program = macros::compile(macros::source(read_resource(path, macros::max_bytes)),
                                         context(observation()));
    MacroRecipe result;
    result.title = path.startsWith(QStringLiteral("data:built-in/")) && !program.name.isEmpty()
                       ? ui(program.name.toUtf8().constData())
                       : QFileInfo(path).completeBaseName();
    u64 delay = 0;
    for (const auto& step : program.steps) {
        switch (step.op) {
        case macros::Op::factory:
            result.factory = true;
            break;
        case macros::Op::restart:
            result.restart = true;
            break;
        case macros::Op::wait:
            delay += u64(step.milliseconds);
            break;
        default:
            for (const auto& key : step.keys) {
                result.events.push_back({delay, key.toStdString(), step.op != macros::Op::release,
                                         step.op == macros::Op::tap});
                delay = 0;
            }
            break;
        }
    }
    if (delay)
        result.events.push_back({delay, {}, false});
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
    if (playing_.empty() || observation().cpu.cycles < next_event_cycle_)
        return;
    try {
        // Make every zero-delay chord one owner-thread transaction. A
        // sleeping CPU must not observe AC/ON before the other contacts.
        const bool startup_chord = held_.size() > 1 && held_.contains("AC/ON");
        Macro batch;
        do {
            const auto& event = playing_[play_index_++];
            if (event.key.empty())
                continue;
            if (!event.tap) {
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
            playing_.clear();
            storage_panel_->setProperty("macro-active", startup_chord && held_.empty());
            return;
        }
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
void preview_step(QTreeWidget* table, const macros::Step& step, u64 elapsed) {
    using macros::Op;
    QString description;
    const auto keys =
        step.keys.join(step.op == Op::tap ? QStringLiteral(" → ") : QStringLiteral(" + "));
    auto symbol = QStyle::SP_MessageBoxWarning;
    const bool dark = table->palette().color(QPalette::Base).lightness() < 128;
    QColor color = dark ? QColor(0xffc287) : QColor(0x994412);
    switch (step.op) {
    case Op::wait:
        description = ui("Wait %1 ms").arg(step.milliseconds);
        symbol = QStyle::SP_MediaPause;
        break;
    case Op::tap:
        description = ui("Tap %1").arg(keys);
        symbol = QStyle::SP_MediaPlay;
        color = dark ? QColor(0x63dcb3) : QColor(0x136948);
        break;
    case Op::press:
        description = ui("Press %1").arg(keys);
        symbol = QStyle::SP_ArrowDown;
        color = dark ? QColor(0x88c5ff) : QColor(0x19599c);
        break;
    case Op::release:
        description = ui("Release %1").arg(keys);
        symbol = QStyle::SP_ArrowUp;
        color = dark ? QColor(0xdeb7ff) : QColor(0x764794);
        break;
    case Op::factory:
        description = ui("Factory self-test erases calculator data. Continue?");
        break;
    case Op::restart:
        description = ui("Restart and discard volatile RAM");
        break;
    }
    auto* row = new QTreeWidgetItem(
        table, {QString::number(step.line), QString::number(qulonglong(elapsed)), description});
    row->setIcon(2, table->style()->standardIcon(symbol));
    row->setForeground(2, color);
    row->setToolTip(2, description);
    row->setTextAlignment(0, Qt::AlignCenter);
    row->setTextAlignment(1, Qt::AlignCenter);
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
    preview->setRootIsDecorated(false);
    preview->setAlternatingRowColors(true);
    preview->setUniformRowHeights(true);
    preview->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    preview->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    preview->setToolTip(ui("Double-click an operation to edit its source line."));
    tabs->addTab(preview, ui("Preview"));
    auto* page = new QWidget(tabs);
    auto* layout = new QVBoxLayout(page);
    auto* tools = new QHBoxLayout;
    layout->addLayout(tools);
    auto* jump = button(tools, ui("Go to line…"));
    jump->setShortcut(QKeySequence(QStringLiteral("Ctrl+G")));
    jump->setToolTip(jump->shortcut().toString(QKeySequence::NativeText));
    auto* complete = button(tools, ui("Complete"));
    complete->setToolTip(QStringLiteral("Ctrl+Space"));
    tools->addStretch();
    auto* copy = button(tools, ui("Save as…"));
    auto* save = button(tools, ui("Save"));
    save->setShortcut(QKeySequence::Save);
    auto* editor = new macros::Editor(page);
    editor->setObjectName(QStringLiteral("macro-editor"));
    layout->addWidget(editor, 1);
    auto* position = new QLabel(page);
    layout->addWidget(position);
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
    const auto refresh_preview = [&] {
        timer.stop();
        run->setEnabled(false);
        save->setEnabled(false);
        preview->clear();
        status->clear();
        try {
            const auto guest = observation();
            const auto program = macros::compile(editor->toPlainText(), context(guest));
            const auto bindings = key_bindings(
                rom_identity_.board == BoardVariant::fd10_pro ? "fx-fd10-pro" : guest.profile.id);
            u64 elapsed = 0;
            QString missing;
            for (const auto& step : program.steps) {
                preview_step(preview, step, elapsed);
                elapsed += u64(step.milliseconds);
                for (const auto& key : step.keys)
                    if (std::ranges::find(bindings, key.toStdString(), &KeyBinding::name) ==
                        bindings.end())
                        missing = key;
            }
            status->setText(
                missing.isEmpty()
                    ? ui("%1 operations · %2 ms").arg(program.steps.size()).arg(qulonglong(elapsed))
                    : ui("Unknown key %1").arg(missing));
            save->setEnabled(!editor->isReadOnly() && editor->document()->isModified());
            run->setEnabled(guest.loaded && missing.isEmpty() && !recording_keys_ &&
                            playing_.empty() && !serial_connected() && !storage_dialog_active_ &&
                            !import_future_);
        } catch (const std::exception& e) {
            status->setText(localized_error(e.what()));
        }
    };
    const auto update_line = [&] {
        position->setText(ui("Line") + QStringLiteral(" %1 / %2")
                                           .arg(editor->textCursor().blockNumber() + 1)
                                           .arg(editor->blockCount()));
    };
    const auto load = [&] {
        const bool user = path.startsWith(QStringLiteral("data:user/"));
        rename->setEnabled(user);
        remove->setEnabled(user);
        editor->setReadOnly(!user);
        complete->setEnabled(user);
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
    connect(&timer, &QTimer::timeout, &dialog, refresh_preview);
    connect(editor, &QPlainTextEdit::cursorPositionChanged, &dialog, update_line);
    connect(editor, &QPlainTextEdit::textChanged, &dialog, [&] {
        run->setEnabled(false);
        save->setEnabled(!editor->isReadOnly() && editor->document()->isModified());
        timer.start(100);
    });
    connect(save, &QPushButton::clicked, &dialog, commit);
    connect(jump, &QPushButton::clicked, &dialog, [&] {
        bool ok = false;
        const auto n = QInputDialog::getInt(&dialog, ui("Go to line…"), ui("Line"),
                                            editor->textCursor().blockNumber() + 1, 1,
                                            editor->blockCount(), 1, &ok);
        if (ok)
            editor->jump(n);
    });
    connect(complete, &QPushButton::clicked, editor, &macros::Editor::complete);
    connect(preview, &QTreeWidget::itemDoubleClicked, &dialog, [&](QTreeWidgetItem* item) {
        if (!item)
            return;
        const int line = item->text(0).toInt();
        tabs->setCurrentIndex(1);
        editor->jump(line);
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
    const auto handle = [&](QPushButton* control, auto fn, bool needs_check = true) {
        connect(control, &QPushButton::clicked, &dialog, [&, fn, needs_check] {
            try {
                if (!needs_check || dialog.may_leave())
                    fn();
            } catch (const std::exception& e) {
                QMessageBox::warning(&dialog, ui("Keyboard macros"), localized_error(e.what()));
            }
        });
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
    handle(copy, [&] { create_file(editor->toPlainText()); }, false);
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

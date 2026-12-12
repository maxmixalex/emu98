#include "debug_workspace.hpp"
#include "workbench.hpp"
#include "localization.hpp"
#include "emu98/disassembly.hpp"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <chrono>
#include <limits>
#include <sstream>

namespace emu98::desktop {
namespace {
QString hx(u32 value, int width = 8) {
    return QStringLiteral("%1").arg(qulonglong(value), width, 16, QLatin1Char('0')).toUpper();
}
QString dec(u64 value) {
    return QString::number(qulonglong(value));
}
u32 address_of(QString value) {
    value = value.trimmed();
    if (value.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive))
        value.remove(0, 2);
    bool ok = false;
    const auto result = value.toULongLong(&ok, 16);
    if (!ok || result > 0xffffffffu || value.startsWith(QLatin1Char('+')) ||
        value.startsWith(QLatin1Char('-')))
        throw Fault("Enter a 32-bit hexadecimal address");
    return u32(result);
}
std::vector<u8> parse_bytes(QString value) {
    value.remove(QLatin1Char(' '));
    if (value.isEmpty() || value.size() % 2 || value.size() > 8192)
        throw Fault("Enter 1..4096 hexadecimal bytes");
    std::vector<u8> bytes;
    for (qsizetype i = 0; i < value.size(); i += 2) {
        bool ok = false;
        const auto byte = value.mid(i, 2).toUInt(&ok, 16);
        if (!ok || byte > 255 || value.at(i) == QLatin1Char('+') || value.at(i) == QLatin1Char('-'))
            throw Fault("Invalid hexadecimal bytes");
        bytes.push_back(u8(byte));
    }
    return bytes;
}
QVBoxLayout* page(QDockWidget* dock) {
    auto* body = new QWidget(dock);
    dock->setWidget(body);
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(8, 8, 8, 8);
    return layout;
}
QPushButton* button(QBoxLayout* layout, const char* label, const char* name = nullptr) {
    auto* result = caption(new QPushButton, label);
    if (name)
        result->setObjectName(QString::fromLatin1(name));
    layout->addWidget(result);
    return result;
}
QLabel* label(QBoxLayout* layout, const char* text = nullptr) {
    auto* result = new QLabel;
    if (text)
        caption(result, text);
    result->setWordWrap(true);
    result->setTextFormat(Qt::PlainText);
    layout->addWidget(result);
    return result;
}
QPlainTextEdit* text_view(QBoxLayout* layout, const char* name) {
    auto* result = new QPlainTextEdit;
    result->setReadOnly(true);
    result->setObjectName(QString::fromLatin1(name));
    result->setLineWrapMode(QPlainTextEdit::NoWrap);
    result->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    layout->addWidget(result, 1);
    return result;
}
QTableWidget* table(QBoxLayout* layout, const char* name, const QStringList& columns) {
    auto* result = new QTableWidget(0, int(columns.size()));
    result->setObjectName(QString::fromLatin1(name));
    result->setHorizontalHeaderLabels(columns);
    result->verticalHeader()->hide();
    result->verticalHeader()->setDefaultSectionSize(22);
    result->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    result->horizontalHeader()->setStretchLastSection(true);
    result->setAlternatingRowColors(true);
    result->setSelectionBehavior(QAbstractItemView::SelectRows);
    result->setSelectionMode(QAbstractItemView::SingleSelection);
    result->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(result, 1);
    return result;
}
void set_row(QTableWidget* grid, int row, const QStringList& values) {
    for (int col = 0; col < values.size(); ++col) {
        auto* item = grid->item(row, col);
        if (!item) {
            item = new QTableWidgetItem;
            grid->setItem(row, col, item);
        }
        if (item->text() != values[col])
            item->setText(values[col]);
    }
}
QString dump(u32 address, std::span<const u8> bytes) {
    QString text;
    for (std::size_t i = 0; i < bytes.size(); i += 16) {
        QString ascii;
        text += hx(address + u32(i)) + QStringLiteral("  ");
        for (std::size_t j = 0; j < 16; ++j) {
            if (i + j >= bytes.size()) {
                text += QStringLiteral("   ");
                continue;
            }
            const auto value = bytes[i + j];
            text += hx(value, 2) + QLatin1Char(' ');
            ascii += value >= 32 && value < 127 ? QLatin1Char(char(value)) : QLatin1Char('.');
        }
        text += QLatin1Char(' ') + ascii + QLatin1Char('\n');
    }
    return text;
}
void update_text(QPlainTextEdit* view, const QString& text) {
    if (view->toPlainText() != text)
        view->setPlainText(text);
}
} // namespace

QDockWidget* DebugWorkspace::dock(const char* title, const char* name) {
    auto* result = caption(new QDockWidget(&window_), title);
    result->setObjectName(QString::fromLatin1(name));
    window_.addDockWidget(Qt::RightDockWidgetArea, result);
    result->hide();
    docks_.push_back(result);
    menu_->addAction(result->toggleViewAction());
    return result;
}
DebugWorkspace::DebugWorkspace(CalculatorWindow& window) : window_(window) {
    menu_ = caption(new QMenu(&window_), "&Debug");
    menu_->setObjectName(QStringLiteral("debug-menu"));
    const auto* help = window_.findChild<QMenu*>(QStringLiteral("help-menu"));
    window_.menuBar()->insertMenu(help ? help->menuAction() : nullptr, menu_);
    control_ = dock("Debug control", "debug-control-dock");
    auto* controls = page(control_);
    control_state_ = label(controls);
    auto* row = new QHBoxLayout;
    controls->addLayout(row);
    for (auto* action : {window_.run_action_, window_.step_action_, window_.reset_action_}) {
        auto* item = new QToolButton;
        item->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        item->setDefaultAction(action);
        row->addWidget(item);
    }
    auto* over = button(row, "Step over");
    auto* out = button(row, "Step out");
    QObject::connect(over, &QPushButton::clicked, &window_, [this] { window_.debug_step_over(); });
    QObject::connect(out, &QPushButton::clicked, &window_, [this] { window_.debug_step_out(); });
    auto* target_row = new QHBoxLayout;
    controls->addLayout(target_row);
    auto* target = new QLineEdit(QStringLiteral("A0000000"));
    target_row->addWidget(target, 1);
    auto* run = button(target_row, "Run to address");
    auto* zero = button(target_row, "Zero cycle counter");
    QObject::connect(run, &QPushButton::clicked, &window_, [this, target] {
        if (!available())
            return;
        try {
            window_.debug_run_to(address_of(target->text()));
        } catch (const std::exception& error) {
            window_.report_error(QString::fromUtf8(error.what()));
        }
    });
    QObject::connect(zero, &QPushButton::clicked, &window_, [this] {
        cycle_origin_ = window_.observation().cpu.cycles;
        refresh();
    });
    controls->addStretch();
    for (auto* existing :
         {window_.registers_dock_, window_.disassembly_dock_, window_.memory_dock_})
        menu_->addAction(existing->toggleViewAction());
    timers_ = dock("Timers", "debug-timers-dock");
    auto* timers_layout = page(timers_);
    rtc_ = label(timers_layout);
    timer_table_ = table(timers_layout, "debug-timer-table",
                         {ui("Timer"), ui("Enabled"), ui("Counter"), ui("Reload"), ui("Control"),
                          ui("Divisor"), ui("Deadline")});
    edit_timer_ = button(timers_layout, "Edit selected timer…", "debug-edit-timer");
    QObject::connect(edit_timer_, &QPushButton::clicked, &window_, [this] { edit_timer(); });
    QObject::connect(timer_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int, int) { edit_timer(); });
    menu_->addAction(window_.breakpoints_dock_->toggleViewAction());
    menu_->addAction(window_.watchpoints_dock_->toggleViewAction());
    ports_ = dock("Port monitor", "debug-ports-dock");
    auto* port_layout = page(ports_);
    auto* tabs = port_tabs_ = new QTabWidget;
    port_layout->addWidget(tabs, 1);
    auto* cached = new QWidget;
    auto* cached_layout = new QVBoxLayout(cached);
    port_table_ = table(cached_layout, "debug-port-table", {ui("Address"), ui("Latched value")});
    tabs->addTab(cached, ui("Latched registers"));
    auto* editable = new QWidget;
    auto* editable_layout = new QVBoxLayout(editable);
    editable_port_table_ = table(editable_layout, "debug-editable-port-table",
                                 {ui("Name"), ui("Address"), ui("Bytes"), ui("Latched value")});
    edit_port_ = button(editable_layout, "Edit selected port…", "debug-edit-port");
    tabs->addTab(editable, ui("Editable registers"));
    QObject::connect(edit_port_, &QPushButton::clicked, &window_, [this] { edit_port(); });
    QObject::connect(editable_port_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int, int) { edit_port(); });
    auto* port_trace = new QWidget;
    auto* trace_layout = new QVBoxLayout(port_trace);
    auto* port_controls = new QHBoxLayout;
    trace_layout->addLayout(port_controls);
    capture_ports_ = caption(new QCheckBox, "Capture MMIO accesses");
    capture_ports_->setObjectName(QStringLiteral("debug-capture-ports"));
    port_controls->addWidget(capture_ports_);
    auto* clear_ports = button(port_controls, "Clear trace");
    port_state_ = label(trace_layout);
    port_log_ = text_view(trace_layout, "debug-port-trace");
    tabs->addTab(port_trace, ui("Access trace"));
    QObject::connect(capture_ports_, &QCheckBox::toggled, &window_, [this] { set_trace(); });
    QObject::connect(clear_ports, &QPushButton::clicked, &window_, [this] {
        if (available())
            window_.runtime_.call([](Session& session) { session.machine().clear_trace(); });
        refresh();
    });
    freezes_ = dock("Frozen values", "debug-freezes-dock");
    auto* freeze_layout = page(freezes_);
    freeze_table_ = table(freeze_layout, "debug-freeze-table", {ui("Target"), ui("Value")});
    freeze_controls_ = new QWidget;
    auto* freeze_row = new QHBoxLayout(freeze_controls_);
    freeze_row->setContentsMargins(0, 0, 0, 0);
    freeze_layout->addWidget(freeze_controls_);
    auto* freeze_target = new QLineEdit;
    freeze_target->setObjectName(QStringLiteral("debug-freeze-target"));
    freeze_target->setPlaceholderText(QStringLiteral("R0 / M32@0x88001000"));
    auto* freeze_value = placeholder(new QLineEdit, "Hex value");
    freeze_value->setObjectName(QStringLiteral("debug-freeze-value"));
    freeze_row->addWidget(freeze_target, 2);
    freeze_row->addWidget(freeze_value, 1);
    auto* set_freeze = button(freeze_row, "Freeze", "debug-freeze-set");
    auto* remove_freeze = button(freeze_row, "Remove", "debug-freeze-remove");
    auto* clear_freeze = button(freeze_row, "Clear all", "debug-freeze-clear");
    QObject::connect(
        set_freeze, &QPushButton::clicked, &window_, [this, freeze_target, freeze_value] {
            if (!available() || window_.observation().running || window_.serial_connected())
                return;
            try {
                const auto target = freeze_target->text().trimmed().toStdString();
                const auto value = address_of(freeze_value->text());
                window_.runtime_.call([target, value](Session& session) {
                    session.machine().debug_set_freeze(target, value);
                });
                refresh();
            } catch (const std::exception& error) {
                window_.report_error(QString::fromUtf8(error.what()));
            }
        });
    QObject::connect(remove_freeze, &QPushButton::clicked, &window_, [this] {
        if (!available() || window_.observation().running || window_.serial_connected())
            return;
        const auto row = freeze_table_->currentRow();
        if (row < 0)
            return;
        try {
            window_.runtime_.call([row](Session& session) {
                session.machine().debug_remove_freeze(std::size_t(row));
            });
            refresh();
        } catch (const std::exception& error) {
            window_.report_error(QString::fromUtf8(error.what()));
        }
    });
    QObject::connect(clear_freeze, &QPushButton::clicked, &window_, [this] {
        if (!available() || window_.observation().running || window_.serial_connected())
            return;
        window_.runtime_.call([](Session& session) { session.machine().debug_clear_freezes(); });
        refresh();
    });
    QObject::connect(freeze_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this, freeze_target, freeze_value](int row, int) {
                         if (const auto* target = freeze_table_->item(row, 0))
                             freeze_target->setText(target->text());
                         if (const auto* value = freeze_table_->item(row, 1))
                             freeze_value->setText(value->text());
                     });
    variables_ = dock("System variables", "debug-variables-dock");
    auto* variable_layout = page(variables_);
    variable_state_ = label(variable_layout, "Native BASIC real scalars (A–Z)");
    variable_table_ =
        table(variable_layout, "debug-variable-table", {ui("Name"), ui("Address"), ui("Value")});
    edit_variable_ = button(variable_layout, "Edit selected variable…", "debug-edit-variable");
    QObject::connect(edit_variable_, &QPushButton::clicked, &window_, [this] {
        if (!available() || window_.observation().running || window_.serial_connected())
            return;
        const auto row = variable_table_->currentRow();
        if (row < 0 || row >= 26)
            return;
        try {
            const auto values = window_.runtime_.call(
                [](Session& session) { return inspect_basic_scalars(session.machine()); });
            if (values.size() != 26 || !values[std::size_t(row)].value)
                throw Fault("Only initialized, recognized native real scalars can be edited");
            const auto& entry = values[std::size_t(row)];
            bool ok = false;
            const auto decimal = QInputDialog::getText(
                &window_, ui("Edit selected variable…"), QString(QChar::fromLatin1(entry.name)),
                QLineEdit::Normal, QString::fromStdString(*entry.value), &ok);
            if (!ok)
                return;
            window_.runtime_.call([entry, decimal = decimal.toStdString()](Session& session) {
                auto& machine = session.machine();
                const auto current = inspect_basic_scalars(machine);
                if (current.size() != 26 ||
                    current[std::size_t(entry.name - 'A')].address != entry.address ||
                    current[std::size_t(entry.name - 'A')].value != entry.value)
                    throw Fault("Native variable changed; refresh before editing");
                edit_basic_scalar(machine, entry.name, decimal);
            });
            refresh();
        } catch (const std::exception& error) {
            window_.report_error(QString::fromUtf8(error.what()));
        }
    });
    QObject::connect(variable_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int row, int) {
                         if (const auto* item = variable_table_->item(row, 1))
                             add_memory(false, address_of(item->text()));
                     });
    basic_ = dock("BASIC debugger", "debug-basic-dock");
    auto* basic_layout = page(basic_);
    basic_state_ = label(basic_layout);
    basic_programs_ = new QComboBox;
    basic_programs_->setObjectName(QStringLiteral("debug-basic-program"));
    basic_layout->addWidget(basic_programs_);
    basic_table_ = table(basic_layout, "debug-basic-source",
                         {QStringLiteral("●"), ui("Line"), ui("Offset"), ui("Source")});
    basic_frames_ =
        table(basic_layout, "debug-basic-frames", {ui("Name"), ui("Line"), ui("Offset")});
    basic_frames_->setMaximumHeight(120);
    basic_controls_ = new QWidget;
    auto* basic_buttons = new QVBoxLayout(basic_controls_);
    basic_buttons->setContentsMargins(0, 0, 0, 0);
    basic_layout->addWidget(basic_controls_);
    auto* basic_modes = new QHBoxLayout;
    basic_buttons->addLayout(basic_modes);
    auto* basic_enable = button(basic_modes, "Enable", "debug-basic-enable");
    auto* basic_disable = button(basic_modes, "Disable", "debug-basic-disable");
    auto* basic_run = new QHBoxLayout;
    basic_buttons->addLayout(basic_run);
    auto* basic_continue = button(basic_run, "Continue", "debug-basic-continue");
    auto* basic_next = button(basic_run, "Next statement", "debug-basic-next");
    auto* basic_steps = new QHBoxLayout;
    basic_buttons->addLayout(basic_steps);
    auto* basic_over = button(basic_steps, "Step over", "debug-basic-over");
    auto* basic_out = button(basic_steps, "Step out", "debug-basic-out");
    QObject::connect(basic_over, &QPushButton::clicked, &window_, [this] { basic_action(5); });
    QObject::connect(basic_out, &QPushButton::clicked, &window_, [this] { basic_action(6); });
    auto* basic_toggle = button(basic_buttons, "Toggle BASIC breakpoint", "debug-basic-toggle");
    QObject::connect(basic_enable, &QPushButton::clicked, &window_, [this] { basic_action(0); });
    QObject::connect(basic_disable, &QPushButton::clicked, &window_, [this] { basic_action(1); });
    QObject::connect(basic_continue, &QPushButton::clicked, &window_, [this] { basic_action(2); });
    QObject::connect(basic_next, &QPushButton::clicked, &window_, [this] { basic_action(3); });
    QObject::connect(basic_toggle, &QPushButton::clicked, &window_, [this] { basic_action(4); });
    QObject::connect(basic_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int, int) { basic_action(4); });
    QObject::connect(basic_programs_, &QComboBox::currentTextChanged, &window_,
                     [this] { refresh(); });
    symbols_ = dock("Symbol watches", "debug-symbols-dock");
    auto* symbol_layout = page(symbols_);
    auto* symbol_row = new QHBoxLayout;
    symbol_layout->addLayout(symbol_row);
    auto* symbol_name = placeholder(new QLineEdit, "Name");
    auto* symbol_address = placeholder(new QLineEdit, "Hex address");
    auto* symbol_width = new QComboBox;
    for (unsigned width : {1u, 2u, 4u})
        symbol_width->addItem(dec(width), width);
    symbol_width->setCurrentIndex(2);
    symbol_row->addWidget(symbol_name, 1);
    symbol_row->addWidget(symbol_address, 1);
    symbol_row->addWidget(symbol_width);
    auto* add_symbol = button(symbol_row, "Add");
    auto* remove_symbol = button(symbol_row, "Remove");
    auto* import_symbols = button(symbol_layout, "Import symbols…", "debug-import-symbols");
    symbol_table_ = table(symbol_layout, "debug-symbol-table",
                          {ui("Name"), ui("Address"), ui("Bytes"), ui("Value")});
    QObject::connect(add_symbol, &QPushButton::clicked, &window_,
                     [this, symbol_name, symbol_address, symbol_width] {
                         try {
                             const auto name = symbol_name->text().trimmed();
                             if (name.isEmpty() || name.size() > 128 || symbol_list_.size() >= 4096)
                                 throw Fault("Invalid symbol or symbol limit reached");
                             symbol_list_.push_back({name.toStdString(),
                                                     address_of(symbol_address->text()),
                                                     symbol_width->currentData().toUInt()});
                             refresh();
                         } catch (const std::exception& error) {
                             window_.report_error(QString::fromUtf8(error.what()));
                         }
                     });
    QObject::connect(import_symbols, &QPushButton::clicked, &window_, [this] {
        if (!available())
            return;
        try {
            const auto path = QFileDialog::getOpenFileName(&window_, ui("Import symbols…"));
            if (path.isEmpty())
                return;
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024)
                throw Fault("Cannot read symbol file (1 MiB maximum)");
            const auto bytes = file.readAll();
            auto symbols =
                parse_debug_symbols(std::string_view(bytes.constData(), std::size_t(bytes.size())));
            symbol_list_ = std::move(symbols);
            refresh();
        } catch (const std::exception& error) {
            window_.report_error(QString::fromUtf8(error.what()));
        }
    });
    QObject::connect(remove_symbol, &QPushButton::clicked, &window_, [this] {
        const auto index = symbol_table_->currentRow();
        if (index >= 0 && std::size_t(index) < symbol_list_.size())
            symbol_list_.erase(symbol_list_.begin() + index);
        refresh();
    });
    QObject::connect(symbol_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int index, int) {
                         if (index >= 0 && std::size_t(index) < symbol_list_.size())
                             add_memory(false, symbol_list_[std::size_t(index)].address);
                     });
    stack_ = dock("System stack", "debug-stack-dock");
    auto* stack_layout = page(stack_);
    stack_state_ = label(stack_layout);
    auto* stack_tabs = new QTabWidget;
    stack_layout->addWidget(stack_tabs, 1);
    auto* calls = new QWidget;
    auto* calls_layout = new QVBoxLayout(calls);
    auto* call_row = new QHBoxLayout;
    calls_layout->addLayout(call_row);
    capture_calls_ = caption(new QCheckBox, "Capture calls");
    capture_calls_->setObjectName(QStringLiteral("debug-capture-calls"));
    call_row->addWidget(capture_calls_);
    auto* clear_calls = button(call_row, "Clear call history");
    call_state_ = label(calls_layout);
    call_table_ = table(
        calls_layout, "debug-call-table",
        {ui("Type"), ui("Call site"), ui("Target"), ui("Return address"), QStringLiteral("SP")});
    stack_tabs->addTab(calls, ui("Call stack"));
    auto* raw = new QWidget;
    auto* raw_layout = new QVBoxLayout(raw);
    stack_table_ = table(raw_layout, "debug-stack-table", {ui("Address"), ui("Value")});
    stack_tabs->addTab(raw, ui("Raw stack"));
    QObject::connect(capture_calls_, &QCheckBox::toggled, &window_, [this](bool enabled) {
        if (!available() || window_.serial_connected())
            return;
        window_.runtime_.call(
            [enabled](Session& session) { session.machine().configure_call_stack(enabled); });
        refresh();
    });
    QObject::connect(clear_calls, &QPushButton::clicked, &window_, [this] {
        if (available()) {
            window_.runtime_.call([](Session& session) { session.machine().clear_call_stack(); });
            refresh();
        }
    });
    QObject::connect(call_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int row, int column) {
                         if (column == 0)
                             return;
                         if (const auto* item = call_table_->item(row, column))
                             add_memory(false, address_of(item->text()));
                     });
    QObject::connect(stack_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int index, int) {
                         if (const auto* item = stack_table_->item(index, 0))
                             add_memory(false, address_of(item->text()));
                     });
    trace_ = dock("Execution trace", "debug-trace-dock");
    auto* execution_layout = page(trace_);
    auto* trace_row = new QHBoxLayout;
    execution_layout->addLayout(trace_row);
    capture_instructions_ = caption(new QCheckBox, "Capture instructions");
    capture_instructions_->setObjectName(QStringLiteral("debug-capture-instructions"));
    trace_row->addWidget(capture_instructions_);
    auto* clear_trace = button(trace_row, "Clear trace");
    trace_state_ = label(execution_layout);
    instruction_log_ = text_view(execution_layout, "debug-instruction-trace");
    QObject::connect(capture_instructions_, &QCheckBox::toggled, &window_, [this] { set_trace(); });
    QObject::connect(clear_trace, &QPushButton::clicked, &window_, [this] {
        if (available())
            window_.runtime_.call([](Session& session) { session.machine().clear_trace(); });
        refresh();
    });
    misc_ = dock("Hardware state", "debug-hardware-dock");
    auto* misc_layout = page(misc_);
    misc_state_ = label(misc_layout);
    misc_layout->addStretch();
    menu_->addAction(window_.log_dock_->toggleViewAction());
    tester_ = dock("Autotester", "debug-autotester-dock");
    auto* test_layout = page(tester_);
    label(test_layout, "Tests run on an isolated copy of the current session.");
    script_ = text_view(test_layout, "debug-test-script");
    script_->setReadOnly(false);
    script_->setPlaceholderText(
        QStringLiteral("# run <cycles>\n# tap/down/up <key>\n# assert-reg PC A0000000\n# "
                       "assert-mem 88000000 1234\n# assert-lcd <sha256>"));
    auto* test_row = new QHBoxLayout;
    test_layout->addLayout(test_row);
    auto* open_test = button(test_row, "Open test…");
    run_test_ = button(test_row, "Run test", "debug-run-test");
    cancel_test_ = button(test_row, "Cancel", "debug-cancel-test");
    cancel_test_->setEnabled(false);
    test_result_ = label(test_layout);
    test_result_->setObjectName(QStringLiteral("debug-test-result"));
    QObject::connect(open_test, &QPushButton::clicked, &window_, [this] {
        const auto path = QFileDialog::getOpenFileName(&window_, ui("Open test…"));
        if (path.isEmpty())
            return;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > 65536) {
            window_.report_error(ui("Test file exceeds limit or cannot be read."));
            return;
        }
        script_->setPlainText(QString::fromUtf8(file.readAll()));
    });
    QObject::connect(run_test_, &QPushButton::clicked, &window_, [this] { run_test(); });
    QObject::connect(cancel_test_, &QPushButton::clicked, &window_, [this] {
        if (cancelled_)
            cancelled_->store(true);
    });
    menu_->addSeparator();
    auto* memory = caption(menu_->addAction(QString{}), "Add memory view");
    memory->setObjectName(QStringLiteral("debug-add-memory"));
    auto* visual = caption(menu_->addAction(QString{}), "Add memory visualizer");
    visual->setObjectName(QStringLiteral("debug-add-visualizer"));
    QObject::connect(memory, &QAction::triggered, &window_, [this] { add_memory(false); });
    QObject::connect(visual, &QAction::triggered, &window_, [this] { add_memory(true); });
    QObject::connect(&timer_, &QTimer::timeout, &window_, [this] { refresh(); });
    timer_.start(250);
    update_available();
}
DebugWorkspace::~DebugWorkspace() {
    timer_.stop();
    if (cancelled_)
        cancelled_->store(true);
    if (test_)
        test_->wait();
    // Destroy dynamic views while callbacks and the registry are still alive.
    while (!extra_.empty()) {
        auto* panel = extra_.back();
        extra_.pop_back();
        delete panel;
    }
}
bool DebugWorkspace::available() const {
    return !busy_ && !window_.storage_dialog_active_ && !window_.import_future_ &&
           window_.observation().loaded;
}
void DebugWorkspace::update_available() {
    const auto ready = available();
    for (auto* panel : docks_)
        panel->widget()->setEnabled(ready);
    for (const auto& panel : extra_)
        if (panel)
            panel->setEnabled(ready);
    basic_controls_->setEnabled(ready && !window_.observation().running &&
                                !window_.serial_connected());
    edit_timer_->setEnabled(ready && !window_.observation().running && !window_.serial_connected());
    edit_port_->setEnabled(ready && !window_.observation().running && !window_.serial_connected());
    freeze_controls_->setEnabled(ready && !window_.observation().running &&
                                 !window_.serial_connected());
    edit_variable_->setEnabled(ready && !window_.observation().running &&
                               !window_.serial_connected() && variable_table_->rowCount() == 26);
    run_test_->setEnabled(ready && !test_ && !window_.serial_connected());
    cancel_test_->setEnabled(test_.has_value());
    capture_instructions_->setEnabled(ready && !window_.serial_connected());
    capture_ports_->setEnabled(ready && !window_.serial_connected());
    capture_calls_->setEnabled(ready && !window_.serial_connected());
}
void DebugWorkspace::set_busy(bool busy) {
    busy_ = busy;
    update_available();
}
void DebugWorkspace::hide_all() {
    for (auto* panel : docks_)
        panel->hide();
    window_.breakpoints_dock_->hide();
    window_.watchpoints_dock_->hide();
    for (const auto& panel : extra_)
        if (panel)
            panel->hide();
}
void DebugWorkspace::retranslate() {
    timer_table_->setHorizontalHeaderLabels({ui("Timer"), ui("Enabled"), ui("Counter"),
                                             ui("Reload"), ui("Control"), ui("Divisor"),
                                             ui("Deadline")});
    port_table_->setHorizontalHeaderLabels({ui("Address"), ui("Latched value")});
    editable_port_table_->setHorizontalHeaderLabels(
        {ui("Name"), ui("Address"), ui("Bytes"), ui("Latched value")});
    port_tabs_->setTabText(0, ui("Latched registers"));
    port_tabs_->setTabText(1, ui("Editable registers"));
    port_tabs_->setTabText(2, ui("Access trace"));
    freeze_table_->setHorizontalHeaderLabels({ui("Target"), ui("Value")});
    stack_table_->setHorizontalHeaderLabels({ui("Address"), ui("Value")});
    call_table_->setHorizontalHeaderLabels(
        {ui("Type"), ui("Call site"), ui("Target"), ui("Return address"), QStringLiteral("SP")});
    symbol_table_->setHorizontalHeaderLabels({ui("Name"), ui("Address"), ui("Bytes"), ui("Value")});
    variable_table_->setHorizontalHeaderLabels({ui("Name"), ui("Address"), ui("Value")});
    basic_table_->setHorizontalHeaderLabels(
        {QStringLiteral("●"), ui("Line"), ui("Offset"), ui("Source")});
    basic_frames_->setHorizontalHeaderLabels({ui("Name"), ui("Line"), ui("Offset")});
    refresh();
}
void DebugWorkspace::refresh_basic() {
    const bool paused = !window_.observation().running;
    basic_controls_->setEnabled(paused && !window_.serial_connected());
    if (!paused)
        return;
    const auto [programs, state] = window_.runtime_.call([](Session& session) {
        const auto& m = session.machine();
        return std::pair{m.debug_basic_programs(), m.debug_basic_inspection()};
    });
    auto status = state.enabled ? ui("Enabled") : ui("Disabled");
    if (programs.empty())
        status = ui("Native BASIC catalog unavailable");
    if (state.location) {
        const auto& loc = *state.location;
        status = QString::fromStdString(loc.program) + QStringLiteral(" — ") +
                 (loc.end ? ui("End of program")
                          : ui("Line") + QStringLiteral(" ") + dec(loc.line) +
                                QStringLiteral(" @ ") + dec(loc.offset));
    }
    const bool new_stop = status != basic_state_->text();
    basic_state_->setText(status);
    auto selected = basic_programs_->currentText();
    if (state.location && new_stop)
        selected = QString::fromStdString(state.location->program);
    {
        const QSignalBlocker blocker(basic_programs_);
        QStringList names;
        for (const auto& p : programs)
            names.push_back(QString::fromStdString(p.name));
        bool same = names.size() == basic_programs_->count();
        for (int i = 0; same && i < basic_programs_->count(); ++i)
            same = names[i] == basic_programs_->itemText(i);
        if (!same) {
            basic_programs_->clear();
            basic_programs_->addItems(names);
        }
        if (names.contains(selected))
            basic_programs_->setCurrentText(selected);
    }
    basic_frames_->setRowCount(int(state.frames.size()));
    for (std::size_t i = 0; i < state.frames.size(); ++i) {
        const auto& frame = state.frames[i];
        set_row(basic_frames_, int(i),
                {QString::fromStdString(frame.program), dec(frame.line), dec(frame.offset)});
    }
    const auto name = basic_programs_->currentText().toStdString();
    const auto program = std::ranges::find(programs, name, &BasicProgram::name);
    if (program == programs.end()) {
        basic_table_->setRowCount(0);
        return;
    }
    basic_table_->setRowCount(int(program->statements.size()));
    for (std::size_t i = 0; i < program->statements.size(); ++i) {
        const auto& statement = program->statements[i];
        const bool current = state.location && state.location->program == name &&
                             state.location->offset == statement.offset && !state.location->end;
        const bool stopped = std::ranges::any_of(state.breakpoints, [&](const auto& p) {
            return p.program == name && p.offset == statement.offset && p.digest == program->digest;
        });
        set_row(basic_table_, int(i),
                {current                ? QStringLiteral("▶")
                 : stopped              ? QStringLiteral("●")
                 : !statement.breakable ? QStringLiteral("—")
                                        : QString{},
                 dec(statement.line), dec(statement.offset),
                 QString::fromStdString(statement.text)});
        if (current && new_stop) {
            basic_table_->selectRow(int(i));
            basic_table_->scrollToItem(basic_table_->item(int(i), 0));
        }
    }
}
void DebugWorkspace::basic_action(int action) {
    if (!available() || window_.observation().running || window_.serial_connected())
        return;
    try {
        const auto name = basic_programs_->currentText().toStdString();
        const auto* item = basic_table_->item(basic_table_->currentRow(), 2);
        const auto offset = item ? std::optional<u32>(item->text().toUInt()) : std::nullopt;
        window_.runtime_.call([action, name, offset](Session& session) {
            auto& m = session.machine();
            switch (action) {
            case 0:
                m.debug_basic_enable();
                break;
            case 1:
                m.debug_basic_disable();
                break;
            case 2:
            case 3:
                m.debug_basic_resume(action == 3);
                break;
            case 5:
                m.debug_basic_step(BasicStep::over);
                break;
            case 6:
                m.debug_basic_step(BasicStep::out);
                break;
            case 4:
                if (!offset)
                    return;
                const auto programs = m.debug_basic_programs();
                const auto program = std::ranges::find(programs, name, &BasicProgram::name);
                if (program == programs.end())
                    throw Fault("Native BASIC program no longer exists");
                const auto state = m.debug_basic_inspection();
                if (std::ranges::any_of(state.breakpoints, [&](const auto& p) {
                        return p.program == name && p.offset == *offset &&
                               p.digest == program->digest;
                    }))
                    m.debug_basic_remove(name, *offset);
                else
                    m.debug_basic_break(name, *offset);
                break;
            }
        });
        if (action == 2 || action == 3 || action == 5 || action == 6)
            window_.set_running(true);
        refresh();
    } catch (const std::exception& error) {
        window_.report_error(QString::fromUtf8(error.what()));
    }
}
void DebugWorkspace::edit_port() {
    if (!available() || window_.observation().running || window_.serial_connected())
        return;
    const auto row = editable_port_table_->currentRow();
    if (row < 0)
        return;
    try {
        const auto ports = window_.runtime_.call(
            [](Session& session) { return session.machine().debug_editable_ports(); });
        if (std::size_t(row) >= ports.size())
            return;
        const auto& port = ports[std::size_t(row)];
        bool ok = false;
        const auto value = QInputDialog::getText(
            &window_, ui("Edit selected port…"), QString::fromStdString(port.name),
            QLineEdit::Normal, hx(port.value, int(port.width * 2)), &ok);
        if (!ok)
            return;
        const auto number = address_of(value);
        window_.runtime_.call([port, number](Session& session) {
            session.machine().debug_write_port(port.address, port.width, number);
        });
        refresh();
    } catch (const std::exception& error) {
        window_.report_error(QString::fromUtf8(error.what()));
    }
}
void DebugWorkspace::edit_timer() {
    if (!available() || window_.observation().running || window_.serial_connected())
        return;
    try {
        const auto row = timer_table_->currentRow();
        const auto state = window_.runtime_.call(
            [](Session& session) { return session.machine().inspect_hardware(); });
        if (row < 0 || std::size_t(row) >= state.timers.size())
            return;
        const auto& item = state.timers[std::size_t(row)];
        QDialog dialog(&window_);
        dialog.setWindowTitle(ui("Edit selected timer…") + QStringLiteral(" — ") +
                              QString::fromStdString(item.name));
        auto* form = new QFormLayout(&dialog);
        auto* reload = new QLineEdit(hx(item.reload), &dialog);
        auto* counter = new QLineEdit(hx(item.counter), &dialog);
        auto* control = new QLineEdit(hx(item.control), &dialog);
        auto* enabled = new QCheckBox(&dialog);
        enabled->setChecked(item.enabled);
        form->addRow(ui("Reload"), reload);
        form->addRow(ui("Counter"), counter);
        form->addRow(ui("Control"), control);
        form->addRow(ui("Enabled"), enabled);
        auto* buttons =
            new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        form->addRow(buttons);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted || !available() || window_.observation().running ||
            window_.serial_connected())
            return;
        const auto r = address_of(reload->text()), c = address_of(counter->text()),
                   flags = address_of(control->text());
        window_.runtime_.call([row, r, c, flags, on = enabled->isChecked()](Session& session) {
            const bool ext = row >= 3;
            session.machine().debug_edit_timer(ext, unsigned(ext ? row - 3 : row), r, c, flags, on);
        });
        refresh();
    } catch (const std::exception& error) {
        window_.report_error(QString::fromUtf8(error.what()));
    }
}
void DebugWorkspace::set_trace() {
    if (!available() || window_.serial_connected())
        return;
    const bool instructions = capture_instructions_->isChecked(),
               ports = capture_ports_->isChecked();
    window_.runtime_.call([instructions, ports](Session& session) {
        session.machine().configure_trace(instructions, ports);
    });
    refresh();
}
void DebugWorkspace::run_test() {
    if (!available() || test_ || window_.serial_connected())
        return;
    try {
        window_.set_running(false);
        const auto source = script_->toPlainText().toStdString();
        auto copy = window_.runtime_.call([](Session& session) {
            if (session.machine().serial_attached() ||
                (session.machine().usb() && session.machine().usb()->attached()))
                throw Fault("Disconnect communication links before running an isolated test");
            return session.fork();
        });
        cancelled_ = std::make_shared<std::atomic_bool>(false);
        test_.emplace(std::async(
            std::launch::async, [copy = std::move(copy), source, flag = cancelled_]() mutable {
                return run_debug_test(copy, source, [flag] { return flag->load(); });
            }));
        test_result_->setText(ui("Running test…"));
        update_available();
    } catch (const std::exception& error) {
        test_result_->setText(QString::fromUtf8(error.what()));
    }
}
void DebugWorkspace::refresh() {
    using namespace std::chrono_literals;
    if (test_ && test_->wait_for(0ms) == std::future_status::ready) {
        try {
            const auto result = test_->get();
            test_result_->setText(ui("%1 — line %2, %3 assertions\n%4")
                                      .arg(result.passed      ? ui("Passed")
                                           : result.cancelled ? ui("Cancelled")
                                                              : ui("Failed"),
                                           dec(result.line), dec(result.assertions),
                                           QString::fromStdString(result.message)));
        } catch (const std::exception& error) {
            test_result_->setText(QString::fromUtf8(error.what()));
        }
        test_.reset();
        cancelled_.reset();
        update_available();
    }
    if (!available())
        return;
    const auto observed = window_.observation();
    basic_controls_->setEnabled(!observed.running && !window_.serial_connected());
    edit_timer_->setEnabled(!observed.running && !window_.serial_connected());
    edit_port_->setEnabled(!observed.running && !window_.serial_connected());
    freeze_controls_->setEnabled(!observed.running && !window_.serial_connected());
    edit_variable_->setEnabled(!observed.running && !window_.serial_connected() &&
                               variable_table_->rowCount() == 26);
    if (observed.cpu.cycles < cycle_origin_)
        cycle_origin_ = observed.cpu.cycles;
    if (control_->isVisible())
        control_state_->setText(QStringLiteral("PC  %1    PR  %2\n%3: %4")
                                    .arg(hx(observed.cpu.pc), hx(observed.cpu.pr), ui("Cycles"),
                                         dec(observed.cpu.cycles - cycle_origin_)));
    try {
        if (freezes_->isVisible()) {
            const auto points = window_.runtime_.call(
                [](Session& session) { return session.machine().debug_freezes(); });
            freeze_table_->setRowCount(int(points.size()));
            for (std::size_t i = 0; i < points.size(); ++i)
                set_row(freeze_table_, int(i),
                        {QString::fromStdString(points[i].target), hx(points[i].value)});
        }
        if (timers_->isVisible() || ports_->isVisible() || misc_->isVisible()) {
            const auto hw = window_.runtime_.call(
                [](Session& session) { return session.machine().inspect_hardware(); });
            if (timers_->isVisible()) {
                rtc_->setText(QStringLiteral("RTC  RCR1 %1  RCR2 %2  %3 %4")
                                  .arg(hx(hw.rtc_control1), hx(hw.rtc_control2), ui("Deadline"),
                                       dec(hw.rtc_deadline)));
                timer_table_->setRowCount(int(hw.timers.size()));
                for (std::size_t i = 0; i < hw.timers.size(); ++i) {
                    const auto& t = hw.timers[i];
                    set_row(timer_table_, int(i),
                            {QString::fromStdString(t.name), t.enabled ? ui("Yes") : ui("No"),
                             hx(t.counter), hx(t.reload), hx(t.control), dec(t.divisor),
                             t.enabled ? dec(t.deadline) : QStringLiteral("—")});
                }
            }
            if (ports_->isVisible()) {
                const auto editable = window_.runtime_.call(
                    [](Session& session) { return session.machine().debug_editable_ports(); });
                editable_port_table_->setRowCount(int(editable.size()));
                for (std::size_t i = 0; i < editable.size(); ++i) {
                    const auto& port = editable[i];
                    set_row(editable_port_table_, int(i),
                            {QString::fromStdString(port.name), hx(port.address), dec(port.width),
                             hx(port.value, int(port.width * 2))});
                }
                port_table_->setRowCount(int(hw.latched_ports.size()));
                for (std::size_t i = 0; i < hw.latched_ports.size(); ++i)
                    set_row(port_table_, int(i),
                            {hx(hw.latched_ports[i].address), hx(hw.latched_ports[i].value)});
            }
            if (misc_->isVisible()) {
                QString state =
                    QStringLiteral("%1: %2\nMMU: %3\nLCD: %4\n%5: %6\nADC: %7\nUSB: %8\nSCIF: %9 "
                                   "baud\nRX: %10   TX: %11\n%12: %13\n%14: %15")
                        .arg(ui("Deep standby"), observed.deep_standby ? ui("Yes") : ui("No"),
                             hw.mmu_enabled ? ui("Enabled") : ui("Disabled"),
                             observed.lcd_enabled ? ui("Enabled") : ui("Disabled"),
                             ui("LCD writes"), dec(hw.lcd_writes),
                             hw.adc_pending ? ui("Pending") : ui("Idle"),
                             hw.usb_attached ? ui("Connected") : ui("Disconnected"),
                             dec(hw.serial_baud), dec(hw.serial_incoming), dec(hw.serial_outgoing),
                             ui("Pending interrupts"), dec(hw.pending_interrupts.size()),
                             ui("Unknown MMIO addresses"), dec(hw.unknown_ports.size()));
                for (const auto& [event, level] : hw.pending_interrupts)
                    state += QStringLiteral("\nIRQ %1  %2").arg(hx(event), dec(level));
                misc_state_->setText(state);
            }
        }
        if (stack_->isVisible()) {
            const auto [words, calls] = window_.runtime_.call([](Session& session) {
                const auto& machine = session.machine();
                return std::pair{debug_stack(machine), machine.inspect_call_stack()};
            });
            {
                const QSignalBlocker blocker(capture_calls_);
                capture_calls_->setChecked(calls.enabled);
            }
            call_state_->setText(calls.enabled
                                     ? ui("%1 observed frames, %2 discontinuities, %3 dropped")
                                           .arg(dec(calls.frames.size()),
                                                dec(calls.discontinuities), dec(calls.dropped))
                                     : ui("Enable capture to follow native calls and returns."));
            call_table_->setRowCount(int(calls.frames.size()));
            for (std::size_t i = 0; i < calls.frames.size(); ++i) {
                const auto& frame = calls.frames[calls.frames.size() - i - 1];
                set_row(call_table_, int(i),
                        {frame.kind == CallFrameKind::call        ? ui("Call")
                         : frame.kind == CallFrameKind::interrupt ? ui("Interrupt")
                                                                  : ui("Exception"),
                         hx(frame.site), hx(frame.target), hx(frame.return_pc), hx(frame.sp)});
            }
            stack_state_->setText(QStringLiteral("R15 (SP)  %1\nPR  %2    SPC  %3\n%4")
                                      .arg(hx(observed.cpu.r[15]), hx(observed.cpu.pr),
                                           hx(observed.cpu.spc),
                                           ui("Call history starts when capture is enabled.")));
            stack_table_->setRowCount(int(words.size()));
            for (std::size_t i = 0; i < words.size(); ++i)
                set_row(stack_table_, int(i), {hx(words[i].address), hx(words[i].value)});
        }
        if (trace_->isVisible() || ports_->isVisible()) {
            const auto data = window_.runtime_.call(
                [](Session& session) { return session.machine().inspect_trace(); });
            {
                const QSignalBlocker a(capture_instructions_), b(capture_ports_);
                capture_instructions_->setChecked(data.instructions_enabled);
                capture_ports_->setChecked(data.ports_enabled);
            }
            const auto summary = [](std::size_t size, u64 dropped) {
                return ui("%1 records, %2 overwritten").arg(dec(size), dec(dropped));
            };
            if (trace_->isVisible()) {
                trace_state_->setText(summary(data.instructions.size(), data.instructions_dropped));
                QString text;
                for (const auto& t :
                     std::span(data.instructions)
                         .last(std::min<std::size_t>(512, data.instructions.size())))
                    text += dec(t.cycle).rightJustified(10) + QStringLiteral("  ") + hx(t.pc) +
                            QStringLiteral("  ") + hx(t.opcode, 4) + QStringLiteral("  ") +
                            QString::fromStdString(disassemble_sh(t.pc, t.opcode)) +
                            QLatin1Char('\n');
                update_text(instruction_log_, text);
            }
            if (ports_->isVisible()) {
                port_state_->setText(summary(data.ports.size(), data.ports_dropped));
                QString text;
                for (const auto& t :
                     std::span(data.ports).last(std::min<std::size_t>(512, data.ports.size())))
                    text += dec(t.cycle).rightJustified(10) + QStringLiteral("  ") + hx(t.pc) +
                            (t.write ? QStringLiteral("  W ") : QStringLiteral("  R ")) +
                            hx(t.address) + QStringLiteral("  ") + hx(t.value, int(t.width * 2)) +
                            QLatin1Char('\n');
                update_text(port_log_, text);
            }
        }
        if (basic_->isVisible())
            refresh_basic();
        if (variables_->isVisible()) {
            const auto values = window_.runtime_.call(
                [](Session& session) { return inspect_basic_scalars(session.machine()); });
            variable_state_->setText(values.empty() ? ui("Native variable layout not recognized")
                                                    : ui("Native BASIC real scalars (A–Z)"));
            variable_table_->setRowCount(int(values.size()));
            edit_variable_->setEnabled(!observed.running && !window_.serial_connected() &&
                                       values.size() == 26);
            for (std::size_t i = 0; i < values.size(); ++i) {
                const auto& scalar = values[i];
                set_row(variable_table_, int(i),
                        {QString(QChar::fromLatin1(scalar.name)), hx(scalar.address),
                         scalar.value         ? QString::fromStdString(*scalar.value)
                         : scalar.initialized ? ui("Unsupported record")
                                              : ui("Uninitialized")});
            }
        }
        if (symbols_->isVisible()) {
            const auto values = window_.runtime_.call([entries = symbol_list_](Session& session) {
                std::vector<std::optional<u32>> result;
                for (const auto& item : entries) {
                    try {
                        result.emplace_back(session.machine().peek(item.address, item.width));
                    } catch (const Fault&) {
                        result.emplace_back();
                    }
                }
                return result;
            });
            symbol_table_->setRowCount(int(symbol_list_.size()));
            for (std::size_t i = 0; i < symbol_list_.size(); ++i) {
                const auto& s = symbol_list_[i];
                set_row(symbol_table_, int(i),
                        {QString::fromStdString(s.name), hx(s.address), dec(s.width),
                         values[i] ? hx(*values[i], int(s.width * 2)) : QStringLiteral("—")});
            }
        }
    } catch (const std::exception& error) {
        if (misc_->isVisible())
            misc_state_->setText(QString::fromUtf8(error.what()));
    }
}

void DebugWorkspace::add_memory(bool visual, u32 address) {
    if (!available())
        return;
    if (extra_.size() >= 12) {
        window_.report_error(ui("Close an additional memory view first."));
        return;
    }
    auto* panel = new QDockWidget(&window_);
    panel->setAttribute(Qt::WA_DeleteOnClose);
    panel->setObjectName(QStringLiteral("debug-extra-memory-%1").arg(++next_view_));
    panel->setWindowTitle(ui(visual ? "Memory visualizer" : "Memory view") +
                          QStringLiteral(" %1").arg(next_view_));
    window_.addDockWidget(Qt::RightDockWidgetArea, panel);
    if (!extra_.empty() && extra_.back())
        window_.tabifyDockWidget(extra_.back(), panel);
    extra_.push_back(panel);
    // The main window owns the docks. Remove the non-owning entry synchronously
    // on destruction; the member timer is a context that dies with this workspace.
    QObject::connect(panel, &QObject::destroyed, &timer_,
                     [this, panel] { std::erase(extra_, panel); });
    auto* layout = page(panel);
    auto* fields = new QHBoxLayout;
    layout->addLayout(fields);
    auto* location = new QLineEdit(hx(address));
    location->setObjectName(QStringLiteral("debug-extra-address"));
    fields->addWidget(location, 1);
    auto* count = new QSpinBox;
    count->setRange(1, visual ? 512 : 4096);
    count->setValue(visual ? 128 : 256);
    fields->addWidget(count);
    auto* read = button(fields, "Read", "debug-extra-read");
    auto* status = label(layout);
    if (visual) {
        auto* height = new QSpinBox;
        height->setRange(1, 512);
        height->setValue(64);
        fields->insertWidget(2, height);
        auto* format = new QComboBox;
        format->addItems({QStringLiteral("1 bpp MSB"), QStringLiteral("1 bpp LSB"),
                          QStringLiteral("8 bpp Gray"), QStringLiteral("RGB565 BE")});
        fields->insertWidget(3, format);
        auto* scroll = new QScrollArea;
        auto* image = new QLabel;
        image->setObjectName(QStringLiteral("debug-memory-image"));
        image->setAlignment(Qt::AlignCenter);
        scroll->setWidget(image);
        scroll->setWidgetResizable(true);
        layout->addWidget(scroll, 1);
        auto* live = caption(new QCheckBox, "Live refresh");
        layout->addWidget(live);
        const auto render = [this, location, count, height, format, image, status] {
            if (!available())
                return;
            try {
                const auto start = address_of(location->text());
                const int w = count->value(), h = height->value(), mode = format->currentIndex();
                const auto stride = std::size_t(mode < 2 ? (w + 7) / 8 : mode == 2 ? w : w * 2);
                const auto bytes = window_.runtime_.call(
                    [start, size = stride * std::size_t(h)](Session& session) {
                        return debug_read_array(session.machine(), start, size);
                    });
                QImage bitmap(w, h, QImage::Format_RGB32);
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) {
                        const auto base = std::size_t(y) * stride;
                        if (mode < 2) {
                            const auto bit = (bytes[base + std::size_t(x / 8)] >>
                                              (mode == 0 ? 7 - x % 8 : x % 8)) &
                                             1;
                            bitmap.setPixel(x, y, bit ? qRgb(0, 0, 0) : qRgb(255, 255, 255));
                        } else if (mode == 2) {
                            const auto value = bytes[base + std::size_t(x)];
                            bitmap.setPixel(x, y, qRgb(value, value, value));
                        } else {
                            const auto i = base + std::size_t(x) * 2;
                            const auto pixel = unsigned(bytes[i]) * 256u + bytes[i + 1];
                            bitmap.setPixel(x, y,
                                            qRgb(int((pixel >> 11) * 255 / 31),
                                                 int(((pixel >> 5) & 63) * 255 / 63),
                                                 int((pixel & 31) * 255 / 31)));
                        }
                    }
                image->setPixmap(QPixmap::fromImage(
                    bitmap.scaled(w * 2, h * 2, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
                status->setText(ui("%1 bytes").arg(dec(bytes.size())));
            } catch (const std::exception& error) {
                image->clear();
                status->setText(QString::fromUtf8(error.what()));
            }
        };
        QObject::connect(read, &QPushButton::clicked, panel, render);
        QObject::connect(&timer_, &QTimer::timeout, panel, [panel, live, render] {
            if (panel->isVisible() && live->isChecked())
                render();
        });
    } else {
        auto* output = text_view(layout, "debug-extra-memory-view");
        auto* search_row = new QHBoxLayout;
        layout->addLayout(search_row);
        auto* pattern = placeholder(new QLineEdit, "Hex bytes or text");
        auto* search_mode = new QComboBox;
        search_mode->addItems({QStringLiteral("HEX"), QStringLiteral("UTF-8")});
        auto* range = new QSpinBox;
        range->setRange(1, 4 * 1024 * 1024);
        range->setValue(4096);
        search_row->addWidget(pattern, 1);
        search_row->addWidget(search_mode);
        search_row->addWidget(range);
        auto* search = button(search_row, "Search");
        auto* write = button(search_row, "Write RAM");
        const auto inspect = [this, location, count, output, status] {
            if (!available())
                return;
            try {
                const auto start = address_of(location->text());
                const auto bytes = window_.runtime_.call(
                    [start, size = std::size_t(count->value())](Session& session) {
                        return debug_read_array(session.machine(), start, size);
                    });
                output->setPlainText(dump(start, bytes));
                status->setText(ui("%1 bytes").arg(dec(bytes.size())));
            } catch (const std::exception& error) {
                output->clear();
                status->setText(QString::fromUtf8(error.what()));
            }
        };
        QObject::connect(read, &QPushButton::clicked, panel, inspect);
        QObject::connect(location, &QLineEdit::returnPressed, panel, inspect);
        QObject::connect(
            search, &QPushButton::clicked, panel,
            [this, location, pattern, range, search_mode, output, status] {
                if (!available())
                    return;
                try {
                    const auto start = address_of(location->text());
                    const auto utf8 = pattern->text().toUtf8();
                    auto bytes = search_mode->currentIndex() == 0
                                     ? parse_bytes(pattern->text())
                                     : std::vector<u8>(utf8.begin(), utf8.end());
                    const auto matches =
                        window_.runtime_.call([start, size = std::size_t(range->value()),
                                               bytes = std::move(bytes)](Session& session) {
                            return debug_search_array(session.machine(), start, size, bytes);
                        });
                    QString text;
                    for (auto hit : matches)
                        text += hx(hit) + QLatin1Char('\n');
                    output->setPlainText(text);
                    status->setText(ui("%1 matches (up to 256)").arg(dec(matches.size())));
                } catch (const std::exception& error) {
                    status->setText(QString::fromUtf8(error.what()));
                }
            });
        QObject::connect(
            write, &QPushButton::clicked, panel, [this, location, pattern, inspect, status] {
                if (!available() || window_.serial_connected())
                    return;
                try {
                    const auto start = address_of(location->text());
                    const auto bytes = parse_bytes(pattern->text());
                    if (QMessageBox::question(&window_, ui("Write RAM"),
                                              ui("Replace the specified bytes in virtual RAM?")) !=
                        QMessageBox::Yes)
                        return;
                    window_.set_running(false);
                    window_.runtime_.call([start, bytes](Session& session) {
                        session.machine().debug_write_array(start, bytes);
                    });
                    inspect();
                } catch (const std::exception& error) {
                    status->setText(QString::fromUtf8(error.what()));
                }
            });
    }
    panel->show();
    panel->raise();
    read->click();
}
} // namespace emu98::desktop

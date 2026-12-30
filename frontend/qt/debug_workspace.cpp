#include "validated_input.hpp"
#include "resource_library.hpp"
#include "debug_workspace.hpp"
#include "python_project.hpp"
#include "guest_task.hpp"
#include "macro_script.hpp"
#include "workbench.hpp"
#include "localization.hpp"
#include "emu98/disassembly.hpp"

#include <QAction>
#include <QApplication>
#include <QAbstractTableModel>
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
#include <QGridLayout>
#include <QSplitter>
#include <QStyle>
#include <QPalette>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTextBlock>
#include <QPushButton>
#include <QScrollArea>
#include <QScopeGuard>
#include <QSignalBlocker>
#include <QItemSelectionModel>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableView>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <chrono>
#include <limits>
#include <sstream>

namespace emu98::desktop {
namespace {
// Theme-aware highlight, with bold text as a second cue.
QBrush changed_value_brush() {
    const auto palette = QApplication::palette();
    const auto base = palette.color(QPalette::Base);
    const auto accent = palette.color(QPalette::Highlight);
    return QBrush(QColor((base.red() * 3 + accent.red()) / 4,
                         (base.green() * 3 + accent.green()) / 4,
                         (base.blue() * 3 + accent.blue()) / 4));
}
void mark_value(QTableWidgetItem* item, bool changed) {
    item->setBackground(changed ? changed_value_brush() : QBrush{});
    auto font = item->font();
    font.setBold(changed);
    item->setFont(font);
}
} // namespace
// A model/view grid keeps large native matrices cheap to inspect. Only cells
// requested by Qt are formatted, and changes of values preserve selection.
class ArrayGridModel final : public QAbstractTableModel {
  public:
    explicit ArrayGridModel(QObject* parent) : QAbstractTableModel(parent) {}
    const std::optional<BasicArray>& array() const {
        return array_;
    }
    int rowCount(const QModelIndex& parent = {}) const override {
        return parent.isValid() || !array_ ? 0 : int(array_->info.rows);
    }
    int columnCount(const QModelIndex& parent = {}) const override {
        return parent.isValid() || !array_ ? 0 : int(array_->info.columns);
    }
    QVariant headerData(int section, Qt::Orientation, int role) const override {
        return role == Qt::DisplayRole ? QVariant(section + 1) : QVariant{};
    }
    const BasicArrayCell* cell(const QModelIndex& index) const {
        if (!array_ || !index.isValid() || index.row() < 0 || index.column() < 0 ||
            index.row() >= rowCount() || index.column() >= columnCount())
            return nullptr;
        return &array_->cells[std::size_t(index.row()) * array_->info.columns +
                              std::size_t(index.column())];
    }
    QVariant data(const QModelIndex& index, int role) const override {
        const auto* value = cell(index);
        if (!value)
            return {};
        if (role == Qt::TextAlignmentRole)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        const auto pos =
            std::size_t(index.row()) * array_->info.columns + std::size_t(index.column());
        const bool changed = pos < changed_.size() && changed_[pos];
        if (role == Qt::BackgroundRole && changed)
            return changed_value_brush();
        if (role == Qt::FontRole && changed) {
            auto font = QApplication::font();
            font.setBold(true);
            return font;
        }
        if (role != Qt::DisplayRole && role != Qt::ToolTipRole)
            return {};
        if (!value->real)
            return role == Qt::ToolTipRole ? ui("Unsupported record") : QStringLiteral("-");
        if (!value->imaginary)
            return QString::fromStdString(*value->real);
        const auto& imag = *value->imaginary;
        return QString::fromStdString(
            *value->real + (imag.starts_with('-') ? " - " + imag.substr(1) : " + " + imag) + "i");
    }
    void replace(std::optional<BasicArray> next) {
        if (array_ == next)
            return;
        if (array_ && next && array_->info == next->info) {
            changed_.assign(next->cells.size(), false);
            for (std::size_t i = 0; i < next->cells.size(); ++i)
                changed_[i] = array_->cells[i] != next->cells[i];
            array_ = std::move(next);
            emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1));
        } else {
            beginResetModel();
            changed_.clear();
            array_ = std::move(next);
            endResetModel();
        }
    }

  private:
    std::optional<BasicArray> array_;
    std::vector<bool> changed_;
};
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
// A form keeps labels, values and accessible names independent, so long
// translations and platform font metrics do not turn a status into a sentence.
QFormLayout* form(QBoxLayout* layout) {
    auto* result = new QFormLayout;
    result->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    result->setRowWrapPolicy(QFormLayout::WrapLongRows);
    layout->addLayout(result);
    return result;
}
QLabel* field(QFormLayout* form_layout, const char* title, const char* name = nullptr) {
    auto* key = caption(new QLabel, title);
    auto* value = new QLabel(QStringLiteral("-"));
    value->setTextFormat(Qt::PlainText);
    value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    value->setWordWrap(true);
    if (name)
        value->setObjectName(QString::fromLatin1(name));
    key->setBuddy(value);
    form_layout->addRow(key, value);
    return value;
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
    if (view->toPlainText() == text)
        return;
    auto* vertical = view->verticalScrollBar();
    const int x = view->horizontalScrollBar()->value();
    const int top = vertical->value();
    const bool follow = top == vertical->maximum() && !view->textCursor().hasSelection();
    // Keep a stable reading window even when an entire ring has rolled
    // over between two polls. Scrolling to the end resumes live updates.
    if (!follow && !text.isEmpty()) {
        const auto previous = view->document()->findBlockByNumber(top).text();
        if (!previous.isEmpty() && !text.contains(previous))
            return;
        if (view->textCursor().hasSelection())
            return;
        view->setPlainText(text);
        vertical->setValue(int(QStringView(text).left(text.indexOf(previous)).count('\n')));
    } else {
        view->setPlainText(text);
        vertical->setValue(vertical->maximum());
    }
    view->horizontalScrollBar()->setValue(x);
}
} // namespace

QDockWidget* DebugWorkspace::dock(const char* title, const char* name) {
    auto* result = caption(new QDockWidget(&window_), title);
    result->setObjectName(QString::fromLatin1(name));
    window_.addDockWidget(Qt::RightDockWidgetArea, result);
    result->hide();
    docks_.push_back(result);
    windows_menu_->addAction(result->toggleViewAction());
    return result;
}
QString python_scope_name(const PythonVariable& var, bool include_owner) {
    auto scope = [&] {
        switch (var.scope) {
        case PythonScope::global:
            return ui("Global");
        case PythonScope::parameter:
            return ui("Parameter");
        case PythonScope::cell:
            return ui("Captured local");
        case PythonScope::closure:
            return var.owner.empty() ? ui("Closure")
                                     : ui("Closure (%1)").arg(QString::fromStdString(var.owner));
        default:
            return ui("Local");
        }
    }();
    if (include_owner && !var.owner.empty() && var.scope != PythonScope::closure)
        return scope + " (" + QString::fromStdString(var.owner) + ")";
    return scope;
}

DebugWorkspace::DebugWorkspace(CalculatorWindow& window) : window_(window) {
    menu_ = caption(new QMenu(&window_), "&Debug");
    menu_->setObjectName(QStringLiteral("debug-menu"));
    const auto* view = window_.findChild<QMenu*>(QStringLiteral("view-menu"));
    window_.menuBar()->insertMenu(view->menuAction(), menu_);
    menu_->addAction(window_.run_action_);
    menu_->addAction(window_.step_action_);
    caption(menu_->addAction(QString{}, &window_, [this] { window_.debug_step_over(); }),
            "Step over");
    caption(menu_->addAction(QString{}, &window_, [this] { window_.debug_step_out(); }),
            "Step out");
    menu_->addSeparator();
    windows_menu_ = caption(menu_->addMenu(QString{}), "Debug windows");
    windows_menu_->setObjectName(QStringLiteral("debug-windows-menu"));
    control_ = dock("Debug control", "debug-control-dock");
    auto* controls = page(control_);
    auto* cpu_fields = form(controls);
    control_pc_ = field(cpu_fields, "PC", "debug-control-pc");
    control_pr_ = field(cpu_fields, "PR", "debug-control-pr");
    control_cycles_ = field(cpu_fields, "Cycles", "debug-control-cycles");
    auto* action_row = new QHBoxLayout;
    controls->addLayout(action_row);
    for (auto* action : {window_.run_action_, window_.step_action_, window_.reset_action_}) {
        auto* item = new QToolButton;
        item->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        item->setDefaultAction(action);
        action_row->addWidget(item);
    }
    auto* over = button(action_row, "Step over");
    auto* out = button(action_row, "Step out");
    QObject::connect(over, &QPushButton::clicked, &window_, [this] { window_.debug_step_over(); });
    QObject::connect(out, &QPushButton::clicked, &window_, [this] { window_.debug_step_out(); });
    auto* target_row = new QHBoxLayout;
    controls->addLayout(target_row);
    auto* address_input = new QLineEdit(QStringLiteral("A0000000"));
    target_row->addWidget(address_input, 1);
    auto* run = button(target_row, "Run to address");
    auto* zero = button(target_row, "Zero cycle counter");
    QObject::connect(run, &QPushButton::clicked, &window_, [this, address_input] {
        if (!available())
            return;
        try {
            window_.debug_run_to(address_of(address_input->text()));
        } catch (const std::exception& error) {
            window_.report_error(localized_error(error.what()));
        }
    });
    QObject::connect(zero, &QPushButton::clicked, &window_, [this] {
        cycle_origin_ = window_.observation().cpu.cycles;
        refresh();
    });
    controls->addStretch();
    for (auto* existing :
         {window_.registers_dock_, window_.disassembly_dock_, window_.memory_dock_})
        windows_menu_->addAction(existing->toggleViewAction());
    timers_ = dock("Timers", "debug-timers-dock");
    auto* timers_layout = page(timers_);
    auto* rtc_fields = form(timers_layout);
    rtc_control1_ = field(rtc_fields, "RTC RCR1", "debug-rtc-rcr1");
    rtc_control2_ = field(rtc_fields, "RTC RCR2", "debug-rtc-rcr2");
    rtc_deadline_ = field(rtc_fields, "Deadline", "debug-rtc-deadline");
    timer_table_ = table(timers_layout, "debug-timer-table",
                         {ui("Timer"), ui("Enabled"), ui("Counter"), ui("Reload"), ui("Control"),
                          ui("Divisor"), ui("Deadline")});
    edit_timer_ = button(timers_layout, "Edit selected timer…", "debug-edit-timer");
    QObject::connect(edit_timer_, &QPushButton::clicked, &window_, [this] { edit_timer(); });
    QObject::connect(timer_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int, int) { edit_timer(); });
    windows_menu_->addAction(window_.breakpoints_dock_->toggleViewAction());
    windows_menu_->addAction(window_.watchpoints_dock_->toggleViewAction());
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
    auto* clear_ports = button(port_controls, "Clear trace", "clear-port-trace");
    auto* port_fields = form(trace_layout);
    port_count_ = field(port_fields, "Records");
    port_dropped_ = field(port_fields, "Overwritten");
    port_log_ = text_view(trace_layout, "debug-port-trace");
    tabs->addTab(port_trace, ui("Access trace"));
    QObject::connect(capture_ports_, &QCheckBox::toggled, &window_, [this] { set_trace(); });
    QObject::connect(clear_ports, &QPushButton::clicked, &window_, [this] {
        if (available())
            window_.runtime_.call([](Session& session) { session.machine().clear_port_trace(); });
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
                window_.report_error(localized_error(error.what()));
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
            window_.report_error(localized_error(error.what()));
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
    auto* variable_dock_layout = page(variables_);
    variable_tabs_ = new QTabWidget;
    variable_tabs_->setObjectName(QStringLiteral("debug-variable-tabs"));
    variable_dock_layout->addWidget(variable_tabs_, 1);
    auto* scalar_page = new QWidget;
    auto* variable_layout = new QVBoxLayout(scalar_page);
    variable_layout->setContentsMargins(0, 4, 0, 0);
    variable_tabs_->addTab(scalar_page, ui("Scalars"));
    variable_state_ = label(variable_layout);
    variable_table_ = table(variable_layout, "debug-variable-table",
                            {ui("Name"), ui("Type"), ui("Value"), ui("Address")});
    variable_table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    variable_table_->horizontalHeader()->setStretchLastSection(false);
    variable_table_->setColumnHidden(3, true);
    auto* variable_actions = new QHBoxLayout;
    variable_layout->addLayout(variable_actions);
    edit_variable_ = button(variable_actions, "Edit…", "debug-edit-variable");
    inspect_variable_ = button(variable_actions, "View memory", "debug-variable-memory");
    QObject::connect(edit_variable_, &QPushButton::clicked, &window_, [this] { edit_variable(); });
    QObject::connect(inspect_variable_, &QPushButton::clicked, &window_, [this] {
        if (const auto* item = variable_table_->item(variable_table_->currentRow(), 3))
            add_memory(false, address_of(item->text()));
    });
    QObject::connect(variable_table_, &QTableWidget::itemSelectionChanged, &window_,
                     [this] { update_variable_actions(); });
    QObject::connect(variable_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int, int) { edit_variable(); });
    auto* array_page = new QWidget;
    auto* array_layout = new QVBoxLayout(array_page);
    array_layout->setContentsMargins(0, 4, 0, 0);
    variable_tabs_->addTab(array_page, ui("Lists and matrices"));
    array_state_ = label(array_layout);
    array_state_->hide();
    auto* array_split = new QSplitter(Qt::Vertical);
    array_layout->addWidget(array_split, 1);
    auto* catalog_page = new QWidget;
    auto* catalog_layout = new QVBoxLayout(catalog_page);
    catalog_layout->setContentsMargins(0, 0, 0, 0);
    array_catalog_ = table(catalog_layout, "debug-array-catalog",
                           {ui("Name"), ui("List file"), ui("Rows"), ui("Columns"), ui("Type")});
    array_catalog_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    array_catalog_->horizontalHeader()->setStretchLastSection(false);
    array_split->addWidget(catalog_page);
    array_grid_ = new QTableView;
    array_grid_->setObjectName(QStringLiteral("debug-array-grid"));
    array_model_ = new ArrayGridModel(array_grid_);
    array_grid_->setModel(array_model_);
    array_grid_->setAlternatingRowColors(true);
    array_grid_->setSelectionMode(QAbstractItemView::SingleSelection);
    array_grid_->setSelectionBehavior(QAbstractItemView::SelectItems);
    array_grid_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    array_grid_->horizontalHeader()->setDefaultSectionSize(110);
    array_grid_->verticalHeader()->setDefaultSectionSize(23);
    array_split->addWidget(array_grid_);
    array_split->setStretchFactor(0, 1);
    array_split->setStretchFactor(1, 2);
    array_split->setChildrenCollapsible(false);
    edit_array_ = button(array_layout, "Edit cell…", "debug-array-edit");
    QObject::connect(edit_array_, &QPushButton::clicked, &window_, [this] { edit_array_cell(); });
    QObject::connect(array_grid_, &QTableView::doubleClicked, &window_,
                     [this](const QModelIndex&) { edit_array_cell(); });
    QObject::connect(array_grid_->selectionModel(), &QItemSelectionModel::currentChanged, &window_,
                     [this] { update_array_actions(); });
    QObject::connect(array_catalog_, &QTableWidget::itemSelectionChanged, &window_,
                     [this] { refresh(); });
    auto* string_page = new QWidget;
    auto* string_layout = new QVBoxLayout(string_page);
    string_layout->setContentsMargins(0, 4, 0, 0);
    variable_tabs_->addTab(string_page, ui("Strings"));
    string_state_ = label(string_layout);
    string_table_ =
        table(string_layout, "debug-string-table", {ui("Name"), ui("Bytes"), ui("Value")});
    string_table_->horizontalHeader()->setStretchLastSection(false);
    string_table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    string_table_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    string_table_->setTextElideMode(Qt::ElideNone);
    string_table_->setWordWrap(false);
    edit_string_ = button(string_layout, "Edit…", "debug-string-edit");
    QObject::connect(edit_string_, &QPushButton::clicked, &window_, [this] { edit_string(); });
    QObject::connect(string_table_, &QTableWidget::itemSelectionChanged, &window_,
                     [this] { update_string_actions(); });
    QObject::connect(string_table_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int, int) { edit_string(); });
    QObject::connect(variable_tabs_, &QTabWidget::currentChanged, &window_, [this] { refresh(); });
    basic_ = dock("BASIC debugger", "debug-basic-dock");
    auto* basic_layout = page(basic_);
    auto* session_row = new QHBoxLayout;
    basic_layout->addLayout(session_row);
    basic_enable_ = caption(new QCheckBox, "Enable BASIC debugging");
    basic_enable_->setObjectName(QStringLiteral("debug-basic-enable"));
    session_row->addWidget(basic_enable_, 1);
    basic_pause_ = button(session_row, "Pause", "debug-basic-pause");
    auto* basic_status = form(basic_layout);
    basic_state_ = field(basic_status, "Status", "debug-basic-status");
    basic_current_program_ = field(basic_status, "Program", "debug-basic-current-program");
    basic_current_line_ = field(basic_status, "Line", "debug-basic-current-line");
    auto* program_form = form(basic_layout);
    basic_programs_ = new QComboBox;
    basic_programs_->setObjectName(QStringLiteral("debug-basic-program"));
    auto* program_label = caption(new QLabel, "Program");
    program_label->setBuddy(basic_programs_);
    program_form->addRow(program_label, basic_programs_);
    // A user-resizable source/call stack split, with offsets available via
    // tooltips rather than permanently consuming the narrow dock's width.
    auto* split = new QSplitter(Qt::Vertical);
    split->setObjectName(QStringLiteral("debug-basic-splitter"));
    basic_layout->addWidget(split, 1);
    auto* source_page = new QWidget;
    auto* source_layout = new QVBoxLayout(source_page);
    source_layout->setContentsMargins(0, 0, 0, 0);
    basic_table_ = table(source_layout, "debug-basic-source",
                         {ui("Breakpoint"), ui("Line"), ui("Offset"), ui("Source")});
    basic_table_->setColumnHidden(2, true);
    // Long native statements should be readable, rather than clipped to
    // the current dock width. Size once for each selected source and let
    // the user scroll horizontally or resize the source column.
    basic_table_->horizontalHeader()->setStretchLastSection(false);
    basic_table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    basic_table_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    basic_table_->setTextElideMode(Qt::ElideNone);
    basic_table_->setWordWrap(false);
    basic_table_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    basic_table_->setAlternatingRowColors(false);
    auto* find_row = new QHBoxLayout;
    source_layout->insertLayout(0, find_row);
    basic_find_ = placeholder(new QLineEdit, "Find in source");
    basic_find_->setObjectName(QStringLiteral("debug-basic-find"));
    basic_find_->setClearButtonEnabled(true);
    find_row->addWidget(basic_find_, 1);
    basic_find_prev_ = new QPushButton(QStringLiteral("↑"));
    basic_find_next_ = new QPushButton(QStringLiteral("↓"));
    basic_find_prev_->setObjectName(QStringLiteral("debug-basic-find-prev"));
    basic_find_next_->setObjectName(QStringLiteral("debug-basic-find-next"));
    basic_find_prev_->setToolTip(ui("Previous"));
    basic_find_next_->setToolTip(ui("Next"));
    basic_find_prev_->setAccessibleName(ui("Previous"));
    basic_find_next_->setAccessibleName(ui("Next"));
    basic_find_prev_->setMaximumWidth(32);
    basic_find_next_->setMaximumWidth(32);
    find_row->addWidget(basic_find_prev_);
    find_row->addWidget(basic_find_next_);
    basic_find_count_ = label(find_row);
    basic_find_count_->setObjectName(QStringLiteral("debug-basic-find-count"));
    QObject::connect(basic_find_, &QLineEdit::textChanged, &window_, [this] { find_basic(2); });
    QObject::connect(basic_find_, &QLineEdit::returnPressed, &window_, [this] { find_basic(1); });
    QObject::connect(basic_find_prev_, &QPushButton::clicked, &window_, [this] { find_basic(-1); });
    QObject::connect(basic_find_next_, &QPushButton::clicked, &window_, [this] { find_basic(1); });
    find_basic(0);
    auto* source_buttons = new QHBoxLayout;
    source_layout->addLayout(source_buttons);
    basic_toggle_ = button(source_buttons, "Toggle breakpoint", "debug-basic-toggle");
    basic_edit_ = button(source_buttons, "Open in program editor", "debug-basic-editor");
    QObject::connect(basic_edit_, &QPushButton::clicked, &window_, [this] {
        const auto* item = basic_table_->item(basic_table_->currentRow(), 1);
        window_.open_program_editor(basic_programs_->currentText() + QStringLiteral(".g1m"), {},
                                    item ? item->text().toInt() : 0);
    });
    split->addWidget(source_page);
    auto* frame_page = new QWidget;
    auto* frame_layout = new QVBoxLayout(frame_page);
    frame_layout->setContentsMargins(0, 0, 0, 0);
    label(frame_layout, "Call stack");
    basic_frames_ =
        table(frame_layout, "debug-basic-frames", {ui("Program"), ui("Line"), ui("Offset")});
    basic_frames_->setColumnHidden(2, true);
    basic_frames_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    basic_frames_->horizontalHeader()->setStretchLastSection(false);
    split->addWidget(frame_page);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 1);
    split->setChildrenCollapsible(false);
    basic_controls_ = new QWidget;
    auto* basic_buttons = new QGridLayout(basic_controls_);
    basic_buttons->setContentsMargins(0, 0, 0, 0);
    basic_layout->addWidget(basic_controls_);
    const auto step_button = [&](const char* text, const char* name, int row, int column,
                                 int action) {
        auto* result = caption(new QPushButton, text);
        result->setObjectName(QString::fromLatin1(name));
        basic_buttons->addWidget(result, row, column);
        QObject::connect(result, &QPushButton::clicked, &window_,
                         [this, action] { basic_action(action); });
        return result;
    };
    basic_continue_ = step_button("Continue", "debug-basic-continue", 0, 0, 2);
    basic_next_ = step_button("Step into", "debug-basic-next", 0, 1, 3);
    basic_over_ = step_button("Step over", "debug-basic-over", 1, 0, 5);
    basic_out_ = step_button("Step out", "debug-basic-out", 1, 1, 6);
    QObject::connect(basic_enable_, &QCheckBox::clicked, &window_,
                     [this](bool enabled) { basic_action(enabled ? 0 : 1); });
    QObject::connect(basic_pause_, &QPushButton::clicked, &window_, [this] {
        window_.set_running(false);
        refresh();
    });
    QObject::connect(basic_toggle_, &QPushButton::clicked, &window_, [this] { basic_action(4); });
    QObject::connect(basic_table_, &QTableWidget::itemSelectionChanged, &window_, [this] {
        update_basic_actions();
        find_basic(0);
    });
    QObject::connect(basic_table_, &QTableWidget::cellClicked, &window_, [this](int, int col) {
        if (col == 0 && basic_toggle_->isEnabled())
            basic_action(4);
    });
    QObject::connect(basic_frames_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int row, int) {
                         const auto* name = basic_frames_->item(row, 0);
                         const auto* offset = basic_frames_->item(row, 2);
                         if (!name || !offset)
                             return;
                         const auto source_name = name->text();
                         const auto source_offset = offset->text().toUInt();
                         basic_programs_->setCurrentText(source_name);
                         // Saved caller cursors may point inside a statement. Select its start.
                         int target = -1;
                         for (int i = 0; i < basic_table_->rowCount(); ++i)
                             if (basic_table_->item(i, 2)->text().toUInt() <= source_offset)
                                 target = i;
                         if (target >= 0) {
                             basic_table_->selectRow(target);
                             basic_table_->scrollToItem(basic_table_->item(target, 3));
                         }
                     });
    QObject::connect(basic_programs_, &QComboBox::currentTextChanged, &window_,
                     [this] { refresh(); });
    build_python();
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
                             window_.report_error(localized_error(error.what()));
                         }
                     });
    QObject::connect(import_symbols, &QPushButton::clicked, &window_, [this] {
        if (!available())
            return;
        try {
            const auto path = QFileDialog::getOpenFileName(&window_, ui("Import symbols…"),
                                                           file_dialog_directory());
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
            window_.report_error(localized_error(error.what()));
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
    auto* stack_fields = form(stack_layout);
    stack_sp_ = field(stack_fields, "R15 (SP)");
    stack_pr_ = field(stack_fields, "PR");
    stack_spc_ = field(stack_fields, "SPC");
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
    auto* call_fields = form(calls_layout);
    call_count_ = field(call_fields, "Frames");
    call_discontinuities_ = field(call_fields, "Discontinuities");
    call_dropped_ = field(call_fields, "Overwritten");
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
    auto* clear_trace = button(trace_row, "Clear trace", "clear-instruction-trace");
    auto* trace_fields = form(execution_layout);
    trace_count_ = field(trace_fields, "Records");
    trace_dropped_ = field(trace_fields, "Overwritten");
    instruction_log_ = text_view(execution_layout, "debug-instruction-trace");
    QObject::connect(capture_instructions_, &QCheckBox::toggled, &window_, [this] { set_trace(); });
    QObject::connect(clear_trace, &QPushButton::clicked, &window_, [this] {
        if (available())
            window_.runtime_.call(
                [](Session& session) { session.machine().clear_instruction_trace(); });
        refresh();
    });
    misc_ = dock("Hardware state", "debug-hardware-dock");
    auto* misc_layout = page(misc_);
    misc_state_ = label(misc_layout);
    misc_state_->hide();
    hardware_table_ = table(misc_layout, "debug-hardware-table", {ui("Name"), ui("Value")});
    label(misc_layout, "Pending interrupts");
    irq_table_ = table(misc_layout, "debug-irq-table", {ui("Event"), ui("Priority")});
    windows_menu_->addAction(window_.log_dock_->toggleViewAction());
    tester_ = dock("Autotester", "debug-autotester-dock");
    auto* test_layout = page(tester_);
    label(test_layout, "Tests run on an isolated copy of the current session.");
    script_ = text_view(test_layout, "debug-test-script");
    script_->setReadOnly(true);
    script_->setPlaceholderText(QStringLiteral("e98 BASIC"));
    auto* test_row = new QHBoxLayout;
    test_layout->addLayout(test_row);
    auto* open_test = button(test_row, "Open test…");
    auto* create_test = button(test_row, "New…", "debug-new-test");
    auto* edit_test = button(test_row, "Editor", "debug-edit-test");
    run_test_ = button(test_row, "Run test", "debug-run-test");
    cancel_test_ = button(test_row, "Cancel", "debug-cancel-test");
    cancel_test_->setEnabled(false);
    auto* result_fields = form(test_layout);
    test_result_ = field(result_fields, "Result", "debug-test-result");
    test_line_ = field(result_fields, "Line");
    test_assertions_ = field(result_fields, "Assertions");
    test_message_ = label(test_layout);
    QObject::connect(create_test, &QPushButton::clicked, &window_, [this] {
        window_.edit_script({}, QStringLiteral("RUN 1\nASSERT REG PC = 00000000\n"), 1, true);
    });
    QObject::connect(edit_test, &QPushButton::clicked, &window_, [this] {
        window_.edit_script({}, script_->toPlainText(), std::max(1, test_line_->text().toInt()),
                            true);
    });
    QObject::connect(open_test, &QPushButton::clicked, &window_, [this] {
        const auto path =
            QFileDialog::getOpenFileName(&window_, ui("Open test…"), file_dialog_directory(),
                                         QStringLiteral("e98 BASIC (*.e98bas)"));
        if (path.isEmpty())
            return;
        try {
            window_.edit_script(path, macros::source(read_resource(path, macros::max_bytes)), 1,
                                true);
        } catch (const std::exception& e) {
            window_.report_error(localized_error(e.what()));
        }
    });
    QObject::connect(run_test_, &QPushButton::clicked, &window_,
                     [this] { run_test(script_->toPlainText()); });
    QObject::connect(cancel_test_, &QPushButton::clicked, &window_, [this] {
        if (cancelled_)
            cancelled_->store(true);
    });
    windows_menu_->addSeparator();
    auto* memory = caption(windows_menu_->addAction(QString{}), "Add memory view");
    memory->setObjectName(QStringLiteral("debug-add-memory"));
    auto* visual = caption(windows_menu_->addAction(QString{}), "Add memory visualizer");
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
        // Qt 6.4 can retain the tab's QWidgetItem until the next layout
        // pass. Detach synchronously before destroying its widget.
        window_.removeDockWidget(panel);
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
    update_basic_actions();
    update_python_actions();
    edit_timer_->setEnabled(ready && !window_.observation().running && !window_.serial_connected());
    edit_port_->setEnabled(ready && !window_.observation().running && !window_.serial_connected());
    freeze_controls_->setEnabled(ready && !window_.observation().running &&
                                 !window_.serial_connected());
    update_variable_actions();
    update_array_actions();
    update_string_actions();
    run_test_->setEnabled(ready && !test_ && !window_.serial_connected() &&
                          !script_->document()->isEmpty());
    cancel_test_->setEnabled(test_.has_value());
    capture_instructions_->setEnabled(ready && !window_.serial_connected());
    capture_ports_->setEnabled(ready && !window_.serial_connected());
    capture_calls_->setEnabled(ready && !window_.serial_connected());
}
void DebugWorkspace::set_busy(bool busy) {
    busy_ = busy;
    update_available();
}
std::vector<QDockWidget*> DebugWorkspace::panels() const {
    std::vector<QDockWidget*> result{window_.registers_dock_,   window_.memory_dock_,
                                     window_.disassembly_dock_, window_.log_dock_,
                                     window_.breakpoints_dock_, window_.watchpoints_dock_};
    result.insert(result.end(), docks_.begin(), docks_.end());
    result.insert(result.end(), extra_.begin(), extra_.end());
    return result;
}
void DebugWorkspace::hide_all() {
    for (auto* panel : panels())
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
    variable_table_->setHorizontalHeaderLabels(
        {ui("Name"), ui("Type"), ui("Value"), ui("Address")});
    variable_tabs_->setTabText(0, ui("Scalars"));
    variable_tabs_->setTabText(1, ui("Lists and matrices"));
    variable_tabs_->setTabText(2, ui("Strings"));
    string_table_->setHorizontalHeaderLabels({ui("Name"), ui("Bytes"), ui("Value")});
    array_catalog_->setHorizontalHeaderLabels(
        {ui("Name"), ui("List file"), ui("Rows"), ui("Columns"), ui("Type")});
    array_infos_.clear(); // Rebuild translated catalog values on refresh.
    basic_table_->setHorizontalHeaderLabels(
        {ui("Breakpoint"), ui("Line"), ui("Offset"), ui("Source")});
    basic_frames_->setHorizontalHeaderLabels({ui("Program"), ui("Line"), ui("Offset")});
    python_table_->setHorizontalHeaderLabels({ui("Breakpoint"), ui("Line"), ui("Source")});
    python_frames_->setHorizontalHeaderLabels(
        {ui("Function"), ui("Line"), ui("File name"), ui("Offset"), ui("Opcode")});
    python_vars_->setHorizontalHeaderLabels({ui("Scope"), ui("Name"), ui("Type"), ui("Value")});
    hardware_table_->setHorizontalHeaderLabels({ui("Name"), ui("Value")});
    irq_table_->setHorizontalHeaderLabels({ui("Event"), ui("Priority")});
    // The static source tooltips are translated, unlike the native source bytes.
    basic_shown_digest_.clear();
    basic_find_prev_->setToolTip(ui("Previous"));
    basic_find_next_->setToolTip(ui("Next"));
    basic_find_prev_->setAccessibleName(ui("Previous"));
    basic_find_next_->setAccessibleName(ui("Next"));
    refresh();
}
void DebugWorkspace::build_python() {
    python_ = dock("Python debugger", "debug-python-dock");
    auto* layout = page(python_);
    auto* toggle = new QHBoxLayout;
    layout->addLayout(toggle);
    python_enable_ = caption(new QCheckBox, "Enable Python debugging");
    python_enable_->setObjectName(QStringLiteral("debug-python-enable"));
    toggle->addWidget(python_enable_, 1);
    python_pause_ = button(toggle, "Pause", "debug-python-pause");
    QObject::connect(python_enable_, &QCheckBox::clicked, &window_, [this](bool enabled) {
        python_action([enabled](Machine& m) {
            if (enabled)
                m.debug_python_enable();
            else
                m.debug_python_disable();
        });
    });
    QObject::connect(python_pause_, &QPushButton::clicked, &window_, [this] {
        window_.set_running(false);
        refresh();
    });
    auto* status = form(layout);
    python_state_ = field(status, "Status", "debug-python-status");
    python_file_ = field(status, "File name", "debug-python-file");
    python_line_ = field(status, "Line", "debug-python-line");
    auto* files = new QHBoxLayout;
    layout->addLayout(files);
    python_select_ = button(files, "Select script…", "debug-python-select");
    python_edit_ = button(files, "Open in program editor", "debug-python-editor");
    QObject::connect(python_select_, &QPushButton::clicked, &window_, [this] { select_python(); });
    QObject::connect(python_edit_, &QPushButton::clicked, &window_, [this] {
        window_.open_program_editor(QString::fromStdString(py_.file),
                                    QString::fromStdString(py_.source),
                                    python_table_->currentRow() + 1);
    });
    python_table_ =
        table(layout, "debug-python-source", {ui("Breakpoint"), ui("Line"), ui("Source")});
    python_table_->setWordWrap(false);
    python_table_->setTextElideMode(Qt::ElideNone);
    python_table_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    python_table_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    python_table_->horizontalHeader()->setStretchLastSection(false);
    python_table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    python_toggle_ = button(layout, "Toggle breakpoint", "debug-python-toggle");
    QObject::connect(python_toggle_, &QPushButton::clicked, &window_, [this] {
        const u32 line = u32(python_table_->currentRow() + 1);
        const bool remove = std::ranges::binary_search(py_.breakpoints, line);
        python_action([line, remove, file = py_.file](Machine& m) {
            if (remove)
                m.debug_python_remove(line, file);
            else
                m.debug_python_break(line, file);
        });
    });
    QObject::connect(python_table_, &QTableWidget::cellClicked, &window_, [this](int, int col) {
        if (col == 0)
            python_toggle_->click();
    });
    QObject::connect(python_table_, &QTableWidget::itemSelectionChanged, &window_,
                     [this] { update_python_actions(); });
    auto* steps = new QGridLayout;
    layout->addLayout(steps);
    const auto add_step = [&](const char* key, const char* id, int row, int col, BasicStep step) {
        auto* result = caption(new QPushButton, key);
        result->setObjectName(QString::fromLatin1(id));
        steps->addWidget(result, row, col);
        QObject::connect(result, &QPushButton::clicked, &window_,
                         [this, step] { run_selected_program(true, step); });
        return result;
    };
    python_continue_ = add_step("Continue", "debug-python-continue", 0, 0, BasicStep::resume);
    python_next_ = add_step("Step into", "debug-python-next", 0, 1, BasicStep::into);
    python_over_ = add_step("Step over", "debug-python-over", 1, 0, BasicStep::over);
    python_out_ = add_step("Step out", "debug-python-out", 1, 1, BasicStep::out);
    python_values_ = dock("Python variables and stack", "debug-python-values-dock");
    auto* values = page(python_values_);
    auto* split = new QSplitter(Qt::Vertical);
    split->setObjectName(QStringLiteral("debug-python-splitter"));
    values->addWidget(split, 1);
    auto* vars = new QWidget;
    auto* var_layout = new QVBoxLayout(vars);
    var_layout->setContentsMargins(0, 0, 0, 0);
    python_vars_ = table(var_layout, "debug-python-variables",
                         {ui("Scope"), ui("Name"), ui("Type"), ui("Value")});
    python_assign_ = button(var_layout, "Edit…", "debug-python-assign");
    QObject::connect(python_assign_, &QPushButton::clicked, &window_,
                     [this] { edit_python_variable(); });
    QObject::connect(python_vars_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int, int) { python_assign_->click(); });
    QObject::connect(python_vars_, &QTableWidget::itemSelectionChanged, &window_,
                     [this] { update_python_actions(); });
    split->addWidget(vars);
    auto* frames = new QWidget;
    auto* frame_layout = new QVBoxLayout(frames);
    frame_layout->setContentsMargins(0, 0, 0, 0);
    python_frames_ =
        table(frame_layout, "debug-python-frames",
              {ui("Function"), ui("Line"), ui("File name"), ui("Offset"), ui("Opcode")});
    split->addWidget(frames);
    split->setStretchFactor(0, 2);
    split->setStretchFactor(1, 1);
    QObject::connect(python_frames_, &QTableWidget::currentCellChanged, &window_,
                     [this](int row, int, int old_row, int) {
                         if (row >= 0 && row != old_row && !window_.observation().running &&
                             available() && py_.stopped)
                             refresh_python();
                     });
    QObject::connect(python_frames_, &QTableWidget::cellDoubleClicked, &window_,
                     [this](int row, int) {
                         const int line = python_frames_->item(row, 1)->text().toInt();
                         if (line > 0 && line <= python_table_->rowCount()) {
                             python_->show();
                             python_->raise();
                             python_table_->selectRow(line - 1);
                             python_table_->scrollToItem(python_table_->item(line - 1, 1));
                         }
                     });
}
void DebugWorkspace::update_python_actions() {
    const auto observed = window_.observation();
    const bool ready = available() && !window_.serial_connected() && observed.python_available;
    const bool paused = ready && !observed.running;
    python_enable_->setEnabled(paused);
    python_pause_->setEnabled(ready && !paused);
    python_select_->setEnabled(paused && !py_.enabled);
    python_edit_->setEnabled(paused && !py_.source.empty());
    python_toggle_->setEnabled(paused && py_.enabled && python_table_->currentRow() >= 0);
    python_continue_->setEnabled(paused && py_.enabled);
    python_next_->setEnabled(paused && py_.enabled);
    const bool in_script = paused && py_.enabled && !py_.completed && !py_.frames.empty();
    python_over_->setEnabled(in_script);
    python_out_->setEnabled(in_script);
    const auto row = std::size_t(python_vars_->currentRow());
    python_assign_->setEnabled(in_script && row < py_.variables.size() &&
                               py_.variables[row].editable);
}
void DebugWorkspace::python_action(const std::function<void(Machine&)>& action) {
    if (!available() || window_.observation().running || window_.serial_connected())
        return;
    try {
        window_.runtime_.call([action](Session& s) { action(s.machine()); });
    } catch (const std::exception& e) {
        window_.report_error(localized_error(e.what()));
    }
    refresh();
}
void DebugWorkspace::select_python() {
    if (!available() || window_.observation().running || window_.serial_connected())
        return;
    try {
        const auto scripts = window_.runtime_.call([](Session& s) {
            QStringList result;
            for (const auto& file : s.storage_catalog().entries) {
                const auto name = QString::fromStdString(file.name);
                if (file.directory.empty() &&
                    name.endsWith(QStringLiteral(".py"), Qt::CaseInsensitive) &&
                    file.size <= 1024 * 1024)
                    result.append(name);
            }
            return result;
        });
        if (scripts.empty())
            throw Fault("No Python scripts in the root of storage memory.");
        const auto file = QInputDialog::getItem(&window_, ui("Python debugger"), ui("File name"),
                                                scripts, 0, false);
        if (file.isEmpty() || !available() || window_.observation().running ||
            window_.serial_connected())
            return;
        window_.runtime_.call([name = file.toStdString()](Session& s) {
            const auto files = python_project::installed(s);
            const auto entry = files.constFind(QString::fromStdString(name).toCaseFolded());
            if (entry == files.cend())
                throw Fault("Storage copy source changed; refresh storage");
            const auto project = python_project::collect(*entry, {}, files);
            auto& machine = s.machine();
            machine.debug_python_enable(name, python_project::text(entry->data).toStdString());
            for (const auto& doc : project)
                machine.debug_python_module(doc.file.name, doc.source.toStdString());
        });
        refresh();
    } catch (const std::exception& e) {
        window_.report_error(localized_error(e.what()));
    }
}
void DebugWorkspace::edit_python_variable() {
    const auto row = std::size_t(python_vars_->currentRow());
    if (row >= py_.variables.size() || !py_.variables[row].editable)
        return;
    const auto var = py_.variables[row];
    const auto cycle = python_stop_cycle_;
    bool ok = false;
    const int value = QInputDialog::getInt(&window_, ui("Edit…"), QString::fromStdString(var.name),
                                           QString::fromStdString(var.value).toInt(), -1073741824,
                                           1073741823, 1, &ok);
    if (ok && cycle == python_stop_cycle_)
        python_action([var, value, cycle](Machine& m) {
            if (m.cpu.cycles == cycle)
                m.debug_python_assign(var.local(), var.name, value);
        });
}
std::size_t DebugWorkspace::python_frame_depth() const {
    const auto observed = window_.observation();
    if (observed.running || observed.cpu.cycles != python_stop_cycle_ || !py_.stopped)
        return 0;
    return std::size_t(std::max(0, python_frames_->currentRow()));
}
void DebugWorkspace::refresh_python() {
    const auto observed = window_.observation();
    // The program editor can arm the debugger and start emulation in one
    // action. Reflect that binding even before the first breakpoint.
    const auto depth = python_frame_depth();
    auto state = window_.runtime_.call(
        [depth](Session& s) { return s.machine().debug_python_inspection(depth); });
    const auto changed_source = py_.source != state.source || py_.file != state.file;
    const auto new_stop =
        !observed.running && state.stopped &&
        (changed_source || state.line != py_.line || python_stop_cycle_ != observed.cpu.cycles);
    const auto line_changed =
        changed_source || state.line != py_.line || py_.breakpoints != state.breakpoints;
    const auto previous = std::move(py_);
    py_ = std::move(state);
    if (new_stop)
        python_stop_cycle_ = observed.cpu.cycles;
    python_enable_->setChecked(py_.enabled);
    python_file_->setText(py_.file.empty() ? QStringLiteral("-")
                                           : QString::fromStdString(py_.file));
    python_line_->setText(py_.line ? dec(py_.line) : QStringLiteral("-"));
    python_state_->setText(
        !observed.python_available ? ui("This ROM has no recognized MicroPython interpreter.")
        : !py_.enabled             ? ui("Disabled")
        : py_.error
            ? (py_.exception.empty() ? ui("Program error") : QString::fromStdString(py_.exception))
        : py_.completed                           ? ui("Program completed")
        : py_.frames.empty() && !py_.file.empty() ? ui("Start debugging")
        : py_.frames.empty() ? ui("Run the script in the calculator’s Python app.")
        : observed.running   ? ui("Running")
                             : ui("Paused"));
    if (changed_source) {
        auto source = QString::fromStdString(py_.source);
        source.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        source.replace(QLatin1Char('\r'), QLatin1Char('\n'));
        const auto lines = source.isEmpty() ? QStringList{} : source.split(QLatin1Char('\n'));
        python_table_->setRowCount(int(lines.size()));
        for (int i = 0; i < lines.size(); ++i)
            set_row(python_table_, i, {QString{}, QString::number(i + 1), lines[i]});
        python_table_->resizeColumnsToContents();
        if (!lines.empty())
            python_table_->selectRow(0);
    }
    if (line_changed) {
        auto marker = [&](u32 line) {
            if (!line || line > u32(python_table_->rowCount()))
                return;
            const int row = int(line) - 1;
            const bool current = line == py_.line;
            const bool stop = std::ranges::binary_search(py_.breakpoints, line);
            auto* flag = python_table_->item(row, 0);
            flag->setText(stop ? QStringLiteral("●") : current ? QStringLiteral("▶") : QString{});
            flag->setTextAlignment(Qt::AlignCenter);
            mark_value(python_table_->item(row, 1), current);
            mark_value(python_table_->item(row, 2), current);
        };
        marker(previous.line);
        marker(py_.line);
        for (const auto line : previous.breakpoints)
            marker(line);
        for (const auto line : py_.breakpoints)
            marker(line);
    }
    if (new_stop && py_.line && py_.line <= u32(python_table_->rowCount())) {
        python_table_->selectRow(int(py_.line) - 1);
        python_table_->scrollToItem(python_table_->item(int(py_.line) - 1, 1));
    }
    const QSignalBlocker updating(python_frames_);
    python_frames_->setRowCount(int(py_.frames.size()));
    for (std::size_t i = 0; i < py_.frames.size(); ++i) {
        const auto& frame = py_.frames[py_.frames.size() - i - 1];
        set_row(python_frames_, int(i),
                {QString::fromStdString(frame.function), dec(frame.line),
                 QString::fromStdString(frame.file), hx(frame.offset, 4), hx(frame.opcode, 2)});
    }
    if (new_stop && depth < py_.frames.size())
        python_frames_->selectRow(int(depth));
    python_vars_->setRowCount(int(py_.variables.size()));
    for (std::size_t i = 0; i < py_.variables.size(); ++i) {
        const auto& var = py_.variables[i];
        const auto value = QString::fromStdString(var.value);
        set_row(python_vars_, int(i),
                {python_scope_name(var, false), QString::fromStdString(var.name),
                 QString::fromStdString(var.type), value});
        python_vars_->item(int(i), 0)->setToolTip(python_scope_name(var, true));
        auto* item = python_vars_->item(int(i), 3);
        item->setToolTip(value);
        if (new_stop || changed_source) {
            const auto it =
                std::ranges::find_if(previous.variables, [&](const PythonVariable& old) {
                    return old.name == var.name && old.scope == var.scope && old.owner == var.owner;
                });
            mark_value(item,
                       !changed_source && it != previous.variables.end() && var.value != it->value);
        }
    }
    update_python_actions();
}
void DebugWorkspace::update_basic_actions() {
    const bool ready = available() && !window_.serial_connected();
    const bool paused = ready && !window_.observation().running;
    basic_edit_->setEnabled(paused && !basic_programs_->currentText().isEmpty());
    basic_enable_->setEnabled(paused);
    basic_pause_->setEnabled(ready && !paused);
    basic_controls_->setEnabled(paused);
    const auto enabled = basic_enable_->isChecked();
    basic_continue_->setEnabled(paused && enabled);
    basic_next_->setEnabled(paused && enabled);
    basic_over_->setEnabled(paused && enabled && basic_can_over_);
    basic_out_->setEnabled(paused && enabled && basic_can_out_);
    const auto* row = basic_table_->item(basic_table_->currentRow(), 0);
    basic_toggle_->setEnabled(paused && row && row->data(Qt::UserRole).toBool());
}
namespace {
QString completion_label(const BasicCompletion& result) {
    switch (result.reason) {
    case BasicEndReason::completed:
        return ui("Program completed");
    case BasicEndReason::stopped:
        return ui("Program stopped");
    case BasicEndReason::interrupted:
        return ui("Program interrupted");
    case BasicEndReason::error:
        return result.error_code == 3 ? ui("Math error") : ui("Program error");
    case BasicEndReason::unknown:
        return ui("Program ended");
    }
    return ui("Program ended");
}
QString completion_tooltip(const BasicCompletion& result) {
    return result.error_code ? ui("Native error code: %1").arg(*result.error_code) : QString{};
}
} // namespace
// Search never removes or reorders source rows; native byte offsets and
// breakpoint selections stay valid. A step may still follow the real PC.
void DebugWorkspace::find_basic(int direction) {
    const auto query = basic_find_->text();
    std::vector<int> matches;
    if (!query.isEmpty())
        for (int row = 0; row < basic_table_->rowCount(); ++row)
            if (const auto* item = basic_table_->item(row, 3);
                item && item->text().contains(query, Qt::CaseInsensitive))
                matches.push_back(row);
    basic_find_prev_->setEnabled(!matches.empty());
    basic_find_next_->setEnabled(!matches.empty());
    if (matches.empty()) {
        basic_find_count_->setText(query.isEmpty() ? QString{} : QStringLiteral("0/0"));
        return;
    }
    const auto row = basic_table_->currentRow();
    if (direction != 0) {
        auto found = direction < 0    ? std::ranges::lower_bound(matches, row)
                     : direction == 2 ? std::ranges::lower_bound(matches, row)
                                      : std::ranges::upper_bound(matches, row);
        int target;
        if (direction < 0)
            target = found == matches.begin() ? matches.back() : *std::prev(found);
        else
            target = found == matches.end() ? matches.front() : *found;
        basic_table_->setCurrentCell(target, 3);
        basic_table_->selectRow(target);
        basic_table_->scrollToItem(basic_table_->item(target, 1));
    }
    const auto current = std::ranges::find(matches, basic_table_->currentRow());
    basic_find_count_->setText(
        QStringLiteral("%1/%2")
            .arg(current == matches.end() ? 0 : int(current - matches.begin() + 1))
            .arg(qulonglong(matches.size())));
}
void DebugWorkspace::mark_basic_row(std::optional<int> row) {
    if (row == basic_marked_row_)
        return;
    const auto mark = [&](int index, bool current) {
        if (index < 0 || index >= basic_table_->rowCount())
            return;
        if (auto* line = basic_table_->item(index, 1)) {
            line->setIcon(current ? window_.style()->standardIcon(QStyle::SP_ArrowRight) : QIcon{});
            line->setToolTip(current ? ui("Current statement") : QString{});
        }
        if (auto* source = basic_table_->item(index, 3)) {
            auto font = source->font();
            font.setBold(current);
            source->setFont(font);
        }
    };
    if (basic_marked_row_)
        mark(*basic_marked_row_, false);
    basic_marked_row_ = row;
    if (row)
        mark(*row, true);
}
void DebugWorkspace::refresh_basic() {
    const auto observed = window_.observation();
    if (observed.running) {
        const auto& completion = observed.basic_completion;
        const auto last = completion ? std::optional<BasicLocation>{completion->last}
                                     : observed.basic_pending_statement;
        basic_state_->setText(completion                    ? completion_label(*completion)
                              : observed.basic_step_pending ? ui("Step pending")
                                                            : ui("Running"));
        basic_state_->setToolTip(completion ? completion_tooltip(*completion)
                                 : observed.basic_step_pending
                                     ? ui("The original program has not reached its next "
                                          "statement. Use the calculator if it requests input.")
                                     : QString{});
        mark_basic_row(std::nullopt);
        basic_last_stop_.reset();
        basic_can_over_ = basic_can_out_ = false;
        basic_current_program_->setText(last ? QString::fromStdString(last->program)
                                             : QStringLiteral("-"));
        basic_current_line_->setText(last ? dec(last->line) : QStringLiteral("-"));
        basic_current_line_->setToolTip(last ? ui("Last observed statement") : QString{});
        basic_current_program_->setToolTip(last ? ui("Last observed statement") : QString{});
        basic_frames_->setRowCount(0);
        update_basic_actions();
        return;
    }
    const auto [programs, state] = window_.runtime_.call([](Session& session) {
        const auto& m = session.machine();
        return std::pair{m.debug_basic_programs(), m.debug_basic_inspection()};
    });
    {
        const QSignalBlocker blocker(basic_enable_);
        basic_enable_->setChecked(state.enabled);
    }
    basic_state_->setText(state.location
                              ? (state.location->end ? ui("End of program") : ui("Paused"))
                          : state.completion ? completion_label(*state.completion)
                          : state.next && state.pending_statement ? ui("Step paused")
                          : state.enabled                         ? ui("Waiting for BASIC")
                          : programs.empty()                      ? ui("No BASIC programs")
                                                                  : ui("Disabled"));
    basic_state_->setToolTip(state.completion ? completion_tooltip(*state.completion)
                             : state.next && state.pending_statement && !state.location
                                 ? ui("The original program has not reached its next statement. "
                                      "Use the calculator if it requests input.")
                                 : QString{});
    const auto location = state.location     ? state.location
                          : state.completion ? std::optional<BasicLocation>{state.completion->last}
                                             : state.pending_statement;
    basic_current_program_->setText(location ? QString::fromStdString(location->program)
                                             : QStringLiteral("-"));
    basic_current_line_->setText(location ? dec(location->line) : QStringLiteral("-"));
    const auto last_hint = location && !state.location ? ui("Last observed statement") : QString{};
    basic_current_line_->setToolTip(last_hint);
    basic_current_program_->setToolTip(last_hint);
    basic_can_over_ = state.location && !state.frames.empty() &&
                      (!state.location->end || state.frames.size() > 1);
    basic_can_out_ = state.frames.size() > 1;
    const auto cycle = window_.observation().cpu.cycles;
    const bool new_stop = state.location && (!basic_last_stop_ || basic_last_stop_cycle_ != cycle ||
                                             basic_last_stop_->program != state.location->program ||
                                             basic_last_stop_->offset != state.location->offset);
    basic_last_stop_ = state.location;
    basic_last_stop_cycle_ = cycle;
    auto selected = basic_programs_->currentText();
    if (new_stop)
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
        const auto& frame = state.frames[state.frames.size() - i - 1];
        set_row(basic_frames_, int(i),
                {QString::fromStdString(frame.program), dec(frame.line), dec(frame.offset)});
    }
    const auto name = basic_programs_->currentText().toStdString();
    const auto program = std::ranges::find(programs, name, &BasicProgram::name);
    if (program == programs.end()) {
        basic_table_->setRowCount(0);
        basic_marked_row_.reset();
        basic_shown_digest_.clear();
        find_basic(0);
        update_basic_actions();
        return;
    }
    // Clear an old selection if the source changes. Avoid resetting the user's
    // selection/scroll position on every timer tick while inspecting a stop.
    const auto identity = program->name + ":" + program->digest;
    const bool source_changed = basic_shown_digest_ != identity;
    if (source_changed) {
        // The source digest covers immutable statement text/offsets. A normal
        // statement step should not rebuild the entire table or repeatedly
        // run header content measurement for hundreds of unchanged rows.
        const QSignalBlocker blocker(basic_table_);
        const bool updates = basic_table_->updatesEnabled();
        basic_table_->setUpdatesEnabled(false);
        const auto restore_updates = qScopeGuard([&] { basic_table_->setUpdatesEnabled(updates); });
        basic_table_->clearSelection();
        basic_table_->setCurrentCell(-1, -1);
        basic_marked_row_.reset();
        basic_table_->clearContents();
        basic_shown_digest_ = identity;
        basic_table_->setRowCount(int(program->statements.size()));
        for (std::size_t i = 0; i < program->statements.size(); ++i) {
            const auto& statement = program->statements[i];
            const int row = int(i);
            set_row(basic_table_, row,
                    {QString{}, dec(statement.line), dec(statement.offset),
                     QString::fromStdString(statement.text)});
            auto* marker = basic_table_->item(row, 0);
            marker->setData(Qt::UserRole, statement.breakable);
            marker->setToolTip(statement.breakable ? ui("Set breakpoint")
                                                   : ui("Not an executable statement"));
            auto* source = basic_table_->item(row, 3);
            source->setToolTip(ui("Offset") + QStringLiteral(": ") + dec(statement.offset) +
                               QStringLiteral("\n") + source->text());
        }
        basic_table_->resizeColumnToContents(0);
        basic_table_->resizeColumnToContents(1);
        // Reserve the current-statement arrow even before the first break.
        basic_table_->setColumnWidth(1, std::max(54, basic_table_->columnWidth(1) + 18));
        basic_table_->resizeColumnToContents(3);
        const auto available = basic_table_->viewport()->width() - basic_table_->columnWidth(0) -
                               basic_table_->columnWidth(1);
        basic_table_->setColumnWidth(3, std::max(basic_table_->columnWidth(3), available));
    }
    std::optional<int> current_row;
    for (std::size_t i = 0; i < program->statements.size(); ++i) {
        const auto& statement = program->statements[i];
        if (state.location && state.location->program == name &&
            state.location->offset == statement.offset && !state.location->end)
            current_row = int(i);
        const bool stopped = std::ranges::any_of(state.breakpoints, [&](const auto& p) {
            return p.program == name && p.offset == statement.offset && p.digest == program->digest;
        });
        auto* marker = basic_table_->item(int(i), 0);
        const auto text = stopped ? ui("Set") : QString{};
        if (marker->text() != text) {
            marker->setText(text);
            marker->setToolTip(!statement.breakable ? ui("Not an executable statement")
                               : stopped            ? ui("Remove breakpoint")
                                                    : ui("Set breakpoint"));
        }
    }
    mark_basic_row(current_row);
    if (current_row && new_stop) {
        basic_table_->selectRow(*current_row);
        basic_table_->scrollToItem(basic_table_->item(*current_row, 1));
    }
    if (source_changed)
        find_basic(0);
    update_basic_actions();
}
void DebugWorkspace::run_selected_program(bool python, BasicStep step) {
    if (!available() || window_.observation().running || window_.serial_connected())
        return;
    try {
        const auto name = basic_programs_->currentText().toStdString();
        const auto title = python ? ui("Python debugger") : ui("BASIC debugger");
        window_.storage_busy(true, title);
        bool paused = false;
        {
            const auto reset = qScopeGuard([this] { window_.storage_busy(false); });
            auto task = window_.runtime_.submit([name, python, step](Session& s) {
                s.run_selected_program(
                    python ? std::nullopt : std::optional<std::string_view>(name), step);
                return s.machine().at_breakpoint();
            });
            paused = wait_for_guest(&window_, task, title,
                                    ui("Starting the program on the calculator…"));
        }
        if (!paused)
            window_.set_running(true);
    } catch (const std::exception& error) {
        window_.report_error(localized_error(error.what()));
    }
    refresh();
}
void DebugWorkspace::basic_action(int action) {
    if (action == 2 || action == 3) {
        run_selected_program(false, action == 2 ? BasicStep::resume : BasicStep::into);
        return;
    }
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
        if (action == 5 || action == 6)
            window_.set_running(true);
        refresh();
    } catch (const std::exception& error) {
        window_.report_error(localized_error(error.what()));
        refresh();
    }
}
void DebugWorkspace::update_variable_actions() {
    const bool ready = available();
    const auto* row = variable_table_->item(variable_table_->currentRow(), 0);
    inspect_variable_->setEnabled(ready && row);
    edit_variable_->setEnabled(ready && !window_.observation().running &&
                               !window_.serial_connected() && row &&
                               row->data(Qt::UserRole).toBool());
}
void DebugWorkspace::edit_variable() {
    if (!edit_variable_->isEnabled())
        return;
    const auto row = variable_table_->currentRow();
    if (row < 0 || row >= 26)
        return;
    try {
        const auto values = window_.runtime_.call(
            [](Session& session) { return inspect_basic_scalars(session.machine()); });
        if (values.size() != 26)
            throw Fault("Native variable layout not recognized");
        const auto& entry = values[std::size_t(row)];
        if (!entry.value && !entry.complex)
            return;
        QDialog dialog(&window_);
        dialog.setObjectName(QStringLiteral("debug-variable-editor"));
        dialog.setWindowTitle(ui("Edit selected variable…"));
        auto* layout = new QVBoxLayout(&dialog);
        auto* fields = form(layout);
        field(fields, "Name")->setText(QString(QChar::fromLatin1(entry.name)));
        field(fields, "Type")->setText(entry.complex ? ui("Complex") : ui("Real"));
        auto* real = new QLineEdit(
            QString::fromStdString(entry.complex ? entry.complex->real : *entry.value));
        real->setObjectName(QStringLiteral("debug-variable-real"));
        auto* real_label = caption(new QLabel, entry.complex ? "Real part" : "Value");
        real_label->setBuddy(real);
        fields->addRow(real_label, real);
        QLineEdit* imaginary = nullptr;
        if (entry.complex) {
            imaginary = new QLineEdit(QString::fromStdString(entry.complex->imaginary));
            imaginary->setObjectName(QStringLiteral("debug-variable-imaginary"));
            auto* imaginary_label = caption(new QLabel, "Imaginary part");
            imaginary_label->setBuddy(imaginary);
            fields->addRow(imaginary_label, imaginary);
        }
        auto* error = label(layout);
        error->hide();
        auto* buttons =
            new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        layout->addWidget(buttons);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
            try {
                if (!available() || window_.observation().running || window_.serial_connected())
                    throw Fault("Pause and disconnect links before editing");
                window_.runtime_.call([entry, r = real->text().trimmed().toStdString(),
                                       i = imaginary ? imaginary->text().trimmed().toStdString()
                                                     : std::string{}](Session& session) {
                    auto& machine = session.machine();
                    const auto current = inspect_basic_scalars(machine);
                    if (current.size() != 26)
                        throw Fault("Native variable layout not recognized");
                    const auto& v = current[std::size_t(entry.name - 'A')];
                    if (v.address != entry.address || v.value != entry.value ||
                        v.complex != entry.complex)
                        throw Fault("Native variable changed; refresh before editing");
                    if (entry.complex)
                        edit_basic_complex(machine, entry.name, r, i);
                    else
                        edit_basic_scalar(machine, entry.name, r);
                });
                dialog.accept();
            } catch (const std::exception& e) {
                error->setText(localized_error(e.what()));
                error->show();
            }
        });
        real->selectAll();
        dialog.exec();
        refresh();
    } catch (const std::exception& e) {
        window_.report_error(localized_error(e.what()));
    }
}
namespace {
QString array_name(const BasicArrayInfo& info) {
    return info.list_file ? ui("List %1").arg(QString::fromStdString(info.id.substr(5)))
                          : ui("Mat %1").arg(QString::fromStdString(info.id.substr(4)));
}
} // namespace
void DebugWorkspace::update_array_actions() {
    const auto* cell = array_model_->cell(array_grid_->currentIndex());
    edit_array_->setEnabled(available() && !window_.observation().running &&
                            !window_.serial_connected() && cell && cell->real.has_value());
}
void DebugWorkspace::update_string_actions() {
    const int row = string_table_->currentRow();
    bool editable = false;
    if (row >= 0 && std::size_t(row) < strings_.size()) {
        const auto raw =
            QByteArray::fromHex(QByteArray::fromStdString(strings_[std::size_t(row)].hex));
        editable =
            !raw.isEmpty() && std::ranges::all_of(raw, [](char c) { return c >= 32 && c <= 126; });
    }
    edit_string_->setEnabled(available() && !window_.observation().running &&
                             !window_.serial_connected() && editable);
}
void DebugWorkspace::edit_string() {
    if (!edit_string_->isEnabled())
        return;
    const auto entry = strings_[std::size_t(string_table_->currentRow())];
    const auto raw = QByteArray::fromHex(QByteArray::fromStdString(entry.hex));
    bool ok = false;
    const auto value = input_name(
        &window_, ui("Edit…"), ui("Same-length printable ASCII (%1 bytes)").arg(entry.bytes),
        QString::fromLatin1(raw), &ok,
        [&](const QString& text) {
            return text.size() == qsizetype(entry.bytes) &&
                           std::ranges::all_of(
                               text,
                               [](QChar ch) { return ch.unicode() >= 32 && ch.unicode() <= 126; })
                       ? QString{}
                       : ui("Same-length printable ASCII (%1 bytes)").arg(entry.bytes);
        },
        {}, InputKind::literal);
    if (!ok)
        return;
    try {
        if (!available() || window_.observation().running || window_.serial_connected())
            throw Fault("Pause execution before editing");
        window_.runtime_.call([&](Session& s) {
            s.machine().debug_basic_string_edit(entry.number, entry.hex, value.toStdString());
        });
        refresh();
    } catch (const std::exception& e) {
        window_.report_error(localized_error(e.what()));
    }
}
void DebugWorkspace::refresh_strings() {
    const auto values = window_.runtime_.call(
        [](Session& session) { return session.machine().debug_basic_strings(); });
    string_state_->setText(values.empty() ? ui("No recognized strings")
                                          : ui("Fixed-length ASCII edits"));
    if (values == strings_) {
        strings_observed_ = true;
        update_string_actions();
        return;
    }
    const auto previous = strings_;
    strings_ = values;
    string_table_->setRowCount(int(values.size()));
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto& entry = values[i];
        const auto text = QString::fromStdString(entry.value);
        set_row(string_table_, int(i),
                {QStringLiteral("Str %1").arg(entry.number), dec(entry.bytes), text});
        const auto old = std::ranges::find(previous, entry.number, &BasicString::number);
        const bool changed = strings_observed_ && (old == previous.end() || *old != entry);
        mark_value(string_table_->item(int(i), 2), changed);
        string_table_->item(int(i), 2)->setToolTip(text);
    }
    strings_observed_ = true;
    string_table_->resizeColumnsToContents();
    update_string_actions();
}
void DebugWorkspace::refresh_arrays() {
    std::string selected;
    const auto row = array_catalog_->currentRow();
    if (row >= 0 && std::size_t(row) < array_infos_.size())
        selected = array_infos_[std::size_t(row)].id;
    auto infos = window_.runtime_.call([](Session& s) { return s.machine().debug_basic_arrays(); });
    if (infos != array_infos_) {
        const QSignalBlocker blocker(array_catalog_);
        array_catalog_->setRowCount(int(infos.size()));
        int next = -1;
        for (std::size_t i = 0; i < infos.size(); ++i) {
            const auto& info = infos[i];
            set_row(array_catalog_, int(i),
                    {array_name(info), info.list_file ? dec(info.list_file) : QStringLiteral("-"),
                     dec(info.rows), dec(info.columns),
                     info.complex_storage ? ui("Complex") : ui("Real")});
            if (info.id == selected)
                next = int(i);
        }
        array_infos_ = std::move(infos);
        if (next < 0 && !array_infos_.empty())
            next = 0;
        if (next >= 0)
            array_catalog_->selectRow(next);
        else
            array_catalog_->clearSelection();
    }
    array_state_->setText(ui("No recognized lists or matrices"));
    array_state_->setVisible(array_infos_.empty());
    const auto current = array_catalog_->currentRow();
    std::optional<BasicArray> data;
    if (current >= 0 && std::size_t(current) < array_infos_.size()) {
        const auto id = array_infos_[std::size_t(current)].id;
        data = window_.runtime_.call([id](Session& s) -> std::optional<BasicArray> {
            try {
                return s.machine().debug_basic_array(id);
            } catch (const Fault&) {
                return std::nullopt;
            }
        });
    }
    array_model_->replace(std::move(data));
    update_array_actions();
}
void DebugWorkspace::edit_array_cell() {
    if (!edit_array_->isEnabled() || !array_model_->array())
        return;
    const auto index = array_grid_->currentIndex();
    const auto* cell = array_model_->cell(index);
    if (!cell || !cell->real)
        return;
    const auto info = array_model_->array()->info;
    const auto expected = *cell;
    const auto row = u32(index.row() + 1), column = u32(index.column() + 1);
    QDialog dialog(&window_);
    dialog.setObjectName(QStringLiteral("debug-array-editor"));
    dialog.setWindowTitle(ui("Edit cell…"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* fields = form(layout);
    field(fields, "Name")->setText(array_name(info));
    if (info.list_file)
        field(fields, "List file")->setText(dec(info.list_file));
    field(fields, "Row")->setText(dec(row));
    if (!info.list_file)
        field(fields, "Column")->setText(dec(column));
    auto* real = new QLineEdit(QString::fromStdString(*expected.real));
    real->setObjectName(QStringLiteral("debug-array-real"));
    auto* real_label = caption(new QLabel, expected.imaginary ? "Real part" : "Value");
    real_label->setBuddy(real);
    fields->addRow(real_label, real);
    QLineEdit* imaginary = nullptr;
    if (expected.imaginary) {
        imaginary = new QLineEdit(QString::fromStdString(*expected.imaginary));
        imaginary->setObjectName(QStringLiteral("debug-array-imaginary"));
        auto* imaginary_label = caption(new QLabel, "Imaginary part");
        imaginary_label->setBuddy(imaginary);
        fields->addRow(imaginary_label, imaginary);
    }
    auto* error = label(layout);
    error->hide();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try {
            if (!available() || window_.observation().running || window_.serial_connected())
                throw Fault("Pause and disconnect links before editing");
            const auto r = real->text().trimmed().toStdString();
            const auto i =
                imaginary ? std::optional(imaginary->text().trimmed().toStdString()) : std::nullopt;
            window_.runtime_.call([info, expected, row, column, r, i](Session& s) {
                auto& machine = s.machine();
                const auto current = machine.debug_basic_array(info.id);
                if (current.info != info ||
                    current.cells[std::size_t(row - 1) * info.columns + column - 1] != expected)
                    throw Fault("Native array cell changed; refresh before editing");
                machine.debug_basic_array_edit(info.id, row, column, r,
                                               i ? std::optional<std::string_view>(*i)
                                                 : std::nullopt);
            });
            dialog.accept();
        } catch (const std::exception& e) {
            error->setText(localized_error(e.what()));
            error->show();
        }
    });
    real->selectAll();
    dialog.exec();
    refresh();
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
        const auto value =
            input_name(&window_, ui("Edit selected port…"), QString::fromStdString(port.name),
                       hx(port.value, int(port.width * 2)), &ok, [&](const QString& text) {
                           try {
                               if ((u64(address_of(text)) >> (port.width * 8)) != 0)
                                   return ui("Invalid port value");
                           } catch (const std::exception& e) {
                               return localized_error(e.what());
                           }
                           return QString{};
                       });
        if (!ok)
            return;
        const auto number = address_of(value);
        window_.runtime_.call([port, number](Session& session) {
            session.machine().debug_write_port(port.address, port.width, number);
        });
        refresh();
    } catch (const std::exception& error) {
        window_.report_error(localized_error(error.what()));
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
        dialog.setWindowTitle(ui("Edit selected timer…") + QStringLiteral(" - ") +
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
        window_.report_error(localized_error(error.what()));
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
void DebugWorkspace::run_test(const QString& source) {
    if (!available() || test_ || window_.serial_connected()) {
        window_.report_error(ui("Test unavailable"));
        return;
    }
    tester_->show();
    tester_->raise();
    script_->setPlainText(source);
    test_line_->setText(QStringLiteral("-"));
    test_assertions_->setText(QStringLiteral("-"));
    try {
        auto program = macros::compile(source, {}, nullptr, false);
        // Fork on the machine's owner thread. The user's original run state is untouched.
        auto copy = window_.runtime_.call([](Session& session) {
            if (session.machine().serial_attached() ||
                (session.machine().usb() && session.machine().usb()->attached()))
                throw Fault("Disconnect communication links before running an isolated test");
            return session.fork();
        });
        cancelled_ = std::make_shared<std::atomic_bool>(false);
        test_.emplace(std::async(std::launch::async, [copy = std::move(copy),
                                                      program = std::move(program),
                                                      flag = cancelled_]() mutable {
            macros::Cursor cursor;
            const auto next = [&](const Machine& machine) -> std::optional<TestStep> {
                const auto& p = machine.profile;
                const auto series = p.id == giii_sh4a_research.id                           ? "GIII"
                                    : p.id == fx_sh3_boot.id || p.id == fx_sh3_slim_boot.id ? "G"
                                                                                            : "GII";
                const auto step =
                    cursor.next(program, {machine.lcd_display_enabled() && !machine.deep_standby(),
                                          QString::fromLatin1(series)});
                if (!step)
                    return {};
                using Op = TestStep::Op;
                TestStep out{Op::wait, unsigned(step->line), u64(step->milliseconds)};
                const auto& args = step->keys;
                if (step->op == macros::Op::test) {
                    const auto& op = args.front();
                    if (op == "RUN") {
                        out.op = Op::run;
                        out.amount = args.at(1).toULongLong();
                    } else {
                        out.op = op == "DOWN"  ? Op::down
                                 : op == "UP"  ? Op::up
                                 : op == "REG" ? Op::reg
                                 : op == "MEM" ? Op::memory
                                               : Op::lcd;
                        for (qsizetype i = 1; i < args.size(); ++i)
                            out.operands.push_back(args.at(i).toStdString());
                    }
                } else {
                    out.op = step->op == macros::Op::tap    ? Op::tap
                             : step->op == macros::Op::hold ? Op::hold
                                                            : Op::wait;
                    for (const auto& key : args)
                        out.operands.push_back(key.toStdString());
                }
                return out;
            };
            return run_debug_test(std::move(copy), next, [flag] { return flag->load(); });
        }));
        test_result_->setText(ui("Running"));
        test_line_->setText(QStringLiteral("-"));
        test_assertions_->setText(QStringLiteral("-"));
        test_message_->clear();
        update_available();
    } catch (const std::exception& error) {
        test_result_->setText(ui("Failed"));
        test_message_->setText(localized_error(error.what()));
    }
}
// The display tick observes runtime stop transitions before the slower
// inspector timer. Refresh visible inspectors at the same stop.
void DebugWorkspace::refresh_on_stop() {
    refresh();
}
void DebugWorkspace::refresh() {
    using namespace std::chrono_literals;
    if (test_ && test_->wait_for(0ms) == std::future_status::ready) {
        try {
            const auto result = test_->get();
            test_result_->setText(result.passed      ? ui("Passed")
                                  : result.cancelled ? ui("Cancelled")
                                                     : ui("Failed"));
            test_line_->setText(dec(result.line));
            test_assertions_->setText(dec(result.assertions));
            auto message = localized_error(result.message.c_str());
            if (!result.expected.empty())
                message += QLatin1Char('\n') + ui("Expected %1, got %2")
                                                   .arg(QString::fromStdString(result.expected),
                                                        QString::fromStdString(result.actual));
            test_message_->setText(message);
        } catch (const std::exception& error) {
            test_result_->setText(ui("Failed"));
            test_message_->setText(localized_error(error.what()));
        }
        test_.reset();
        cancelled_.reset();
        update_available();
    }
    if (!available())
        return;
    const auto observed = window_.observation();
    update_basic_actions();
    edit_timer_->setEnabled(!observed.running && !window_.serial_connected());
    edit_port_->setEnabled(!observed.running && !window_.serial_connected());
    freeze_controls_->setEnabled(!observed.running && !window_.serial_connected());
    update_variable_actions();
    update_array_actions();
    update_string_actions();
    if (observed.cpu.cycles < cycle_origin_)
        cycle_origin_ = observed.cpu.cycles;
    if (control_->isVisible()) {
        control_pc_->setText(hx(observed.cpu.pc));
        control_pr_->setText(hx(observed.cpu.pr));
        control_cycles_->setText(dec(observed.cpu.cycles - cycle_origin_));
    }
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
                rtc_control1_->setText(hx(hw.rtc_control1));
                rtc_control2_->setText(hx(hw.rtc_control2));
                rtc_deadline_->setText(dec(hw.rtc_deadline));
                timer_table_->setRowCount(int(hw.timers.size()));
                for (std::size_t i = 0; i < hw.timers.size(); ++i) {
                    const auto& t = hw.timers[i];
                    set_row(timer_table_, int(i),
                            {QString::fromStdString(t.name), t.enabled ? ui("Yes") : ui("No"),
                             hx(t.counter), hx(t.reload), hx(t.control),
                             t.clock_ticks == 1
                                 ? dec(t.clock_cycles)
                                 : dec(t.clock_cycles) + QStringLiteral("/") + dec(t.clock_ticks),
                             t.enabled ? dec(t.deadline) : QStringLiteral("-")});
                }
            }
            if (ports_->isVisible()) {
                const auto editable = window_.runtime_.call(
                    [](Session& session) { return session.machine().debug_editable_ports(); });
                editable_port_table_->setRowCount(int(editable.size()));
                for (std::size_t i = 0; i < editable.size(); ++i) {
                    const auto& port = editable[i];
                    auto name = QString::fromStdString(port.name);
                    if (port.pins)
                        name += QStringLiteral(" [Q2…0 %1]")
                                    .arg(*port.pins & 7u, 3, 2, QLatin1Char('0'));
                    set_row(editable_port_table_, int(i),
                            {name, hx(port.address), dec(port.width),
                             hx(port.value, int(port.width * 2))});
                }
                port_table_->setRowCount(int(hw.latched_ports.size()));
                for (std::size_t i = 0; i < hw.latched_ports.size(); ++i)
                    set_row(port_table_, int(i),
                            {hx(hw.latched_ports[i].address), hx(hw.latched_ports[i].value)});
            }
            if (misc_->isVisible()) {
                const std::array<std::pair<QString, QString>, 11> fields{
                    {{ui("Deep standby"), observed.deep_standby ? ui("Yes") : ui("No")},
                     {QStringLiteral("MMU"), hw.mmu_enabled ? ui("Enabled") : ui("Disabled")},
                     {QStringLiteral("LCD"), observed.lcd_enabled ? ui("Enabled") : ui("Disabled")},
                     {ui("LCD writes"), dec(hw.lcd_writes)},
                     {QStringLiteral("ADC"), hw.adc_pending ? ui("Pending") : ui("Idle")},
                     {QStringLiteral("USB"),
                      hw.usb_attached ? ui("Connected") : ui("Disconnected")},
                     {ui("Serial baud rate"), dec(hw.serial_baud)},
                     {ui("Received bytes"), dec(hw.serial_incoming)},
                     {ui("Transmitted bytes"), dec(hw.serial_outgoing)},
                     {ui("Pending interrupts"), dec(hw.pending_interrupts.size())},
                     {ui("Unknown MMIO addresses"), dec(hw.unknown_ports.size())}}};
                hardware_table_->setRowCount(int(fields.size()));
                for (std::size_t i = 0; i < fields.size(); ++i)
                    set_row(hardware_table_, int(i), {fields[i].first, fields[i].second});
                irq_table_->setRowCount(int(hw.pending_interrupts.size()));
                for (std::size_t i = 0; i < hw.pending_interrupts.size(); ++i) {
                    const auto [event, level] = hw.pending_interrupts[i];
                    set_row(irq_table_, int(i), {hx(event), dec(level)});
                }
                misc_state_->hide();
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
            call_count_->setText(calls.paused_at
                                     ? ui("%1 (paused at cycle %2)")
                                           .arg(dec(calls.frames.size()), dec(*calls.paused_at))
                                     : dec(calls.frames.size()));
            capture_calls_->setToolTip(ui("Resuming capture starts a new call stack."));
            call_discontinuities_->setText(dec(calls.discontinuities));
            call_dropped_->setText(dec(calls.dropped));
            call_table_->setRowCount(int(calls.frames.size()));
            for (std::size_t i = 0; i < calls.frames.size(); ++i) {
                const auto& frame = calls.frames[calls.frames.size() - i - 1];
                set_row(call_table_, int(i),
                        {frame.kind == CallFrameKind::call        ? ui("Call")
                         : frame.kind == CallFrameKind::interrupt ? ui("Interrupt")
                                                                  : ui("Exception"),
                         hx(frame.site), hx(frame.target), hx(frame.return_pc), hx(frame.sp)});
            }
            stack_sp_->setText(hx(observed.cpu.r[15]));
            stack_pr_->setText(hx(observed.cpu.pr));
            stack_spc_->setText(hx(observed.cpu.spc));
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
            if (trace_->isVisible()) {
                const auto total = data.instructions.size();
                const auto visible = observed.running && data.instructions_enabled
                                         ? std::min<std::size_t>(512, total)
                                         : total;
                trace_count_->setText(visible < total
                                          ? ui("Last %1 of %2").arg(dec(visible), dec(total))
                                          : dec(total));
                trace_count_->setToolTip(ui("Pause emulation or capture to view all records."));
                trace_dropped_->setText(dec(data.instructions_dropped));
                QString text;
                for (const auto& t : std::span(data.instructions).last(visible))
                    text += dec(t.cycle).rightJustified(10) + QStringLiteral("  ") + hx(t.pc) +
                            QStringLiteral("  ") + hx(t.opcode, 4) + QStringLiteral("  ") +
                            QString::fromStdString(disassemble_sh(t.pc, t.opcode)) +
                            QLatin1Char('\n');
                update_text(instruction_log_, text);
            }
            if (ports_->isVisible()) {
                const auto total = data.ports.size();
                const auto visible = observed.running && data.ports_enabled
                                         ? std::min<std::size_t>(512, total)
                                         : total;
                port_count_->setText(visible < total
                                         ? ui("Last %1 of %2").arg(dec(visible), dec(total))
                                         : dec(total));
                port_count_->setToolTip(ui("Pause emulation or capture to view all records."));
                port_dropped_->setText(dec(data.ports_dropped));
                QString text;
                for (const auto& t : std::span(data.ports).last(visible))
                    text += dec(t.cycle).rightJustified(10) + QStringLiteral("  ") + hx(t.pc) +
                            (t.write ? QStringLiteral("  W ") : QStringLiteral("  R ")) +
                            hx(t.address) + QStringLiteral("  ") + hx(t.value, int(t.width * 2)) +
                            QLatin1Char('\n');
                update_text(port_log_, text);
            }
        }
        if (basic_->isVisible())
            refresh_basic();
        if (python_->isVisible() || python_values_->isVisible())
            refresh_python();
        if (variables_->isVisible() && variable_tabs_->currentIndex() == 1)
            refresh_arrays();
        if (variables_->isVisible() && variable_tabs_->currentIndex() == 2)
            refresh_strings();
        if (variables_->isVisible() && variable_tabs_->currentIndex() == 0) {
            const auto values = window_.runtime_.call(
                [](Session& session) { return inspect_basic_scalars(session.machine()); });
            variable_state_->setText(values.empty() ? ui("Native variable layout not recognized")
                                                    : QString{});
            variable_state_->setVisible(values.empty());
            const bool comparable = variable_table_->rowCount() == int(values.size());
            std::vector<bool> changed(values.size(), false);
            variable_table_->setRowCount(int(values.size()));
            for (std::size_t i = 0; i < values.size(); ++i) {
                const auto& scalar = values[i];
                QString value = QStringLiteral("-");
                if (scalar.value)
                    value = QString::fromStdString(*scalar.value);
                else if (scalar.complex) {
                    const auto& parts = *scalar.complex;
                    value = QString::fromStdString(parts.real +
                                                   (parts.imaginary.starts_with('-')
                                                        ? " - " + parts.imaginary.substr(1)
                                                        : " + " + parts.imaginary) +
                                                   "i");
                }
                const auto* prior = variable_table_->item(int(i), 2);
                const auto* address = variable_table_->item(int(i), 3);
                changed[i] = comparable && prior && address &&
                             address->text() == hx(scalar.address) && prior->text() != value;
                set_row(variable_table_, int(i),
                        {QString(QChar::fromLatin1(scalar.name)),
                         scalar.value         ? ui("Real")
                         : scalar.complex     ? ui("Complex")
                         : scalar.initialized ? ui("Unsupported record")
                                              : ui("Uninitialized"),
                         value, hx(scalar.address)});
                variable_table_->item(int(i), 0)->setData(Qt::UserRole,
                                                          bool(scalar.value || scalar.complex));
                variable_table_->item(int(i), 2)->setToolTip(value);
            }
            if (!comparable || std::ranges::any_of(changed, [](bool v) { return v; }))
                for (std::size_t i = 0; i < changed.size(); ++i)
                    mark_value(variable_table_->item(int(i), 2), changed[i]);
            update_variable_actions();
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
                         values[i] ? hx(*values[i], int(s.width * 2)) : QStringLiteral("-")});
            }
        }
    } catch (const std::exception& error) {
        if (misc_->isVisible()) {
            misc_state_->setText(localized_error(error.what()));
            misc_state_->show();
        }
    }
}

QDockWidget* DebugWorkspace::add_memory(bool visual, u32 address, unsigned id) {
    const bool restoring = id != 0;
    if (!restoring && !available())
        return nullptr;
    if (extra_.size() >= 12) {
        window_.report_error(ui("Close an additional memory view first."));
        return nullptr;
    }
    if (!restoring)
        id = ++next_view_;
    else
        next_view_ = std::max(next_view_, id);
    // Changing a dock title while it has a QMainWindow ancestor searches
    // all dock areas synchronously on Qt 6.4. Construct the replacement
    // outside the window until it has its final title and content.
    auto* panel = new QDockWidget(ui(visual ? "Memory visualizer" : "Memory view") +
                                  QStringLiteral(" %1").arg(id));
    panel->setAttribute(Qt::WA_DeleteOnClose);
    panel->setObjectName(QStringLiteral("debug-extra-memory-%1").arg(id));
    panel->setProperty("extraViewId", id);
    panel->setProperty("extraViewVisual", visual);
    auto* layout = page(panel);
    window_.addDockWidget(Qt::RightDockWidgetArea, panel);
    if (!extra_.empty() && extra_.back())
        window_.tabifyDockWidget(extra_.back(), panel);
    extra_.push_back(panel);
    windows_menu_->addAction(panel->toggleViewAction());
    // The main window owns the docks. Remove the non-owning entry synchronously
    // on destruction; the member timer is a context that dies with this workspace.
    QObject::connect(panel, &QObject::destroyed, &timer_,
                     [this, panel] { std::erase(extra_, panel); });
    auto* fields = new QHBoxLayout;
    layout->addLayout(fields);
    auto* location = new QLineEdit(hx(address));
    location->setObjectName(QStringLiteral("debug-extra-address"));
    fields->addWidget(location, 1);
    auto* count = new QSpinBox;
    count->setObjectName(QStringLiteral("debug-extra-count"));
    count->setRange(1, visual ? 512 : 4096);
    count->setValue(visual ? 128 : 256);
    fields->addWidget(count);
    auto* read = button(fields, "Read", "debug-extra-read");
    auto* status = label(layout);
    if (visual) {
        auto* height = new QSpinBox;
        height->setObjectName(QStringLiteral("debug-extra-height"));
        height->setRange(1, 512);
        height->setValue(64);
        fields->insertWidget(2, height);
        auto* format = new QComboBox;
        format->setObjectName(QStringLiteral("debug-extra-format"));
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
        live->setObjectName(QStringLiteral("debug-extra-live"));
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
                status->setText(localized_error(error.what()));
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
        search_mode->setObjectName("debug-extra-mode");
        pattern->setObjectName("debug-extra-pattern");
        search_mode->addItems({QStringLiteral("HEX"), QStringLiteral("UTF-8")});
        auto* range = new QSpinBox;
        range->setObjectName("debug-extra-range");
        range->setRange(1, 4 * 1024 * 1024);
        range->setValue(4096);
        search_row->addWidget(pattern, 1);
        search_row->addWidget(search_mode);
        search_row->addWidget(range);
        auto* search = button(search_row, "Search");
        auto* write = button(search_row, "Write RAM", "debug-extra-write");
        search->setObjectName("debug-extra-search");
        const auto input_bytes = [pattern, search_mode] {
            if (search_mode->currentIndex() == 0)
                return parse_bytes(pattern->text());
            const auto utf8 = pattern->text().toUtf8();
            if (utf8.isEmpty() || utf8.size() > 4096)
                throw Fault(ui("Enter 1 to 4096 bytes.").toStdString());
            return std::vector<u8>(utf8.begin(), utf8.end());
        };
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
                status->setText(localized_error(error.what()));
            }
        };
        QObject::connect(read, &QPushButton::clicked, panel, inspect);
        QObject::connect(location, &QLineEdit::returnPressed, panel, inspect);
        auto* more = button(search_row, "Next", "debug-extra-next");
        more->hide();
        struct Search {
            u64 resume = 0, end = 0;
            std::size_t offset = 0;
        };
        const auto page = std::make_shared<Search>();
        const auto reset = [page, more] {
            *page = {};
            more->hide();
        };
        for (auto* field : {location, pattern})
            QObject::connect(field, &QLineEdit::textChanged, panel, reset);
        QObject::connect(search_mode, &QComboBox::currentIndexChanged, panel, reset);
        QObject::connect(range, &QSpinBox::valueChanged, panel, reset);
        QObject::connect(read, &QPushButton::clicked, panel, reset);
        QObject::connect(write, &QPushButton::clicked, panel, reset);
        QObject::connect(location, &QLineEdit::returnPressed, panel, reset);
        const auto find_page = [this, location, input_bytes, range, output, status, more, page,
                                reset](bool first) {
            if (!available())
                return;
            try {
                if (first) {
                    reset();
                    page->resume = address_of(location->text());
                    page->end = page->resume + u64(range->value());
                }
                auto matches = window_.runtime_.call([start = u32(page->resume),
                                                      size = std::size_t(page->end - page->resume),
                                                      bytes = input_bytes()](Session& session) {
                    return debug_search_array(session.machine(), start, size, bytes, 257);
                });
                const bool next = matches.size() > 256;
                if (next) {
                    matches.pop_back();
                    page->resume = u64(matches.back()) + 1;
                }
                QString text;
                for (auto hit : matches)
                    text += hx(hit) + QLatin1Char('\n');
                output->setPlainText(text);
                more->setVisible(next);
                const auto from = page->offset + 1;
                page->offset += matches.size();
                status->setText(matches.empty() ? ui("No matches")
                                                : QStringLiteral("%1–%2%3")
                                                      .arg(qulonglong(from))
                                                      .arg(qulonglong(page->offset))
                                                      .arg(next ? QStringLiteral("+") : QString{}));
            } catch (const std::exception& error) {
                reset();
                output->clear();
                status->setText(localized_error(error.what()));
            }
        };
        QObject::connect(search, &QPushButton::clicked, panel, [find_page] { find_page(true); });
        QObject::connect(more, &QPushButton::clicked, panel, [find_page] { find_page(false); });
        QObject::connect(
            write, &QPushButton::clicked, panel, [this, location, input_bytes, inspect, status] {
                if (!available() || window_.serial_connected())
                    return;
                try {
                    const auto start = address_of(location->text());
                    const auto bytes = input_bytes();
                    const auto head =
                        QByteArray(reinterpret_cast<const char*>(bytes.data()),
                                   qsizetype(std::min<std::size_t>(bytes.size(), 16)));
                    const auto detail = hx(start) + QStringLiteral("  /  ") +
                                        ui("%1 bytes").arg(dec(bytes.size())) + QLatin1Char('\n') +
                                        QString::fromLatin1(head.toHex(' ').toUpper()) +
                                        (bytes.size() > 16 ? QStringLiteral(" …") : QString{});
                    if (QMessageBox::question(&window_, ui("Write RAM"),
                                              ui("Replace the specified bytes in virtual RAM?") +
                                                  QStringLiteral("\n\n") + detail,
                                              QMessageBox::Yes | QMessageBox::No,
                                              QMessageBox::No) != QMessageBox::Yes)
                        return;
                    window_.set_running(false);
                    window_.runtime_.call([start, bytes](Session& session) {
                        session.machine().debug_write_array(start, bytes);
                    });
                    inspect();
                } catch (const std::exception& error) {
                    status->setText(localized_error(error.what()));
                }
            });
    }
    if (!restoring) {
        panel->show();
        panel->raise();
        read->click();
    }
    return panel;
}

QVariantList DebugWorkspace::extra_layout_views() const {
    QVariantList result;
    for (const auto* panel : extra_) {
        QVariantMap view{
            {QStringLiteral("id"), panel->property("extraViewId")},
            {QStringLiteral("visual"), panel->property("extraViewVisual")},
            {QStringLiteral("address"),
             panel->findChild<QLineEdit*>(QStringLiteral("debug-extra-address"))->text()},
            {QStringLiteral("count"),
             panel->findChild<QSpinBox*>(QStringLiteral("debug-extra-count"))->value()}};
        if (view.value(QStringLiteral("visual")).toBool()) {
            view.insert(QStringLiteral("height"),
                        panel->findChild<QSpinBox*>(QStringLiteral("debug-extra-height"))->value());
            view.insert(
                QStringLiteral("format"),
                panel->findChild<QComboBox*>(QStringLiteral("debug-extra-format"))->currentIndex());
            view.insert(
                QStringLiteral("live"),
                panel->findChild<QCheckBox*>(QStringLiteral("debug-extra-live"))->isChecked());
        } else {
            view.insert("mode", panel->findChild<QComboBox*>("debug-extra-mode")->currentIndex());
            view.insert("range", panel->findChild<QSpinBox*>("debug-extra-range")->value());
        }
        result.push_back(view);
    }
    return result;
}
bool DebugWorkspace::restore_layout_views(const QVariantList& views) {
    if (views.size() > 12)
        return false;
    std::vector<unsigned> ids;
    for (const auto& item : views) {
        const auto view = item.toMap();
        const auto id = view.value(QStringLiteral("id")).toUInt();
        if (!id || id > 1000000 || std::ranges::find(ids, id) != ids.end() ||
            view.value(QStringLiteral("address")).toString().size() > 64)
            return false;
        ids.push_back(id);
    }
    while (!extra_.empty()) {
        auto* panel = extra_.back();
        extra_.pop_back();
        // Qt 6.4 can retain the tab's QWidgetItem until the next layout
        // pass. Detach synchronously before destroying its widget.
        window_.removeDockWidget(panel);
        delete panel;
    }
    for (const auto& item : views) {
        const auto view = item.toMap();
        const bool visual = view.value(QStringLiteral("visual")).toBool();
        auto* panel = add_memory(visual, 0x88000000, view.value(QStringLiteral("id")).toUInt());
        panel->findChild<QLineEdit*>(QStringLiteral("debug-extra-address"))
            ->setText(view.value(QStringLiteral("address")).toString());
        panel->findChild<QSpinBox*>(QStringLiteral("debug-extra-count"))
            ->setValue(view.value(QStringLiteral("count")).toInt());
        if (visual) {
            panel->findChild<QSpinBox*>(QStringLiteral("debug-extra-height"))
                ->setValue(view.value(QStringLiteral("height")).toInt());
            panel->findChild<QComboBox*>(QStringLiteral("debug-extra-format"))
                ->setCurrentIndex(std::clamp(view.value(QStringLiteral("format")).toInt(), 0, 3));
            panel->findChild<QCheckBox*>(QStringLiteral("debug-extra-live"))
                ->setChecked(view.value(QStringLiteral("live")).toBool());
        } else {
            panel->findChild<QComboBox*>("debug-extra-mode")
                ->setCurrentIndex(view.value("mode").toInt() == 1 ? 1 : 0);
            panel->findChild<QSpinBox*>("debug-extra-range")
                ->setValue(view.value("range", 4096).toInt());
        }
    }
    update_available();
    return true;
}
} // namespace emu98::desktop

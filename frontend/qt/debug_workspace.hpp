#pragma once
#include "emu98/debug_tools.hpp"
#include <QTimer>
#include <QVariant>
#include <atomic>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <vector>

class QAction;
class QDockWidget;
class QMenu;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QCheckBox;
class QComboBox;
class QTableWidget;
class QTableView;
class QTabWidget;
class QWidget;
class QString;

namespace emu98::desktop {
class CalculatorWindow;
class ArrayGridModel;
QString python_scope_name(const PythonVariable& var, bool include_owner);
class DebugWorkspace {
  public:
    explicit DebugWorkspace(CalculatorWindow& window);
    ~DebugWorkspace();
    void hide_all();
    QVariantList extra_layout_views() const;
    bool restore_layout_views(const QVariantList& views);
    std::vector<QDockWidget*> panels() const;
    void update_available();
    void refresh_on_stop();
    void run_test(const QString& source);
    std::size_t python_frame_depth() const;
    void set_busy(bool busy);
    void retranslate();

  private:
    CalculatorWindow& window_;
    QMenu* menu_ = nullptr;
    QMenu* windows_menu_ = nullptr;
    QTimer timer_;
    std::vector<QDockWidget*> docks_;
    std::vector<QDockWidget*> extra_;
    unsigned next_view_ = 0;
    bool busy_ = false;
    QDockWidget *control_ = nullptr, *timers_ = nullptr, *ports_ = nullptr, *stack_ = nullptr,
                *trace_ = nullptr, *misc_ = nullptr, *symbols_ = nullptr, *tester_ = nullptr,
                *variables_ = nullptr, *freezes_ = nullptr, *basic_ = nullptr;
    QLabel *control_pc_ = nullptr, *control_pr_ = nullptr, *control_cycles_ = nullptr,
           *rtc_control1_ = nullptr, *rtc_control2_ = nullptr, *rtc_deadline_ = nullptr,
           *stack_sp_ = nullptr, *stack_pr_ = nullptr, *stack_spc_ = nullptr,
           *trace_count_ = nullptr, *trace_dropped_ = nullptr, *port_count_ = nullptr,
           *port_dropped_ = nullptr, *misc_state_ = nullptr, *test_result_ = nullptr,
           *test_line_ = nullptr, *test_assertions_ = nullptr, *test_message_ = nullptr,
           *variable_state_ = nullptr, *call_count_ = nullptr, *call_discontinuities_ = nullptr,
           *call_dropped_ = nullptr, *basic_state_ = nullptr, *basic_current_program_ = nullptr,
           *basic_current_line_ = nullptr;
    QTableWidget *timer_table_ = nullptr, *port_table_ = nullptr, *stack_table_ = nullptr,
                 *symbol_table_ = nullptr, *variable_table_ = nullptr, *call_table_ = nullptr,
                 *editable_port_table_ = nullptr, *freeze_table_ = nullptr, *basic_table_ = nullptr,
                 *basic_frames_ = nullptr, *hardware_table_ = nullptr, *irq_table_ = nullptr;
    QComboBox* basic_programs_ = nullptr;
    QLineEdit* basic_find_ = nullptr;
    QPushButton *basic_find_prev_ = nullptr, *basic_find_next_ = nullptr;
    QLabel* basic_find_count_ = nullptr;
    QWidget* basic_controls_ = nullptr;
    QCheckBox* basic_enable_ = nullptr;
    QPushButton *basic_continue_ = nullptr, *basic_next_ = nullptr, *basic_over_ = nullptr,
                *basic_out_ = nullptr, *basic_pause_ = nullptr, *basic_toggle_ = nullptr;
    QPushButton* basic_edit_ = nullptr;
    QDockWidget *python_ = nullptr, *python_values_ = nullptr;
    QCheckBox* python_enable_ = nullptr;
    QPushButton *python_continue_ = nullptr, *python_next_ = nullptr, *python_over_ = nullptr,
                *python_out_ = nullptr, *python_pause_ = nullptr, *python_toggle_ = nullptr,
                *python_edit_ = nullptr, *python_select_ = nullptr, *python_assign_ = nullptr;
    QLabel *python_state_ = nullptr, *python_file_ = nullptr, *python_line_ = nullptr;
    QTableWidget *python_table_ = nullptr, *python_frames_ = nullptr, *python_vars_ = nullptr;
    PythonDebugInspection py_;
    u64 python_stop_cycle_ = 0;
    bool basic_can_over_ = false, basic_can_out_ = false;
    std::optional<BasicLocation> basic_last_stop_;
    u64 basic_last_stop_cycle_ = 0;
    std::string basic_shown_digest_;
    std::optional<int> basic_marked_row_;
    QTabWidget* port_tabs_ = nullptr;
    QTabWidget* variable_tabs_ = nullptr;
    QTableWidget* array_catalog_ = nullptr;
    QTableView* array_grid_ = nullptr;
    ArrayGridModel* array_model_ = nullptr;
    QLabel* array_state_ = nullptr;
    QLabel* string_state_ = nullptr;
    QTableWidget* string_table_ = nullptr;
    std::vector<BasicString> strings_;
    bool strings_observed_ = false;
    QPushButton* edit_string_ = nullptr;
    QPushButton* edit_array_ = nullptr;
    std::vector<BasicArrayInfo> array_infos_;
    QWidget* freeze_controls_ = nullptr;
    QPlainTextEdit *port_log_ = nullptr, *instruction_log_ = nullptr, *script_ = nullptr;
    QCheckBox *capture_ports_ = nullptr, *capture_instructions_ = nullptr,
              *capture_calls_ = nullptr;
    QPushButton *run_test_ = nullptr, *cancel_test_ = nullptr, *edit_timer_ = nullptr,
                *edit_variable_ = nullptr, *inspect_variable_ = nullptr, *edit_port_ = nullptr;
    u64 cycle_origin_ = 0;
    std::optional<std::future<DebugTestResult>> test_;
    std::shared_ptr<std::atomic_bool> cancelled_;
    std::vector<DebugSymbol> symbol_list_;
    QDockWidget* dock(const char* label, const char* name);
    QDockWidget* add_memory(bool visual, u32 address = 0x88000000, unsigned id = 0);
    void refresh();
    void build_python();
    void refresh_python();
    void update_python_actions();
    void run_selected_program(bool python, BasicStep step);
    void python_action(const std::function<void(Machine&)>& action);
    void select_python();
    void edit_python_variable();
    void refresh_basic();
    void mark_basic_row(std::optional<int> row);
    void find_basic(int direction);
    void basic_action(int action);
    void update_basic_actions();
    void update_variable_actions();
    void edit_variable();
    void refresh_arrays();
    void refresh_strings();
    void update_string_actions();
    void edit_string();
    void update_array_actions();
    void edit_array_cell();
    bool available() const;
    void set_trace();
    void edit_timer();
    void edit_port();
};
} // namespace emu98::desktop

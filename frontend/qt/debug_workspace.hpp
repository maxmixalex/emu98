#pragma once
#include "emu98/debug_tools.hpp"
#include <QTimer>
#include <atomic>
#include <future>
#include <memory>
#include <optional>
#include <vector>

class QAction;
class QDockWidget;
class QMenu;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QCheckBox;
class QComboBox;
class QTableWidget;
class QTabWidget;
class QWidget;
class QString;

namespace emu98::desktop {
class CalculatorWindow;
class DebugWorkspace {
  public:
    explicit DebugWorkspace(CalculatorWindow& window);
    ~DebugWorkspace();
    void hide_all();
    void update_available();
    void set_busy(bool busy);
    void retranslate();

  private:
    CalculatorWindow& window_;
    QMenu* menu_ = nullptr;
    QTimer timer_;
    std::vector<QDockWidget*> docks_;
    std::vector<QDockWidget*> extra_;
    unsigned next_view_ = 0;
    bool busy_ = false;
    QDockWidget *control_ = nullptr, *timers_ = nullptr, *ports_ = nullptr, *stack_ = nullptr,
                *trace_ = nullptr, *misc_ = nullptr, *symbols_ = nullptr, *tester_ = nullptr,
                *variables_ = nullptr, *freezes_ = nullptr, *basic_ = nullptr;
    QLabel *control_state_ = nullptr, *rtc_ = nullptr, *stack_state_ = nullptr,
           *trace_state_ = nullptr, *port_state_ = nullptr, *misc_state_ = nullptr,
           *test_result_ = nullptr, *variable_state_ = nullptr, *call_state_ = nullptr,
           *basic_state_ = nullptr;
    QTableWidget *timer_table_ = nullptr, *port_table_ = nullptr, *stack_table_ = nullptr,
                 *symbol_table_ = nullptr, *variable_table_ = nullptr, *call_table_ = nullptr,
                 *editable_port_table_ = nullptr, *freeze_table_ = nullptr, *basic_table_ = nullptr,
                 *basic_frames_ = nullptr;
    QComboBox* basic_programs_ = nullptr;
    QWidget* basic_controls_ = nullptr;
    QTabWidget* port_tabs_ = nullptr;
    QWidget* freeze_controls_ = nullptr;
    QPlainTextEdit *port_log_ = nullptr, *instruction_log_ = nullptr, *script_ = nullptr;
    QCheckBox *capture_ports_ = nullptr, *capture_instructions_ = nullptr,
              *capture_calls_ = nullptr;
    QPushButton *run_test_ = nullptr, *cancel_test_ = nullptr, *edit_timer_ = nullptr,
                *edit_variable_ = nullptr, *edit_port_ = nullptr;
    u64 cycle_origin_ = 0;
    std::optional<std::future<DebugTestResult>> test_;
    std::shared_ptr<std::atomic_bool> cancelled_;
    std::vector<DebugSymbol> symbol_list_;
    QDockWidget* dock(const char* label, const char* name);
    void add_memory(bool visual, u32 address = 0x88000000);
    void refresh();
    void refresh_basic();
    void basic_action(int action);
    bool available() const;
    void set_trace();
    void edit_timer();
    void edit_port();
    void run_test();
};
} // namespace emu98::desktop

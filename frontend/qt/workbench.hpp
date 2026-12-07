#pragma once
#include "emu98/session.hpp"

#include <QElapsedTimer>
#include <QImage>
#include <QMainWindow>
#include <QStringList>
#include <QTimer>

#include <map>
#include <string>

class QAction;
class QCloseEvent;
class QComboBox;
class QDockWidget;
class QDragEnterEvent;
class QDropEvent;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QWidget;

namespace emu98::desktop {
class Screen;
std::unique_ptr<Machine> open_image(const QString& path);

class CalculatorWindow final : public QMainWindow {
  public:
    explicit CalculatorWindow(std::unique_ptr<Machine> machine = {}, const QString& source = {},
                              bool test_mode = false);
    CalculatorWindow(Session session, const QString& source, bool test_mode = false);
    ~CalculatorWindow() override;
    // Shared by dialogs and the offscreen integration test; requires paused execution.
    void save_state_file(const QString& path);
    void load_state_file(const QString& path);
    Machine& machine() {
        return session_.machine();
    }
    const QImage& rendered() const;
    void advance(u64 cycles);
    void refresh();
    void set_running(bool running);
    void developer_layout();

  protected:
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    bool event(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

  private:
    Session session_;
    QString source_;
    bool test_mode_ = false;
    Screen* screen_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QWidget* calculator_ = nullptr;
    QLabel* caption_ = nullptr;
    QLabel* model_status_ = nullptr;
    QAction* run_action_ = nullptr;
    QAction* step_action_ = nullptr;
    QAction* reset_action_ = nullptr;
    QAction* import_action_ = nullptr;
    QAction* save_action_ = nullptr;
    QAction* screenshot_action_ = nullptr;
    QAction* copy_action_ = nullptr;
    QAction* duplicate_action_ = nullptr;
    QAction* state_save_action_ = nullptr;
    QAction* state_load_action_ = nullptr;
    QAction* state_fork_action_ = nullptr;
    QAction* release_keys_action_ = nullptr;
    QMenu* recent_menu_ = nullptr;
    QComboBox* speed_ = nullptr;
    QDockWidget* registers_dock_ = nullptr;
    QDockWidget* memory_dock_ = nullptr;
    QDockWidget* log_dock_ = nullptr;
    QDockWidget* disassembly_dock_ = nullptr;
    QPlainTextEdit* registers_ = nullptr;
    QPlainTextEdit* memory_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    QPlainTextEdit* disassembly_ = nullptr;
    QLineEdit* memory_address_ = nullptr;
    QLineEdit* breakpoint_address_ = nullptr;
    QLineEdit* disassembly_address_ = nullptr;
    QComboBox* breakpoint_list_ = nullptr;
    QPushButton* follow_pc_ = nullptr;
    std::vector<u32> displayed_breakpoints_;
    QSpinBox* memory_count_ = nullptr;
    QMetaObject::Connection focus_connection_;
    QTimer timer_;
    QElapsedTimer wall_clock_;
    QElapsedTimer sample_clock_;
    QElapsedTimer inspector_clock_;
    u64 sample_cycles_ = 0;
    double measured_rate_ = 0;
    std::map<int, std::string> keyboard_down_;
    std::map<std::string, unsigned> held_;

    void build_calculator();
    void build_actions();
    void build_docks();
    void update_actions();
    void update_registers();
    void update_breakpoints();
    void update_disassembly();
    void tick();
    void press(const std::string& key);
    void release(const std::string& key);
    void release_inputs();
    void report_error(const QString& message);
    void note(const QString& message);
    void choose_open();
    void load_path(const QString& path);
    void remember_path(const QString& path);
    void rebuild_recent();
    bool confirm_discard();
    bool save_flash();
    void save_screen();
    void import_files();
    void import_paths(const QStringList& paths);
    void save_state();
    void load_state(const QString& selected = {});
    void fork_window();
    void inspect_memory();
    void configure_breakpoint();
    void restart();
    void step_once();
    void new_window(bool duplicate);
    void restore_preferences();
    void store_preferences();
};
} // namespace emu98::desktop

#pragma once
#include <atomic>
#include <QProgressDialog>
#include "emu98/runtime.hpp"
#include "display.hpp"
#include "keybindings.hpp"
#include "lcd_gif.hpp"

#include <QElapsedTimer>
#include <QHash>
#include <QSet>
#include <QImage>
#include <QDateTime>
#include <QFileInfo>
#include <QMainWindow>
#include <QVariant>
#include <QStringList>
#include <QTimer>

#include <map>
#include <string>

class QAction;
class QFormLayout;
class QCloseEvent;
class QComboBox;
class QDockWidget;
class QDragEnterEvent;
class QDropEvent;
class QKeyEvent;
class QLabel;
class QJsonArray;
class QLineEdit;
class QListWidget;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QScrollArea;
class QStackedWidget;
class QSplitter;
class QWidget;

namespace emu98::desktop {
inline QString sd_image_name(QString path, bool vhd) {
    const auto suffix = vhd ? QStringLiteral(".vhd") : QStringLiteral(".img");
    if (path.endsWith(suffix, Qt::CaseInsensitive))
        return path;
    for (const auto* known : {".img", ".vhd", ".bin"}) {
        if (path.endsWith(QLatin1String(known), Qt::CaseInsensitive)) {
            path.chop(4);
            break;
        }
    }
    return path + suffix;
}

// QFileInfo can query the filesystem again when an absent file appears.
// Keep the actual values that were confirmed in the save dialog.
struct OutputStamp {
    qint64 size = -1;
    QDateTime modified;
    OutputStamp() = default;
    explicit OutputStamp(const QString& path) {
        const QFileInfo file(path);
        if (file.exists()) {
            size = file.size();
            modified = file.lastModified();
        }
    }
    bool operator==(const OutputStamp&) const = default;
};

class Screen;
struct SkinDefinition;
QWidget* preview_lcd(const SkinDefinition& skin, const std::array<u8, 1024>& frame,
                     const LcdPalette& palette, int contrast, QWidget* parent);
class StoragePanel;
class DebugWorkspace;
const char* dock_description(const QString& name);
std::unique_ptr<Machine> open_image(const QString& path);

// Shared native widget construction for the live memory inspector and layout preview.
struct MemoryInspectorWidgets {
    QLineEdit* address;
    QSpinBox* count;
    QPushButton* read;
    QPushButton* pc;
    QComboBox* watch_mode;
    QPushButton* watch_add;
    QPlainTextEdit* memory;
};
MemoryInspectorWidgets build_memory_inspector(QDockWidget* dock);

class CalculatorWindow final : public QMainWindow {
  public:
    explicit CalculatorWindow(std::unique_ptr<Machine> machine = {}, const QString& source = {},
                              bool test_mode = false);
    CalculatorWindow(Session session, const QString& source, bool test_mode = false);
    ~CalculatorWindow() override;
    // Shared by dialogs and the offscreen integration test; requires paused execution.
    void show_manual(const QString& topic = {}, const QString& symbol = {});
    void save_state_file(const QString& path);
    void load_state_file(const QString& path);
    RuntimeObservation observation() const;
    void connect_serial(CalculatorWindow& peer);
    void disconnect_serial();
    bool serial_connected() const {
        return bool(serial_link_) || runtime_.observation().physical_serial;
    }
    void connect_host_serial(const QString& path);
    // Offscreen test injection only, serialized on the owner thread.
    template <class F> auto test_machine(F&& fn) -> std::invoke_result_t<F, Machine&> {
        if (!test_mode_ || observation().running)
            throw Fault("Test access requires a paused test window");
        return runtime_.call([operation = std::forward<F>(fn)](Session& session) mutable {
            return std::invoke(operation, session.machine());
        });
    }
    template <class F> auto test_session(F&& fn) -> std::invoke_result_t<F, Session&> {
        if (!test_mode_ || observation().running)
            throw Fault("Test access requires a paused test window");
        return runtime_.call(std::forward<F>(fn));
    }
    const QImage& rendered() const;
    void advance(u64 cycles);
    void refresh();
    void set_running(bool running);
    void developer_layout();
    void calculator_layout();
    void storage_layout();
    void basic_layout();
    void open_program_editor(const QString& path = {}, const QString& text = {}, int line = 0);
    void python_layout();
    void select_skin(const QString& path);
    void use_automatic_skin();
    QString current_skin_path() const {
        return skin_path_;
    }
    void select_lcd_palette(const QString& id);
    void set_split_display(bool enabled, bool preserve_placement = false);
    void set_rotation(int target, int degrees);
    void set_host_bindings(HostBindings bindings);
    QString lcd_palette_id() const {
        return display_.selected;
    }

  protected:
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

  private:
    friend class DebugWorkspace;
    friend class ProgramEditor;
    bool close_program_editor();
    SessionRuntime runtime_;
    std::unique_ptr<DebugWorkspace> debug_workspace_;
    std::shared_ptr<SerialRuntimeLink> serial_link_;
    // GUI-thread observer; reciprocal detach runs before either runtime is destroyed.
    CalculatorWindow* serial_peer_ = nullptr;
    bool serial_left_ = false;
    QAction* serial_connect_action_ = nullptr;
    QAction* host_serial_action_ = nullptr;
    QAction* serial_disconnect_action_ = nullptr;
    QLabel* serial_status_ = nullptr;
    unsigned serial_window_id_ = 0;
    bool auto_accelerate_link_ = false;
    void choose_serial_peer();
    void update_serial_status();
    void detach_serial(bool update_self);
    QString source_;
    bool test_mode_ = false;
    Screen* screen_ = nullptr;
    Screen* dock_screen_ = nullptr;
    QDockWidget* lcd_dock_ = nullptr;
    QDockWidget* keypad_dock_ = nullptr;
    bool changing_split_ = false;
    bool split_layout_needs_sizing_ = true;
    std::map<QString, int> joined_dock_widths_;
    int joined_calculator_width_ = 0;
    void restore_joined_dock_widths();
    void queue_fullscreen_sync();
#ifdef Q_OS_WIN
    QTimer fullscreen_guard_;
    void refresh_fullscreen_taskbar();
    bool fullscreen_sync_pending_ = false;
    bool fullscreen_shell_marked_ = false;
#endif
    bool closing_ = false;
    void sync_calculator_docks();
    bool split_display_ = false;
    QAction* split_action_ = nullptr;
    std::array<int, 3> rotations_{};
    std::array<QMenu*, 3> rotation_menus_{};
    void apply_rotations();
    QListWidget* recent_list_ = nullptr;
    QLabel* welcome_empty_ = nullptr;
    HostBindings bindings_ = default_host_bindings();
    QString keyboard_layout_;
    QString hotkey_profile_;
    void select_hotkeys(const QString& reference, bool remember);
    void rebuild_hotkey_menu(QMenu* menu);
    void preferences(const QString& editor_language = {});
    void manage_layouts(QString* pending = nullptr);
    void import_dropped_resources(const QStringList& paths);
    bool storage_drop_at(const QPoint& global) const;
    void dispatch_file_drop(QDropEvent& event, const QPoint& global, bool commit);
    void rebuild_layout_menu();
    void apply_builtin_layout(const char* filename);
    bool apply_layout_recipe(const QJsonArray& variants);
    bool apply_saved_layout(const QByteArray& state, const QByteArray& geometry, bool split,
                            const QVariantList& extra_views);
    QMenu* layout_menu_ = nullptr;
    void rom_wizard();
    void rom_information();
    void retranslate();
    void refresh_recent_list();
    QStackedWidget* pages_ = nullptr;
    QSplitter* calculator_split_ = nullptr;
    QWidget* calculator_ = nullptr;
    QScrollArea* calculator_scroll_ = nullptr;
    QString skin_path_;
    bool automatic_skin_ = true;
    QAction* auto_skin_action_ = nullptr;
    void select_manual_skin(const QString& path);
    void install_skin(const QString& path);
    void apply_rom_skin();
    DisplayPreferences display_;
    bool shift_pending_ = false, last_lcd_powered_ = false, last_slim_backlight_ = false;
    QAction* backlight_action_ = nullptr;
    QMenu* display_menu_ = nullptr;
    void apply_lcd_palette();
    void rebuild_display_menu();
    void manage_palettes();
    void toggle_backlight();
    void refresh_backlight();
    void refresh_backlight(const RuntimeObservation& observed);
    void refresh_observation(const RuntimeObservation& observed, bool force);
    QLabel* model_status_ = nullptr;
    QLabel* profile_status_ = nullptr;
    QLabel* rom_status_ = nullptr;
    QLabel* firmware_status_ = nullptr;
    QAction* rom_information_action_ = nullptr;
    QLabel* pc_status_ = nullptr;
    QLabel* cycles_status_ = nullptr;
    QLabel* speed_status_ = nullptr;
    QLabel* battery_status_ = nullptr;
    RomIdentity rom_identity_;
    void update_identity();
    int storage_size_style_ = 0, filename_encoding_ = 0;
    int gif_fps_ = 10, gif_scale_ = 1;
    u16 gif_delay_ = 10;
    enum class LogLevel : u8 { debug, info, warning, error };
    LogLevel log_level_ = LogLevel::info;
    std::vector<std::pair<LogLevel, QString>> log_records_;
    void rebuild_log();
    QAction* run_action_ = nullptr;
    QAction* step_action_ = nullptr;
    QAction* reset_action_ = nullptr;
    QAction* battery_action_ = nullptr;
    void edit_battery();
    std::function<void()> battery_fields(QWidget* panel, QFormLayout* form);
    QAction* exit_exam_action_ = nullptr;
    bool shown_exam_ = false;
    bool shown_sd_busy_ = false;
    void exit_examination_mode();
    QAction* import_action_ = nullptr;
    QAction* sd_import_action_ = nullptr;
    QAction* storage_action_ = nullptr;
    QAction* msc_mount_action_ = nullptr;
    QAction* save_action_ = nullptr;
    QAction* screenshot_action_ = nullptr;
    QAction* gif_action_ = nullptr;
    QTimer gif_timer_;
    QElapsedTimer gif_clock_;
    std::optional<LcdGif> gif_;
    QString gif_path_;
    OutputStamp gif_stamp_;
    void toggle_gif();
    void sample_gif();
    void stop_gif(const QString& reason = {});
    void update_gif_action();
    QAction* copy_action_ = nullptr;
    QAction* duplicate_action_ = nullptr;
    QAction* state_save_action_ = nullptr;
    QAction* state_load_action_ = nullptr;
    QAction* state_fork_action_ = nullptr;
    QAction* release_keys_action_ = nullptr;
    QMenu* recent_menu_ = nullptr;
    QComboBox* speed_ = nullptr;
    QDockWidget* registers_dock_ = nullptr;
    QDockWidget* breakpoints_dock_ = nullptr;
    QDockWidget* watchpoints_dock_ = nullptr;
    QDockWidget* memory_dock_ = nullptr;
    QDockWidget* log_dock_ = nullptr;
    QDockWidget* disassembly_dock_ = nullptr;
    QPlainTextEdit* registers_ = nullptr;
    QPlainTextEdit* memory_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    QPlainTextEdit* disassembly_ = nullptr;
    QLineEdit* memory_address_ = nullptr;
    QLineEdit* breakpoint_address_ = nullptr;
    QLineEdit* breakpoint_condition_ = nullptr;
    QLineEdit* disassembly_address_ = nullptr;
    QComboBox* breakpoint_list_ = nullptr;
    QPushButton* follow_pc_ = nullptr;
    std::vector<u32> displayed_breakpoints_;
    std::vector<ConditionalBreakpoint> displayed_conditional_breakpoints_;
    QSpinBox* memory_count_ = nullptr;
    QComboBox* watch_mode_ = nullptr;
    QComboBox* watch_list_ = nullptr;
    std::vector<Watchpoint> displayed_watchpoints_;
    std::optional<WatchpointHit> displayed_watch_hit_;
    QMetaObject::Connection focus_connection_;
    QTimer timer_;
    QElapsedTimer inspector_clock_;
    std::string reported_fault_;
    bool shown_running_ = false, shown_breakpoint_ = false;
    bool storage_dialog_active_ = false;
    QTimer storage_notice_;
    std::shared_ptr<const unsigned> storage_mount_id_;
    bool resume_after_storage_ = false;
    QDockWidget* storage_dock_ = nullptr;
    StoragePanel* storage_panel_ = nullptr;
    void storage_busy(bool busy, const QString& message = {});
    std::optional<std::future<void>> import_future_;
    std::shared_ptr<std::atomic<std::size_t>> import_progress_count_;
    std::shared_ptr<std::atomic_bool> import_cancel_;
    QProgressDialog* import_progress_ = nullptr;
    int import_total_ = 0;
    bool import_programs_ = false;
    bool resume_after_import_ = false;
    void finish_import();
    void set_busy(bool busy);
    void browse_storage();
    void mount_storage();
    std::map<int, std::string> keyboard_down_;
    std::map<std::string, unsigned> held_, manual_held_;

    void build_calculator();
    bool manage_skins(QString* pending = nullptr);
    QComboBox* populate_skin_choices(QComboBox* choices = nullptr);
    void build_actions();
    void build_docks();
    void update_actions();
    void update_skin_checks();
    void apply_status_order(const QStringList& order);
    QStringList status_order_;
    void update_registers();
    void update_breakpoints();
    void update_watchpoints(const RuntimeObservation& observed);
    void update_disassembly();
    void tick();
    void press(const std::string& key);
    void release(const std::string& key);
    void release_inputs();
    void release_manual_inputs();
    bool finish_recording(bool leaving);
    struct KeyEvent {
        u64 delay_ms;
        std::string key;
        bool down;
        bool tap = false;
        int step = 0;
    };
    using Macro = std::vector<KeyEvent>;
    Macro recording_, playing_;
    bool recording_keys_ = false, recording_full_ = false;
    u64 last_event_cycle_ = 0, next_event_cycle_ = 0;
    std::size_t play_index_ = 0;
    QAction *record_keys_ = nullptr, *play_keys_ = nullptr;
    struct MacroBatch {
        Macro events;
        bool factory = false;
    };
    struct MacroRecipe {
        QString title;
        QStringList operations;
        std::function<MacroBatch()> advance;
        bool confirmed = false;
    } playback_recipe_;
    bool handling_macro_ = false;
    void edit_script(const QString& path, const QString& text, int line, bool test);
    void run_script(const QString& text, bool test);
    MacroRecipe read_macro(const QString& path, const QString& source = {}) const;
    void start_macro(const QString& path, const QString& source = {});
    QString last_macro_;
    QHash<QString, QSet<QString>> folded_macro_rows_;
    void build_keyboard_menu(QMenu* menu);
    void record_key(const std::string& key, bool down);
    void toggle_record_keys();
    void play_next();
    void show_playback(const QString& title);
    void update_playback(int step);
    void close_playback();
    QAction* recording_space_ = nullptr;
    QAction* macro_indicator_ = nullptr;
    QAction* gif_indicator_ = nullptr;
    void update_activity();
    QAction* playback_action_ = nullptr;
    QLabel* playback_label_ = nullptr;
    QWidget* playback_ = nullptr;
    QWidget* keypad_shade_ = nullptr;
    bool lock_playback_keys_ = true;
    std::vector<int> tap_steps_;
    bool playback_locked() const {
        return !playing_.empty() && lock_playback_keys_;
    }
    void manage_macros(bool play);
    void report_error(const QString& message);
    void note(const QString& message, LogLevel level = LogLevel::info);
    void choose_open();
    void load_path(const QString& path, std::unique_ptr<Machine> inspected = {});
    void remember_path(const QString& path);
    void rebuild_recent();
    bool confirm_discard();
    bool confirm_sd_discard();
    bool save_sd();
    void convert_sd_image();
    enum class SdAction : std::uint8_t { create, direct, readonly, eject, choose };
    void change_sd(SdAction mode, const QString& selected = {});
    std::optional<SdAction> choose_sd_action(const QString& path);
    QAction* sd_create_action_ = nullptr;
    QAction* sd_attach_action_ = nullptr;
    QAction* sd_readonly_action_ = nullptr;
    void mount_sd();
    QAction* sd_mount_action_ = nullptr;
    QAction* sd_export_action_ = nullptr;
    QAction* sd_eject_action_ = nullptr;
    bool save_flash();
    void save_screen();
    void import_files(std::string directory = {}, std::optional<bool> main_memory = {});
    void import_paths(const QStringList& paths, std::string directory = {},
                      std::optional<bool> main_memory = {});
    void restore_state(std::vector<u8> bytes);
    void save_state();
    void load_state(const QString& selected = {});
    void fork_window();
    void inspect_memory();
    void configure_breakpoint();
    void restart();
    void step_once();
    void debug_run_to(u32 target);
    void debug_step_over();
    void debug_step_out();
    void debug_edit_register();
    void new_window(bool duplicate);
    void restore_preferences();
    void store_preferences();
};
} // namespace emu98::desktop

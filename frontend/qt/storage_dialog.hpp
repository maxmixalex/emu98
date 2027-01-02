#pragma once
#include "emu98/runtime.hpp"
#include "emu98/sd_catalog.hpp"
#include <QTimer>
#include <QElapsedTimer>
#include <QWidget>
#include <QStringList>

#include <functional>
#include <atomic>

class QAction;
class QDropEvent;
class QCheckBox;
class QDialog;
class QProgressBar;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace emu98::desktop {
QIcon sd_card_icon();
// Index 0 is strict UTF-8 with lossless byte escapes on failure. Preserve the
// explicit raw option so a decoded name never becomes a file identifier.
struct FilenameCodec {
    const char* name;
    unsigned windows_page;
};
inline constexpr FilenameCodec filename_codecs[] = {
    {"UTF-8", 65001},       {"GB18030", 54936},     {"Shift-JIS", 932}, {nullptr, 0},
    {"Windows-1252", 1252}, {"Windows-1251", 1251}, {"Big5", 950},      {"EUC-KR", 51949}};
class CapacityChart;
// Collect visible file rows selected directly or through their parent folder.
std::vector<std::size_t> selected_storage_rows(QTreeWidget& tree, std::size_t entry_count);
// Empty for a selection within both transaction limits.
QString storage_export_limit_message(std::size_t count, u64 bytes, int size_style = 0);
// Render directory records (including empty directories) as folders, not files.
void render_storage_tree(QTreeWidget& tree, std::span<const UsbEntry> entries, int size_style = 0,
                         int filename_encoding = 0, bool fat = false);
struct StorageSelection {
    StorageEdit edit;
    std::vector<std::string> paths;
};
std::optional<StorageSelection>
storage_delete_selection(QTreeWidget& tree, std::span<const UsbEntry> entries, bool fat = false);
// A single selected file uses its parent; a selected folder uses itself.
// No selection selects the root. Ambiguous or hidden selections are refused.
std::optional<std::string>
storage_import_directory(QTreeWidget& tree, std::span<const UsbEntry> entries, bool fat = false);
std::optional<StorageSelection>
storage_rename_selection(QTreeWidget& tree, std::span<const UsbEntry> entries, bool fat = false);
class StoragePanel final : public QWidget {
  public:
    explicit StoragePanel(SessionRuntime& runtime,
                          std::function<void(bool, const QString&)> on_busy,
                          std::function<void(const QStringList&, std::string, bool)> on_import,
                          std::function<void()> on_mutated, QWidget* parent = nullptr);
    std::function<void(const QString&)> on_program_open;
    std::function<void(const QString&)> on_status;
    void set_floating(bool floating);
    void reload(bool automatic = false);
    std::optional<std::vector<UsbEntry>> cached_storage_entries() const;
    void request_refresh();
    void invalidate();
    void set_loaded(bool loaded);
    void set_available(bool available);
    void set_import_allowed(bool allowed, bool main_programs);
    void set_optimization_allowed(bool allowed);
    void retranslate();
    void set_display_options(int size_style, int filename_encoding);
    void set_mount_action(QAction* action);
    void set_sd_actions(QAction* create, QAction* attach, QAction* readonly, QAction* export_image,
                        QAction* eject, QAction* mount);
    void set_sd_filename(const QString& name);
    void refresh_media();
    void import_sd_root();
    void handle_file_drop(QDropEvent& event, const QPoint& global, bool commit);
    void clear_file_drop_target();
    void track_file_drag(const QDropEvent& event);
    void end_file_drag();
    bool busy() const;

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    SessionRuntime& runtime_;
    std::function<void(bool, const QString&)> on_busy_;
    std::function<void(const QStringList&, std::string, bool)> on_import_;
    std::function<void()> on_mutated_;
    QTreeWidget* tree_ = nullptr;
    QLineEdit* filter_ = nullptr;
    QLabel* status_ = nullptr;
    void set_status(const QString& message);
    std::optional<QString> drop_status_;
    QString drop_message_;
    QWidget* capacity_panel_ = nullptr;
    QLabel* capacity_title_ = nullptr;
    QLabel* used_label_ = nullptr;
    QLabel* capacity_label_ = nullptr;
    QLabel* nominal_label_ = nullptr;
    QLabel* total_caption_ = nullptr;
    QLabel* used_size_ = nullptr;
    QLabel* free_size_ = nullptr;
    QLabel* total_size_ = nullptr;
    QLabel* capacity_note_ = nullptr;
    QLabel* reclaim_caption_ = nullptr;
    QLabel* reclaim_label_ = nullptr;
    QLabel* reclaim_size_ = nullptr;
    QLabel* reclaim_swatch_ = nullptr;
    std::optional<u32> obsolete_;
    std::optional<std::array<u64, 4>> controls_media_;
    QCheckBox* auto_refresh_ = nullptr;
    u64 catalog_revision_ = 0;
    bool refresh_pending_ = false;
    bool catalog_stale_ = false;
    QElapsedTimer main_checked_;
    std::optional<std::future<std::vector<StorageFile>>> main_probe_;
    void check_main_memory(const RuntimeObservation& state);
    void update_refresh_indicator();
    QString sd_filename_;
    CapacityChart* capacity_chart_ = nullptr;
    std::optional<SdVolumeUsage> sd_usage_;
    QTreeWidgetItem* sd_item_ = nullptr;
    std::vector<QAction*> sd_actions_;
    std::shared_ptr<std::atomic_bool> cancel_flag_;
    std::shared_ptr<std::atomic<StorageEditStage>> edit_stage_;
    QWidget* stale_banner_ = nullptr;
    QPushButton* refresh_ = nullptr;
    QPushButton* export_ = nullptr;
    QPushButton* import_ = nullptr;
    QPushButton* manage_ = nullptr;
    QAction* copy_ = nullptr;
    QAction* paste_ = nullptr;
    QAction* mkdir_ = nullptr;
    QAction* delete_ = nullptr;
    QAction* rename_ = nullptr;
    QAction* optimize_ = nullptr;
    QAction* mount_ = nullptr;
    QTimer timer_;
    QTimer drag_timer_;
    QStringList drag_paths_;
    std::optional<QPoint> drag_position_;
    struct Inspection {
        std::optional<StorageCatalog> internal;
        std::vector<StorageFile> main_files;
        std::vector<SdDirectoryEntry> sd;
        std::optional<SdVolumeUsage> sd_usage;
        std::string internal_error, sd_error;
    };
    std::optional<std::future<Inspection>> catalog_, copy_task_;
    struct CopiedFile {
        StoragePath source;
        u32 size;
        QString name;
        bool directory = false;
        std::optional<std::size_t> parent = std::nullopt;
    };
    std::vector<CopiedFile> copied_;
    std::vector<StorageFile> copied_main_;
    bool preparing_paste_ = false;
    std::vector<CopiedFile> copy_selection() const;
    std::vector<std::size_t> main_selection(bool editable_only) const;
    bool main_paste_target(const QTreeWidgetItem* target) const;
    std::vector<StorageFile> read_clipboard(std::vector<CopiedFile> clipboard);
    void paste_main();
    void start_transfer(const QString& message, bool main_only,
                        std::function<void(Session&, const std::function<bool()>&)> transfer,
                        bool paused = false);
    void copy_selected();
    void paste_selected();
    static Inspection inspect_storage(Session& session, std::optional<StorageCatalog> cached = {},
                                      bool automatic = false);
    std::optional<std::future<StorageCatalog>> edit_task_;
    std::vector<SdDirectoryEntry> sd_entries_;
    std::string internal_error_, sd_error_;
    QString inspection_errors() const;
    void render_sd_entries();
    std::optional<std::future<std::vector<StorageFile>>> export_task_;
    std::optional<std::future<std::pair<u64, QString>>> sd_export_task_;
    std::shared_ptr<std::atomic<u64>> sd_export_progress_;
    u64 sd_export_size_ = 0;
    QDialog* sd_progress_dialog_ = nullptr;
    QLabel* sd_progress_label_ = nullptr;
    QProgressBar* sd_progress_bar_ = nullptr;
    std::shared_ptr<std::atomic<std::size_t>> sd_edit_progress_;
    std::size_t sd_edit_sources_ = 0, sd_edit_count_ = 0;
    void show_sd_progress(const QString& title);
    void update_sd_progress(const QString& message, int value, int maximum);
    void close_sd_progress();
    struct SdItemSelection {
        std::vector<std::u16string> path;
        std::optional<u32> size;
    };
    using SdSelection = std::vector<SdItemSelection>;
    SdSelection sd_selection() const;
    std::optional<SdItemSelection> sd_item_selection() const;
    std::optional<SdItemSelection> sd_item_at(const QTreeWidgetItem* item,
                                              bool include_hidden = false) const;
    std::optional<std::vector<std::u16string>> sd_destination() const;
    bool sd_editable() const;
    void import_sd(const std::vector<std::u16string>& directory);
    void import_sd_paths(const std::vector<std::u16string>& directory, const QStringList& sources);
    void start_sd_edit(std::vector<SdEditRequest> requests, const QStringList& sources = {});
    std::optional<std::future<Inspection>> sd_edit_task_;
    void export_sd(SdSelection selection);
    QString output_;
    std::vector<UsbEntry> entries_;
    std::vector<StorageFile> main_files_;
    u32 capacity_ = 0;
    std::optional<u32> internal_capacity_;
    bool fat_storage() const;
    int size_style_ = 0, filename_encoding_ = 0;
    void update_capacity();
    bool main_programs_ = false;
    bool loaded_ = false, available_ = true, catalog_valid_ = false, import_allowed_ = true;
    bool optimization_allowed_ = true;
    void update_controls();
    void export_selected();
    void create_directory();
    void delete_selected();
    void rename_selected();
    std::optional<std::string> import_directory() const;
    void start_edit(StorageSelection selection);
    void poll();
    void populate();
    void apply_filter();
    std::vector<std::size_t> selected() const;
    bool can_export(std::span<const std::size_t> rows) const;
};
} // namespace emu98::desktop

#pragma once
#include "emu98/runtime.hpp"
#include <QTimer>
#include <QWidget>

#include <functional>

class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

namespace emu98::desktop {
// Collect visible file rows selected directly or through their parent folder.
std::vector<std::size_t> selected_storage_rows(QTreeWidget& tree, std::size_t entry_count);
class StoragePanel final : public QWidget {
  public:
    explicit StoragePanel(SessionRuntime& runtime, std::function<void(bool)> on_busy,
                          std::function<void()> on_import, QWidget* parent = nullptr);
    void reload();
    void invalidate();
    void set_loaded(bool loaded);
    void set_available(bool available);
    void set_import_allowed(bool allowed);
    void retranslate();

  private:
    SessionRuntime& runtime_;
    std::function<void(bool)> on_busy_;
    QTreeWidget* tree_ = nullptr;
    QLineEdit* filter_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* refresh_ = nullptr;
    QPushButton* export_ = nullptr;
    QPushButton* import_ = nullptr;
    QTimer timer_;
    std::optional<std::future<StorageCatalog>> catalog_;
    std::optional<std::future<std::vector<StorageFile>>> export_task_;
    QString output_;
    std::vector<UsbEntry> entries_;
    u32 capacity_ = 0;
    bool loaded_ = false, available_ = true, catalog_valid_ = false, import_allowed_ = true;
    bool busy() const;
    void update_controls();
    void export_selected();
    void poll();
    void populate();
    void apply_filter();
    std::vector<std::size_t> selected() const;
    bool can_export(std::span<const std::size_t> rows) const;
};
} // namespace emu98::desktop

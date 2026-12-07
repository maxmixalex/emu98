#pragma once
#include "emu98/runtime.hpp"
#include <QDialog>
#include <QTimer>

class QCloseEvent;
class QLabel;
class QPushButton;
class QTableWidget;

namespace emu98::desktop {
class StorageDialog final : public QDialog {
  public:
    explicit StorageDialog(SessionRuntime& runtime, QWidget* parent = nullptr);
    void reject() override;

  protected:
    void closeEvent(QCloseEvent* event) override;

  private:
    SessionRuntime& runtime_;
    QTableWidget* table_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* refresh_ = nullptr;
    QPushButton* export_ = nullptr;
    QPushButton* close_ = nullptr;
    QTimer timer_;
    std::optional<std::future<StorageCatalog>> catalog_;
    std::optional<std::future<std::vector<u8>>> export_task_;
    QString output_;
    std::vector<UsbEntry> entries_;
    u32 capacity_ = 0;
    bool busy() const;
    void update_controls();
    void reload();
    void export_selected();
    void poll();
};
} // namespace emu98::desktop

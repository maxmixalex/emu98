#pragma once
#include "localization.hpp"
#include <QEventLoop>
#include <QProgressDialog>
#include <QTimer>
#include <future>
namespace emu98::desktop {
// Optional early dismissal is for self-contained read-only work only.
// A mutating operation must wait for commit or rollback.
struct GuestReadCancelled {};
template <class Task>
auto wait_for_guest(QWidget* owner, Task& task, const QString& title, const QString& message,
                    bool dismiss_read = false) {
    if (task.wait_for(std::chrono::milliseconds(30)) == std::future_status::ready)
        return task.get();
    QProgressDialog progress(message, QString{}, 0, 0, owner);
    progress.setWindowTitle(title);
    progress.setWindowModality(Qt::WindowModal);
    if (dismiss_read)
        progress.setCancelButtonText(ui("Cancel"));
    else
        progress.setCancelButton(nullptr);
    progress.setWindowFlag(Qt::WindowCloseButtonHint, dismiss_read);
    progress.setMinimumDuration(0);
    progress.show();
    QEventLoop ready;
    if (dismiss_read)
        QObject::connect(&progress, &QProgressDialog::canceled, &ready, &QEventLoop::quit);
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &ready, [&] {
        if (task.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            ready.quit();
    });
    poll.start(25);
    ready.exec();
    poll.stop();
    progress.hide();
    if (dismiss_read && progress.wasCanceled())
        throw GuestReadCancelled{};
    return task.get();
}

} // namespace emu98::desktop

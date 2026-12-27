#pragma once
#include <QEventLoop>
#include <QProgressDialog>
#include <QTimer>
#include <future>
namespace emu98::desktop {
template <class Task>
auto wait_for_guest(QWidget* owner, Task& task, const QString& title, const QString& message) {
    if (task.wait_for(std::chrono::milliseconds(30)) == std::future_status::ready)
        return task.get();
    QProgressDialog progress(message, QString{}, 0, 0, owner);
    progress.setWindowTitle(title);
    progress.setWindowModality(Qt::WindowModal);
    progress.setCancelButton(nullptr);
    progress.setWindowFlag(Qt::WindowCloseButtonHint, false);
    progress.setMinimumDuration(0);
    progress.show();
    QEventLoop ready;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &ready, [&] {
        if (task.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            ready.quit();
    });
    poll.start(25);
    ready.exec();
    poll.stop();
    progress.hide();
    return task.get();
}

} // namespace emu98::desktop

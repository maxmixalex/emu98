#pragma once
#include "localization.hpp"
#include <QHBoxLayout>
#include <QProgressBar>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QStyle>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <utility>

namespace emu98::desktop {
// Progress and cancellation never enter the GUI from a worker thread. A
// successful task commits on the GUI thread after the last cancellation check.
class BackgroundTask final : public QWidget {
  public:
    using Progress = std::function<void(std::uint64_t, std::uint64_t)>;
    using Work = std::function<void(const Progress&)>;
    using Finish = std::function<void(bool, const QString&)>;
    BackgroundTask(QStatusBar* status, const QString& title, const QString& detail, Work work,
                   Finish finish)
        : QWidget(status), done_(std::move(finish)) {
        setObjectName("background-task");
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(2, 0, 2, 0);
        row->setSpacing(3);
        auto* bar = new QProgressBar(this);
        bar->setTextVisible(true);
        bar->setFormat(title + QStringLiteral(" %p%"));
        bar->setMinimumWidth(std::max(140, bar->fontMetrics().horizontalAdvance(title) + 66));
        bar->setFixedHeight(bar->fontMetrics().height() + 5);
        bar->setRange(0, 1000);
        bar->setValue(0);
        bar->setToolTip(detail);
        row->addWidget(bar);
        auto* cancel = new QToolButton(this);
        cancel->setObjectName("background-cancel");
        cancel->setAutoRaise(true);
        cancel->setIcon(style()->standardIcon(QStyle::SP_DialogCancelButton));
        cancel->setToolTip(ui("Cancel"));
        cancel->setAccessibleName(cancel->toolTip());
        row->addWidget(cancel);
        connect(cancel, &QToolButton::clicked, this, [this, cancel] {
            cancelled_ = true;
            cancel->setEnabled(false);
        });
        future_ = std::async(std::launch::async, [this, task = std::move(work)] {
            task([this](std::uint64_t value, std::uint64_t total) {
                if (cancelled_.load())
                    throw Cancelled{};
                if (total)
                    progress_.store(int(1000.0 * double(value) / double(total)));
            });
        });
        auto* poll = new QTimer(this);
        connect(poll, &QTimer::timeout, this, [this, status, bar, poll] {
            bar->setValue(progress_.load());
            if (future_.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
                return;
            poll->stop();
            status->removeWidget(this);
            QString error;
            try {
                future_.get();
            } catch (const Cancelled&) {
                cancelled_ = true;
            } catch (const std::exception& e) {
                error = localized_error(e.what());
            }
            auto callback = std::move(done_);
            deleteLater();
            callback(cancelled_.load(), error);
        });
        status->insertPermanentWidget(0, this);
        poll->start(45);
    }
    ~BackgroundTask() override {
        cancelled_ = true;
        if (future_.valid())
            future_.wait();
    }

  private:
    struct Cancelled {};
    std::atomic_bool cancelled_{false};
    std::atomic_int progress_{0};
    Finish done_;
    std::future<void> future_;
};
} // namespace emu98::desktop

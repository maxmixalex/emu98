#pragma once
#include "emu98/session.hpp"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <thread>
#include <type_traits>
#include <utility>

namespace emu98 {
// Owned observations; frontends never borrow live machine memory.
struct RuntimeObservation {
    CpuState cpu;
    std::array<u8, 1024> lcd{};
    std::vector<u32> breakpoints;
    MachineProfile profile = gii_sh4a;
    bool loaded = false, running = false, breakpoint = false;
    double model_rate = 0;
    std::string fault;
};

// One owner thread per desktop session; commands run between bounded slices.
// Commands must not call this runtime recursively or return borrowed state.
class SessionRuntime {
  public:
    explicit SessionRuntime(Session session = {});
    ~SessionRuntime();
    SessionRuntime(const SessionRuntime&) = delete;
    SessionRuntime& operator=(const SessionRuntime&) = delete;

    RuntimeObservation observation() const;
    void start(unsigned percent = 100);
    void pause();
    void set_speed(unsigned percent);

    template <class F> auto submit(F&& fn) -> std::future<std::invoke_result_t<F, Session&>> {
        if (owner_thread_)
            throw Fault("Runtime owner cannot submit a nested command");
        using R = std::invoke_result_t<F, Session&>;
        static_assert(!std::is_reference_v<R> && !std::is_pointer_v<R>,
                      "Runtime commands must return owned values");
        auto task = std::make_shared<std::packaged_task<R()>>(
            [this, operation = std::forward<F>(fn)]() mutable -> R {
                try {
                    if constexpr (std::is_void_v<R>) {
                        std::invoke(operation, session_);
                        publish();
                    } else {
                        auto result = std::invoke(operation, session_);
                        publish();
                        return result;
                    }
                } catch (...) {
                    publish();
                    throw;
                }
            });
        auto result = task->get_future();
        {
            const std::lock_guard lock(queue_mutex_);
            if (closing_ || queue_.size() >= 1024)
                throw Fault("Runtime command queue unavailable");
            queue_.emplace_back([task] { (*task)(); });
        }
        wake_.notify_one();
        return result;
    }

    template <class F> auto call(F&& fn) -> std::invoke_result_t<F, Session&> {
        return submit(std::forward<F>(fn)).get();
    }

  private:
    static thread_local bool owner_thread_;
    using Clock = std::chrono::steady_clock;
    Session session_;
    mutable std::mutex observation_mutex_;
    RuntimeObservation observation_;
    std::mutex queue_mutex_;
    std::condition_variable wake_;
    std::deque<std::function<void()>> queue_;
    bool closing_ = false;
    // Only accessed on the owner thread after construction.
    bool running_ = false;
    unsigned speed_ = 100;
    double rate_ = 0;
    std::string fault_;
    Clock::time_point last_slice_{}, sample_time_{};
    u64 sample_cycles_ = 0;
    std::thread thread_;

    void publish();
    void loop();
    void slice();
    void reset_clock();
};
} // namespace emu98

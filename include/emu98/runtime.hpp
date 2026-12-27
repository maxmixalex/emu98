#pragma once
#include "emu98/session.hpp"
#include "emu98/host_serial.hpp"
#include "emu98/serial_pair.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <memory>
#include <optional>
#include <thread>
#include <type_traits>
#include <utility>

namespace emu98 {
// An immutable native RGB565 frame. Consumers can keep a frame across owner
// updates and snapshot restores without borrowing the machine's GRAM.
struct ColorLcdFrame {
    unsigned width = 0, height = 0;
    std::vector<u16> pixels;
};
// Owned observations; frontends never borrow live machine memory.
struct RuntimeObservation {
    CpuState cpu;
    int lcd_contrast_offset = 0;
    std::optional<unsigned> battery_percent;
    u16 battery_input = 0;
    std::array<u8, 1024> lcd{};
    std::shared_ptr<const ColorLcdFrame> color_lcd;
    std::vector<u32> breakpoints;
    std::vector<ConditionalBreakpoint> conditional_breakpoints;
    std::vector<Watchpoint> watchpoints;
    std::optional<WatchpointHit> watchpoint_hit;
    std::optional<BasicCompletion> basic_completion;
    std::optional<BasicLocation> basic_pending_statement;
    bool basic_step_pending = false;
    bool usb_mass_storage = false, python_available = false;
    MachineProfile profile = gii_sh4a;
    bool loaded = false, running = false, breakpoint = false, serial_enabled = false;
    bool sd_present = false, sd_writable = false, sd_modified = false, sd_busy = false;
    bool sd_file_backed = false, lcd_enabled = false, deep_standby = false;
    u64 sd_capacity = 0;
    u64 storage_revision = 0;
    bool storage_io_idle = false, examination_mode = false;
    u8 exam_led_level = 0;
    bool physical_serial = false, physical_accelerated = false;
    u64 physical_boost_cycles = 0, physical_pending_input = 0;
    HostSerialStats physical_stats;
    std::string physical_port;
    double model_rate = 0;
    std::string fault;
};

// One autonomous owner thread per session. A cable can borrow both paused
// sessions under the execution locks. Commands must not execute independently
// while linked, recursively call a runtime, or return borrowed state.
class SessionRuntime {
  public:
    explicit SessionRuntime(Session session = {});
    ~SessionRuntime();
    SessionRuntime(const SessionRuntime&) = delete;
    SessionRuntime& operator=(const SessionRuntime&) = delete;

    RuntimeObservation observation() const;
    void start(unsigned percent = 100);
    // Stops at target or any existing breakpoint. The target is not persisted.
    void run_to(u32 address, unsigned percent = 100);
    void pause();
    void set_speed(unsigned percent);
    void connect_host_serial(const std::string& port, bool accelerate);
    void disconnect_host_serial();
    void set_host_acceleration(bool enabled);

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
            ++pending_commands_;
        }
        wake_.notify_one();
        return result;
    }

    template <class F> auto call(F&& fn) -> std::invoke_result_t<F, Session&> {
        return submit(std::forward<F>(fn)).get();
    }

  private:
    friend class SerialRuntimeLink;
    static thread_local bool owner_thread_;
    using Clock = std::chrono::steady_clock;
    Session session_;
    std::array<u64, 5> storage_stamp_{};
    u64 storage_revision_ = 0;
    std::unique_ptr<HostSerialLink> host_link_;
    std::string host_port_;
    bool host_acceleration_ = false, host_accelerated_ = false;
    u64 host_boost_cycles_ = 0;
    mutable std::mutex observation_mutex_;
    RuntimeObservation observation_;
    std::mutex execution_mutex_;
    bool serial_linked_ = false;
    std::mutex queue_mutex_;
    std::condition_variable wake_;
    std::deque<std::function<void()>> queue_;
    // Includes a dequeued command waiting for the execution lock.
    std::atomic<unsigned> pending_commands_{0};
    bool closing_ = false;
    // Owner loop reads running outside execution_mutex_; paired publications
    // can stop it as well. Other execution state is protected by that mutex.
    std::atomic<bool> running_{false};
    unsigned speed_ = 100;
    double rate_ = 0;
    std::string fault_;
    Clock::time_point last_slice_{}, sample_time_{};
    u64 sample_cycles_ = 0, cycle_debt_ = 0;
    std::thread thread_;

    void publish();
    void loop();
    void slice();
    void check_paused_host_serial();
    void stop_on_fault(std::string message);
    void reset_clock();
};
struct SerialLinkObservation {
    SerialPairStats stats;
    bool running = false, accelerated = false;
    bool sd_present = false, sd_writable = false, sd_modified = false, sd_busy = false;
    double model_rate = 0;
    std::string fault;
};

// Caller-owned endpoints must outlive the cable. The cable owns a single paced
// worker, runs the existing lockstep pair engine, and is a pause barrier for
// both sessions. Only serialized, non-execution commands may be submitted to
// its attached endpoints. SCIF hardware persists independently of this cable.
class SerialRuntimeLink {
  public:
    SerialRuntimeLink(SessionRuntime& left, SessionRuntime& right);
    ~SerialRuntimeLink();
    SerialRuntimeLink(const SerialRuntimeLink&) = delete;
    SerialRuntimeLink& operator=(const SerialRuntimeLink&) = delete;
    void start();
    void pause();
    void set_auto_acceleration(bool enabled);
    SerialPairStats advance(u64 cycles);
    SerialLinkObservation observation() const;

  private:
    using Clock = std::chrono::steady_clock;
    SessionRuntime& left_;
    SessionRuntime& right_;
    u64 ips_ = 0;
    std::optional<SerialPairClock> pair_clock_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    SerialLinkObservation observation_;
    bool closing_ = false, executing_ = false, auto_acceleration_ = false;
    Clock::time_point last_{}, last_transfer_{};
    std::thread worker_;
    SerialPairStats run_pair(u64 cycles);
    void accumulate(const SerialPairStats& stats);
    void loop();
};
} // namespace emu98

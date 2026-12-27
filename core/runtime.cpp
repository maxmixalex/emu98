#include "emu98/runtime.hpp"

#include <algorithm>

namespace emu98 {
namespace {
void validate_speed(unsigned percent) {
    if (percent < 25 || percent > 400)
        throw Fault("Runtime speed must be 25..400 percent");
}
} // namespace

thread_local bool SessionRuntime::owner_thread_ = false;

SessionRuntime::SessionRuntime(Session session) : session_(std::move(session)) {
    publish();
    thread_ = std::thread([this] { loop(); });
}

SessionRuntime::~SessionRuntime() {
    {
        const std::lock_guard lock(queue_mutex_);
        closing_ = true;
    }
    wake_.notify_one();
    thread_.join();
}

RuntimeObservation SessionRuntime::observation() const {
    const std::lock_guard lock(observation_mutex_);
    return observation_;
}

void SessionRuntime::reset_clock() {
    last_slice_ = sample_time_ = Clock::now();
    sample_cycles_ = session_.loaded() ? session_.machine().cpu.cycles : 0;
    rate_ = 0;
    cycle_debt_ = 0;
}

void SessionRuntime::start(unsigned percent) {
    validate_speed(percent);
    call([this, percent](Session& session) {
        if (serial_linked_)
            throw Fault("Use the virtual cable to run linked sessions");
        if (!session.loaded())
            throw Fault("No runnable machine or stopped at breakpoint");
        session.machine().clear_watchpoint_hit();
        if (session.machine().at_breakpoint())
            throw Fault("No runnable machine or stopped at breakpoint");
        speed_ = percent;
        fault_.clear();
        running_ = true;
        reset_clock();
    });
}

void SessionRuntime::run_to(u32 address, unsigned percent) {
    validate_speed(percent);
    if (address & 1u)
        throw Fault("SuperH instruction breakpoints must be halfword-aligned");
    call([this, address, percent](Session& session) {
        if (serial_linked_ || host_link_)
            throw Fault("Disconnect the cable before running to a debug address");
        auto& m = session.machine();
        running_ = false;
        m.debug_stop_.reset();
        m.clear_watchpoint_hit();
        if (m.cpu.pc == address && !m.instruction_refill_pending()) {
            rate_ = 0;
            return;
        }
        // Resume past an existing breakpoint without modifying the user's list.
        if (m.at_breakpoint())
            session.step_cycle();
        if ((m.cpu.pc == address && !m.instruction_refill_pending()) || m.at_breakpoint()) {
            rate_ = 0;
            return;
        }
        m.debug_stop_ = address;
        speed_ = percent;
        fault_.clear();
        running_ = true;
        reset_clock();
    });
}

void SessionRuntime::pause() {
    call([this](Session& session) {
        if (session.loaded())
            session.machine().debug_stop_.reset();
        running_ = false;
        rate_ = 0;
    });
}

void SessionRuntime::set_speed(unsigned percent) {
    validate_speed(percent);
    call([this, percent](Session&) {
        speed_ = percent;
        reset_clock();
    });
}

void SessionRuntime::connect_host_serial(const std::string& port, bool accelerate) {
    call([this, port, accelerate](Session& session) {
        if (running_ || serial_linked_ || host_link_ || !session.loaded() ||
            session.machine().has_debug_stops())
            throw Fault("Pause an unlinked machine without debug stops before connecting a port");
        auto link = std::make_unique<HostSerialLink>(session.machine(), port);
        host_port_ = port;
        host_link_ = std::move(link);
        host_acceleration_ = accelerate;
        host_accelerated_ = false;
        host_boost_cycles_ = 0;
        fault_.clear();
        reset_clock();
    });
}
void SessionRuntime::disconnect_host_serial() {
    call([this](Session&) {
        host_link_.reset();
        host_port_.clear();
        host_accelerated_ = false;
        host_boost_cycles_ = 0;
        reset_clock();
    });
}
void SessionRuntime::set_host_acceleration(bool enabled) {
    call([this, enabled](Session&) {
        host_acceleration_ = enabled;
        if (!enabled)
            host_accelerated_ = false;
    });
}
void SessionRuntime::publish() {
    RuntimeObservation next;
    next.loaded = session_.loaded();
    std::array<u64, 5> stamp{};
    if (next.loaded) {
        const auto& m = session_.machine();
        next.cpu = m.cpu;
        if (m.profile.battery_adc) {
            next.battery_input = m.adc_input(m.profile.battery_channel);
            const auto pack = m.battery();
            if (pack.kind != Battery::manual)
                next.battery_percent = (pack.charge_ppm + 5000u) / 10000u;
            else if (next.battery_input == m.profile.battery_adc)
                next.battery_percent = 100;
        }
        next.lcd = m.visible_lcd();
        next.lcd_contrast_offset = m.lcd_display_enabled() ? m.lcd_contrast_offset() : 0;
        next.lcd_enabled = m.lcd_display_enabled();
        if (const auto* panel = m.color_display()) {
            std::shared_ptr<const ColorLcdFrame> previous;
            bool previous_enabled = false;
            {
                const std::lock_guard lock(observation_mutex_);
                previous = observation_.color_lcd;
                previous_enabled = observation_.lcd_enabled;
            }
            const auto pixels = panel->pixels();
            // A snapshot may restore an older LCD generation counter. Compare
            // actual visible pixels rather than assuming generations are monotonic.
            if (previous && previous->width == R61524::width &&
                previous->height == R61524::height && previous_enabled == next.lcd_enabled &&
                (!next.lcd_enabled || std::ranges::equal(previous->pixels, pixels))) {
                next.color_lcd = std::move(previous);
            } else {
                auto frame = std::make_shared<ColorLcdFrame>();
                frame->width = R61524::width;
                frame->height = R61524::height;
                frame->pixels.resize(pixels.size());
                if (next.lcd_enabled)
                    std::ranges::copy(pixels, frame->pixels.begin());
                next.color_lcd = std::move(frame);
            }
        }
        next.deep_standby = m.deep_standby();
        next.usb_mass_storage = m.uses_usb_mass_storage();
        // Matching the interpreter disassembles a firmware signature. Recheck
        // only when opening a machine or replacing its state, never per frame.
        next.python_available =
            !observation_.loaded || session_.media_generation() != storage_stamp_.front()
                ? m.supports_python()
                : observation_.python_available;
        next.examination_mode = m.examination_mode();
        next.exam_led_level = m.exam_led_level();
        next.profile = m.profile;
        next.serial_enabled = m.serial() != nullptr;
        const auto nor = m.nor_status();
        stamp = {session_.media_generation(), m.flash_change_count(), nor ? nor->programs : 0,
                 nor ? nor->erases : 0, m.sd() ? m.sd()->media_change_count() : 0};
        next.storage_io_idle =
            (m.cpu.sleeping || !running_) && !m.serial_attached() &&
            !(m.usb() && m.usb()->attached()) && !(nor && nor->busy) &&
            !(m.sd() && m.sd()->busy()) &&
            (!next.usb_mass_storage ||
             (m.storage_transfer_idle() && !m.has_debug_stops() && !m.cpu.illegal) ||
             (!running_ && m.can_settle_usb_capture()));
        if (const auto* sd = m.sd()) {
            next.sd_present = sd->present();
            next.sd_capacity = sd->capacity();
            next.sd_writable = sd->writable();
            next.sd_modified = sd->modified();
            next.sd_busy = sd->busy();
            next.sd_file_backed = sd->file_backed();
        }
        next.breakpoints = m.breakpoints();
        next.conditional_breakpoints = m.conditional_breakpoints();
        next.watchpoints = m.watchpoints();
        next.watchpoint_hit = m.watchpoint_hit();
        next.basic_completion = m.debug_basic_completion();
        next.basic_step_pending = m.debug_basic_step_pending();
        next.basic_pending_statement = m.debug_basic_pending_statement();
        next.breakpoint = m.at_breakpoint();
    }
    if (stamp != storage_stamp_) {
        storage_stamp_ = stamp;
        ++storage_revision_;
    }
    next.storage_revision = storage_revision_;
    if (!next.loaded || next.breakpoint) {
        running_ = false;
        rate_ = 0;
    }
    // A run-to target expires on any stop, including a fault or manual pause.
    if (next.loaded && !running_)
        session_.machine().debug_stop_.reset();
    next.running = running_;
    next.physical_serial = bool(host_link_);
    next.physical_port = host_port_;
    next.physical_accelerated = host_link_ && running_ && host_accelerated_;
    next.physical_boost_cycles = host_boost_cycles_;
    if (host_link_) {
        next.physical_stats = host_link_->stats();
        next.physical_pending_input = session_.machine().serial()->incoming();
    }
    next.model_rate = rate_;
    next.fault = fault_;
    const std::lock_guard lock(observation_mutex_);
    observation_ = std::move(next);
}

void SessionRuntime::slice() {
    const auto now = Clock::now();
    const auto elapsed = std::clamp<std::int64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(now - last_slice_).count(), 1,
        50'000);
    last_slice_ = now;
    try {
        const auto ips = session_.machine().profile.model_ips;
        const auto speed = host_link_ ? 100u : speed_;
        const auto due = ips * speed * u64(elapsed) / 100'000'000;
        // Keep a bounded amount of elapsed time across short execution slices.
        // A coarse host timer (e.g. 16 ms on Windows) must not silently discard
        // the portion beyond one 250k-cycle quantum. Still drop prolonged debt
        // when the host cannot keep up, and leave physical serial pacing alone.
        if (host_link_)
            cycle_debt_ = 0;
        else
            cycle_debt_ = std::min<u64>(cycle_debt_ + due, ips * speed / 2000);
        const auto nominal = std::min<u64>(250'000, host_link_ ? due : cycle_debt_);
        if (!host_link_)
            cycle_debt_ -= nominal;
        if (host_link_)
            host_link_->pump();
        const auto budget =
            host_link_
                ? std::min<u64>(250'000, host_link_->execution_budget(nominal, host_acceleration_))
                : nominal;
        host_accelerated_ = budget > nominal;
        const auto before = session_.machine().cpu.cycles;
        session_.run(budget);
        const auto cycles = session_.machine().cpu.cycles;
        if (host_link_) {
            host_link_->pump();
            const auto executed = cycles >= before ? cycles - before : 0;
            if (host_accelerated_ && executed > nominal)
                host_boost_cycles_ += executed - nominal;
        }
        const auto duration = std::chrono::duration<double>(now - sample_time_).count();
        if (cycles < sample_cycles_) {
            reset_clock();
        } else if (duration >= 0.5) {
            rate_ = double(cycles - sample_cycles_) / (duration * double(ips));
            sample_time_ = now;
            sample_cycles_ = cycles;
        }
    } catch (const std::exception& e) {
        stop_on_fault(e.what());
    } catch (...) {
        stop_on_fault("Unknown runtime failure");
    }
    publish();
}

void SessionRuntime::stop_on_fault(std::string message) {
    fault_ = std::move(message);
    host_link_.reset();
    host_port_.clear();
    host_accelerated_ = false;
    running_ = false;
    rate_ = 0;
}

void SessionRuntime::check_paused_host_serial() {
    try {
        host_link_->check_connection();
        return;
    } catch (const std::exception& e) {
        stop_on_fault(e.what());
    } catch (...) {
        stop_on_fault("Unknown runtime failure");
    }
    publish();
}

void SessionRuntime::loop() {
    using namespace std::chrono_literals;
    owner_thread_ = true;
    for (;;) {
        std::function<void()> command;
        {
            std::unique_lock lock(queue_mutex_);
            if (running_)
                wake_.wait_until(lock, cycle_debt_ ? Clock::now() : last_slice_ + 2ms,
                                 [this] { return closing_ || !queue_.empty(); });
            else if (host_link_)
                // Monitor a paused physical cable without running the guest or
                // consuming bytes. No periodic wakeups for unconnected sessions.
                wake_.wait_for(lock, 25ms, [this] { return closing_ || !queue_.empty(); });
            else
                wake_.wait(lock, [this] { return closing_ || !queue_.empty(); });
            if (!queue_.empty()) {
                command = std::move(queue_.front());
                queue_.pop_front();
            } else if (closing_) {
                lock.unlock();
                const std::lock_guard execution(execution_mutex_);
                host_link_.reset();
                return;
            }
        }
        const std::lock_guard execution(execution_mutex_);
        if (command) {
            command();
            --pending_commands_;
        } else if (running_)
            slice();
        else if (host_link_)
            check_paused_host_serial();
    }
}
SerialRuntimeLink::SerialRuntimeLink(SessionRuntime& left, SessionRuntime& right)
    : left_(left), right_(right) {
    if (SessionRuntime::owner_thread_ || &left == &right)
        throw Fault("Virtual cable requires distinct runtimes outside an owner command");
    const std::scoped_lock execution(left_.execution_mutex_, right_.execution_mutex_);
    if (left_.running_ || right_.running_ || left_.serial_linked_ || right_.serial_linked_)
        throw Fault("Pause both unlinked runtimes before connecting");
    const auto& a = left_.session_.machine();
    const auto& b = right_.session_.machine();
    if (a.serial_attached() || b.serial_attached() || a.has_debug_stops() || b.has_debug_stops())
        throw Fault("Virtual cable requires unplugged peers with no breakpoints");
    pair_clock_.emplace(a.profile.model_ips, b.profile.model_ips, a.cpu.cycles, b.cpu.cycles);
    ips_ = pair_clock_->reference_ips();
    worker_ = std::thread([this] { loop(); });
    left_.session_.machine().enable_serial();
    right_.session_.machine().enable_serial();
    left_.serial_linked_ = right_.serial_linked_ = true;
}

SerialRuntimeLink::~SerialRuntimeLink() {
    {
        const std::lock_guard lock(mutex_);
        closing_ = true;
        observation_.running = false;
    }
    wake_.notify_all();
    worker_.join();
    const std::scoped_lock execution(left_.execution_mutex_, right_.execution_mutex_);
    if (left_.session_.loaded())
        left_.session_.machine().serial_disconnect();
    if (right_.session_.loaded())
        right_.session_.machine().serial_disconnect();
    left_.serial_linked_ = right_.serial_linked_ = false;
}

SerialLinkObservation SerialRuntimeLink::observation() const {
    const std::lock_guard lock(mutex_);
    return observation_;
}

void SerialRuntimeLink::start() {
    if (SessionRuntime::owner_thread_)
        throw Fault("Owner command cannot start virtual cable");
    const std::lock_guard lock(mutex_);
    if (executing_ && !observation_.running)
        throw Fault("Virtual cable pause in progress");
    if (observation_.running)
        return;
    observation_.fault.clear();
    observation_.running = true;
    last_transfer_ = {};
    observation_.accelerated = false;
    last_ = Clock::now();
    wake_.notify_all();
}

void SerialRuntimeLink::pause() {
    if (SessionRuntime::owner_thread_)
        throw Fault("Owner command cannot pause virtual cable");
    std::unique_lock lock(mutex_);
    observation_.running = false;
    observation_.model_rate = 0;
    observation_.accelerated = false;
    last_transfer_ = {};
    wake_.notify_all();
    wake_.wait(lock, [this] { return !executing_; });
}

void SerialRuntimeLink::set_auto_acceleration(bool enabled) {
    const std::lock_guard lock(mutex_);
    auto_acceleration_ = enabled;
    if (!enabled) {
        last_transfer_ = {};
        observation_.accelerated = false;
    }
}

SerialPairStats SerialRuntimeLink::run_pair(u64 cycles) {
    const std::scoped_lock execution(left_.execution_mutex_, right_.execution_mutex_);
    try {
        auto stats = run_serial_pair(left_.session_.machine(), right_.session_.machine(), cycles,
                                     *pair_clock_);
        left_.publish();
        right_.publish();
        return stats;
    } catch (...) {
        left_.publish();
        right_.publish();
        throw;
    }
}

void SerialRuntimeLink::accumulate(const SerialPairStats& stats) {
    observation_.stats.left_to_right += stats.left_to_right;
    observation_.stats.right_to_left += stats.right_to_left;
    observation_.stats.left_dropped += stats.left_dropped;
    observation_.stats.right_dropped += stats.right_dropped;
}

SerialPairStats SerialRuntimeLink::advance(u64 cycles) {
    if (SessionRuntime::owner_thread_)
        throw Fault("Owner command cannot advance virtual cable");
    std::unique_lock lock(mutex_);
    if (observation_.running || executing_)
        throw Fault("Pause virtual cable before manual advance");
    executing_ = true;
    lock.unlock();
    SerialPairStats stats;
    try {
        stats = run_pair(cycles);
    } catch (...) {
        lock.lock();
        executing_ = false;
        wake_.notify_all();
        throw;
    }
    lock.lock();
    accumulate(stats);
    executing_ = false;
    wake_.notify_all();
    return stats;
}

void SerialRuntimeLink::loop() {
    using namespace std::chrono_literals;
    std::unique_lock lock(mutex_);
    auto sampled = Clock::now();
    u64 sample_cycles = 0;
    while (!closing_) {
        if (!observation_.running) {
            wake_.wait(lock, [this] { return closing_ || observation_.running; });
            sampled = Clock::now();
            sample_cycles = 0;
            continue;
        }
        if (wake_.wait_until(lock, last_ + 2ms,
                             [this] { return closing_ || !observation_.running; }))
            continue;
        // Slow hosts can overrun the pacing interval on every slice. Give queued
        // owner commands precedence before reacquiring the two execution locks.
        // Counting dequeued commands prevents a worker waiting for its lock from
        // being mistaken for an idle owner. Do not rely on mutex fairness.
        if (left_.pending_commands_ || right_.pending_commands_) {
            wake_.wait_for(lock, 1ms, [this] { return closing_ || !observation_.running; });
            continue;
        }
        const auto now = Clock::now();
        const auto elapsed = std::clamp<std::int64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(now - last_).count(), 1, 50'000);
        last_ = now;
        observation_.accelerated = auto_acceleration_ && last_transfer_ != Clock::time_point{} &&
                                   now - last_transfer_ < 750ms;
        const auto multiplier = observation_.accelerated ? 4u : 1u;
        const auto budget = std::min<u64>(250'000, ips_ * multiplier * u64(elapsed) / 1'000'000);
        executing_ = true;
        lock.unlock();
        SerialPairStats stats;
        std::string fault;
        try {
            stats = run_pair(budget);
        } catch (const std::exception& e) {
            fault = e.what();
        } catch (...) {
            fault = "Unknown virtual cable failure";
        }
        lock.lock();
        accumulate(stats);
        if (auto_acceleration_ && observation_.running &&
            (stats.left_to_right || stats.right_to_left)) {
            last_transfer_ = Clock::now();
            observation_.accelerated = true;
        }
        sample_cycles += budget;
        if (!fault.empty()) {
            observation_.fault = std::move(fault);
            observation_.running = false;
        }
        const auto duration = std::chrono::duration<double>(now - sampled).count();
        if (!observation_.running) {
            observation_.model_rate = 0;
            observation_.accelerated = false;
        } else if (duration >= 0.5) {
            observation_.model_rate = double(sample_cycles) / (duration * double(ips_));
            sampled = now;
            sample_cycles = 0;
        }
        executing_ = false;
        wake_.notify_all();
    }
}
} // namespace emu98

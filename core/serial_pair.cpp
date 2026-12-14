#include "emu98/serial_pair.hpp"
#include "emu98/machine.hpp"

#include <algorithm>
#include <limits>

namespace emu98 {
namespace {
constexpr u64 max_cycles = 50'000'000;
void route(Machine& source, Machine& destination, u64& delivered, u64& dropped) {
    const auto count = source.serial()->outgoing();
    if (!count)
        return;
    const auto* receiver = destination.serial();
    const bool available = receiver->external_receiver_available();
    if (available && count > Scif::host_limit - receiver->incoming())
        throw Fault("Virtual serial peer input queue full");
    auto frames = source.serial_drain_frames();
    if (!available) {
        dropped += frames.size();
        return;
    }
    destination.serial_inject_frames(frames);
    delivered += frames.size();
}
} // namespace
SerialPairClock::SerialPairClock(u64 left_ips, u64 right_ips, u64 left_start, u64 right_start)
    : left_ips_(left_ips), right_ips_(right_ips), reference_(std::max(left_ips, right_ips)),
      targets_{left_start, right_start} {
    if (!left_ips || !right_ips || reference_ > std::numeric_limits<u64>::max() / (max_cycles + 1))
        throw Fault("Virtual serial cable clock rate out of range");
}
bool SerialPairClock::matches(u64 left_ips, u64 right_ips) const noexcept {
    return left_ips_ == left_ips && right_ips_ == right_ips;
}
SerialPairTargets SerialPairClock::advance(u64 cycles) {
    if (cycles > max_cycles)
        throw Fault("Virtual serial cable run budget out of range");
    const auto left = cycles * left_ips_ + left_remainder_;
    const auto right = cycles * right_ips_ + right_remainder_;
    const auto ld = left / reference_, rd = right / reference_;
    if (ld >= std::numeric_limits<u64>::max() - targets_.left ||
        rd >= std::numeric_limits<u64>::max() - targets_.right)
        throw Fault("Virtual serial cable cycle overflow");
    targets_.left += ld;
    targets_.right += rd;
    left_remainder_ = left % reference_;
    right_remainder_ = right % reference_;
    return targets_;
}
SerialPairStats run_serial_pair(Machine& left, Machine& right, u64 cycles, SerialPairClock& clock) {
    constexpr u64 quantum = 1024;
    if (&left == &right || !left.serial_attached() || !right.serial_attached() ||
        !clock.matches(left.profile.model_ips, right.profile.model_ips))
        throw Fault("Virtual serial cable requires two distinct enabled peers and matching timing");
    if (left.has_debug_stops() || right.has_debug_stops())
        throw Fault("Virtual serial cable requires both debuggers off");
    // Preflight the entire budget before mutating either guest or the clock.
    auto end = clock;
    (void)end.advance(cycles);
    SerialPairStats stats;
    for (u64 elapsed = 0; elapsed < cycles;) {
        const auto step = std::min(quantum, cycles - elapsed);
        elapsed += step;
        const auto target = clock.advance(step);
        if (left.cpu.cycles < target.left)
            left.run(target.left - left.cpu.cycles);
        if (right.cpu.cycles < target.right)
            right.run(target.right - right.cpu.cycles);
        route(left, right, stats.left_to_right, stats.left_dropped);
        route(right, left, stats.right_to_left, stats.right_dropped);
    }
    return stats;
}
SerialPairStats run_serial_pair(Machine& left, Machine& right, u64 cycles) {
    SerialPairClock clock(left.profile.model_ips, right.profile.model_ips, left.cpu.cycles,
                          right.cpu.cycles);
    return run_serial_pair(left, right, cycles, clock);
}
} // namespace emu98

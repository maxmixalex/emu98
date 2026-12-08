#include "emu98/serial_pair.hpp"
#include "emu98/machine.hpp"

#include <algorithm>
#include <limits>

namespace emu98 {
namespace {
void route(Machine& source, Machine& destination, u64& delivered, u64& dropped) {
    const auto count = source.serial()->outgoing();
    if (!count)
        return;
    const auto* receiver = destination.serial();
    const bool available = receiver->external_receiver_available();
    if (available && count > Scif::host_limit - receiver->incoming())
        throw Fault("Virtual serial peer input queue full");
    auto bytes = source.serial_drain();
    if (!available) {
        dropped += bytes.size();
        return;
    }
    destination.serial_inject(bytes);
    delivered += bytes.size();
}
} // namespace
SerialPairStats run_serial_pair(Machine& left, Machine& right, u64 cycles) {
    constexpr u64 quantum = 1024;
    constexpr u64 max_cycles = 50'000'000;
    if (&left == &right || !left.serial_attached() || !right.serial_attached() ||
        left.profile.model_ips != right.profile.model_ips)
        throw Fault("Virtual serial cable requires two distinct enabled peers with equal clocks");
    if (left.breakpoint_address() || right.breakpoint_address())
        throw Fault("Virtual serial cable requires both debuggers off");
    if (cycles > max_cycles || cycles >= std::numeric_limits<u64>::max() - left.cpu.cycles ||
        cycles >= std::numeric_limits<u64>::max() - right.cpu.cycles)
        throw Fault("Virtual serial cable run budget out of range");
    const auto left_start = left.cpu.cycles;
    const auto right_start = right.cpu.cycles;
    SerialPairStats stats;
    for (u64 elapsed = 0; elapsed < cycles;) {
        elapsed += std::min(quantum, cycles - elapsed);
        const auto lt = left_start + elapsed;
        const auto rt = right_start + elapsed;
        if (left.cpu.cycles < lt)
            left.run(lt - left.cpu.cycles);
        if (right.cpu.cycles < rt)
            right.run(rt - right.cpu.cycles);
        route(left, right, stats.left_to_right, stats.left_dropped);
        route(right, left, stats.right_to_left, stats.right_dropped);
    }
    return stats;
}
} // namespace emu98

#pragma once
#include "emu98/types.hpp"

namespace emu98 {
class Machine;
struct SerialPairStats {
    u64 left_to_right = 0, right_to_left = 0;
    u64 left_dropped = 0, right_dropped = 0;
};
struct SerialPairTargets {
    u64 left, right;
};
// Budgets are expressed in cycles of the faster endpoint (the original cycle
// unit for equal-clock pairs). Keep absolute targets and fractional remainders
// across slices, so small advances and instruction overshoot cannot accumulate
// a clock-rate error. A new connection starts an independent timing epoch.
class SerialPairClock {
  public:
    SerialPairClock(u64 left_ips, u64 right_ips, u64 left_start, u64 right_start);
    u64 reference_ips() const noexcept {
        return reference_;
    }
    bool matches(u64 left_ips, u64 right_ips) const noexcept;
    SerialPairTargets advance(u64 cycles);

  private:
    u64 left_ips_, right_ips_, reference_;
    SerialPairTargets targets_;
    u64 left_remainder_ = 0, right_remainder_ = 0;
};
// Byte-level virtual three-pin cable. Both caller-owned endpoints have an attached
// transport and run on the same thread. No host protocol responder is involved.
// Keep the clock for repeated advances. Completed bytes retain FIFO order.
SerialPairStats run_serial_pair(Machine& left, Machine& right, u64 cycles, SerialPairClock& clock);
SerialPairStats run_serial_pair(Machine& left, Machine& right, u64 cycles);
} // namespace emu98

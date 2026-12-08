#pragma once
#include "emu98/types.hpp"

namespace emu98 {
class Machine;
struct SerialPairStats {
    u64 left_to_right = 0, right_to_left = 0;
    u64 left_dropped = 0, right_dropped = 0;
};
// Byte-level virtual three-pin cable. Both caller-owned endpoints have an attached
// transport and run on the same thread. No host protocol responder is involved.
// A call advances both clocks by the same requested cycle budget (up to one
// instruction of overshoot per endpoint). Completed bytes retain FIFO order.
SerialPairStats run_serial_pair(Machine& left, Machine& right, u64 cycles);
} // namespace emu98

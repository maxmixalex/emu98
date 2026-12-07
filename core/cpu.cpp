#include "emu98/cpu.hpp"

#include <algorithm>

namespace emu98 {
void sh4_set_sr(CpuState& cpu, u32 value) {
    constexpr auto bank_mask = MD | RB;
    if (((value & bank_mask) == bank_mask) != ((cpu.sr & bank_mask) == bank_mask))
        for (unsigned i = 0; i < cpu.bank.size(); ++i)
            std::swap(cpu.r[i], cpu.bank[i]);
    cpu.sr = value;
}
} // namespace emu98

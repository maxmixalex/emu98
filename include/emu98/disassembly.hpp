#pragma once
#include "emu98/machine.hpp"

namespace emu98 {
struct DisassemblyLine {
    u32 address;
    u16 opcode;
    std::string text;
    bool pc, breakpoint;
};
// Integer SH preview. Unrecognized encodings remain .word; this is not an ISA oracle.
std::string disassemble_sh(u32 address, u16 opcode);
std::vector<DisassemblyLine> inspect_disassembly(const Machine& machine, u32 address,
                                                 unsigned count);
} // namespace emu98

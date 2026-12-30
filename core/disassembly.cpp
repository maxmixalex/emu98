#include "emu98/disassembly.hpp"

#include <array>
#include <iomanip>
#include <limits>
#include <sstream>

namespace emu98 {
namespace {
std::string hex_value(u32 value, unsigned width = 8) {
    std::ostringstream out;
    out << "0x" << std::hex << std::setfill('0') << std::setw(int(width)) << value;
    return out.str();
}
std::string reg_name(unsigned index) {
    return "r" + std::to_string(index);
}
int sign_extend(unsigned value, unsigned bits) {
    const auto sign = 1u << (bits - 1);
    return int(value & (sign - 1)) - int(value & sign);
}
struct Pattern {
    u16 mask, value;
    std::string_view mnemonic;
};
constexpr Pattern exact[] = {
    {0xffff, 0x0009, "nop"},   {0xffff, 0x0008, "clrt"},   {0xffff, 0x0018, "sett"},
    {0xffff, 0x0019, "div0u"}, {0xffff, 0x0028, "clrmac"}, {0xffff, 0x0048, "clrs"},
    {0xffff, 0x0058, "sets"},  {0xffff, 0x001b, "sleep"},  {0xffff, 0x0038, "ldtlb"},
    {0xffff, 0x000b, "rts"},   {0xffff, 0x002b, "rte"},    {0xffff, 0x00ab, "synco"}};
constexpr Pattern unary[] = {
    {0xf0ff, 0x0029, "movt"},   {0xf0ff, 0x0003, "bsrf"},   {0xf0ff, 0x0023, "braf"},
    {0xf0ff, 0x4000, "shll"},   {0xf0ff, 0x4020, "shal"},   {0xf0ff, 0x4001, "shlr"},
    {0xf0ff, 0x4021, "shar"},   {0xf0ff, 0x4004, "rotl"},   {0xf0ff, 0x4005, "rotr"},
    {0xf0ff, 0x4024, "rotcl"},  {0xf0ff, 0x4025, "rotcr"},  {0xf0ff, 0x4008, "shll2"},
    {0xf0ff, 0x4009, "shlr2"},  {0xf0ff, 0x4018, "shll8"},  {0xf0ff, 0x4019, "shlr8"},
    {0xf0ff, 0x4028, "shll16"}, {0xf0ff, 0x4029, "shlr16"}, {0xf0ff, 0x4010, "dt"},
    {0xf0ff, 0x4011, "cmp/pz"}, {0xf0ff, 0x4015, "cmp/pl"}};
constexpr Pattern binary[] = {
    {0xf00f, 0x2007, "div0s"},  {0xf00f, 0x2008, "tst"},     {0xf00f, 0x2009, "and"},
    {0xf00f, 0x200a, "xor"},    {0xf00f, 0x200b, "or"},      {0xf00f, 0x200c, "cmp/str"},
    {0xf00f, 0x200d, "xtrct"},  {0xf00f, 0x200e, "mulu.w"},  {0xf00f, 0x200f, "muls.w"},
    {0xf00f, 0x3000, "cmp/eq"}, {0xf00f, 0x3002, "cmp/hs"},  {0xf00f, 0x3003, "cmp/ge"},
    {0xf00f, 0x3004, "div1"},   {0xf00f, 0x3005, "dmulu.l"}, {0xf00f, 0x3006, "cmp/hi"},
    {0xf00f, 0x3007, "cmp/gt"}, {0xf00f, 0x3008, "sub"},     {0xf00f, 0x300a, "subc"},
    {0xf00f, 0x300b, "subv"},   {0xf00f, 0x300c, "add"},     {0xf00f, 0x300d, "dmuls.l"},
    {0xf00f, 0x300e, "addc"},   {0xf00f, 0x300f, "addv"},    {0xf00f, 0x6003, "mov"},
    {0xf00f, 0x6007, "not"},    {0xf00f, 0x6008, "swap.b"},  {0xf00f, 0x6009, "swap.w"},
    {0xf00f, 0x600a, "negc"},   {0xf00f, 0x600b, "neg"},     {0xf00f, 0x600c, "extu.b"},
    {0xf00f, 0x600d, "extu.w"}, {0xf00f, 0x600e, "exts.b"},  {0xf00f, 0x600f, "exts.w"},
    {0xf00f, 0x400c, "shad"},   {0xf00f, 0x400d, "shld"},    {0xf00f, 0x0007, "mul.l"}};
constexpr std::array<std::string_view, 3> moves{"mov.b", "mov.w", "mov.l"};
std::string instruction(std::string_view mnemonic, const std::string& operands) {
    return std::string(mnemonic) + " " + operands;
}
std::string disp(unsigned value, const std::string& base) {
    return "@(" + std::to_string(value) + "," + base + ")";
}
} // namespace

std::string disassemble_sh(u32 address, u16 opcode) {
    const unsigned hi = opcode >> 12, n = (opcode >> 8) & 15u, m = (opcode >> 4) & 15u,
                   d = opcode & 15u, imm = opcode & 255u;
    const auto rn = reg_name(n), rm = reg_name(m);
    for (const auto& p : exact)
        if ((opcode & p.mask) == p.value)
            return std::string(p.mnemonic);
    for (const auto& p : unary)
        if ((opcode & p.mask) == p.value)
            return instruction(p.mnemonic, rn);
    for (const auto& p : binary) {
        if ((opcode & p.mask) == p.value) {
            auto operands = rm;
            operands += ',';
            operands += rn;
            return instruction(p.mnemonic, operands);
        }
    }
    // Cache maintenance instructions are decoded independently of cache execution support.
    constexpr Pattern cache[] = {{0xf0ff, 0x0083, "pref"},
                                 {0xf0ff, 0x0093, "ocbi"},
                                 {0xf0ff, 0x00a3, "ocbp"},
                                 {0xf0ff, 0x00b3, "ocbwb"},
                                 {0xf0ff, 0x00e3, "icbi"}};
    for (const auto& p : cache)
        if ((opcode & p.mask) == p.value)
            return instruction(p.mnemonic, "@" + rn);
    if ((opcode & 0xf0ff) == 0x00c3)
        return instruction("movca.l", "r0,@" + rn);
    // Standard SH system-register transfer encodings. Leave ambiguous extensions raw.
    constexpr std::array<std::string_view, 5> control{"sr", "gbr", "vbr", "ssr", "spc"};
    constexpr std::array<std::string_view, 3> system{"mach", "macl", "pr"};
    if (hi == 0 && d == 2 && m < control.size())
        return instruction("stc", std::string(control[m]) + "," + rn);
    if (hi == 0 && d == 2 && m >= 8)
        return instruction("stc", reg_name(m & 7u) + "_bank," + rn);
    if (hi == 0 && d == 10 && m < system.size())
        return instruction("sts", std::string(system[m]) + "," + rn);
    if (hi == 4 && m < control.size()) {
        if (d == 14)
            return instruction("ldc", rn + "," + std::string(control[m]));
        if (d == 7)
            return instruction("ldc.l", "@" + rn + "+," + std::string(control[m]));
        if (d == 3)
            return instruction("stc.l", std::string(control[m]) + ",@-" + rn);
    }
    if (hi == 4 && m < system.size()) {
        if (d == 10)
            return instruction("lds", rn + "," + std::string(system[m]));
        if (d == 6)
            return instruction("lds.l", "@" + rn + "+," + std::string(system[m]));
        if (d == 2)
            return instruction("sts.l", std::string(system[m]) + ",@-" + rn);
    }
    if (hi == 4 && m >= 8) {
        const auto bank = reg_name(m & 7u) + "_bank";
        if (d == 14)
            return instruction("ldc", rn + "," + bank);
        if (d == 7)
            return instruction("ldc.l", "@" + rn + "+," + bank);
        if (d == 3)
            return instruction("stc.l", bank + ",@-" + rn);
    }
    if (hi == 14 || hi == 7)
        return instruction(hi == 14 ? "mov" : "add",
                           "#" + std::to_string(sign_extend(imm, 8)) + "," + rn);
    if (hi == 10 || hi == 11)
        return instruction(hi == 10 ? "bra" : "bsr",
                           hex_value(address + 4 + u32(sign_extend(opcode & 4095u, 12) * 2)));
    if (hi == 8) {
        if (n == 9 || n == 11 || n == 13 || n == 15) {
            const auto mnemonic = n == 9 ? "bt" : n == 11 ? "bf" : n == 13 ? "bt/s" : "bf/s";
            return instruction(mnemonic, hex_value(address + 4 + u32(sign_extend(imm, 8) * 2)));
        }
        if (n == 8)
            return instruction("cmp/eq", "#" + std::to_string(sign_extend(imm, 8)) + ",r0");
        if (n == 0 || n == 1 || n == 4 || n == 5) {
            const auto operand = disp(d * (1u << (n & 1u)), rm);
            return instruction(moves[n & 1u], n < 4 ? "r0," + operand : operand + ",r0");
        }
    }
    if (hi == 9 || hi == 13) {
        const auto target = hi == 9 ? address + 4 + imm * 2 : ((address + 4) & ~3u) + imm * 4;
        return instruction(hi == 9 ? "mov.w" : "mov.l", "@(" + hex_value(target) + ")," + rn);
    }
    if (hi == 1)
        return instruction("mov.l", rm + "," + disp(d * 4, rn));
    if (hi == 5)
        return instruction("mov.l", disp(d * 4, rm) + "," + rn);
    if (hi == 2 && (d <= 2 || (d >= 4 && d <= 6)))
        return instruction(moves[d & 3u], rm + (d <= 2 ? ",@" : ",@-") + rn);
    if (hi == 6 && (d <= 2 || (d >= 4 && d <= 6)))
        return instruction(moves[d & 3u], "@" + rm + (d <= 2 ? "," : "+,") + rn);
    if (hi == 0 && d >= 4 && d <= 6)
        return instruction(moves[d - 4], rm + ",@(r0," + rn + ")");
    if (hi == 0 && d >= 12 && d <= 14)
        return instruction(moves[d - 12], "@(r0," + rm + ")," + rn);
    if ((hi == 0 || hi == 4) && d == 15)
        return instruction(hi == 0 ? "mac.l" : "mac.w", "@" + rm + "+,@" + rn + "+");
    if (hi == 4 && (imm == 0x0b || imm == 0x2b || imm == 0x1b))
        return instruction(imm == 0x0b ? "jsr" : imm == 0x2b ? "jmp" : "tas.b", "@" + rn);
    if (hi == 12) {
        if (n <= 2 || (n >= 4 && n <= 6)) {
            const auto operand = disp(imm * (1u << (n & 3u)), "gbr");
            return instruction(moves[n & 3u], n < 4 ? "r0," + operand : operand + ",r0");
        }
        if (n == 3)
            return instruction("trapa", "#" + hex_value(imm, 2));
        if (n == 7)
            return instruction("mova", "@(" + hex_value(((address + 4) & ~3u) + imm * 4) + "),r0");
        constexpr std::array<std::string_view, 8> logic{"tst",   "and",   "xor",   "or",
                                                        "tst.b", "and.b", "xor.b", "or.b"};
        if (n >= 8)
            return instruction(logic[n - 8],
                               "#" + hex_value(imm, 2) + (n < 12 ? ",r0" : ",@(r0,gbr)"));
    }
    return instruction(".word", hex_value(opcode, 4));
}

static std::string dsp_packet(u16 first, u16 alu) {
    constexpr std::array regs{"",   "",   "",   "",   "",   "a1", "",   "a0",
                              "x0", "x1", "y0", "y1", "m0", "",   "m1", ""};
    constexpr unsigned xs[] = {8, 9, 7, 5}, ys[] = {10, 11, 12, 14};
    const auto op = alu >> 8;
    const auto dest = alu & 15;
    // Describe the ALU slot separately from any parallel memory transfers.
    std::string text;
    if (*regs[dest] && ((op & 0xfc) == 0xb0 || (op & 0xfc) == 0xa0)) {
        if ((op & 3) >= 2)
            text = op & 1 ? "dcf " : "dct ";
        text += op & 0x10 ? "padd" : "psub";
        text += (op & 3) ? " " : "c ";
        text += std::string(regs[xs[(alu >> 6) & 3]]) + "," + regs[ys[(alu >> 4) & 3]] + "," +
                regs[dest];
    } else {
        text = "dsp " + hex_value(alu, 4);
    }
    if (first & 0x7ff)
        text += " || " + hex_value(first, 4);
    return text;
}
std::vector<DisassemblyLine> inspect_disassembly(const Machine& machine, u32 address,
                                                 unsigned count) {
    if ((address & 1u) || count == 0 || count > 256 ||
        u64(address) + u64(count) * 2 - 1 > std::numeric_limits<u32>::max())
        throw Fault("Disassembly requires 1..256 aligned instructions without address wrap");
    const auto breakpoints = machine.breakpoints();
    std::vector<DisassemblyLine> rows;
    rows.reserve(count);
    u64 cursor = address;
    for (unsigned i = 0; i < count; ++i) {
        if (cursor > 0xfffffffeu)
            throw Fault("Disassembly address wrap");
        const auto at = u32(cursor);
        const auto opcode = u16(machine.peek(at, 2));
        cursor += 2;
        const bool packet = machine.profile.architecture == CpuArchitecture::sh4a &&
                            (opcode & 0xf800u) == 0xf800u && opcode != 0xfffd;
        if (packet && cursor > 0xfffffffeu)
            throw Fault("Truncated DSP instruction");
        const auto text = packet ? dsp_packet(opcode, u16(machine.peek(u32(cursor), 2)))
                                 : disassemble_sh(at, opcode);
        if (packet)
            cursor += 2;
        rows.push_back(
            {at, opcode, text, machine.cpu.pc == at,
             std::binary_search(breakpoints.begin(), breakpoints.end(), at) ||
                 std::ranges::any_of(machine.conditional_breakpoints(),
                                     [at](const auto& bp) { return bp.address == at; })});
    }
    return rows;
}
} // namespace emu98

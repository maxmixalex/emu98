// SuperH interpreter, independently organized for the C++ core. Behavioral
// reference: the CASIOWIN 0.34 Go emulator (MIT; see licenses/).
#pragma once
#include "emu98/cpu.hpp"
#include <algorithm>
#include <bit>
#include <limits>
namespace emu98 {
namespace detail {
// SH-3 LDC and SH4AL-DSP §2. The latter has RC, DSP, DMX, DMY and
// RF fields, but no FPU disable bit. Reserved fields read as zero.
constexpr u32 status_mask(bool sh3) {
    return sh3 ? 0x700003f3u : 0x7fff1fffu;
}
constexpr u32 sx8(u32 v) {
    return u32(std::int32_t(std::int8_t(v)));
}
constexpr u32 sx16(u32 v) {
    return u32(std::int32_t(std::int16_t(v)));
}
constexpr u32 sx12(u32 v) {
    return (v & 0x800) ? v | 0xfffff000 : v;
}
constexpr std::int32_t signed32(u32 v) {
    return std::bit_cast<std::int32_t>(v);
}
// SH-3 Software Manual §8.1, §8.2.35/38; SH-4A Software Manual §5.
constexpr bool slot_forbidden(u16 op, bool sh3) {
    const auto reg_op = op & 0xf0ff;
    if (!sh3 && ((op & 0xb000) == 0x9000 || (op & 0xff00) == 0xc700 || reg_op == 0x400e ||
                 reg_op == 0x4007 || reg_op == 0x00d3 || reg_op == 0x00e3))
        return true;
    return (op & 0xe000) == 0xa000 || (op & 0xfd00) == 0x8900 || (op & 0xfd00) == 0x8d00 ||
           (op & 0xff00) == 0xc300 || (op & 0xf0ff) == 0x0003 || (op & 0xf0ff) == 0x0023 ||
           (op & 0xf0ff) == 0x400b || (op & 0xf0ff) == 0x402b || op == 0x000b || op == 0x002b;
}
// Check before a postincrement, memory access or register-bank switch.
// GBR transfers are ordinary user instructions. DBR and SGR use the
// system-register encoding but are privileged control registers.
constexpr bool privileged(u16 op, bool dsp) {
    if (op == 0x002b || op == 0x0038 || op == 0x001b)
        return true;
    const auto kind = op & 0xf00f;
    const auto reg = (op >> 4) & 15;
    if (kind == 0x0002 || kind == 0x400e || kind == 0x4007 || kind == 0x4003)
        return reg != 1 && !(dsp && reg == 0);
    return (reg == 3 || reg == 15) &&
           (kind == 0x000a || kind == 0x400a || kind == 0x4006 || kind == 0x4002);
}
} // namespace detail
template <class Port>
void Sh4Executor<Port>::check_address(u32 address, unsigned width, bool writing,
                                      bool instruction) const {
    // The SH-4A store queues and local memory have user aliases. The
    // translation and device layers still check their own permissions.
    const bool high = address >= 0x80000000u && !(cpu.sr & MD);
    if ((address & (width - 1)) ||
        (high && (sh3_ || ((instruction || (address & 0xfc000000u) != 0xe0000000u) &&
                           (address & 0xff000000u) != 0xe5000000u))))
        throw MmuFault{address, writing ? 0x100u : 0xe0u, 0x100};
}
template <class Port> u16 Sh4Executor<Port>::fetch(u32 address) {
    check_address(address, 2, false, true);
    return bus_.fetch(address);
}
template <class Port> u32 Sh4Executor<Port>::read(u32 address, unsigned width) {
    check_address(address, width, false);
    return bus_.read(address, width);
}
template <class Port> void Sh4Executor<Port>::write(u32 address, unsigned width, u32 value) {
    check_address(address, width, true);
    bus_.write(address, width, value);
}
template <class Port> void Sh4Executor<Port>::exception(u32 code, u32 at, u32 vector) {
    if ((!sh3_ && code == 0x140) || (cpu.sr & BL)) {
        // SH-4A §5.6 and SH7705 §5. A blocked CPU exception enters
        // the reset vector. On SH-3 EXPEVT/SPC/SSR are undefined here:
        // leave them alone. This is a CPU/MMU transition, not a power cut.
        const u32 reset_code = !sh3_ && code == 0x140 ? 0x140u : 0x20u;
        if (!sh3_)
            bus_.write(0xff000024, 4, reset_code);
        bus_.write(sh3_ ? 0xffffffe0 : 0xff000010, 4, 0);
        sh4_set_sr(cpu, MD | RB | BL | IMASK);
        cpu.vbr = 0;
        cpu.pc = 0xa0000000;
        cpu.reservation = false;
        cpu.last_exception = reset_code;
        ++cpu.exceptions;
        pipeline_.slot_exception = pipeline_.in_slot;
        return;
    }
    bus_.write(sh3_ ? 0xffffffd4 : 0xff000024, 4, code);
    cpu.ssr = cpu.sr;
    cpu.spc = at;
    cpu.sgr = cpu.r[15];
    cpu.reservation = false;
    sh4_set_sr(cpu, cpu.sr | MD | RB | BL);
    cpu.pc = cpu.vbr + vector;
    pipeline_.slot_exception = pipeline_.in_slot;
    ++cpu.exceptions;
    cpu.last_exception = code;
}
template <class Port> void Sh4Executor<Port>::illegal(u16) {
    ++cpu.illegal;
    exception(pipeline_.in_slot ? 0x1a0 : 0x180,
              pipeline_.in_slot ? pipeline_.slot_pc : cpu.pc - 2);
}
template <class Port> void Sh4Executor<Port>::branch(u32 target, bool restore_sr) {
    const u32 at = cpu.pc - 2;
    // RTE fetches the slot using the old MD. Its data operand and
    // register bank see the restored status.
    const u16 op = fetch(cpu.pc);
    if (restore_sr)
        sh4_set_sr(cpu, cpu.ssr & detail::status_mask(sh3_));
    if (detail::slot_forbidden(op, sh3_) ||
        (!sh3_ && (cpu.sr & DSP) && ((op & 0xf800) == 0xf800 || (op & 0xfd00) == 0x8c00))) {
        ++cpu.illegal;
        exception(0x1a0, at);
        return;
    }
    cpu.pc += 2;
    pipeline_.in_slot = true;
    pipeline_.slot_pc = at;
    // Target is latched even if the slot overwrites the jump register.
    try {
        execute(op, target + 2);
    } catch (...) {
        // A host bus refusal must not poison the next debugger step.
        // The caller retains the branch PC for architectural faults.
        pipeline_.in_slot = false;
        pipeline_.slot_exception = false;
        throw;
    }
    pipeline_.in_slot = false;
    if (pipeline_.slot_exception) {
        pipeline_.slot_exception = false;
        return;
    }
    cpu.pc = target;
}
template <class Port> void Sh4Executor<Port>::execute_instruction() {
    const auto at = cpu.pc;
    const auto op = fetch(at);
    cpu.pc += 2;
    const bool repeat =
        !sh3_ && (cpu.sr & DSP) && (cpu.sr & 0x0fff0000u) && ((cpu.dsp.re & ~1u) == at);
    const auto before = cpu.exceptions;
    execute(op, cpu.pc + 2);
    if (repeat && cpu.exceptions == before && (cpu.sr & 0x0fff0000u)) {
        cpu.sr -= 1u << 16;
        if (cpu.sr & 0x0fff0000u)
            cpu.pc = cpu.dsp.rs;
        else
            cpu.sr &= ~12u;
    }
}
template <class Port> void Sh4Executor<Port>::handle_address_fault(const MmuFault& fault, u32 at) {
    bus_.record_mmu_fault(fault);
    exception(fault.code, pipeline_.in_slot ? pipeline_.slot_pc : at, fault.vector);
    pipeline_.in_slot = false;
    pipeline_.slot_exception = false;
}
template <class Port> void Sh4Executor<Port>::execute_translated() {
    const CpuState checkpoint = cpu;
    try {
        execute_instruction();
    } catch (const MmuFault& fault) {
        if (bus_.translation_enabled())
            cpu = checkpoint;
        handle_address_fault(fault, checkpoint.pc);
    }
}
template <class Port> void Sh4Executor<Port>::execute_next() {
    if (bus_.translation_enabled()) {
        execute_translated();
    } else {
        // The untranslated hot path need not initialize or copy a CPU checkpoint.
        const auto at = cpu.pc, pr = cpu.pr;
        try {
            execute_instruction();
        } catch (const MmuFault& fault) {
            cpu.pr = pr;
            handle_address_fault(fault, at);
        }
    }
    ++cpu.cycles;
}
template <class Port> void Sh4Executor<Port>::execute(u16 op, u32 relative_pc) {
    const bool dsp = !sh3_ && (cpu.sr & DSP);
    if (dsp && dsp_control(op))
        return;
    if (!(cpu.sr & MD) && detail::privileged(op, dsp))
        return illegal(op);
    auto& r = cpu.r;
    const unsigned n = (op >> 8) & 15, m = (op >> 4) & 15, d = op & 15, imm = op & 255,
                   hi = op >> 12;
    auto load = [&](u32 a, unsigned w) {
        u32 v = read(a, w);
        return w == 1 ? detail::sx8(v) : w == 2 ? detail::sx16(v) : v;
    };
    auto store = [&](u32 a, unsigned w, u32 v) { write(a, w, v); };
    auto carry = [&](u64 v) {
        set_t(v > 0xffffffffULL);
        r[n] = u32(v);
    };
    auto overflow = [&](std::int64_t v) {
        set_t(v > INT32_MAX || v < INT32_MIN);
        r[n] = u32(v);
    };
    auto product = [&](u64 v) {
        cpu.mach = u32(v >> 32);
        cpu.macl = u32(v);
    };
    auto mac = [&](unsigned w) {
        auto a = std::int64_t(detail::signed32(load(r[n], w)));
        auto b = std::int64_t(detail::signed32(load(r[m] + (n == m ? w : 0), w)));
        r[n] += w;
        r[m] += w;
        const auto p = a * b;
        if (!(cpu.sr & S)) {
            product((u64(cpu.mach) << 32 | cpu.macl) + u64(p));
            return;
        }
        if (w == 2) {
            // Only SH-1 mirrors saturation in MACH bit zero.
            const auto v = std::int64_t(detail::signed32(cpu.macl)) + p;
            cpu.macl = u32(std::clamp(v, std::int64_t(INT32_MIN), std::int64_t(INT32_MAX)));
        } else {
            // MAC.L with S set uses a signed 48-bit accumulator. The upper
            // half of MACH is neither an input nor a destination. A 32-bit
            // product plus these 48 bits always fits a signed 64-bit sum.
            const auto upper = std::int64_t(detail::signed32(detail::sx16(cpu.mach)));
            const auto prev = upper * (std::int64_t{1} << 32) + cpu.macl;
            constexpr std::int64_t lo = -(1LL << 47), high = (1LL << 47) - 1;
            const auto result = u64(std::clamp(prev + p, lo, high));
            cpu.mach = (cpu.mach & 0xffff0000u) | u16(result >> 32);
            cpu.macl = u32(result);
        }
    };
    switch (op) {
    case 0x0009:
        return;
    case 0x00ab:
        if (sh3_)
            return illegal(op);
        return;
    case 0x0008:
        cpu.sr &= ~T;
        return;
    case 0x0018:
        cpu.sr |= T;
        return;
    case 0x0019:
        cpu.sr &= ~(T | Q | M);
        return;
    case 0x0028:
        cpu.mach = cpu.macl = 0;
        return;
    case 0x0048:
        cpu.sr &= ~S;
        return;
    case 0x0058:
        cpu.sr |= S;
        return;
    case 0x001b:
        cpu.sleeping = true;
        return;
    case 0x0038:
        bus_.load_tlb();
        return;
    case 0x000b:
        branch(cpu.pr);
        return;
    case 0x002b: {
        branch(cpu.spc, true);
        return;
    }
    default:
        break;
    }
    switch (hi) {
    case 0:
        switch (imm) {
        case 0x02:
            r[n] = cpu.sr;
            return;
        case 0x12:
            r[n] = cpu.gbr;
            return;
        case 0x22:
            r[n] = cpu.vbr;
            return;
        case 0x32:
            r[n] = cpu.ssr;
            return;
        case 0x42:
            r[n] = cpu.spc;
            return;
        case 0x0a:
            r[n] = cpu.mach;
            return;
        case 0x1a:
            r[n] = cpu.macl;
            return;
        case 0x2a:
            r[n] = cpu.pr;
            return;
        case 0x3a:
            if (sh3_)
                return illegal(op);
            r[n] = cpu.sgr;
            return;
        case 0x6a:
            if (!dsp)
                return illegal(op);
            r[n] = cpu.dsr & 0xffffu;
            return;
        case 0xfa:
            if (sh3_)
                return illegal(op);
            r[n] = cpu.dbr;
            return;
        case 0x29:
            r[n] = cpu.sr & T;
            return;
        case 0x03:
            cpu.pr = cpu.pc + 2;
            branch(cpu.pc + 2 + r[n]);
            return;
        case 0x23:
            branch(cpu.pc + 2 + r[n]);
            return;
        case 0x83:
            if constexpr (requires { bus_.cache_op(u8(op), r[n]); })
                bus_.cache_op(u8(op), r[n]);
            return;
        case 0x93:
        case 0xa3:
        case 0xb3:
        case 0xd3:
        case 0xe3:
            if (sh3_)
                return illegal(op);
            if (imm != 0xd3)
                check_address(r[n], 1, imm == 0x93, imm == 0xe3);
            if constexpr (requires { bus_.cache_op(u8(op), r[n]); })
                bus_.cache_op(u8(op), r[n]);
            return;
        case 0x63:
            if (sh3_)
                return illegal(op);
            r[0] = read(r[n], 4);
            cpu.reservation = true;
            return;
        case 0x73:
            if (sh3_)
                return illegal(op);
            if (cpu.reservation)
                write(r[n], 4, r[0]);
            set_t(cpu.reservation);
            cpu.reservation = false;
            return;
        case 0xc3:
            if (sh3_)
                return illegal(op);
            check_address(r[n], 4, true);
            if constexpr (requires { bus_.cache_op(u8(op), r[n]); })
                bus_.cache_op(u8(op), r[n]);
            write(r[n], 4, r[0]);
            return;
        default:
            break;
        }
        if ((op & 0x8f) == 0x82) {
            r[n] = cpu.bank[m & 7];
            return;
        }
        if (d >= 4 && d <= 6) {
            store(r[0] + r[n], 1u << (d - 4), r[m]);
            return;
        }
        if (d >= 12 && d <= 14) {
            r[n] = load(r[0] + r[m], 1u << (d - 12));
            return;
        }
        if (d == 7) {
            cpu.macl = r[n] * r[m];
            return;
        }
        if (d == 15) {
            mac(4);
            return;
        }
        break;
    case 1:
        store(r[n] + 4 * d, 4, r[m]);
        return;
    case 2:
        if (d <= 2) {
            store(r[n], 1u << d, r[m]);
            return;
        }
        if (d >= 4 && d <= 6) {
            const u32 w = 1u << (d - 4);
            const u32 value = r[m];
            store(r[n] - w, w, value);
            r[n] -= w;
            return;
        }
        switch (d) {
        case 7:
            cpu.sr = (cpu.sr & ~(Q | M)) | ((r[n] >> 31) ? Q : 0) | ((r[m] >> 31) ? M : 0);
            set_t(((r[n] ^ r[m]) >> 31) != 0);
            return;
        case 8:
            set_t((r[n] & r[m]) == 0);
            return;
        case 9:
            r[n] &= r[m];
            return;
        case 10:
            r[n] ^= r[m];
            return;
        case 11:
            r[n] |= r[m];
            return;
        case 12: {
            auto x = r[n] ^ r[m];
            set_t(!(x & 255) || !(x & 0xff00) || !(x & 0xff0000) || !(x & 0xff000000));
            return;
        }
        case 13:
            r[n] = (r[m] << 16) | (r[n] >> 16);
            return;
        case 14:
            cpu.macl = (r[n] & 65535) * (r[m] & 65535);
            return;
        case 15:
            cpu.macl =
                u32(detail::signed32(detail::sx16(r[n])) * detail::signed32(detail::sx16(r[m])));
            return;
        default:
            break;
        }
        break;
    case 3:
        switch (d) {
        case 0:
            set_t(r[n] == r[m]);
            return;
        case 2:
            set_t(r[n] >= r[m]);
            return;
        case 3:
            set_t(detail::signed32(r[n]) >= detail::signed32(r[m]));
            return;
        case 6:
            set_t(r[n] > r[m]);
            return;
        case 7:
            set_t(detail::signed32(r[n]) > detail::signed32(r[m]));
            return;
        case 8:
            r[n] -= r[m];
            return;
        case 12:
            r[n] += r[m];
            return;
        case 10: {
            auto v = std::int64_t(r[n]) - r[m] - (cpu.sr & T);
            set_t(v < 0);
            r[n] = u32(v);
            return;
        }
        case 14:
            carry(u64(r[n]) + r[m] + (cpu.sr & T));
            return;
        case 11:
            overflow(std::int64_t(detail::signed32(r[n])) - detail::signed32(r[m]));
            return;
        case 15:
            overflow(std::int64_t(detail::signed32(r[n])) + detail::signed32(r[m]));
            return;
        case 5:
            product(u64(r[n]) * r[m]);
            return;
        case 13:
            product(u64(std::int64_t(detail::signed32(r[n])) * detail::signed32(r[m])));
            return;
        case 4: {
            bool q = bool(r[n] >> 31), oldq = cpu.sr & Q, mb = cpu.sr & M;
            u32 x = (r[n] << 1) | (cpu.sr & T);
            const bool subtract = oldq == mb;
            u32 v = subtract ? x - r[m] : x + r[m];
            bool c = subtract ? v > x : v < x;
            q = q ^ c ^ mb;
            cpu.sr = (cpu.sr & ~Q) | (q ? Q : 0);
            set_t(q == mb);
            r[n] = v;
            return;
        }
        default:
            break;
        }
        break;
    case 4: {
        switch (imm) {
        case 0:
        case 0x20:
            set_t(r[n] >> 31);
            r[n] <<= 1;
            return;
        case 1:
            set_t(r[n] & 1);
            r[n] >>= 1;
            return;
        case 0x21:
            set_t(r[n] & 1);
            r[n] = u32(detail::signed32(r[n]) >> 1);
            return;
        case 4:
            set_t(r[n] >> 31);
            r[n] = std::rotl(r[n], 1);
            return;
        case 5:
            set_t(r[n] & 1);
            r[n] = std::rotr(r[n], 1);
            return;
        case 0x24: {
            auto t = r[n] >> 31;
            r[n] = (r[n] << 1) | (cpu.sr & T);
            set_t(t);
            return;
        }
        case 0x25: {
            auto t = r[n] & 1;
            r[n] = (r[n] >> 1) | ((cpu.sr & T) << 31);
            set_t(t);
            return;
        }
        case 8:
            r[n] <<= 2;
            return;
        case 9:
            r[n] >>= 2;
            return;
        case 0x18:
            r[n] <<= 8;
            return;
        case 0x19:
            r[n] >>= 8;
            return;
        case 0x28:
            r[n] <<= 16;
            return;
        case 0x29:
            r[n] >>= 16;
            return;
        case 0x10:
            set_t(--r[n] == 0);
            return;
        case 0x11:
            set_t(detail::signed32(r[n]) >= 0);
            return;
        case 0x15:
            set_t(detail::signed32(r[n]) > 0);
            return;
        case 0x0b:
            cpu.pr = cpu.pc + 2;
            branch(r[n]);
            return;
        case 0x2b:
            branch(r[n]);
            return;
        case 0x1b: {
            auto v = read(r[n], 1);
            write(r[n], 1, v | 128);
            set_t(v == 0);
            return;
        }
        case 0xa9:
        case 0xe9: {
            if (sh3_)
                return illegal(op);
            // MOVUA.L is the explicit unaligned load.
            check_address(r[n], 1, false);
            if (r[n] & 3u)
                check_address(r[n] + 3, 1, false);
            u32 v = 0;
            // Translate both pages when an unaligned long straddles a
            // possible 1 KiB page boundary. Registers commit only on success.
            if ((r[n] & 1023u) > 1020u) {
                for (unsigned i = 0; i < 4; ++i)
                    v = (v << 8) | read(r[n] + i, 1);
            } else
                v = bus_.read(r[n], 4);
            if (imm == 0xe9 && n)
                r[n] += 4;
            r[0] = v;
            return;
        }
        default:
            break;
        }
        // System/control registers share the same transfer encoding.
        u32* cr = nullptr;
        unsigned mode = imm & 15;
        switch (imm >> 4) {
        case 0:
            cr = (mode == 0xe || mode == 7 || mode == 3) ? &cpu.sr : &cpu.mach;
            break;
        case 1:
            cr = (mode == 0xe || mode == 7 || mode == 3) ? &cpu.gbr : &cpu.macl;
            break;
        case 2:
            cr = (mode == 0xe || mode == 7 || mode == 3) ? &cpu.vbr : &cpu.pr;
            break;
        case 3:
            if (mode == 0xe || mode == 7 || mode == 3)
                cr = &cpu.ssr;
            else if (mode == 0xa || mode == 6 || mode == 2)
                cr = &cpu.sgr;
            break;
        case 4:
            if (mode == 0xe || mode == 7 || mode == 3)
                cr = &cpu.spc;
            break;
        case 6:
            // SH4AL-DSP §§2,5. Reject disabled DSP transfers before any
            // access. The FPUL encodings (register 5) are not implemented.
            if (mode == 0xa || mode == 6 || mode == 2) {
                if (!dsp)
                    return illegal(op);
                cr = &cpu.dsr;
            }
            break;
        case 15:
            if (mode == 0xa || mode == 6 || mode == 2)
                cr = &cpu.dbr;
            break;
        default:
            break;
        }
        if (sh3_ && (cr == &cpu.sgr || cr == &cpu.dbr))
            return illegal(op);
        if (cr) {
            const auto load_control = [&](u32 value) {
                if (cr == &cpu.sr) {
                    // User DSP mode can only update RC, DMX, DMY and RF.
                    constexpr u32 user_dsp_fields = 0x0fff0c0cu;
                    if (!(cpu.sr & MD))
                        value = (cpu.sr & ~user_dsp_fields) | (value & user_dsp_fields);
                    sh4_set_sr(cpu, value & detail::status_mask(sh3_));
                } else if (cr == &cpu.ssr)
                    cpu.ssr = value & detail::status_mask(sh3_);
                else
                    *cr = cr == &cpu.dsr ? value & 0xffffu : value;
            };
            if (mode == 0xe || mode == 0xa) {
                load_control(r[n]);
                return;
            }
            if (mode == 7 || mode == 6) {
                u32 v = read(r[n], 4);
                // Postincrement the issuing register bank before LDC changes RB.
                r[n] += 4;
                load_control(v);
                return;
            }
            if (mode == 3 || mode == 2) {
                write(r[n] - 4, 4, cr == &cpu.dsr ? *cr & 0xffffu : *cr);
                r[n] -= 4;
                return;
            }
        }
        if ((op & 0x8f) == 0x8e) {
            cpu.bank[m & 7] = r[n];
            return;
        }
        if ((op & 0x8f) == 0x87) {
            cpu.bank[m & 7] = read(r[n], 4);
            r[n] += 4;
            return;
        }
        if ((op & 0x8f) == 0x83) {
            write(r[n] - 4, 4, cpu.bank[m & 7]);
            r[n] -= 4;
            return;
        }
        if (d == 15) {
            mac(2);
            return;
        }
        if (d == 12 || d == 13) {
            const u32 sh = r[m];
            if (!(sh & 0x80000000))
                r[n] <<= sh & 31;
            else {
                auto count = (0u - sh) & 31;
                if (!count)
                    r[n] = (d == 12 && r[n] & 0x80000000) ? 0xffffffff : 0;
                else
                    r[n] = d == 12 ? u32(detail::signed32(r[n]) >> count) : r[n] >> count;
            }
            return;
        }
        break;
    }
    case 5:
        r[n] = read(r[m] + d * 4, 4);
        return;
    case 6:
        if (d <= 2) {
            r[n] = load(r[m], 1u << d);
            return;
        }
        if (d >= 4 && d <= 6) {
            unsigned w = 1u << (d - 4);
            auto a = r[m];
            r[n] = load(a, w);
            if (m != n)
                r[m] += w;
            return;
        }
        switch (d) {
        case 3:
            r[n] = r[m];
            return;
        case 7:
            r[n] = ~r[m];
            return;
        case 8:
            r[n] = (r[m] & 0xffff0000) | ((r[m] & 255) << 8) | ((r[m] >> 8) & 255);
            return;
        case 9:
            r[n] = std::rotl(r[m], 16);
            return;
        case 10: {
            auto v = std::int64_t(0) - r[m] - (cpu.sr & T);
            set_t(v < 0);
            r[n] = u32(v);
            return;
        }
        case 11:
            r[n] = 0u - r[m];
            return;
        case 12:
            r[n] = r[m] & 255;
            return;
        case 13:
            r[n] = r[m] & 65535;
            return;
        case 14:
            r[n] = detail::sx8(r[m]);
            return;
        case 15:
            r[n] = detail::sx16(r[m]);
            return;
        default:
            break;
        }
        break;
    case 7:
        r[n] += detail::sx8(imm);
        return;
    case 8:
        switch (n) {
        case 0:
            store(r[m] + d, 1, r[0]);
            return;
        case 1:
            store(r[m] + d * 2, 2, r[0]);
            return;
        case 4:
            r[0] = load(r[m] + d, 1);
            return;
        case 5:
            r[0] = load(r[m] + d * 2, 2);
            return;
        case 8:
            set_t(r[0] == detail::sx8(imm));
            return;
        case 9:
        case 11:
            if (bool(cpu.sr & T) == (n == 9))
                cpu.pc += 2 + detail::sx8(imm) * 2;
            return;
        case 13:
        case 15:
            if (bool(cpu.sr & T) == (n == 13))
                branch(cpu.pc + 2 + detail::sx8(imm) * 2);
            else if (!sh3_)
                // SH-4A §2: even a not-taken BT/S or BF/S has a slot.
                // On SH-3 it behaves as NOP and the next PC is interruptible.
                branch(cpu.pc + 2);
            return;
        default:
            break;
        }
        break;
    case 9:
        r[n] = load(relative_pc + imm * 2, 2);
        return;
    case 10:
    case 11:
        if (hi == 11)
            cpu.pr = cpu.pc + 2;
        branch(cpu.pc + 2 + detail::sx12(op & 4095) * 2);
        return;
    case 12:
        if (n <= 2) {
            unsigned w = 1u << n;
            store(cpu.gbr + imm * w, w, r[0]);
            return;
        }
        if (n >= 4 && n <= 6) {
            unsigned w = 1u << (n - 4);
            r[0] = load(cpu.gbr + imm * w, w);
            return;
        }
        switch (n) {
        case 3:
            bus_.write(sh3_ ? 0xffffffd0 : 0xff000020, 4, imm << 2);
            exception(0x160, cpu.pc);
            return;
        case 7:
            r[0] = (relative_pc & ~3u) + imm * 4;
            return;
        case 8:
            set_t((r[0] & imm) == 0);
            return;
        case 9:
            r[0] &= imm;
            return;
        case 10:
            r[0] ^= imm;
            return;
        case 11:
            r[0] |= imm;
            return;
        case 12:
            set_t((read(cpu.gbr + r[0], 1) & imm) == 0);
            return;
        case 13:
        case 14:
        case 15: {
            auto a = cpu.gbr + r[0], v = read(a, 1);
            write(a, 1, n == 13 ? v & imm : n == 14 ? v ^ imm : v | imm);
            return;
        }
        default:
            break;
        }
        break;
    case 13:
        r[n] = read((relative_pc & ~3u) + imm * 4, 4);
        return;
    case 14:
        r[n] = detail::sx8(imm);
        return;
    case 15:
        // H'FFFD is explicitly defined to trap on SH-4A (§5.6).
        // With SR.DSP clear the CPU traps before DSP execution. Never
        // turn an unsupported enabled DSP operation into a successful NOP.
        if (!dsp || op == 0xfffd)
            return illegal(op);
        return dsp_packet(op);
    default:
        break;
    }
    illegal(op);
}
} // namespace emu98
#include "emu98/detail/dsp.hpp"

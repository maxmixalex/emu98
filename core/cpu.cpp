// SuperH interpreter, independently organized for the C++ core. Behavioral
// reference: the CASIOWIN 0.34 Go emulator (MIT; see licenses/).
#include "emu98/machine.hpp"
#include <algorithm>
#include <bit>
#include <limits>
namespace emu98 {
namespace {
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
constexpr bool banked(u32 sr) {
    return (sr & (MD | RB)) == (MD | RB);
}
constexpr bool slot_forbidden(u16 op) {
    return (op & 0xe000) == 0xa000 || (op & 0xfd00) == 0x8900 || (op & 0xfd00) == 0x8d00 ||
           (op & 0xff00) == 0xc300 || (op & 0xf0ff) == 0x0003 || (op & 0xf0ff) == 0x0023 ||
           (op & 0xf0ff) == 0x400b || (op & 0xf0ff) == 0x402b || (op & 0xf0ff) == 0x400e ||
           (op & 0xf0ff) == 0x4007 || op == 0x000b || op == 0x002b;
}
} // namespace
void Machine::set_sr(u32 v) {
    if (banked(v) != banked(cpu.sr))
        for (unsigned i = 0; i < 8; ++i)
            std::swap(cpu.r[i], cpu.bank[i]);
    cpu.sr = v;
}
void Machine::exception(u32 code, u32 at, u32 vector) {
    if (cpu.sr & BL)
        throw Fault("exception while SR.BL set; hardware reset not modeled");
    write(0xff000024, 4, code);
    cpu.ssr = cpu.sr;
    cpu.spc = at;
    cpu.sgr = cpu.r[15];
    cpu.reservation = false;
    set_sr(cpu.sr | MD | RB | BL);
    cpu.pc = cpu.vbr + vector;
    slot_exception_ = in_slot_;
    ++cpu.exceptions;
    cpu.last_exception = code;
}
void Machine::illegal(u16) {
    ++cpu.illegal;
    exception(in_slot_ ? 0x1a0 : 0x180, in_slot_ ? slot_pc_ : cpu.pc - 2);
}
void Machine::branch(u32 target) {
    const u32 at = cpu.pc - 2;
    const u16 op = fetch(cpu.pc);
    if (slot_forbidden(op)) {
        ++cpu.illegal;
        exception(0x1a0, at);
        return;
    }
    cpu.pc += 2;
    in_slot_ = true;
    slot_pc_ = at;
    execute(op);
    in_slot_ = false;
    if (slot_exception_) {
        slot_exception_ = false;
        return;
    }
    cpu.pc = target;
}
void Machine::raise_irq(u32 event, u32 level) {
    for (auto p : pending_)
        if (p.event == event)
            return;
    pending_.push_back({event, level});
}
int Machine::best_irq() {
    int best = -1;
    for (unsigned i = 0; i < pending_.size();) {
        bool masked = false;
        int pri = irq_priority(pending_[i].event, masked);
        if (pri == 0) {
            pending_.erase(pending_.begin() + i);
            if (best >= int(i))
                --best;
            continue;
        }
        if (!masked && (best < 0 || pending_[i].level > pending_[best].level ||
                        (pending_[i].level == pending_[best].level &&
                         pending_[i].event > pending_[best].event)))
            best = int(i);
        ++i;
    }
    return best;
}
bool Machine::accept_irq() {
    if (pending_.empty() || (cpu.sr & BL))
        return false;
    int i = best_irq();
    if (i < 0 || pending_[i].level <= ((cpu.sr & IMASK) >> 4))
        return false;
    const auto p = pending_[i];
    pending_.erase(pending_.begin() + i);
    cpu.ssr = cpu.sr;
    cpu.spc = cpu.pc;
    cpu.sgr = cpu.r[15];
    cpu.reservation = false;
    write(0xff000028, 4, p.event);
    u32 sr = cpu.sr | MD | RB | BL;
    if (reg(0xff2f0000) & 8)
        sr = (sr & ~IMASK) | (p.level << 4);
    set_sr(sr);
    cpu.pc = cpu.vbr + 0x600;
    ++cpu.interrupts;
    return true;
}
void Machine::step() {
    auto finish_nor = [&] {
        if (timed_nor_ && timed_nor_->deadline() <= cpu.cycles)
            timed_nor_->advance(memory_.flash_, cpu.cycles);
    };
    if (cpu.sleeping) {
        ++cpu.cycles;
        ++cpu.idle;
        finish_nor();
        if (!pending_.empty() && best_irq() >= 0)
            cpu.sleeping = false;
        return;
    }
    accept_irq();
    const auto at = cpu.pc;
    CpuState checkpoint;
    if (mmu_.enabled())
        checkpoint = cpu;
    try {
        const auto op = fetch(cpu.pc);
        cpu.pc += 2;
        execute(op);
    } catch (const MmuFault& f) {
        if (mmu_.enabled())
            cpu = checkpoint;
        write(0xff00000c, 4, f.va);
        write(0xff000000, 4, (reg(0xff000000) & 0xff) | (f.va & 0xfffffc00));
        exception(f.code, in_slot_ ? slot_pc_ : at, f.vector);
        in_slot_ = false;
        slot_exception_ = false;
    }
    ++cpu.cycles;
    finish_nor();
}
void Machine::execute(u16 op) {
    auto& r = cpu.r;
    const unsigned n = (op >> 8) & 15, m = (op >> 4) & 15, d = op & 15, imm = op & 255,
                   hi = op >> 12;
    auto load = [&](u32 a, unsigned w) {
        u32 v = read(a, w);
        return w == 1 ? sx8(v) : w == 2 ? sx16(v) : v;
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
        auto a = std::int64_t(signed32(load(r[n], w)));
        r[n] += w;
        auto b = std::int64_t(signed32(load(r[m], w)));
        r[m] += w;
        const auto p = a * b;
        if (!(cpu.sr & S)) {
            product((u64(cpu.mach) << 32 | cpu.macl) + u64(p));
            return;
        }
        if (w == 2) {
            auto v = std::int64_t(signed32(cpu.macl)) + p;
            if (v > INT32_MAX || v < INT32_MIN)
                cpu.mach |= 1;
            cpu.macl = u32(std::clamp(v, std::int64_t(INT32_MIN), std::int64_t(INT32_MAX)));
        } else {
            const auto prev = std::bit_cast<std::int64_t>(u64(cpu.mach) << 32 | cpu.macl);
            constexpr std::int64_t lo = -(1LL << 47), high = (1LL << 47) - 1;
            std::int64_t v;
            if (p > 0 && prev > high - p)
                v = high;
            else if (p < 0 && prev < lo - p)
                v = lo;
            else
                v = std::clamp(prev + p, lo, high);
            product(u64(v));
        }
    };
    switch (op) {
    case 0x0009:
    case 0x00ab:
    case 0x0093:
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
        load_tlb();
        return;
    case 0x000b:
        branch(cpu.pr);
        return;
    case 0x002b: {
        auto target = cpu.spc;
        set_sr(cpu.ssr);
        branch(target);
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
            r[n] = cpu.sgr;
            return;
        case 0xfa:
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
        case 0x93:
        case 0xa3:
        case 0xb3:
        case 0xd3:
        case 0xe3:
            return;
        case 0x63:
            r[0] = read(r[n], 4);
            cpu.reservation = true;
            return;
        case 0x73:
            if (cpu.reservation)
                write(r[n], 4, r[0]);
            set_t(cpu.reservation);
            cpu.reservation = false;
            return;
        case 0xc3:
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
            r[n] -= w;
            store(r[n], w, value);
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
            cpu.macl = u32(signed32(sx16(r[n])) * signed32(sx16(r[m])));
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
            set_t(signed32(r[n]) >= signed32(r[m]));
            return;
        case 6:
            set_t(r[n] > r[m]);
            return;
        case 7:
            set_t(signed32(r[n]) > signed32(r[m]));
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
            overflow(std::int64_t(signed32(r[n])) - signed32(r[m]));
            return;
        case 15:
            overflow(std::int64_t(signed32(r[n])) + signed32(r[m]));
            return;
        case 5:
            product(u64(r[n]) * r[m]);
            return;
        case 13:
            product(u64(std::int64_t(signed32(r[n])) * signed32(r[m])));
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
            r[n] = u32(signed32(r[n]) >> 1);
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
            set_t(signed32(r[n]) >= 0);
            return;
        case 0x15:
            set_t(signed32(r[n]) > 0);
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
            set_t(v == 0);
            write(r[n], 1, v | 128);
            return;
        }
        case 0xa9:
        case 0xe9: {
            auto v = read(r[n], 4);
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
            cr = (mode == 0xe || mode == 7 || mode == 3) ? &cpu.ssr : &cpu.sgr;
            break;
        case 4:
            if (mode == 0xe || mode == 7 || mode == 3)
                cr = &cpu.spc;
            break;
        case 5:
            if (mode == 0xa || mode == 6 || mode == 2)
                cr = &cpu.fpul;
            break;
        case 6:
            if (mode == 0xa || mode == 6 || mode == 2)
                cr = &cpu.fpscr;
            break;
        case 15:
            if (mode == 0xa || mode == 6 || mode == 2)
                cr = &cpu.dbr;
            break;
        default:
            break;
        }
        if (cr) {
            if (mode == 0xe || mode == 0xa) {
                if (cr == &cpu.sr)
                    set_sr(r[n]);
                else
                    *cr = r[n];
                return;
            }
            if (mode == 7 || mode == 6) {
                u32 v = read(r[n], 4);
                if (cr == &cpu.sr)
                    set_sr(v);
                else
                    *cr = v;
                r[n] += 4;
                return;
            }
            if (mode == 3 || mode == 2) {
                r[n] -= 4;
                write(r[n], 4, *cr);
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
            r[n] -= 4;
            write(r[n], 4, cpu.bank[m & 7]);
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
                    r[n] = d == 12 ? u32(signed32(r[n]) >> count) : r[n] >> count;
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
            r[n] = sx8(r[m]);
            return;
        case 15:
            r[n] = sx16(r[m]);
            return;
        default:
            break;
        }
        break;
    case 7:
        r[n] += sx8(imm);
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
            set_t(r[0] == sx8(imm));
            return;
        case 9:
        case 11:
            if (bool(cpu.sr & T) == (n == 9))
                cpu.pc += 2 + sx8(imm) * 2;
            return;
        case 13:
        case 15:
            if (bool(cpu.sr & T) == (n == 13))
                branch(cpu.pc + 2 + sx8(imm) * 2);
            return;
        default:
            break;
        }
        break;
    case 9:
        r[n] = load(cpu.pc + 2 + imm * 2, 2);
        return;
    case 10:
    case 11:
        if (hi == 11)
            cpu.pr = cpu.pc + 2;
        branch(cpu.pc + 2 + sx12(op & 4095) * 2);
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
            write(0xff000020, 4, imm << 2);
            exception(0x160, cpu.pc);
            return;
        case 7:
            r[0] = ((cpu.pc + 2) & ~3u) + imm * 4;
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
        r[n] = read(((cpu.pc + 2) & ~3u) + imm * 4, 4);
        return;
    case 14:
        r[n] = sx8(imm);
        return;
    case 15:
        throw Fault("SH4AL-DSP opcode not implemented");
    default:
        break;
    }
    illegal(op);
}
} // namespace emu98

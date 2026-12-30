#pragma once
// SH4AL-DSP Software Manual rev 1.50, sections 3 and 6.
// A packet reads the old register file for both transfer and ALU fields.
namespace emu98 {
namespace detail {
using Wide = std::int64_t;
constexpr bool dsp_data(unsigned i) {
    return i == 5 || i == 7 || (i >= 8 && i <= 12) || i == 14;
}
inline Wide dsp_value(const DspState& d, unsigned i) {
    if (i == 5 || i == 7)
        return (Wide(std::int8_t(d.reg[i + 8])) * 0x100000000LL) + d.reg[i];
    return signed32(d.reg[i]);
}
inline void dsp_store(DspState& d, unsigned i, Wide v) {
    d.reg[i] = u32(v);
    if (i == 5 || i == 7)
        d.reg[i + 8] = u8(v >> 32);
    if (i == 13 || i == 15)
        d.reg[i] = u8(v);
}
struct DspResult {
    DspState registers;
    u32 sr, dsr, mach, macl;
    explicit DspResult(const CpuState& c)
        : registers(c.dsp), sr(c.sr), dsr(c.dsr), mach(c.mach), macl(c.macl) {}
    enum class Conditions : std::uint8_t { arithmetic, with_carry, shift, logical };
    void flags(Wide value, Conditions mode, bool carry, bool overflow) {
        // Arithmetic N and Z include all eight guard bits, even if the destination
        // only stores 32 bits. GT/GE use the sign before a 40-bit wrap (sec. 6.5.4).
        const bool compare = mode == Conditions::arithmetic || mode == Conditions::with_carry;
        const bool neg = (u64(value) >> (mode == Conditions::logical ? 31 : 39)) & 1u;
        const bool zero = !(u64(value) & 0xffffffffffu);
        const bool ge = compare && value >= 0;
        const bool gt = ge && !zero;
        const bool v = overflow && !(sr & S);
        const auto select = [&](u32 selector, bool link) {
            switch (selector & 7u) {
            case 0:
                return carry;
            case 1:
                return neg;
            case 2:
                return zero;
            case 3:
                return link ? overflow : v;
            case 4:
                return gt;
            case 5:
                return ge;
            default:
                return false;
            }
        };
        const u32 bits = (gt ? 128u : 0u) | (zero ? 64u : 0u) | (neg ? 32u : 0u) | (v ? 16u : 0u);
        const bool dc = mode == Conditions::with_carry ? carry : select(dsr >> 1, false);
        dsr = (dsr & 0xff0eu) | bits | u32(dc);
        // Overflow protection suppresses V and overflow-mode DC but preserves
        // the original overflow for accumulation and the T link (sec. 6.5.12).
        if (dsr & 0xf00u)
            dsr |= (bits << 8) | (overflow ? 0x1000u : 0u);
        if (dsr & 0x100u)
            sr = (sr & ~T) | u32(select(dsr >> 9, true));
    }
    void arithmetic(unsigned dest, Wide v, bool set_flags, bool carry = false,
                    Conditions mode = Conditions::arithmetic) {
        const bool overflow = v > INT32_MAX || v < INT32_MIN;
        if ((sr & S) && overflow)
            v = std::clamp<Wide>(v, INT32_MIN, INT32_MAX);
        if (dest)
            dsp_store(registers, dest, v);
        if (set_flags)
            flags(v, mode, carry, overflow);
    }
    void logical(unsigned dest, u32 value, bool update, bool carry = false) {
        // Logical operations write only the high word and clear the guard.
        value &= 0xffff0000u;
        dsp_store(registers, dest, value);
        if (update)
            flags(value, Conditions::logical, carry, false);
    }
    bool execute(u16 w) {
        constexpr unsigned xs[] = {8, 9, 7, 5}, ys[] = {10, 11, 12, 14}, du[] = {8, 10, 7, 5};
        const auto& r = registers.reg;
        const unsigned x = (w >> 6) & 3, y = (w >> 4) & 3, z = w & 15, code = w >> 8;
        const Wide lhs = dsp_value(registers, xs[x]), rhs = dsp_value(registers, ys[y]);
        const auto add = [&](unsigned dest, Wide a, Wide b, bool sub, bool with_dc, bool update) {
            const auto extra = with_dc ? (dsr & 1u) : 0u;
            const Wide res = sub ? a - b - extra : a + b + extra;
            const bool carry = sub ? u64(u32(a)) < u64(u32(b)) + extra
                                   : u64(u32(a)) + u32(b) + extra > 0xffffffffu;
            arithmetic(dest, res, update, carry,
                       with_dc ? Conditions::with_carry : Conditions::arithmetic);
        };
        if ((w & 0xc000u) == 0x4000u) {
            constexpr unsigned se[] = {8, 9, 10, 5}, sf[] = {10, 11, 8, 5}, dg[] = {12, 14, 7, 5};
            const auto g = dg[(w >> 2) & 3], u = du[w & 3];
            const auto product = Wide(std::int16_t(r[se[(w >> 10) & 3]] >> 16)) *
                                 std::int16_t(r[sf[(w >> 8) & 3]] >> 16) * 2;
            if (code >= 0x60) {
                if (g == u)
                    return false;
                add(u, lhs, rhs, code < 0x70, false, true);
            } else if ((w & 0xf0f0u) == 0x4010u) {
                if (g == u)
                    return false;
                arithmetic(u, 0, true);
            } else if ((w & 0xf0f3u) != 0x4000u)
                return false;
            arithmetic(g, product, false);
            return true;
        }
        if (code == 0x84 && !z) {
            add(0, lhs, rhs, true, false, true);
            return true;
        }
        if (!dsp_data(z))
            return false;
        const auto shift = [&](Wide a, unsigned encoded, bool word, bool update) {
            // PSHL takes a signed 6-bit count and shifts bits 31:16. PSHA
            // takes a signed 7-bit count and shifts the entire accumulator.
            const int sign = word ? 32 : 64;
            const int count = (int(encoded) & (sign - 1)) - (int(encoded) & sign);
            const int width = word ? 16 : 32;
            if (count > width || count < -width)
                return false;
            const auto raw = word ? u64(u32(a) >> 16) : u64(a);
            const bool carry = count > 0   ? ((raw >> (width - count)) & 1u) != 0
                               : count < 0 ? ((raw >> (-count - 1)) & 1u) != 0
                                           : false;
            if (word) {
                const auto result = count >= 0 ? raw << count : raw >> (-count);
                logical(z, u32(result << 16), update, carry);
            } else {
                const auto bits = count >= 0 ? raw << count : u64(a >> (-count));
                const Wide result = Wide(std::int8_t(bits >> 32)) * 0x100000000LL + u32(bits);
                arithmetic(z, result, update, carry, Conditions::shift);
            }
            return true;
        };
        if ((w & 0xe800u) == 0)
            return shift(dsp_value(registers, z), w >> 4, !(w & 0x1000u), true);
        if (code == 0xb0 || code == 0xa0) {
            add(z, lhs, rhs, code == 0xa0, true, true);
            return true;
        }
        if (code == 0x88 || code == 0xa8 || code == 0x98 || code == 0xb8) {
            const bool from_y = (code & 32u) != 0;
            if (from_y ? x != 0 : y != 0)
                return false;
            const auto v = from_y ? rhs : lhs;
            if (code & 16u)
                arithmetic(z, (v + 32768) & ~Wide(65535), true, u32(v) >= 0xffff8000u);
            else
                arithmetic(z, v < 0 ? -v : v, true, v < 0);
            return true;
        }
        const auto cc = code & 3u;
        if (!cc)
            return false;
        const bool update = cc == 1;
        const bool enabled = update || ((cc == 2) == bool(dsr & 1u));
        const unsigned kind = code & 0xfcu;
        if (kind == 0x8c || kind == 0xcc || kind == 0xdc || kind == 0xec || kind == 0xfc) {
            if (x || y)
                return false;
            if (!enabled)
                return true;
            if (kind == 0x8c)
                arithmetic(z, 0, update);
            else if (kind == 0xec)
                mach = r[z];
            else if (kind == 0xfc)
                macl = r[z];
            else
                dsp_store(registers, z, signed32(kind == 0xcc ? mach : macl));
            return true;
        }
        switch (kind) {
        case 0xa0:
        case 0xb0:
        case 0x84:
            if (enabled)
                add(z, kind == 0x84 ? rhs : lhs, kind == 0x84 ? lhs : rhs, kind != 0xb0, false,
                    update);
            return true;
        case 0x94:
        case 0xa4:
        case 0xb4: {
            if (!enabled)
                return true;
            const auto v = kind == 0x94 ? (lhs & rhs) : kind == 0xa4 ? (lhs ^ rhs) : (lhs | rhs);
            logical(z, u32(v), update);
            return true;
        }
        case 0x80:
        case 0x90: {
            return !enabled || shift(lhs, u32(rhs) >> 16, kind == 0x80, update);
        }
        default:
            break;
        }
        const bool from_y = (kind & 32u) != 0;
        const auto field = from_y ? x : y;
        Wide value = from_y ? rhs : lhs;
        const auto family = kind & ~32u;
        if (family == 0xc8 || family == 0xd8) {
            if (field)
                return false;
            if (enabled)
                arithmetic(z, family == 0xc8 ? -value : value, update,
                           family == 0xc8 && u32(value) != 0);
            return true;
        }
        if ((family != 0x88 && family != 0x98 && family != 0x9c) || field > 1)
            return false;
        if (!enabled)
            return true;
        bool carry = false;
        if (family == 0x88) {
            carry = field ? value < 0 : (u32(value) >> 16) == 0;
            value = field ? (value < 0 ? -value : value) : ((value >> 16) - 1) * 65536;
        } else if (family == 0x98) {
            carry = field ? u32(value) >= 0xffff8000u : (u32(value) >> 16) == 0xffff;
            value = field ? ((value + 32768) & ~Wide(65535)) : ((value >> 16) + 1) * 65536;
        } else if (field)
            value = signed32(std::rotl(u32(value), 16));
        else {
            const auto bits = value < 0 ? u64(~value) : u64(value);
            value = Wide(std::countl_zero(bits) - 33) * 65536;
        }
        arithmetic(z, value, update, carry);
        return true;
    }
};
} // namespace detail
template <class Port> bool Sh4Executor<Port>::dsp_control(u16 op) {
    auto& d = cpu.dsp;
    auto& rn = cpu.r[(op >> 8) & 15];
    if (op == 0x0088 || op == 0x0098 || op == 0x00c8) {
        cpu.sr = (cpu.sr & ~0xc00u) | (op == 0x0098 ? 0x400u : op == 0x00c8 ? 0x800u : 0u);
        return true;
    }
    if ((op & 0xfd00) == 0x8c00) {
        ((op & 512) ? d.re : d.rs) = cpu.pc + 2 + 2 * (op & 255);
        return true;
    }
    const bool immediate = (op & 0xf700) == 0x8200;
    if (immediate || (op & 0xf0df) == 0x4014) {
        if (!(op & (immediate ? 0x800 : 0x20))) {
            // SETRC supplies the detection PC plus four. Resolve the
            // final three instruction boundaries, including long packets.
            const auto diff = detail::signed32(d.rs - d.re);
            if (diff > 4 || (diff & 1)) {
                illegal(op);
                return true;
            }
            auto end = d.re - 4;
            const auto start = diff >= 0 ? end : d.rs;
            for (int i = diff >= 0 ? 1 + diff / 2 : 0; i < 3; ++i)
                end += (fetch(end) & 0xf800) == 0xf800 ? 4 : 2;
            d.rs = start;
            d.re = end;
        }
        d.re |= 1;
        cpu.sr = (cpu.sr & ~0x0fff0000u) | ((immediate ? op & 255u : rn & 4095u) << 16);
        return true;
    }
    const auto m = (op >> 4) & 15u;
    const unsigned code = op & 0xf00f;
    const bool control = code == 2 || code == 0x400e || code == 0x4003 || code == 0x4007;
    const bool data = code == 10 || code == 0x400a || code == 0x4002 || code == 0x4006;
    if (!(control && m >= 5 && m <= 7) && !(data && m >= 7 && m <= 11))
        return false;
    auto& reg = control ? (m == 5 ? d.mod : m == 6 ? d.rs : d.re) : d.reg[m];
    if (code < 16)
        rn = reg;
    else if (code == 0x4003 || code == 0x4002) {
        write(rn - 4, 4, reg);
        rn -= 4;
    } else {
        const bool post = code == 0x4007 || code == 0x4006;
        const u32 value = post ? read(rn, 4) : rn;
        if (control)
            reg = value;
        else
            detail::dsp_store(d, m, detail::signed32(value));
        if (post)
            rn += 4;
    }
    return true;
}

template <class Port> void Sh4Executor<Port>::dsp_packet(u16 op) {
    detail::DspResult next(cpu);
    const bool long_op = op & 0x800;
    if (long_op) {
        u16 alu;
        if constexpr (requires { bus_.fetch_extension(cpu.pc); })
            alu = bus_.fetch_extension(cpu.pc);
        else
            alu = fetch(cpu.pc);
        if (!next.execute(alu))
            return illegal(op);
    }
    struct Move {
        unsigned ar, reg, width;
        u32 address, after, value;
        bool store;
    };
    Move transfers[2]{};
    unsigned count = 0;
    auto move = [&](unsigned ar, unsigned reg, unsigned width, unsigned mode, bool store,
                    unsigned index, u32 modulo) {
        auto addr = cpu.r[ar];
        if (!mode)
            addr -= width;
        check_address(addr, width, store);
        auto after = addr;
        if (mode >= 2) {
            after += mode == 2 ? width : cpu.r[index];
            // SH4AL-DSP §3.2.2. ME is MOD[31:16], MS is MOD[15:0].
            // DMY wins if software sets both bits. MOVS never wraps.
            const auto enabled = cpu.sr & 0x800u ? 0x800u : cpu.sr & 0x400u;
            if (modulo && modulo == enabled && u16(addr) == (cpu.dsp.mod >> 16))
                after = (addr & 0xffff0000u) | u16(cpu.dsp.mod);
        }
        const auto raw = cpu.dsp.reg[reg];
        const auto value = reg == 13 || reg == 15 ? detail::sx8(raw) : width == 2 ? raw >> 16 : raw;
        transfers[count++] = {ar, reg, width, addr, after, value, store};
    };
    const unsigned a = (op >> 8) & 3, b = (op >> 6) & 3, x = (op >> 2) & 3, y = op & 3;
    if (op & 0x400) {
        constexpr unsigned addr[] = {4, 5, 2, 3};
        const unsigned reg = (op >> 4) & 15;
        if (!detail::dsp_data(reg) && reg != 13 && reg != 15)
            return illegal(op);
        move(addr[a], reg, op & 2 ? 4 : 2, x, op & 1, 8, 0);
    } else if (x && y) {
        const bool sx = op & 32, sy = op & 16;
        move(4 + (a >> 1), sx ? 7 - 2 * (b >> 1) : 8 + (b >> 1), 2, x, sx, 8, 0x400);
        move(6 + (a & 1), sy ? 7 - 2 * (b & 1) : 10 + (b & 1), 2, y, sy, 9, 0x800);
    } else if (x || y) {
        constexpr unsigned ax[] = {4, 0, 5, 1}, ay[] = {6, 7, 2, 3};
        constexpr unsigned dx[] = {8, 10, 9, 11}, dy[] = {10, 11, 8, 9};
        constexpr unsigned sx[] = {7, 8, 5, 9}, sy[] = {7, 5, 10, 11};
        if (x)
            move(ax[a], op & 32 ? sx[b] : dx[b], op & 16 ? 4 : 2, x, op & 32, 8, 0x400);
        else
            move(ay[a], op & 16 ? sy[b] : dy[b], op & 32 ? 4 : 2, y, op & 16, 9, 0x800);
    } else if (op & 0x3ff)
        return illegal(op);
    for (unsigned i = 0; i < count; ++i) {
        auto& t = transfers[i];
        if (t.store)
            continue;
        auto value = read(t.address, t.width);
        if (t.width == 2 && t.reg != 13 && t.reg != 15)
            value <<= 16;
        detail::dsp_store(next.registers, t.reg, detail::signed32(value));
    }
    for (unsigned i = 0; i < count; ++i) {
        auto& t = transfers[i];
        if (t.store)
            write(t.address, t.width, t.value);
    }
    for (unsigned i = 0; i < count; ++i)
        cpu.r[transfers[i].ar] = transfers[i].after;
    cpu.dsp = next.registers;
    cpu.sr = next.sr;
    cpu.dsr = next.dsr;
    cpu.mach = next.mach;
    cpu.macl = next.macl;
    if (long_op)
        cpu.pc += 2;
}
} // namespace emu98

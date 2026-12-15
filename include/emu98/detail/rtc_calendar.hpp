#pragma once
#include "emu98/types.hpp"
#include <array>
#include <chrono>
namespace emu98::detail::rtc {
constexpr u16 bcd(unsigned value) {
    u16 result = 0;
    for (unsigned shift = 0; shift < 16; shift += 4) {
        result |= u16((value % 10) << shift);
        value /= 10;
    }
    return result;
}
constexpr unsigned decimal(u16 value) {
    unsigned result = 0;
    for (int shift = 12; shift >= 0; shift -= 4)
        result = result * 10 + ((value >> shift) & 15u);
    return result;
}
constexpr bool valid_field(unsigned index, u32 value) {
    constexpr std::array<u16, 7> masks{0x7f, 0x7f, 0x3f, 7, 0x3f, 0x1f, 0xffff};
    constexpr std::array<unsigned, 7> minimum{0, 0, 0, 0, 1, 1, 0};
    constexpr std::array<unsigned, 7> maximum{59, 59, 23, 6, 31, 12, 9999};
    if (value & ~u32(masks[index]))
        return false;
    const auto n = decimal(u16(value));
    return bcd(n) == value && n >= minimum[index] && n <= maximum[index];
}

inline void add_seconds(std::array<u16, 7>& c, u64 seconds) {
    using namespace std::chrono;
    if (!seconds)
        return;
    const u64 time = decimal(c[0]) + 60ull * decimal(c[1]) + 3600ull * decimal(c[2]) + seconds;
    const auto day_carry = time / 86400;
    c[0] = bcd(unsigned(time % 60));
    c[1] = bcd(unsigned(time / 60 % 60));
    c[2] = bcd(unsigned(time / 3600 % 24));
    if (!day_carry)
        return;
    c[3] = u16((c[3] + day_carry) % 7);
    constexpr sys_days epoch = year{0} / January / 1;
    constexpr auto calendar_span = (sys_days{year{10000} / January / 1} - epoch).count();
    // Valid BCD fields may temporarily describe an invalid combined date while
    // the clock is stopped. A running calendar carries from the normalized day.
    const sys_days old =
        sys_days{year{int(decimal(c[6]))} / month{decimal(c[5])} / 1} + days{decimal(c[4]) - 1};
    const auto offset = (u64((old - epoch).count()) + day_carry) % u64(calendar_span);
    const year_month_day date{epoch + days{static_cast<days::rep>(offset)}};
    c[4] = bcd(unsigned(date.day()));
    c[5] = bcd(unsigned(date.month()));
    c[6] = bcd(unsigned(int(date.year())));
}
} // namespace emu98::detail::rtc

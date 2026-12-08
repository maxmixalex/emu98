#pragma once
#include "emu98/sh3_cpu.hpp"
#include "emu98/sh3_keyboard.hpp"
#include "emu98/sh3_tmu.hpp"
#include "emu98/sh3_rtc.hpp"
#include "emu98/sh3_wdt.hpp"

namespace emu98 {
// Reference composition of SH3 CPU, TMU, IPRA and keyboard GPIO. The caller supplies
// memory and peripheral-clock time; board-specific buses remain independent.
template <class Memory> class Sh3ReferenceSystem {
    class Bus {
      public:
        explicit Bus(Memory& memory, u32 peripheral_hz) : rtc(peripheral_hz), memory_(memory) {}
        Sh3Tmu tmu;
        Sh3Keyboard keyboard;
        Sh3Rtc rtc;
        Sh3Wdt wdt;
        u8 standby = 0;
        u32 read(u32 address, unsigned width) {
            if (Sh3Wdt::contains(address))
                return wdt.read(address, width);
            if (address == stbcr && width == 1)
                return standby;
            if (Sh3Tmu::contains(address))
                return tmu.read(address, width);
            if (Sh3Keyboard::contains(address))
                return keyboard.read(address, width);
            if (Sh3Rtc::contains(address)) {
                if (standby & 2)
                    throw Fault("SH3 RTC register access in module standby");
                return rtc.read(address, width);
            }
            return memory_.read(address, width);
        }
        void write(u32 address, unsigned width, u32 value) {
            if (Sh3Wdt::contains(address))
                wdt.write(address, width, value);
            else if (address == stbcr && width == 1) {
                const auto next = u8(value & 0x97);
                if ((next & 4) && !(standby & 4))
                    tmu.write(Sh3Tmu::tstr, 1, 0);
                standby = next;
            } else if (Sh3Tmu::contains(address))
                tmu.write(address, width, value);
            else if (Sh3Keyboard::contains(address))
                keyboard.write(address, width, value);
            else if (Sh3Rtc::contains(address)) {
                if (standby & 2)
                    throw Fault("SH3 RTC register access in module standby");
                rtc.write(address, width, value);
            } else
                memory_.write(address, width, value);
        }

      private:
        Memory& memory_;
    };
    Bus bus_;
    Sh3Cpu<Bus> cpu_;

  public:
    static constexpr u32 stbcr = 0xffffff82;
    explicit Sh3ReferenceSystem(Memory& memory, u32 peripheral_hz = 0)
        : bus_(memory, peripheral_hz), cpu_(bus_) {}
    Sh3ReferenceSystem(const Sh3ReferenceSystem&) = delete;
    Sh3ReferenceSystem& operator=(const Sh3ReferenceSystem&) = delete;
    Sh3Cpu<Bus>& cpu() noexcept {
        return cpu_;
    }
    Sh3Keyboard& keyboard() noexcept {
        return bus_.keyboard;
    }
    const Sh3Rtc& rtc() const noexcept {
        return bus_.rtc;
    }
    const Sh3Wdt& wdt() const noexcept {
        return bus_.wdt;
    }
    u8 standby_control() const noexcept {
        return bus_.standby;
    }
    void reset() {
        bus_.wdt = Sh3Wdt{};
        bus_.standby = 0;
        bus_.tmu = Sh3Tmu{};
        bus_.keyboard = Sh3Keyboard{};
        bus_.rtc.power_on_reset();
        cpu_.power_on_reset();
    }
    // Synchronize the devices at an instruction boundary. A sleeping CPU
    // still receives clocks. An interrupt remains asserted until guest ACK.
    bool advance(u64 clocks) {
        // Deep standby requires oscillator-start and wakeup circuitry that is not yet modeled.
        if (cpu_.state().sleeping && (bus_.standby & 0x80))
            throw Fault("SH3 deep standby transition not modeled");
        bus_.wdt.advance(clocks);
        if (bus_.wdt.reset_request() != Sh3Wdt::Reset::none)
            throw Fault(bus_.wdt.reset_request() == Sh3Wdt::Reset::manual
                            ? "SH3 WDT requested manual reset (not modeled)"
                            : "SH3 WDT requested power-on reset (not modeled)");
        bus_.rtc.advance(clocks);
        if (!(bus_.standby & 4))
            bus_.tmu.advance(clocks);
        auto irq = bus_.tmu.pending();
        // TMU0..2 precede RTC at equal priority. RTC resolves its own sources.
        if (const auto rtc_event = bus_.rtc.pending()) {
            const unsigned level = bus_.tmu.read(Sh3Tmu::ipra, 2) & 15u;
            if (level && (!irq || level > irq->level))
                irq = Sh3Tmu::Interrupt{*rtc_event, level};
        }
        // WDT has lower fixed priority than TMU and RTC on an equal IP level.
        if (bus_.wdt.pending()) {
            const unsigned level = bus_.wdt.priority();
            if (level && (!irq || level > irq->level))
                irq = Sh3Tmu::Interrupt{Sh3Wdt::interval_event, level};
        }
        if (!irq || !cpu_.accept_interrupt(irq->event, irq->level))
            return false;
        bus_.tmu.accepted(*irq);
        return true;
    }
    // Device writes take effect before the explicit following clock interval.
    bool step(u64 clocks) {
        const bool before = advance(0);
        if (!before)
            cpu_.execute_next();
        const bool after = advance(clocks);
        return before || after;
    }
};
} // namespace emu98

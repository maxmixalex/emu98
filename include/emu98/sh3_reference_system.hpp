#pragma once
#include "emu98/sh3_cpu.hpp"
#include "emu98/sh3_keyboard.hpp"
#include "emu98/sh3_tmu.hpp"
#include "emu98/sh3_rtc.hpp"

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
        u32 read(u32 address, unsigned width) {
            if (Sh3Tmu::contains(address))
                return tmu.read(address, width);
            if (Sh3Keyboard::contains(address))
                return keyboard.read(address, width);
            if (Sh3Rtc::contains(address))
                return rtc.read(address, width);
            return memory_.read(address, width);
        }
        void write(u32 address, unsigned width, u32 value) {
            if (Sh3Tmu::contains(address))
                tmu.write(address, width, value);
            else if (Sh3Keyboard::contains(address))
                keyboard.write(address, width, value);
            else if (Sh3Rtc::contains(address))
                rtc.write(address, width, value);
            else
                memory_.write(address, width, value);
        }

      private:
        Memory& memory_;
    };
    Bus bus_;
    Sh3Cpu<Bus> cpu_;

  public:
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
    void reset() {
        bus_.tmu = Sh3Tmu{};
        bus_.keyboard = Sh3Keyboard{};
        bus_.rtc.power_on_reset();
        cpu_.power_on_reset();
    }
    // Synchronize the devices at an instruction boundary. A sleeping CPU
    // still receives clocks. An interrupt remains asserted until guest ACK.
    bool advance(u64 clocks) {
        bus_.rtc.advance(clocks);
        bus_.tmu.advance(clocks);
        auto irq = bus_.tmu.pending();
        // TMU0..2 precede RTC at equal priority. RTC resolves its own sources.
        if (const auto rtc_event = bus_.rtc.pending()) {
            const unsigned level = bus_.tmu.read(Sh3Tmu::ipra, 2) & 15u;
            if (level && (!irq || level > irq->level))
                irq = Sh3Tmu::Interrupt{*rtc_event, level};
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

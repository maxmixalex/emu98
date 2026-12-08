#pragma once
#include "emu98/sh3_cpu.hpp"
#include "emu98/sh3_keyboard.hpp"
#include "emu98/sh3_tmu.hpp"

namespace emu98 {
// Reference composition of SH3 CPU, TMU, IPRA and keyboard GPIO. The caller supplies
// memory and peripheral-clock time; board-specific buses remain independent.
template <class Memory> class Sh3ReferenceSystem {
    class Bus {
      public:
        explicit Bus(Memory& memory) : memory_(memory) {}
        Sh3Tmu tmu;
        Sh3Keyboard keyboard;
        u32 read(u32 address, unsigned width) {
            if (Sh3Tmu::contains(address))
                return tmu.read(address, width);
            if (Sh3Keyboard::contains(address))
                return keyboard.read(address, width);
            return memory_.read(address, width);
        }
        void write(u32 address, unsigned width, u32 value) {
            if (Sh3Tmu::contains(address))
                tmu.write(address, width, value);
            else if (Sh3Keyboard::contains(address))
                keyboard.write(address, width, value);
            else
                memory_.write(address, width, value);
        }

      private:
        Memory& memory_;
    };
    Bus bus_;
    Sh3Cpu<Bus> cpu_;

  public:
    explicit Sh3ReferenceSystem(Memory& memory) : bus_(memory), cpu_(bus_) {}
    Sh3ReferenceSystem(const Sh3ReferenceSystem&) = delete;
    Sh3ReferenceSystem& operator=(const Sh3ReferenceSystem&) = delete;
    Sh3Cpu<Bus>& cpu() noexcept {
        return cpu_;
    }
    Sh3Keyboard& keyboard() noexcept {
        return bus_.keyboard;
    }
    void reset() {
        bus_.tmu = Sh3Tmu{};
        bus_.keyboard = Sh3Keyboard{};
        cpu_.power_on_reset();
    }
    // Synchronize the devices at an instruction boundary. A sleeping CPU
    // still receives clocks. An interrupt remains asserted until guest ACK.
    bool advance(u64 clocks) {
        bus_.tmu.advance(clocks);
        const auto irq = bus_.tmu.pending();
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

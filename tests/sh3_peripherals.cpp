#include "emu98/sh3_reference_system.hpp"

#include <iostream>
#include <limits>

using namespace emu98;
namespace {
void require(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}

void counters_and_interrupts() {
    Sh3Tmu timer;
    require(timer.read(Sh3Tmu::tstr, 1) == 0 && timer.read(Sh3Tmu::ipra, 2) == 0 &&
                timer.read(Sh3Tmu::tcnt(0), 4) == 0xffffffff && !timer.pending(),
            "Reset defaults");
    timer.write(Sh3Tmu::tcor(0), 4, 2);
    timer.write(Sh3Tmu::tcnt(0), 4, 1);
    timer.write(Sh3Tmu::tcr(0), 2, 0x120);
    require(timer.read(Sh3Tmu::tcr(0), 2) == 0x20, "UNF cannot be set by software");
    timer.write(Sh3Tmu::tstr, 1, 1);
    timer.advance(3);
    require(timer.read(Sh3Tmu::tcnt(0), 4) == 1, "Fractional prescale");
    timer.advance(1);
    require(timer.read(Sh3Tmu::tcnt(0), 4) == 0, "Zero is not underflow");
    timer.advance(4);
    require(timer.read(Sh3Tmu::tcnt(0), 4) == 2 && timer.read(Sh3Tmu::tcr(0), 2) == 0x120,
            "Underflow and reload");
    require(!timer.pending(), "IPRA zero masks even an enabled pending timer");
    timer.write(Sh3Tmu::ipra, 2, 0x5000);
    const auto unmasked = timer.pending();
    require(unmasked && unmasked->level == 5 && unmasked->event == 0x400,
            "Unmask pending interrupt");
    timer.write(Sh3Tmu::tcr(0), 2, 0x100);
    require(!timer.pending() && timer.read(Sh3Tmu::tcr(0), 2) == 0x100,
            "Disable IRQ without clearing UNF");
    timer.write(Sh3Tmu::tcr(0), 2, 0x20);
    require(!timer.pending() && timer.read(Sh3Tmu::tcr(0), 2) == 0x20, "Clear UNF");
    timer.advance(32);
    require(timer.read(Sh3Tmu::tcnt(0), 4) == 0 && timer.pending(), "Multiple reloads in one tick");
    timer.write(Sh3Tmu::tstr, 1, 0);
    timer.advance(100);
    require(timer.read(Sh3Tmu::tcnt(0), 4) == 0, "Stopped timer holds count");
    timer.write(Sh3Tmu::tcr(0), 2, 0x24);
    timer.write(Sh3Tmu::tstr, 1, 1);
    timer.advance(1023);
    require(!timer.pending(), "Prescale /1024, one tick short");
    timer.advance(1);
    require(timer.pending() && timer.read(Sh3Tmu::tcnt(0), 4) == 2, "Prescale /1024 overflow");
}

void arbitration_and_large_steps() {
    Sh3Tmu timer;
    for (unsigned i = 0; i < 3; ++i) {
        timer.write(Sh3Tmu::tcor(i), 4, i);
        timer.write(Sh3Tmu::tcnt(i), 4, 0);
        timer.write(Sh3Tmu::tcr(i), 2, 0x20);
    }
    timer.write(Sh3Tmu::tstr, 1, 7);
    timer.write(Sh3Tmu::ipra, 2, 0x3770);
    timer.advance(4);
    const auto irq = timer.pending();
    require(irq && irq->event == 0x420 && irq->level == 7,
            "Equal priority favors channel 1 over 2");
    timer.accepted(*irq);
    require(timer.read(0x04000000, 4) == 0x420 && timer.read(0x84000000, 4) == 0x420 &&
                timer.read(Sh3Tmu::intevt2, 4) == 0x420,
            "INTEVT2 aliases");
    timer.write(Sh3Tmu::intevt2, 4, 0);
    const auto still_pending = timer.pending();
    require(timer.read(Sh3Tmu::intevt2, 4) == 0x420 && still_pending &&
                still_pending->event == 0x420,
            "Accepting interrupt does not clear source; event latch read-only");
    timer.write(Sh3Tmu::tcr(1), 2, 0x20);
    const auto second = timer.pending();
    require(second && second->event == 0x440, "Second pending channel retained");
    timer.write(Sh3Tmu::tcr(2), 2, 0x20);
    const auto third = timer.pending();
    require(third && third->event == 0x400, "Lower priority pending channel retained");
    // Batch versus chunked time, including maximum 64-bit host interval.
    auto chunked = timer;
    timer.advance(std::numeric_limits<u64>::max());
    chunked.advance(std::numeric_limits<u64>::max() - 23);
    chunked.advance(23);
    for (unsigned i = 0; i < 3; ++i)
        require(timer.read(Sh3Tmu::tcnt(i), 4) == chunked.read(Sh3Tmu::tcnt(i), 4) &&
                    timer.read(Sh3Tmu::tcr(i), 2) == chunked.read(Sh3Tmu::tcr(i), 2),
                "Partition invariant clock advancement");
    for (const u32 mode : {5u, 6u, 7u, 0x40u}) {
        bool rejected = false;
        try {
            timer.write(Sh3Tmu::tcr(2), 2, mode);
        } catch (const Fault&) {
            rejected = true;
        }
        require(rejected, "Unsupported clock/capture mode rejected");
    }
}

class Memory {
  public:
    std::array<u8, 0x2000> bytes{};
    u32 read(u32 address, unsigned width) const {
        const auto offset = address & 0x1fffffffu;
        if (u64(offset) + width > bytes.size())
            throw Fault("Unexpected reference bus read");
        u32 value = 0;
        for (unsigned i = 0; i < width; ++i)
            value = (value << 8) | bytes[offset + i];
        return value;
    }
    void write(u32 address, unsigned width, u32 value) {
        const auto offset = address & 0x1fffffffu;
        if (u64(offset) + width > bytes.size())
            throw Fault("Unexpected reference bus write");
        for (unsigned i = 0; i < width; ++i)
            bytes[offset + i] = u8(value >> (8 * (width - i - 1)));
    }
};

void guest_interrupt() {
    Memory memory;
    Sh3ReferenceSystem<Memory> system(memory);
    auto& core = system.cpu();
    auto& cpu = core.state();
    cpu.sr = MD | 0x40;
    cpu.vbr = 0xa0001000;
    const auto op = [&](u16 opcode) {
        memory.write(cpu.pc, 2, opcode);
        require(!system.step(0), "Unexpected interrupt during guest setup");
    };
    const auto guest_write = [&](u32 address, u32 value, u16 opcode) {
        cpu.r[0] = value;
        cpu.r[1] = address;
        op(opcode);
    };
    guest_write(Sh3Tmu::tcor(0), 2, 0x2102); // MOV.L R0,@R1
    guest_write(Sh3Tmu::tcnt(0), 1, 0x2102);
    guest_write(Sh3Tmu::tcr(0), 0x20, 0x2101); // MOV.W R0,@R1
    guest_write(Sh3Tmu::ipra, 0x4000, 0x2101); // Masked by SR.IMASK.
    guest_write(Sh3Tmu::tstr, 1, 0x2100);      // MOV.B R0,@R1
    op(0x001b);                                // SLEEP
    const auto resume = cpu.pc;
    require(cpu.sleeping && !system.advance(8), "Masked timer must not wake CPU");
    require(core.read(Sh3Tmu::tcr(0), 2) == 0x120, "Timer advances during SLEEP");
    cpu.sr = MD;
    require(system.advance(0) && !cpu.sleeping && cpu.pc == 0xa0001600 && cpu.spc == resume &&
                cpu.ssr == MD && core.read(0xffffffd8, 4) == 0x400 &&
                core.read(Sh3Tmu::intevt2, 4) == 0x400,
            "IRQ entry via peripheral MMIO and both event registers");
    // A pending source cannot reenter while BL is set. Guest ACK then RTE.
    require(!system.advance(0), "BL prevents nested timer interrupt");
    guest_write(Sh3Tmu::tcr(0), 0x20, 0x2101);
    memory.write(cpu.pc + 2, 2, 0x0009); // RTE delay-slot NOP.
    op(0x002b);
    require(cpu.pc == resume && cpu.sr == MD && cpu.interrupts == 1 && !system.advance(0),
            "Guest ACK and RTE restore execution");
    require(system.advance(12) && cpu.interrupts == 2, "Periodic interrupt retriggers");
    system.reset();
    require(core.state().pc == 0xa0000000 && core.read(Sh3Tmu::ipra, 2) == 0 &&
                core.read(Sh3Tmu::tstr, 1) == 0 && core.read(Sh3Tmu::intevt2, 4) == 0,
            "Reference system reset clears devices and CPU");
}

void guest_keyboard() {
    Memory memory;
    Sh3ReferenceSystem<Memory> system(memory);
    auto& core = system.cpu();
    auto& cpu = core.state();
    cpu.sr = MD;
    const auto op = [&](u16 opcode) {
        memory.write(cpu.pc, 2, opcode);
        require(!system.step(0), "Keyboard fixture must not generate timer interrupts");
    };
    const auto write = [&](u32 address, u32 value, u16 opcode) {
        cpu.r[0] = value;
        cpu.r[1] = address;
        op(opcode);
    };
    const auto scan = [&] {
        cpu.r[1] = Sh3Keyboard::padr;
        op(0x6010); // MOV.B @R1,R0 (sign extended).
        return u8(cpu.r[0]);
    };
    write(Sh3Keyboard::pacr, 0xaaaa, 0x2101);
    write(Sh3Keyboard::pbcr, 0xaaaa, 0x2101);
    write(Sh3Keyboard::pmcr, 0xaaaa, 0x2101);
    system.keyboard().set_key(2, 3, true);
    system.keyboard().set_key(2, 6, true);
    system.keyboard().set_key(9, 1, true);
    require(scan() == 0xff, "Keys on undriven rows do not pull down columns");
    write(Sh3Keyboard::pbdr, 0xfb, 0x2100);
    write(Sh3Keyboard::pbcr, 0xaa9a, 0x2101); // Row 2 output, others input.
    require(scan() == 0xb7, "Two keys on a B row");
    write(Sh3Keyboard::pmdr, 0xfd, 0x2100);
    write(Sh3Keyboard::pmcr, 0xaaa6, 0x2101); // Row 9 (M1) output.
    require(scan() == 0xb5, "Independent row groups combine active-low columns");
    write(Sh3Keyboard::pbcr, 0xaaaa, 0x2101);
    require(scan() == 0xfd, "Only M row remains selected");
    write(Sh3Keyboard::pmdr, 0xff, 0x2100);
    require(scan() == 0xff, "Driven high row is not selected");
    write(Sh3Keyboard::pmdr, 0xfd, 0x2100);
    system.keyboard().set_key(9, 1, false);
    require(scan() == 0xff, "Released key no longer grounds column");
    require(core.read(0x04000100, 2) == 0xaaaa && core.read(0x84000120, 1) == 0xff,
            "Physical/P1 aliases of PFC and data registers");
    write(Sh3Keyboard::pacr, 0xaaa9, 0x2101); // A0 output; read back latch.
    write(Sh3Keyboard::padr, 0, 0x2100);
    require(scan() == 0xfe, "Output column reads its own latch");
    system.reset();
    require(core.read(Sh3Keyboard::pacr, 2) == 0 && core.read(Sh3Keyboard::pbcr, 2) == 0,
            "Reset clears reference keyboard registers");
    bool rejected = false;
    try {
        system.keyboard().set_key(12, 0, true);
    } catch (const Fault&) {
        rejected = true;
    }
    require(rejected, "Out of range matrix coordinate rejected");
}

// Emit a self-contained ROM fixture, including literal loads and exception handler.
// Unlike the instruction-by-instruction tests, no host register injection is used.
class Program {
  public:
    Program(Memory& memory, u32 pc, u32 pool) : memory_(memory), pc_(pc), pool_(pool) {}
    void emit(u16 opcode) {
        memory_.write(pc_, 2, opcode);
        pc_ += 2;
    }
    void load(unsigned reg, u32 value) {
        const u32 base = (pc_ + 4) & ~3u;
        require(reg < 16 && pool_ >= base && pool_ - base <= 1020 && (pool_ & 3) == 0,
                "Fixture literal range");
        emit(u16(0xd000 | (reg << 8) | ((pool_ - base) / 4)));
        memory_.write(pool_, 4, value);
        pool_ += 4;
    }
    void write(u32 address, u32 value, unsigned size_code) {
        load(0, value);
        load(1, address);
        emit(u16(0x2100 | size_code));
    }
    void read_store(u32 address, u32 destination, unsigned size_code) {
        load(1, address);
        emit(u16(0x6010 | size_code));
        load(1, destination);
        emit(u16(0x2100 | size_code));
    }

  private:
    Memory& memory_;
    u32 pc_, pool_;
};

void reset_to_isr() {
    Memory memory;
    constexpr u32 marker = 0xa0000180;
    Program boot(memory, 0xa0000000, 0xa0000200);
    boot.load(0, MD);
    boot.emit(0x400e); // LDC R0,SR
    boot.load(0, 0xa0001000);
    boot.emit(0x402e); // LDC R0,VBR
    boot.write(Sh3Keyboard::pacr, 0xaaaa, 1);
    boot.write(Sh3Keyboard::pbdr, 0xfb, 0);
    boot.write(Sh3Keyboard::pbcr, 0xaa9a, 1);
    boot.read_store(Sh3Keyboard::padr, marker, 0);
    boot.write(Sh3Tmu::tcor(0), 0xffffffff, 2);
    boot.write(Sh3Tmu::tcnt(0), 15, 2);
    boot.write(Sh3Tmu::tcr(0), 0x20, 1);
    boot.write(Sh3Tmu::ipra, 0x5000, 1);
    boot.write(Sh3Tmu::tstr, 1, 0);
    boot.emit(0x001b); // SLEEP until timer IRQ.
    boot.write(marker + 1, 0x5a, 0);
    boot.emit(0x001b);
    Program handler(memory, 0xa0001600, 0xa0001700);
    handler.write(Sh3Tmu::tcr(0), 0x20, 1);
    handler.read_store(Sh3Tmu::intevt2, marker + 4, 2);
    handler.emit(0x002b); // RTE
    handler.emit(0x0009); // delay slot

    Sh3ReferenceSystem<Memory> system(memory);
    system.keyboard().set_key(2, 3, true);
    const auto run_to_sleep = [&] {
        for (unsigned i = 0; i < 128 && !system.cpu().state().sleeping; ++i)
            system.step(4);
        require(system.cpu().state().sleeping, "Synthetic program did not reach SLEEP");
    };
    run_to_sleep();
    require(memory.read(marker, 1) == 0xf7 && memory.read(marker + 1, 1) == 0,
            "Reset program scanned a physical key and slept before the marker");
    require(system.advance(64), "Peripheral clock wakes the reset program");
    run_to_sleep();
    require(memory.read(marker + 1, 1) == 0x5a && memory.read(marker + 4, 4) == 0x400 &&
                system.cpu().state().interrupts == 1 && system.cpu().state().illegal == 0,
            "Guest handler ACK, INTEVT2, RTE and resumed program verified");
}
} // namespace

int main() {
    try {
        counters_and_interrupts();
        arbitration_and_large_steps();
        guest_interrupt();
        guest_keyboard();
        reset_to_isr();
        std::cout << "SH3 reference timer, interrupts and keyboard GPIO tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

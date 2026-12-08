#include "emu98/sh3_board.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <utility>

using namespace emu98;
namespace {
void require(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
template <class F> void fails(F action) {
    try {
        action();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected board fault");
}
std::vector<u8> image() {
    return std::vector<u8>(Sh3BoardMemory::flash_bytes, 0xff);
}
void reg(Sh3BoardMemory& memory, u8 index, u8 value) {
    memory.write(Sh3Lcd::select, 1, index);
    memory.write(Sh3Lcd::data, 1, value);
}
void address(Sh3BoardMemory& memory, u8 row, u8 col) {
    reg(memory, 4, row);
    reg(memory, 4, col);
    memory.write(Sh3Lcd::select, 1, 7);
}
void arrays_and_display() {
    auto rom = image();
    rom[0] = 0x12;
    rom[1] = 0x34;
    Sh3BoardMemory memory(rom);
    for (auto base : {0u, 0x80000000u, 0xa0000000u})
        require(memory.read(base, 4) == 0x1234ffff, "Flash aliases and big endian");
    memory.write(0x88000000, 4, 0x12345678);
    require(memory.read(0x08000000, 4) == 0x12345678 && memory.read(0xa8000001, 1) == 0x34,
            "RAM aliases");
    memory.write(0xa807fffe, 2, 0x5678);
    require(memory.read(0x8807fffe, 2) == 0x5678, "Last RAM word");
    fails([&] { memory.write(0, 2, 0); });
    fails([&] { memory.read(0x003fffff, 2); });
    fails([&] { memory.read(0x88080000, 1); });
    fails([&] { memory.write(0xe8000000, 4, 1); });
    fails([&] { memory.read(0xb4010000, 2); });
    fails([&] { memory.read(0xa4000020, 2); });
    require(memory.flash_image()[0] == 0x12 && memory.flash_image()[1] == 0x34,
            "Read-only flash did not change");

    reg(memory, 0, 3);
    reg(memory, 1, 1);
    address(memory, 0xc0, 19);
    memory.write(0x94010000, 1, 0x77);
    memory.write(0x14010000, 1, 0x81);
    memory.write(Sh3Lcd::data, 1, 0x42);
    auto frame = memory.lcd().frame();
    require(frame[0] == 0x81 && frame[1] == 0x42 && frame[16] == 0,
            "20-page counter wraps without corrupting visible frame");
    address(memory, 0xc0, 19);
    require(memory.read(Sh3Lcd::data, 1) == 0x77 && memory.read(Sh3Lcd::data, 1) == 0x81 &&
                memory.read(Sh3Lcd::data, 1) == 0x42,
            "Immediate GRAM read and increment");
    reg(memory, 1, 0);
    address(memory, 0xc0, 0);
    require(memory.read(Sh3Lcd::data, 1) == 0x81 && memory.read(Sh3Lcd::data, 1) == 0x77,
            "Decrement wraps across hidden pages");
    reg(memory, 1, 3);
    address(memory, 0xff, 0);
    memory.write(Sh3Lcd::data, 1, 0x18);
    memory.write(Sh3Lcd::data, 1, 0x24);
    reg(memory, 1, 2);
    address(memory, 0xc0, 0);
    require(memory.read(Sh3Lcd::data, 1) == 0x24 && memory.read(Sh3Lcd::data, 1) == 0x18,
            "Row decrement wraps from 0 to 63");
    reg(memory, 1, 1);
    address(memory, 0x80, 0);
    memory.write(Sh3Lcd::data, 1, 0xff);
    address(memory, 0x80, 0);
    require(memory.read(Sh3Lcd::data, 1) == 0xff && memory.lcd().frame()[0] == 0x24,
            "Icon RAM is separate from normal row zero");
    reg(memory, 5, 63);
    frame = memory.lcd().frame();
    require(frame[0] == 0x18 && frame[16] == 0x24, "Vertical scroll viewport");
    reg(memory, 0, 2);
    frame = memory.lcd().frame();
    require(std::ranges::all_of(frame, [](u8 byte) { return byte == 0; }), "Display off");
    reg(memory, 0, 3);
    require(memory.lcd().frame()[0] == 0x18 && memory.lcd().writes() == 6,
            "Display on preserves GRAM and write count");
    fails([&] { reg(memory, 4, 20); });
    fails([&] { reg(memory, 8, 0); });
    memory.advance(std::numeric_limits<u64>::max());
    fails([&] { memory.advance(1); });
    require(memory.clocks() == std::numeric_limits<u64>::max(), "No clock wraparound");
}
NorProfile synthetic_nor() {
    NorIdentification id;
    id.source = "synthetic bottom-boot x16 test geometry, not physical identification";
    id.cfi.resize(37);
    const auto set = [&](unsigned word, u8 value) { id.cfi[word - 0x10] = value; };
    set(0x10, 'Q');
    set(0x11, 'R');
    set(0x12, 'Y');
    set(0x13, 2);
    set(0x27, 22);
    set(0x28, 1);
    set(0x2c, 2);
    set(0x2d, 7);
    set(0x2f, 32);
    set(0x31, 62);
    set(0x34, 1);
    id.autoselect = {{0u, u16(1)}, {1u, u16(0x1234)}, {2u, u16(1)}};
    id.protected_sectors = {0};
    NorProfile profile;
    profile.identification = std::move(id);
    return profile;
}
void nor_copy() {
    const auto rom = image();
    fails([&] { Sh3BoardMemory no_capture(rom, NorProfile{}); });
    Sh3BoardMemory memory(rom, synthetic_nor());
    const auto unlock = [&] {
        memory.write(0xa0000aaa, 2, 0xaa);
        memory.write(0x80000554, 2, 0x55);
    };
    const auto program = [&](u32 target) {
        unlock();
        memory.write(0xa0000aaa, 2, 0xa0);
        memory.write(target, 2, 0x1234);
    };
    fails([&] { program(0xa0000000); });
    program(0xa0002000);
    memory.advance(63);
    require(memory.flash_image()[0x2000] == 0xff, "No early NOR commit");
    memory.advance(1);
    require(memory.read(0x80002000, 2) == 0x1234 && rom[0x2000] == 0xff,
            "NOR programs only the private copy at deadline");
    unlock();
    memory.write(0xa0000aaa, 2, 0x80);
    unlock();
    memory.write(0xa0002000, 2, 0x30);
    memory.advance(4096);
    require(memory.read(0x80002000, 2) == 0xffff, "8 KiB sector erase");
}

class Program {
  public:
    Program(std::vector<u8>& rom, u32 pc, u32 pool) : rom_(rom), pc_(pc), pool_(pool) {}
    void emit(u16 opcode) {
        rom_.at(pc_++) = u8(opcode >> 8);
        rom_.at(pc_++) = u8(opcode);
    }
    void load(unsigned reg, u32 value) {
        const u32 base = (pc_ + 4) & ~3u;
        require(pool_ >= base && pool_ - base <= 1020, "Fixture literal range");
        emit(u16(0xd000 | (reg << 8) | ((pool_ - base) / 4)));
        for (unsigned i = 0; i < 4; ++i)
            rom_.at(pool_++) = u8(value >> (24 - 8 * i));
    }
    void write(u32 target, u32 value, unsigned size_code) {
        load(0, value);
        load(1, target);
        emit(u16(0x2100 | size_code));
    }
    void lcd(u8 reg, u8 value) {
        write(Sh3Lcd::select, reg, 0);
        write(Sh3Lcd::data, value, 0);
    }

  private:
    std::vector<u8>& rom_;
    u32 pc_, pool_;
};
void boot_and_ram() {
    auto rom = image();
    Program boot(rom, 0, 0x300);
    boot.load(0, MD);
    boot.emit(0x400e);
    boot.load(0, 0xa0001000);
    boot.emit(0x402e);
    boot.lcd(0, 3);
    boot.lcd(1, 1);
    boot.lcd(4, 0xc0);
    boot.lcd(4, 0);
    boot.lcd(7, 0xa5);
    boot.write(0x88000000, 0x001b0009, 2);
    boot.write(Sh3Keyboard::pacr, 0xaaaa, 1);
    boot.write(Sh3Keyboard::pbdr, 0xfb, 0);
    boot.write(Sh3Keyboard::pbcr, 0xaa9a, 1);
    boot.load(1, Sh3Keyboard::padr);
    boot.emit(0x6010);
    boot.load(1, 0x88000004);
    boot.emit(0x2100);
    boot.write(Sh3Tmu::tcor(0), 0xffffffff, 2);
    boot.write(Sh3Tmu::tcnt(0), 50, 2);
    boot.write(Sh3Tmu::tcr(0), 0x20, 1);
    boot.write(Sh3Tmu::ipra, 0x5000, 1);
    boot.write(Sh3Tmu::tstr, 1, 0);
    boot.emit(0x001b);
    boot.load(1, 0x88000000);
    boot.emit(0x412b);
    boot.emit(0x0009);
    Program handler(rom, 0x1600, 0x1800);
    handler.write(Sh3Tmu::tcr(0), 0x20, 1);
    handler.lcd(7, 0x5a);
    handler.emit(0x002b);
    handler.emit(0x0009);
    Sh3Board board(rom);
    board.system().keyboard().set_key(2, 3, true);
    auto& cpu = board.system().cpu();
    for (unsigned i = 0; i < 512 && cpu.state().pc != 0x88000002; ++i)
        board.step(4);
    const auto frame = board.memory().lcd().frame();
    require(cpu.state().pc == 0x88000002 && cpu.state().sleeping && cpu.state().illegal == 0 &&
                cpu.state().interrupts == 1 && cpu.read(0xa8000004, 1) == 0xf7 &&
                frame[0] == 0xa5 && frame[1] == 0x5a,
            "ROM boot, keyboard, guest LCD, timer ISR and RAM execution");
    require(std::ranges::equal(board.memory().flash_image(), rom), "Guest did not modify ROM");
}
void boot_rtc() {
    auto rom = image();
    Program boot(rom, 0, 0x300);
    boot.load(0, MD);
    boot.emit(0x400e);
    boot.load(0, 0xa0001000);
    boot.emit(0x402e);
    boot.write(Sh3Tmu::ipra, 5, 1);
    boot.write(Sh3Rtc::rcr2, 0x6b, 0); // Start periodic 1-second interrupt.
    boot.emit(0x001b);
    boot.write(0x88000000, 0x98765432, 2);
    boot.emit(0x001b);
    Program handler(rom, 0x1600, 0x1800);
    handler.write(Sh3Rtc::rcr2, 9, 0); // ACK and disable periodic requests.
    handler.write(0x88000004, 0x12345678, 2);
    handler.emit(0x002b);
    handler.emit(0x0009);
    Sh3Board board(rom, std::nullopt, 256);
    auto& cpu = board.system().cpu();
    for (unsigned i = 0; i < 512; ++i)
        board.step(1);
    require(cpu.state().sleeping && cpu.state().illegal == 0 && cpu.state().interrupts == 1 &&
                cpu.read(0xa8000000, 4) == 0x98765432 && cpu.read(0xa8000004, 4) == 0x12345678 &&
                cpu.read(Sh3Tmu::intevt2, 4) == 0x4a0,
            "Complete guest RTC setup, SLEEP, interrupt ACK and RTE");
    require(std::ranges::equal(board.memory().flash_image(), rom), "RTC boot preserves flash");
}
void boot_wdt() {
    auto rom = image();
    Program boot(rom, 0, 0x300);
    boot.load(0, MD);
    boot.emit(0x400e);
    boot.load(0, 0xa0001000);
    boot.emit(0x402e);
    boot.write(Sh3Wdt::iprb, 0x5000, 1);
    boot.write(Sh3Wdt::wtcnt, 0x5af0, 1);
    boot.write(Sh3Wdt::wtcsr, 0xa580, 1);
    boot.emit(0x001b);
    boot.write(0x88000000, 0x560, 2);
    boot.emit(0x001b);
    Program handler(rom, 0x1600, 0x1800);
    handler.write(Sh3Wdt::wtcsr, 0xa500, 1);
    handler.emit(0x002b);
    handler.emit(0x0009);
    Sh3Board board(rom);
    auto& cpu = board.system().cpu();
    for (unsigned i = 0; i < 128; ++i)
        board.step(1);
    require(cpu.state().sleeping && cpu.state().illegal == 0 && cpu.state().interrupts == 1 &&
                cpu.read(0xa8000000, 4) == 0x560 &&
                cpu.read(Sh3Tmu::intevt2, 4) == Sh3Wdt::interval_event,
            "Complete guest WDT configuration, SLEEP, ISR ACK and RTE");
    require(std::ranges::equal(board.memory().flash_image(), rom), "WDT boot preserves flash");
}
} // namespace

int main() {
    try {
        arrays_and_display();
        nor_copy();
        boot_and_ram();
        boot_rtc();
        boot_wdt();
        std::cout << "SH3 reference board memory, LCD, NOR and complete guest boot tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

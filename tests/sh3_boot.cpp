// Synthetic reset-peripheral tests and optional read-only native boot probes.
#include "emu98/session.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
using namespace emu98;
namespace {
void require(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}
template <class F> void rejects(F&& fn) {
    try {
        fn();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected refusal");
}
void synthetic() {
    std::vector<u8> rom(fx_sh3_boot.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + fx_sh3_boot.signature_offset);
    const std::array<u8, 4> loop{0xaf, 0xfe, 0, 9};
    std::copy(loop.begin(), loop.end(), rom.begin());
    const std::array<u8, 12> literals{0xff, 0xff, 0xff, 0x82, 0xff, 0xff,
                                      0xff, 0xec, 0xff, 0xff, 0xfe, 0xc0};
    std::copy(literals.begin(), literals.end(), rom.begin() + 0x100);
    require(identify_rom(rom).profile_id == fx_sh3_boot.id, "SH3 reset layout identity");
    rejects([&] { Machine wrong(rom); });
    Session session(std::make_unique<Machine>(rom, true, std::nullopt, fx_sh3_boot.id));
    auto& m = session.machine();
    m.write(0xa5600000, 4, 0x12345678);
    require(m.peek(0xa5600000, 4) == 0x12345678, "SH3 internal RAM");
    rejects([&] { (void)m.read(0xa44b0000, 2); });
    rejects([&] { m.enable_usb(); });
    rejects([&] { m.enable_serial(); });
    rejects([&] { m.key("1"); });
    require(!m.storage_transfer_idle(), "Unqualified SH3 storage paths refused");
    m.write(0xffffff84, 2, 0x5afe);
    m.write(0xffffff84, 2, 0x1111);
    m.write(0xffffff86, 2, 0xa585);
    m.run(255);
    require(m.read(0xffffff84, 1) == 0xfe, "WDT clock and keyed write");
    m.run(1);
    require(m.read(0xffffff84, 1) == 0xff, "WDT first tick");
    auto fork = session.fork();
    fork.run(256);
    require(fork.machine().read(0xffffff84, 1) == 0 &&
                (fork.machine().read(0xffffff86, 1) & 8) != 0 &&
                m.read(0xffffff84, 1) == 0xff,
            "WDT overflow and independent snapshot timing");
    m.write(0xffffff86, 2, 0xa505);
    m.run(1024);
    require(m.read(0xffffff84, 1) == 0xff, "WDT stop");
    m.write(0xffffffe0, 4, 0x104);
    require(m.read(0xffffffe0, 4) == 0x100, "MMU invalidate self-clears");
    rejects([&] { m.write(0xffffffe0, 4, 0x101); });
    m.write(0xa40a0008, 2, 0xa521);
    m.write(0xa40a0008, 2, 0x0055);
    require(m.read(0xa40a0008, 1) == 0x21, "UCLKCR accepts only keyed writes");
    rejects([&] { m.write(0xa40a0008, 1, 0); });

    // Ordinary SH3 timer: divide the nominal clock by four. Underflow is
    // latched, reloads the count and can be cleared but not set by software.
    m.write(0xfffffe94, 4, 5);
    m.write(0xfffffe98, 4, 2);
    m.write(0xfffffe9c, 2, 0);
    m.write(0xfffffe92, 1, 1);
    m.run(8);
    require(m.read(0xfffffe98, 4) == 0, "SH3 TMU countdown");
    m.run(5);
    require((m.read(0xfffffe9c, 2) & 0x100) != 0, "SH3 TMU underflow");
    m.write(0xfffffe9c, 2, 0);
    m.write(0xfffffe92, 1, 0);
    require((m.read(0xfffffe9c, 2) & 0x100) == 0, "SH3 TMU clear");
    rejects([&] { m.write(0xfffffe9c, 2, 5); });

    // RTC-clock extension runs independently of the nominal TMU clock.
    m.write(0xa44c0034, 4, 3);
    m.write(0xa44c0038, 4, 0);
    m.write(0xa44c003c, 1, 0);
    m.write(0xa44c0030, 1, 1);
    m.run(fx_sh3_boot.model_ips / 32768 + 1);
    require((m.read(0xa44c003c, 1) & 2) != 0, "SH3 ETMU underflow");
    m.write(0xa44c0030, 1, 0);

    m.write(0xa4000088, 2, 0x2002);
    auto conversion = session.fork();
    conversion.run(fx_sh3_boot.model_ips / 10000 + 1);
    require(conversion.machine().read(0xa4000084, 2) == 0x7140 &&
                (conversion.machine().read(0xa4000088, 2) & 0xa000) == 0x8000 &&
                (m.read(0xa4000088, 2) & 0xa000) == 0x2000,
            "SH3 ADC single conversion and snapshot independence");
    m.write(0xa4000088, 2, 0);
    rejects([&] { m.write(0xa4000088, 2, 0x3000); });
    require(m.read(0xa4000088, 2) == 0, "Rejected conversion leaves control unchanged");
    // A pending ADC IRQ must honor IMASK, then enter the native SH3 vector.
    m.cpu.vbr = 0x88000000;
    m.write(m.cpu.vbr + 0x600, 2, 0x0009);
    m.write(m.cpu.vbr + 0x602, 2, 0x0009);
    sh4_set_sr(m.cpu, MD | IMASK);
    m.write(0xa400001a, 2, 5);
    m.write(0xa4000088, 2, 0x6000);
    m.cpu.sleeping = true;
    const auto executed = m.cpu.cycles - m.cpu.idle;
    m.run(fx_sh3_boot.model_ips / 10000 + 10);
    require(m.cpu.sleeping && m.cpu.interrupts == 0 &&
                m.cpu.cycles - m.cpu.idle == executed,
            "Masked SH3 interrupt does not wake CPU");
    sh4_set_sr(m.cpu, MD);
    m.run(2);
    require(!m.cpu.sleeping && m.cpu.interrupts == 1 &&
                m.read(0xa4000000, 4) == 0x980 && m.cpu.pc == m.cpu.vbr + 0x602,
            "Unmasked SH3 ADC enters native interrupt vector");
    m.write(0xa4000088, 2, 0);
    require(m.read(0xa441001c, 2) == 0, "SH3 disconnected SCIF FIFO");
    (void)m.read(0xa455001c, 2); // no card, but guest controller is accessible
    auto empty_sd = session.fork();
    require(empty_sd.machine().read(0xa455001c, 2) == m.read(0xa455001c, 2),
            "Absent SD controller survives snapshot");
    require(m.cold_restart()->cpu.pc == fx_sh3_boot.reset_pc, "Cold reset with absent SD");
    std::cout << "SH3 synthetic reset/peripheral/independent snapshot checks passed\n";
}
void probe(const char* path, const char* name, std::string_view digest, u32 pc, bool sleeps) {
    constexpr std::size_t archive_size = 0x250000;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(bool(file) && file.tellg() == std::streamoff(archive_size), "Expected archive prefix");
    std::vector<u8> image(archive_size);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(image.data()),
                           static_cast<std::streamsize>(image.size()))), "Read archive prefix");
    require(sha256(image) == digest, "Archive identity mismatch");
    u32 sum = 0, expected = 0;
    for (std::size_t i = 0x10000; i < 0x24fff8; ++i)
        sum += image[i];
    for (std::size_t i = 0x24fff8; i < 0x24fffc; ++i)
        expected = (expected << 8) | image[i];
    require(sum == expected, "Original OS checksum");
    image.resize(fx_sh3_boot.flash_bytes, 0xff);
    require(identify_rom(image).profile_id == fx_sh3_boot.id, "Original SH3 reset layout");
    rejects([&] { Machine wrong(image); });
    Machine m(image, true, std::nullopt, fx_sh3_boot.id);
    require(m.cpu.pc == fx_sh3_boot.reset_pc, "Original reset entry");
    bool blocked = false;
    try {
        m.run(20'000'000);
    } catch (const Fault& fault) {
        blocked = std::string_view(fault.what()) == "unimplemented SH3 MMIO write: a4480000";
    }
    require(m.cpu.pc == pc && m.cpu.cycles > 5'300'000 && m.cpu.exceptions == 0 &&
                m.cpu.illegal == 0 && m.lcd_writes >= 2640,
            "Original OS reaches LCD and peripheral initialization");
    if (sleeps) {
        require(!blocked && m.cpu.sleeping && !m.lcd_display_enabled() &&
                    m.read(0xffffff82, 1) == 0x80 && m.cpu.interrupts >= 1,
                "Original OS enters LCD-off standby");
        const auto executed = (m.cpu.cycles - m.cpu.idle);
        m.run(fx_sh3_boot.model_ips * 2);
        require(m.cpu.sleeping && (m.cpu.cycles - m.cpu.idle) == executed && !m.lcd_display_enabled(),
                "Original SH3 standby remains asleep for two modeled seconds");
    } else {
        require(blocked && !m.cpu.sleeping && m.cpu.cycles < 5'400'000,
                "Original GII reaches scoped USB initialization blocker");
    }
    require(std::ranges::equal(image, m.flash_image()), "Original flash unchanged");
    std::cout << name << " reset -> OS -> LCD, pc=0x" << std::hex << m.cpu.pc << std::dec
              << " cycles=" << m.cpu.cycles << " writes=" << m.lcd_writes
              << " irq=" << m.cpu.interrupts
              << (sleeps ? " native standby; no wake/input yet\n"
                         : " USB initialization blocker; no menu yet\n");
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc == 1) {
            synthetic();
        } else if (argc == 4) {
            probe(argv[1], "fx-9860G", "5a436627962b49f26c96b7c173a11cbf81c67bfd851292c917c99d80383ac6d8", 0x8003b4fc, true);
            probe(argv[2], "fx-9860GII", "92a4b29d034e1a2c297b092c916d0618f5f5fe772eea912bd20ca8a655165adc", 0x80068af6, false);
            probe(argv[3], "fx-9860G Slim", "bc3a6b05f6f81c83d982972cf151258ce9fd32e9d33bf9042ba8735929ab9074", 0x80049ac4, true);
        } else
            throw Fault("Pass zero or three local SH3 archive prefixes");
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

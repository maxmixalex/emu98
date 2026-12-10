// Opt-in regression using local, verified archive prefixes. Never modify input files.
#include "emu98/session.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>

using namespace emu98;
namespace {
constexpr std::size_t archive_size = 0x270000;
constexpr std::size_t protected_size = 0x250000;
void require(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}
std::vector<u8> load_archive(const char* path, std::string_view digest) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(bool(file) && file.tellg() == std::streamoff(archive_size),
            "Expected an exact local Graph E archive prefix, not a complete user ROM");
    std::vector<u8> image(archive_size);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(image.data()),
                           static_cast<std::streamsize>(image.size()))),
            "Read archive prefix");
    require(sha256(image) == digest, "Archive fixture identity mismatch");
    u32 sum = 0, expected = 0;
    for (std::size_t i = 0x10000; i < 0x24fff8; ++i)
        sum += image[i];
    for (std::size_t i = 0x24fff8; i < 0x24fffc; ++i)
        expected = (expected << 8) | image[i];
    require(sum == expected, "Original OS checksum");
    image.resize(gii_sh4a.flash_bytes, 0xff);
    return image;
}
void tap(Machine& m, const char* name, u64 wait = 8'000'000) {
    m.key(name);
    m.run(wait);
}
void screen(const Machine& m, const char* name, std::string_view expected) {
    const auto digest = sha256(m.visible_lcd());
    std::cout << name << " lcd=" << digest << " cycles=" << m.cpu.cycles << '\n';
    require(m.lcd_display_enabled() && digest == expected, "Unexpected original OS display");
}
void calculation(Machine& m, std::string_view expected) {
    for (const char* key : {"EXE", "2", "+", "3", "EXE"})
        tap(m, key);
    screen(m, "RUN-MAT 2+3=5", expected);
    tap(m, "MENU");
}
void check_firmware(const Machine& m, std::span<const u8> image) {
    require(m.cpu.exceptions == 0 && m.cpu.illegal == 0, "Unexpected CPU fault");
    require(std::equal(image.begin(), image.begin() + protected_size, m.flash_image().begin()),
            "Original boot and OS must remain unchanged");
}
void request_off(Machine& m) {
    tap(m, "SHIFT");
    m.key_matrix(0, 0, true);
    m.run(100'000);
    m.key_matrix(0, 0, false);
}
bool wait_standby(Machine& m, unsigned steps) {
    for (unsigned i = 0; i < steps; ++i) {
        m.run(1'000);
        if (m.deep_standby())
            return true;
    }
    return false;
}
void exam_keys(Machine& m) {
    m.key("COS", "down");
    m.key("7", "down");
    m.key("AC/ON", "down");
    m.run(12'000'000);
    m.key("", "release-all");
    m.run(3'000'000);
}
void graph35(const char* path) {
    const auto image =
        load_archive(path, "9ab8edf28d86032c0122abd23f5432103f1cb2b5115fa2d128d1567fd8014a92");
    Session session(std::make_unique<Machine>(image, false, NorProfile{}));
    auto& m = session.machine();
    require(m.board == BoardVariant::graph35e, "Graph35 board descriptor");
    m.enable_gpio_keys();
    m.run(60'000'000);
    screen(m, "Graph35 main menu",
           "4c1b2d7066edd27385fc5aa2759a502ebbfb33b1fec78d74a36347a03d822948");
    calculation(m, "83d3e0aff4d7b5b619af59cca1dd587e9f6f4660a19c9f97cb822e6eb1223422");
    request_off(m);
    require(wait_standby(m, 10'000) && !m.lcd_display_enabled(), "Normal standby and LCD off");
    const auto normal_executed = m.cpu.cycles - m.cpu.idle;
    m.run(2 * m.profile.model_ips);
    require(m.deep_standby() && !m.lcd_display_enabled() &&
                m.cpu.cycles - m.cpu.idle == normal_executed,
            "Normal OFF remains asleep for two seconds");
    tap(m, "1");
    require(m.deep_standby() && !m.lcd_display_enabled() &&
                m.cpu.cycles - m.cpu.idle == normal_executed,
            "Ordinary key does not wake OFF");
    exam_keys(m);
    screen(m, "Graph35 examination confirmation",
           "be01de7b1dd5c944e743e8143f601fc85818cc4562f4e1d476eb9be1d3473f60");
    tap(m, "F1");
    tap(m, "F2");
    tap(m, "EXIT");
    screen(m, "Graph35 examination menu",
           "cd7795c5d353fc40de95f2fe389bec2f681c405dd0ce456594c645d022d6351f");
    unsigned pulses = 0;
    u8 previous = 0;
    u64 last_rise = 0;
    for (unsigned i = 0; i < 900; ++i) {
        m.run(300'000);
        const auto level = m.exam_led_level();
        if (level != 0 && previous == 0) {
            require(level == 1, "Native red examination pulse");
            if (pulses != 0) {
                const auto period = m.cpu.cycles - last_rise;
                require(period >= 59'000'000 && period <= 62'000'000,
                        "Unexpected native examination pulse period");
            } else {
                auto fork = session.fork();
                require(fork.machine().exam_led_level() == level &&
                            fork.machine().cpu.cycles == m.cpu.cycles,
                        "Active native examination pulse survives snapshot fork");
                fork.run(4'000'000);
                require(fork.machine().exam_led_level() == 0 && m.exam_led_level() == level,
                        "Pulse expires independently on fork");
            }
            ++pulses;
            last_rise = m.cpu.cycles;
            std::cout << "Native exam LED rising cycle=" << last_rise << '\n';
        }
        previous = level;
    }
    require(pulses >= 4, "Graph35 native examination pulses");
    request_off(m);
    bool standby = false, unexpected_wake = false, off_pulse = false;
    for (unsigned i = 0; i < 80'000; ++i) {
        m.run(1'000);
        if (m.deep_standby())
            standby = true;
        if (standby && m.lcd_display_enabled())
            unexpected_wake = true;
        if (standby && !m.lcd_display_enabled() && m.exam_led_level() != 0)
            off_pulse = true;
    }
    require(standby && !unexpected_wake && m.deep_standby() && !m.lcd_display_enabled(),
            "Examination OFF enters and remains in standby");
    const auto off_executed = m.cpu.cycles - m.cpu.idle;
    auto off_fork = session.fork();
    require(off_fork.machine().deep_standby() && !off_fork.machine().lcd_display_enabled(),
            "OFF state survives snapshot fork");
    m.run(2 * m.profile.model_ips);
    require(m.deep_standby() && m.cpu.cycles - m.cpu.idle == off_executed,
            "Examination OFF has no spurious CPU execution");
    auto& fork = off_fork.machine();
    fork.key("AC/ON", "down");
    fork.run(100'000);
    fork.key("AC/ON", "up");
    fork.run(20'000'000);
    require(!fork.deep_standby() && fork.lcd_display_enabled() &&
                fork.cpu.cycles - fork.cpu.idle > off_executed && m.deep_standby(),
            "AC/ON wakes OFF independently of original session");
    check_firmware(fork, image);
    std::cout << "Graph35 OFF: no instructions during 2-second steady interval; snapshot AC/ON "
                 "wake passed\n";
    std::cout << "Graph35 power-off qualification: standby=" << standby
              << " unsolicited-display-wake=" << unexpected_wake << " off-pulse=" << off_pulse
              << " (diagnostic only)\n";
    check_firmware(m, image);
}
void graph75(const char* path) {
    const auto image =
        load_archive(path, "19169bad3759fad03f08c4e2fea0473b068d4010fe55c0e60ea4eee6932b47ab");
    Machine m(image, false, NorProfile{});
    require(m.board == BoardVariant::graph75e, "Graph75 board descriptor");
    m.enable_gpio_keys();
    m.run(60'000'000);
    screen(m, "Graph75 archive storage initialization prompt",
           "923ff0a6c2da55fbae27d1b5d7f4f78c293a0d1dd950b676e888f68e6dea46b0");
    // The digest and exact prompt above guard this operation. Only the disposable
    // archive's emulated flash is initialized, never an input file or live device.
    tap(m, "F6", 132'000'000);
    screen(m, "Graph75 storage initialized",
           "d7f228e15aa1c9e43446ddd3810f60eb2780dfa093a6dc0a4460067be0ee5992");
    tap(m, "MENU", 20'000'000);
    screen(m, "Graph75 factory diagnostics",
           "c21d6eae5831c8b783601b7af429967526ba784c0127b57b5302ef38b1412fd7");
    tap(m, "EXIT", 20'000'000);
    screen(m, "Graph75 main menu",
           "6f2ff20f393a3e2914a94b433a64e56b7f1e9ac7c397c959a45038b35dad2c77");
    calculation(m, "4bc26461608ed5f5b146803538294a0748bd6fab5532826b53afe68f7b5a9187");
    check_firmware(m, image);
    request_off(m);
    require(wait_standby(m, 10'000), "Graph75 enters standby");
    exam_keys(m);
    std::cout << "Graph75 exam wake LCD=" << sha256(m.visible_lcd())
              << " (diagnostic only; examination LED not qualified)\n";
    check_firmware(m, image);
}
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 3, "Usage: emu98-native-graph-e-tests graph35-prefix graph75-prefix");
        graph35(argv[1]);
        graph75(argv[2]);
        std::cout
            << "Graph E scoped native regression passed; full power/exam support not qualified\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

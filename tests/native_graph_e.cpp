// Opt-in regression using local, verified archive prefixes. Never modify input files.
#include "emu98/session.hpp"
#include "emu98/serial_pair.hpp"
#include "native_scalar.hpp"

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
// Store the marker through native RUN-MAT, not by changing an OS record.
void assign_marker(Machine& m, const char* first, const char* second) {
    for (const char* key : {"EXE", first, second, "STORE", "A", "EXE"})
        tap(m, key);
    const auto expected = std::string(first) + second;
    require(inspect_basic_scalars(m).at(0).value == expected, "Native exam marker assignment");
    tap(m, "MENU");
}
void verify_exit_prompt(const Machine& m) {
    const auto digest = sha256(m.visible_lcd());
    std::cout << "Native exam exit prompt lcd=" << digest << '\n';
    require(m.lcd_display_enabled() &&
                (digest == "22446f58e3172f3d94061b21648fa93fac14e99dcb40aae3a74cc426c97ccf4b" ||
                 digest == "729e8d8616b572c642f9002c3c5965fad75629fd9003f8043d6ce6e4868c9dbb" ||
                 digest == "bed1061198803b3fe55ee8eff0615767388f75151c1844589ea3cc7fbbe12b62"),
            "Expected original OS examination exit confirmation");
}
void verify_restored_memory(Machine& m, std::string_view normal_menu) {
    screen(m, "Native examination exit main menu", normal_menu);
    tap(m, "EXE");
    require(inspect_basic_scalars(m).at(0).value == "73", "Exam exit restores pre-exam marker");
    tap(m, "MENU");
    for (unsigned i = 0; i < 500; ++i) {
        m.run(300'000);
        require(!m.exam_led_level(), "Examination LED must remain off after native exit");
    }
}
void verify_usb_exit(Machine& m, std::string_view normal_menu) {
    // Exercise the ordinary virtual USB controller and Protocol 7 exchange.
    // No host-side examination flag or firmware mutation is involved.
    assign_marker(m, "4", "2");
    m.enable_usb();
    m.usb_connect(true);
    m.run(20'000'000);
    tap(m, "F1", 12'000'000);
    require(m.usb()->ready(), "Native examination DataTrans connection");
    auto host = m.usb_host();
    host.enumerate();
    require(m.usb()->active(), "Native examination Protocol 7 session");
    host.end();
    m.run(20'000'000);
    verify_exit_prompt(m);
    m.usb_connect(false);
    m.run(20'000'000);
    verify_exit_prompt(m);
    tap(m, "EXIT", 60'000'000);
    verify_restored_memory(m, normal_menu);
    std::cout << "Native examination USB exit: pre-exam memory restored and LED inactive\n";
}
void verify_serial_exit(Machine& m, Machine& peer, std::string_view normal_menu,
                        const char* link_key) {
    assign_marker(m, "4", "2");
    // Select the original OS LINK application and three-pin cable on both ends.
    for (auto* endpoint : {&m, &peer}) {
        tap(*endpoint, link_key);
        tap(*endpoint, "F4");
        tap(*endpoint, "F2");
    }
    tap(m, "F2"); // Native receiver initializes its serial controller.
    m.enable_serial();
    peer.enable_serial();
    SerialPairClock clock(m.profile.model_ips, peer.profile.model_ips, m.cpu.cycles,
                          peer.cpu.cycles);
    u64 sent = 0, received = 0;
    const auto advance = [&](u64 cycles) {
        const auto stats = run_serial_pair(m, peer, cycles, clock);
        require(!stats.left_dropped && !stats.right_dropped,
                "Native examination link dropped bytes");
        sent += stats.left_to_right;
        received += stats.right_to_left;
    };
    peer.key("F3");
    advance(8'000'000);
    peer.key("F1");
    advance(8'000'000);
    peer.key("F1");
    for (unsigned i = 0; i < 8; ++i)
        advance(30'000'000);
    require(sent > 0 && received > 0, "Native examination link bidirectional traffic");
    verify_exit_prompt(m);
    m.key("EXIT");
    advance(30'000'000);
    m.serial_disconnect();
    peer.serial_disconnect();
    m.run(30'000'000);
    verify_restored_memory(m, normal_menu);
    require(inspect_basic_scalars(peer).at(0).value == "73", "Peer memory remains intact");
    std::cout << "Native examination three-pin exit: " << sent << "/" << received
              << " bytes, no drops, pre-exam memory restored and LED inactive\n";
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
void verify_exam_pulses(Session& session, std::span<const u8> image, Session& normal_peer,
                        std::string_view normal_menu, const char* link_key = "C") {
    auto& m = session.machine();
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
    require(pulses >= 4, "Graph E native examination pulses");
    request_off(m);
    require(wait_standby(m, 80'000) && !m.lcd_display_enabled(), "Examination OFF enters standby");
    unsigned off_pulses = 0;
    u8 off_previous = 0;
    u64 off_last_rise = 0;
    bool returned_to_standby = false;
    for (unsigned i = 0; i < 1200; ++i) {
        m.run(300'000);
        require(!m.lcd_display_enabled(), "Examination timer must not wake display");
        const auto level = m.exam_led_level();
        if (level && !off_previous) {
            require(level == 1, "Native OFF red indicator");
            if (off_pulses) {
                const auto period = m.cpu.cycles - off_last_rise;
                require(period >= 59'000'000 && period <= 62'000'000, "Native OFF pulse period");
                require(returned_to_standby, "Original OS returns to deep standby between pulses");
            }
            returned_to_standby = false;
            ++off_pulses;
            off_last_rise = m.cpu.cycles;
            std::cout << "Native OFF LED rising cycle=" << off_last_rise << '\n';
            if (off_pulses == 1) {
                auto pulse = session.fork();
                require(pulse.machine().exam_led_level() == level &&
                            !pulse.machine().lcd_display_enabled(),
                        "OFF pulse survives snapshot");
                pulse.run(12'000'000);
                require(pulse.machine().deep_standby() && !pulse.machine().lcd_display_enabled() &&
                            !pulse.machine().exam_led_level(),
                        "Snapshot finishes pulse and sleeps");
            }
        }
        if (off_pulses && m.deep_standby())
            returned_to_standby = true;
        off_previous = level;
    }
    require(off_pulses >= 5, "Repeated native OFF examination pulses");
    require(wait_standby(m, 10'000) && !m.lcd_display_enabled(),
            "Return to deep standby after examination pulse");
    auto off_fork = session.fork();
    tap(m, "1");
    require(!m.lcd_display_enabled(), "Ordinary key does not wake examination OFF");
    auto& fork = off_fork.machine();
    fork.key("AC/ON", "down");
    fork.run(100'000);
    fork.key("AC/ON", "up");
    fork.run(20'000'000);
    require(!fork.deep_standby() && fork.lcd_display_enabled() && !m.lcd_display_enabled(),
            "AC/ON wakes OFF independently of original session");
    auto serial_fork = off_fork.fork();
    verify_usb_exit(fork, normal_menu);
    check_firmware(fork, image);
    verify_serial_exit(serial_fork.machine(), normal_peer.machine(), normal_menu, link_key);
    check_firmware(serial_fork.machine(), image);
    check_firmware(normal_peer.machine(), image);
    std::cout << "Graph E native OFF pulses=" << off_pulses
              << "; LCD stays off, snapshot return and AC/ON wake passed\n";
    check_firmware(m, image);
}
void graph35(const char* path, bool version210 = false) {
    const auto image = load_archive(
        path, version210 ? "7ed0c975de93825fea853f8de12199b5bfc92479080a4e1c23bbd636b62ab539"
                         : "9ab8edf28d86032c0122abd23f5432103f1cb2b5115fa2d128d1567fd8014a92");
    std::cout << "Graph35 OS " << (version210 ? "2.10" : "2.05") << '\n';
    Session session(std::make_unique<Machine>(image, false, NorProfile{}));
    auto& m = session.machine();
    require(m.board == BoardVariant::graph35e, "Graph35 board descriptor");
    m.enable_gpio_keys();
    m.run(60'000'000);
    screen(m, "Graph35 main menu",
           version210 ? "eb53b5ce9619a49c75dbefa7810c6b3cd808eba0398f1913892c7266d7801f3f"
                      : "4c1b2d7066edd27385fc5aa2759a502ebbfb33b1fec78d74a36347a03d822948");
    {
        auto copy = session.fork();
        tap(copy.machine(), "EXE");
        verify_native_scalars(copy);
    }
    calculation(m, "83d3e0aff4d7b5b619af59cca1dd587e9f6f4660a19c9f97cb822e6eb1223422");
    assign_marker(m, "7", "3");
    auto normal_peer = session.fork();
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
           version210 ? "07f1d28d271764d8efa75f2b6064549b2f85c804305c632a49abb47e7686459b"
                      : "be01de7b1dd5c944e743e8143f601fc85818cc4562f4e1d476eb9be1d3473f60");
    tap(m, "F1");
    tap(m, "F2");
    tap(m, "EXIT");
    screen(m, "Graph35 examination menu",
           "cd7795c5d353fc40de95f2fe389bec2f681c405dd0ce456594c645d022d6351f");
    verify_exam_pulses(session, image, normal_peer,
                       version210
                           ? "eb53b5ce9619a49c75dbefa7810c6b3cd808eba0398f1913892c7266d7801f3f"
                           : "4c1b2d7066edd27385fc5aa2759a502ebbfb33b1fec78d74a36347a03d822948",
                       version210 ? "D" : "C");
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
    screen(m, "Graph75 erased identity examination wake diagnostics",
           "c21d6eae5831c8b783601b7af429967526ba784c0127b57b5302ef38b1412fd7");
    check_firmware(m, image);
    // The archived Graph75 has all four factory identity slots erased.
    // This is not a peripheral bug: the native startup routine refuses to
    // proceed without a factory record. Create a test-only, clearly synthetic
    // identity in a disposable copy; never rewrite the source archive or an
    // executable instruction. Production boot retains the original bytes.
    auto personalized = image;
    require(std::ranges::all_of(std::span(image).subspan(0xffd0, 32),
                                [](u8 byte) { return byte == 0xff; }),
            "Graph75 archive has erased factory record");
    std::copy_n("E98TEST0", 8, personalized.begin() + 0xffd0);
    Session session(std::make_unique<Machine>(personalized, false, NorProfile{}));
    auto& virtual_board = session.machine();
    virtual_board.enable_gpio_keys();
    virtual_board.run(60'000'000);
    screen(virtual_board, "Graph75 virtual board storage initialization prompt",
           "923ff0a6c2da55fbae27d1b5d7f4f78c293a0d1dd950b676e888f68e6dea46b0");
    tap(virtual_board, "F6", 132'000'000);
    screen(virtual_board, "Graph75 virtual board storage initialized",
           "d7f228e15aa1c9e43446ddd3810f60eb2780dfa093a6dc0a4460067be0ee5992");
    tap(virtual_board, "MENU", 20'000'000);
    screen(virtual_board, "Graph75 virtual board menu",
           "6f2ff20f393a3e2914a94b433a64e56b7f1e9ac7c397c959a45038b35dad2c77");
    {
        auto copy = session.fork();
        tap(copy.machine(), "EXE");
        verify_native_scalars(copy);
    }
    calculation(virtual_board, "83d3e0aff4d7b5b619af59cca1dd587e9f6f4660a19c9f97cb822e6eb1223422");
    assign_marker(virtual_board, "7", "3");
    auto normal_peer = session.fork();
    request_off(virtual_board);
    require(wait_standby(virtual_board, 10'000), "Graph75 virtual board enters standby");
    exam_keys(virtual_board);
    screen(virtual_board, "Graph75 examination confirmation",
           "7087131716b97fd1df33b9a6e9f808e52bd5b6e278abfbf9886c87b08e3c321f");
    tap(virtual_board, "F1");
    tap(virtual_board, "F2");
    tap(virtual_board, "EXIT");
    screen(virtual_board, "Graph75 examination menu",
           "cd7795c5d353fc40de95f2fe389bec2f681c405dd0ce456594c645d022d6351f");
    verify_exam_pulses(session, personalized, normal_peer,
                       "6f2ff20f393a3e2914a94b433a64e56b7f1e9ac7c397c959a45038b35dad2c77", "E");
}
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 3 || argc == 4, "Usage: emu98-native-graph-e-tests graph35-205-prefix "
                                        "graph75-prefix [graph35-210-prefix]");
        graph35(argv[1]);
        if (argc == 4)
            graph35(argv[3], true);
        graph75(argv[2]);
        std::cout << "Graph E native ON/OFF examination regression passed (Graph75 synthetic "
                     "identity fixture)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

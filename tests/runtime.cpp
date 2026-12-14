#include "emu98/runtime.hpp"

#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <limits>
#include <thread>

using namespace emu98;
using namespace std::chrono_literals;
namespace {
void require(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}
std::vector<u8> fixture() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, u8{0xff});
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    const std::array<u8, 8> code{0xe0, 2, 0x70, 3, 0xaf, 0xfe, 0, 9};
    std::copy(code.begin(), code.end(), rom.begin());
    return rom;
}
void color_runtime() {
    auto rom = fixture();
    rom.resize(cg50.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + cg50.signature_offset);
    SessionRuntime runtime{Session(Machine::open_image(rom, true, std::nullopt, cg50.id))};
    auto blank = runtime.observation().color_lcd;
    require(blank && blank->width == 396 && blank->height == 224 &&
                blank->pixels.size() == 396u * 224u && blank->pixels[0] == 0,
            "Native color frame geometry and display-off state");
    const auto select = [](Machine& m, u16 index) {
        m.write(R61524::rs_gpio, 1, 0);
        m.write(0xb4000000, 2, index);
        m.write(R61524::rs_gpio, 1, 0x10);
    };
    const auto reg = [&](Machine& m, u16 index, u16 value) {
        select(m, index);
        m.write(0xb4000000, 2, value);
    };
    runtime.call([&](Session& s) {
        auto& m = s.machine();
        reg(m, 3, 0xa0);
        reg(m, 0x210, 395);
        reg(m, 0x211, 395);
        reg(m, 0x212, 0);
        reg(m, 0x213, 0);
        reg(m, 0x200, 0);
        reg(m, 0x201, 0);
        select(m, 0x202);
        m.write(0xb4000000, 2, 0xf800);
    });
    require(runtime.observation().color_lcd == blank,
            "Hidden GRAM updates reuse the blank visible frame");
    runtime.call([&](Session& s) { reg(s.machine(), 7, 0x100); });
    const auto red = runtime.observation().color_lcd;
    require(red != blank && red->pixels[0] == 0xf800 && blank->pixels[0] == 0,
            "Color publication preserves old observations");
    const auto state = runtime.call([](Session& s) { return s.save_snapshot(); });
    require(runtime.observation().color_lcd == red, "Unchanged frame is shared");
    runtime.call([&](Session& s) {
        select(s.machine(), 0x202);
        s.machine().write(0xb4000000, 2, 0x07e0);
    });
    require(runtime.observation().color_lcd->pixels[0] == 0x07e0 && red->pixels[0] == 0xf800,
            "Native RGB565 update is immutable");
    runtime.call([&](Session& s) { s.load_snapshot(state); });
    require(runtime.observation().color_lcd->pixels == red->pixels,
            "Snapshot rollback publishes restored color pixels");
    runtime.call([&](Session& s) { reg(s.machine(), 7, 0); });
    require(runtime.observation().color_lcd->pixels[0] == 0,
            "Color display-off blanks visible pixels");
    runtime.call([](Session& s) { s.replace(std::make_unique<Machine>(fixture())); });
    require(!runtime.observation().color_lcd, "Mono replacement releases color frame");
}
void wait_for(const std::function<bool()>& predicate) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    while (!predicate()) {
        require(std::chrono::steady_clock::now() < end, "Runtime progress timeout");
        std::this_thread::sleep_for(1ms);
    }
}
// Simultaneous clients submit ordered work while another host thread reads
// immutable observations. Each client waits only for its own command result.
void concurrent_clients(const std::vector<u8>& rom) {
    SessionRuntime runtime{Session(std::make_unique<Machine>(rom))};
    std::atomic<bool> failed = false;
    std::atomic<unsigned> reads = 0;
    std::atomic<bool> stop = false;
    auto observer = std::async(std::launch::async, [&] {
        u64 previous = 0;
        while (!stop.load()) {
            const auto observation = runtime.observation();
            if (!observation.loaded || observation.cpu.cycles < previous ||
                observation.cpu.r[0] != (observation.cpu.cycles == 0   ? 0u
                                         : observation.cpu.cycles == 1 ? 2u
                                                                       : 5u))
                failed = true;
            previous = observation.cpu.cycles;
            ++reads;
            // Avoid a busy observer starving command publication on Windows.
            std::this_thread::sleep_for(100us);
        }
    });
    // Stop the observer before its future joins, including on exceptional exits.
    struct StopObserver {
        std::atomic<bool>& requested;
        ~StopObserver() {
            requested = true;
        }
    } stop_on_exit{stop};
    wait_for([&] { return reads.load() > 0; });
    constexpr unsigned clients = 4, iterations = 128;
    std::vector<std::future<void>> producers;
    for (unsigned index = 0; index < clients; ++index) {
        producers.emplace_back(std::async(std::launch::async, [&] {
            try {
                for (unsigned i = 0; i < iterations; ++i)
                    runtime.call([](Session& s) { s.run(1); });
            } catch (...) {
                failed = true;
            }
        }));
    }
    for (auto& producer : producers)
        producer.get();
    stop = true;
    observer.get();
    require(!failed && reads > 0 && runtime.observation().cpu.cycles == clients * iterations,
            "Concurrent command submission and immutable observations");
    // A nested synchronous command used to deadlock its own owner. Refuse it
    // before enqueueing, and preserve the outer runtime and its subsequent work.
    bool rejected = false;
    try {
        runtime.call([&](Session&) { runtime.pause(); });
    } catch (const Fault&) {
        rejected = true;
    }
    require(rejected, "Nested command must be refused");
    runtime.call([](Session& s) { s.run(1); });
    require(runtime.observation().cpu.cycles == clients * iterations + 1,
            "Owner remains usable after nested command refusal");
}
void watchpoint_runtime() {
    auto rom = fixture();
    constexpr std::array<u8, 6> code{0x21, 0x02, 0xaf, 0xfd, 0x00, 0x09};
    std::ranges::copy(code, rom.begin());
    SessionRuntime runtime{Session(std::make_unique<Machine>(rom))};
    runtime.call([](Session& session) {
        auto& m = session.machine();
        m.cpu.r[0] = 42;
        m.cpu.r[1] = 0x88001000;
        m.add_watchpoint({0x88001000, 4, WatchAccess::access});
    });
    runtime.start();
    wait_for([&] { return runtime.observation().watchpoint_hit.has_value(); });
    auto first = runtime.observation();
    require(!first.running && first.breakpoint && first.cpu.cycles == 1 &&
                first.watchpoint_hit->value == 42,
            "Runtime publishes immutable data breakpoint stop");
    runtime.start();
    wait_for([&] {
        const auto now = runtime.observation();
        return now.watchpoint_hit.has_value() && now.cpu.cycles > first.cpu.cycles;
    });
    require(!runtime.observation().running && runtime.observation().cpu.cycles == 3,
            "Resume rearms data breakpoint");
}
void linked_runtimes(const std::vector<u8>& rom) {
    SessionRuntime left{Session(std::make_unique<Machine>(rom))};
    SessionRuntime right{Session(std::make_unique<Machine>(rom))};
    const auto configure = [](Session& session) {
        auto& m = session.machine();
        m.set_sr(MD | IMASK);
        m.run(10);
        m.write(Scif::base, 2, 9);
        m.write(Scif::base + 4, 1, 11);
        m.write(Scif::base + 8, 2, 0x30);
        return m.serial()->frame_cycles();
    };
    const auto frame = left.call(configure);
    right.call(configure);
    left.call([](Session& s) {
        s.machine().write(0x88001000, 4, 0x12345678);
        s.run(100);
    });
    const auto left_start = left.observation().cpu.cycles;
    const auto right_start = right.observation().cpu.cycles;
    require(left_start > right_start, "Independent preconnection clocks");
    require(left.observation().serial_enabled && right.observation().serial_enabled,
            "Serial endpoint observation");
    {
        SerialRuntimeLink cable(left, right);
        require(left.observation().cpu.cycles == left_start &&
                    right.observation().cpu.cycles == right_start && left.call([](Session& s) {
                        return s.machine().peek(0x88001000, 4);
                    }) == 0x12345678u,
                "Hotplug does not reset CPU clocks or RAM");
        bool refused = false;
        try {
            left.start();
        } catch (const Fault&) {
            refused = true;
        }
        require(refused, "Attached endpoint cannot execute independently");
        left.call([](Session& s) { s.machine().write(Scif::base + 0xc, 1, 0x42); });
        right.call([](Session& s) { s.machine().write(Scif::base + 0xc, 1, 0x24); });
        cable.advance(frame * 4);
        const auto stats = cable.observation().stats;
        require(stats.left_to_right == 1 && stats.right_to_left == 1 && !stats.left_dropped &&
                    !stats.right_dropped,
                "Linked runtime uses the virtual serial cable engine");
        require(left.call([](Session& s) { return s.machine().read(Scif::base + 0x14, 1); }) ==
                        0x24u &&
                    right.call([](Session& s) { return s.machine().read(Scif::base + 0x14, 1); }) ==
                        0x42u,
                "Linked runtime receives both bytes");
        const auto before = left.observation().cpu.cycles;
        cable.set_auto_acceleration(true);
        left.call([](Session& s) { s.machine().write(Scif::base + 0xc, 1, 0x55); });
        cable.start();
        wait_for([&] { return cable.observation().accelerated; });
        cable.set_auto_acceleration(false);
        require(!cable.observation().accelerated,
                "Disabling transfer acceleration restores pacing");
        wait_for([&] { return left.observation().cpu.cycles > before + 10'000; });
        // Both owner queues must make progress even when the shared scheduler
        // continually reacquires execution locks on a slow host.
        for (unsigned i = 0; i < 32; ++i) {
            auto l = left.submit([](Session& s) { return s.machine().cpu.cycles; });
            auto r = right.submit([](Session& s) { return s.machine().cpu.cycles; });
            require(l.wait_for(2s) == std::future_status::ready &&
                        r.wait_for(2s) == std::future_status::ready,
                    "Linked owner commands must not starve");
            require(l.get() >= left_start && r.get() >= right_start, "Linked command state");
        }
        right.call([](Session& s) { s.machine().key("EXE", "down"); });
        right.call([](Session& s) { s.machine().key("EXE", "up"); });
        cable.pause();
        const auto l = left.observation().cpu.cycles;
        const auto r = right.observation().cpu.cycles;
        std::this_thread::sleep_for(25ms);
        require(left.observation().cpu.cycles == l && right.observation().cpu.cycles == r &&
                    !cable.observation().running,
                "Linked pause is a two-endpoint barrier");
        const auto le = l - left_start, re = r - right_start;
        require(le >= re ? le - re <= 2 : re - le <= 2, "Equal linked clock budgets");
        right.call([](Session& s) { s.machine().add_breakpoint(0xa0000000); });
        cable.start();
        wait_for([&] { return !cable.observation().fault.empty(); });
        require(!cable.observation().running, "Linked fault stops both endpoints");
        right.call([](Session& s) { s.machine().clear_breakpoint(); });
        // Unplugging discards not-yet-received line bytes, without resetting RAM.
        left.call([](Session& s) {
            const std::array<u8, 2> bytes{1, 2};
            s.machine().serial_inject(bytes);
        });
    }
    require(left.call([](Session& s) { return s.machine().serial()->incoming(); }) == 0,
            "Unplug clears stale line input");
    const auto state = left.call([](Session& s) { return s.save_snapshot(); });
    left.call([&](Session& s) { s.load_snapshot(state); });
    require(left.call([](Session& s) { return !s.machine().serial_attached(); }),
            "Detached runtime snapshots remain available");
    const auto before = right.observation().cpu.cycles;
    left.start();
    wait_for([&] { return left.observation().running; });
    left.pause();
    require(right.observation().cpu.cycles == before, "Unplug restores independent scheduling");
    require(left.observation().serial_enabled && right.observation().serial_enabled,
            "Unplug preserves the emulated serial controller");
}
} // namespace
int main() {
    try {
        const auto rom = fixture();
        color_runtime();
        std::cerr << "Runtime: watchpoint stop and resume\n";
        watchpoint_runtime();
        std::cerr << "Runtime: independent owners and execution barriers\n";
        SessionRuntime runtime{Session(std::make_unique<Machine>(rom))};
        SessionRuntime independent{Session(std::make_unique<Machine>(rom))};
        runtime.call([](Session& s) { s.machine().add_breakpoint(0xa0000004); });
        runtime.start();
        wait_for([&] { return runtime.observation().breakpoint; });
        auto stopped = runtime.observation();
        require(!stopped.running && stopped.cpu.r[0] == 5 && stopped.cpu.cycles == 2,
                "Owner thread breakpoint stop");
        runtime.call([](Session& s) { s.machine().clear_breakpoint(); });
        runtime.call([](Session& s) { s.machine().cpu.pc = 0xa0000000; });
        runtime.run_to(0xa0000004);
        wait_for([&] { return !runtime.observation().running; });
        require(runtime.observation().cpu.pc == 0xa0000004 &&
                    runtime.observation().breakpoints.empty(),
                "Run-to target is not a persistent breakpoint");
        runtime.call([](Session& s) { s.machine().cpu.pc = 0xa0000004; });
        runtime.start(400);
        wait_for([&] { return runtime.observation().cpu.cycles > 10'000; });
        runtime.pause();
        const auto cycles = runtime.observation().cpu.cycles;
        std::this_thread::sleep_for(25ms);
        require(runtime.observation().cpu.cycles == cycles, "Pause is a barrier");
        require(independent.observation().cpu.cycles == 0, "Independent runtime");
        const auto revision = independent.observation().storage_revision;
        independent.call([](Session& s) { s.run(10); });
        require(independent.observation().storage_revision == revision,
                "CPU progress alone does not invalidate storage");
        independent.call([&rom](Session& s) { s.replace(std::make_unique<Machine>(rom)); });
        require(independent.observation().storage_revision > revision &&
                    independent.observation().storage_io_idle,
                "Media replacement publishes a storage revision");
        runtime.call([](Session& s) {
            auto& m = s.machine();
            m.write(0xb4000000, 1, 7);
            m.write(0xb4010000, 1, 0x81);
            m.write(0xb4000000, 1, 0);
            m.write(0xb4010000, 1, 0x0e);
        });
        require(runtime.observation().lcd[0] == 0 &&
                    runtime.call([](Session& s) { return s.machine().lcd[0]; }) == 0x81,
                "Runtime publishes visible display, not disabled controller RAM");
        runtime.call([](Session& s) { s.machine().write(0xb4010000, 1, 0x0f); });
        require(runtime.observation().lcd[0] == 0x81, "Runtime republishes retained pixels");
        std::cerr << "Runtime: snapshot restore and FIFO publication\n";
        const auto state = runtime.call([](Session& s) { return s.save_snapshot(); });
        runtime.call([](Session& s) { s.run(100); });
        runtime.call([&](Session& s) { s.load_snapshot(state); });
        require(runtime.observation().cpu.cycles == cycles, "Restore observation is current");
        // The worker must not hold the observation or submission mutex during a command.
        std::promise<void> release;
        auto gate = release.get_future().share();
        auto entered = std::make_shared<std::atomic<bool>>(false);
        auto task = runtime.submit([gate, entered](Session& s) {
            *entered = true;
            gate.wait_for(5s);
            s.run(2);
        });
        wait_for([&] { return entered->load(); });
        const auto observation = runtime.observation();
        auto next = runtime.submit([](Session& s) { return s.machine().cpu.cycles; });
        release.set_value();
        task.get();
        require(observation.cpu.cycles == cycles && next.get() == cycles + 2,
                "Nonblocking observation and FIFO commands");
        std::cerr << "Runtime: command and execution fault recovery\n";
        // An invalid request exercises the same owner exception/publication path
        // without booting a disposable guest that has no native USB firmware.
        // The full synthetic-storage refusal remains in the session test.
        bool refused = false;
        try {
            runtime.call([](Session& s) { s.export_storage_batch({}); });
        } catch (const Fault& error) {
            refused = std::string_view(error.what()) == "Storage export requires 1..64 files";
        }
        require(refused && runtime.observation().cpu.cycles == cycles + 2 &&
                    runtime.call([](Session& s) { return s.machine().cpu.cycles; }) == cycles + 2,
                "Command error leaves runtime usable");
        runtime.call([](Session& s) { s.machine().cpu.cycles = std::numeric_limits<u64>::max(); });
        runtime.start();
        wait_for([&] { return !runtime.observation().fault.empty(); });
        require(!runtime.observation().running, "Execution fault stops owner thread");
        runtime.call([](Session& s) { s.restart(); });
        runtime.start(25);
        wait_for([&] { return runtime.observation().cpu.cycles > 0; });
        runtime.pause();
        require(runtime.observation().fault.empty(), "Restart after execution fault");
        std::cerr << "Independent runtime checks passed; concurrent clients\n";
        concurrent_clients(rom);
        std::cerr << "Concurrent clients passed; linked runtimes\n";
        linked_runtimes(rom);
        std::cout << "Runtime ownership, pacing, barriers and asynchronous command tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

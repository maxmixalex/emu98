#include "emu98/runtime.hpp"

#include <atomic>
#include <chrono>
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
void wait_for(const std::function<bool()>& predicate) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    while (!predicate()) {
        require(std::chrono::steady_clock::now() < end, "Runtime progress timeout");
        std::this_thread::sleep_for(1ms);
    }
}
} // namespace
int main() {
    try {
        const auto rom = fixture();
        SessionRuntime runtime{Session(std::make_unique<Machine>(rom))};
        SessionRuntime independent{Session(std::make_unique<Machine>(rom))};
        runtime.call([](Session& s) { s.machine().add_breakpoint(0xa0000004); });
        runtime.start();
        wait_for([&] { return runtime.observation().breakpoint; });
        auto stopped = runtime.observation();
        require(!stopped.running && stopped.cpu.r[0] == 5 && stopped.cpu.cycles == 2,
                "Owner thread breakpoint stop");
        runtime.call([](Session& s) { s.machine().clear_breakpoint(); });
        runtime.start(400);
        wait_for([&] { return runtime.observation().cpu.cycles > 10'000; });
        runtime.pause();
        const auto cycles = runtime.observation().cpu.cycles;
        std::this_thread::sleep_for(25ms);
        require(runtime.observation().cpu.cycles == cycles, "Pause is a barrier");
        require(independent.observation().cpu.cycles == 0, "Independent runtime");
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
        bool refused = false;
        try {
            runtime.call([](Session& s) { s.export_storage("TEST.G1A"); });
        } catch (const Fault&) {
            refused = true;
        }
        require(refused && runtime.observation().cpu.cycles == cycles + 2,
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
        std::cout << "Runtime ownership, pacing, barriers and asynchronous command tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

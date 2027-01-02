#pragma once
#include "emu98/session.hpp"
#include <atomic>
#include <condition_variable>
#include <mutex>

namespace emu98 {
// The owner serializes each call. Live desktops dispatch onto SessionRuntime,
// while a CLI or a disposable fork can call the same operations directly.
using SessionOperation = std::function<void(Session&)>;
using SessionAccess = std::function<void(const SessionOperation&)>;

class Duration {
  public:
    explicit Duration(u64 nanoseconds);
    u64 nanoseconds() const noexcept {
        return ns_;
    }

  private:
    u64 ns_;
};
// One clock per script (or agent connection). Carry fractional cycles across
// waits without converting the absolute simulated clock to floating point.
class AutomationClock {
  public:
    u64 advance(Duration, u64 cycles_per_second);

  private:
    u64 fraction_ = 0;
};

struct ScreenCapture {
    DisplayLayout layout;
    std::vector<u8> data;
    u32 pixel(unsigned x, unsigned y) const;
    std::string hash() const;
};

struct Automation {
    static void key(Session&, std::string_view name, std::string_view action);
    static void run(Session&, u64 cycles);
    // An empty key span advances time without pressing any keys.
    static void hold(Session&, std::span<const std::string> keys, Duration, AutomationClock&);
    static void tap(Session&, std::string_view key);
    static u64 tap_cycles(const Session&, std::string_view name);
    static std::vector<std::string_view> keys(const Session&);
    static bool has_key(const Session&, std::string_view name);
    static std::vector<u8> read_bytes(const Session&, u32 address, std::size_t count);
    static void write_bytes(Session&, u32 address, std::span<const u8>);
    static u32 read(const Session&, u32 address, unsigned width);
    static void write(Session&, u32 address, unsigned width, u32 value);
    static std::span<const std::string_view> registers(const Session&);
    static u32 reg(const Session&, std::string_view name);
    static ScreenCapture capture(const Session&);
    static u32 pixel(const Session&, unsigned x, unsigned y);
    static std::string screen_hash(const Session&);
    static std::string_view model(const Session&);
    static std::string_view architecture(const Session&);
    static std::string_view series(const Session&);
    static bool is_on(const Session&);
};
struct ScriptLimits {
    u64 cycles = 10'000'000'000ULL;
    u64 instructions = 10'000'000;
    u64 memory_bytes = 16 * 1024 * 1024;
    u64 output_bytes = 65536;
};
struct ScriptDialog {
    bool confirm;
    std::string text, title;
};
struct ScriptControl {
    // Configure before launching the worker. No UI callbacks run on its thread.
    ScriptLimits limits{};
    bool interactive = false;
    std::atomic<unsigned> line{};
    std::atomic<bool> stopped{}, paused{};
    void pause(bool on);
    void stop();
    void checkpoint();
    void append(std::string_view text);
    std::string output() const;
    bool dialog(ScriptDialog);
    std::optional<ScriptDialog> take_dialog();
    void reply(bool accepted);

  private:
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::string output_;
    std::optional<ScriptDialog> dialog_;
    std::optional<bool> answer_;
};
struct ScriptResult {
    bool success = false;
    bool cancelled = false;
    unsigned line = 0;
    std::string output, error;
};
inline constexpr std::size_t script_size_limit = 1024 * 1024;
ScriptResult execute_lua(const SessionAccess&, std::string_view source, bool isolated,
                         ScriptControl& control);
ScriptResult execute_lua(Session&, std::string_view source, bool isolated,
                         ScriptLimits limits = {});
} // namespace emu98

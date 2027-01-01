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
struct Automation {
    static void key(Session&, std::string_view name, std::string_view action);
    static void run(Session&, u64 cycles);
    // An empty key span advances time without pressing any keys.
    static void hold(Session&, std::span<const std::string> keys, std::string_view duration);
    static u32 read(const Session&, u32 address, unsigned width);
    static void write(Session&, u32 address, unsigned width, u32 value);
    static u32 reg(const Session&, std::string_view name);
    static bool pixel(const Session&, unsigned x, unsigned y);
    static std::string screen_hash(const Session&);
    static std::string_view series(const Session&);
    static bool is_on(const Session&);
};
struct ScriptControl {
    std::atomic<unsigned> line{};
    std::atomic<bool> stopped{}, paused{};
    void pause(bool on);
    void stop();
    void checkpoint();
    void append(std::string_view text);
    std::string output() const;

  private:
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::string output_;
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
ScriptResult execute_lua(Session&, std::string_view source, bool isolated);
} // namespace emu98

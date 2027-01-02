#include "emu98/automation.hpp"
#include "emu98/debug_tools.hpp"
#include "emu98/keymap.hpp"
#include <cmath>
#include <utility>
#include "emu98/storage.hpp"
#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cctype>
#include <set>
#include <lauxlib.h>
#include <lualib.h>

namespace emu98 {
namespace {
std::string normalized_key(std::string_view s) {
    if (s.empty() || s.size() > 64)
        throw Fault("Invalid key name");
    std::string key(s);
    for (auto& c : key)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return key;
}

constexpr u64 max_ns = INT64_MAX;
} // namespace
Duration::Duration(u64 ns) : ns_(ns) {
    if (ns > max_ns)
        throw Fault("Duration exceeds 2^63-1 nanoseconds");
}
u64 AutomationClock::advance(Duration elapsed, u64 rate) {
    constexpr u64 billion = 1'000'000'000;
    const u64 seconds = elapsed.nanoseconds() / billion;
    const u64 remainder = elapsed.nanoseconds() % billion;
    if (!rate || rate > UINT64_MAX / billion)
        throw Fault("Unsupported model clock");
    const auto scaled = remainder * rate + fraction_;
    const auto carry = scaled / billion;
    if (seconds > (UINT64_MAX - carry) / rate)
        throw Fault("Duration exceeds model cycle range");
    fraction_ = scaled % billion;
    return seconds * rate + carry;
}
void Automation::run(Session& s, u64 cycles) {
    s.run(cycles);
}
void Automation::key(Session& s, std::string_view key, std::string_view action) {
    s.machine().key(key, action);
}
std::string_view Automation::model(const Session& s) {
    return s.machine().board == BoardVariant::fd10_pro ? "fx-fd10-pro" : s.machine().profile.id;
}
std::string_view Automation::architecture(const Session& s) {
    switch (s.machine().profile.architecture) {
    case CpuArchitecture::sh3:
        return "sh3";
    case CpuArchitecture::sh4a:
        return "sh4a";
    }
    throw Fault("Unsupported processor architecture");
}
std::span<const std::string_view> Automation::registers(const Session& s) {
    static constexpr std::string_view sh[] = {
        "r0",  "r1",  "r2",  "r3", "r4", "r5", "r6",  "r7",  "r8",  "r9",  "r10",  "r11", "r12",
        "r13", "r14", "r15", "pc", "pr", "sr", "gbr", "vbr", "spc", "ssr", "mach", "macl"};
    switch (s.machine().profile.architecture) {
    case CpuArchitecture::sh3:
    case CpuArchitecture::sh4a:
        return sh;
    }
    throw Fault("Unsupported processor architecture");
}
u32 Automation::reg(const Session& s, std::string_view name) {
    if (name.size() > 5)
        throw Fault("Unknown CPU register");
    std::string upper(name);
    for (auto& c : upper)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return cpu_register(s.machine().cpu, upper);
}
std::vector<std::string_view> Automation::keys(const Session& s) {
    std::vector<std::string_view> result;
    for (const auto& key : key_bindings(model(s)))
        result.push_back(key.name);
    return result;
}
bool Automation::has_key(const Session& s, std::string_view name) {
    if (name.empty() || name.size() > 64)
        return false;
    const auto all = key_bindings(model(s));
    return std::ranges::find(all, normalized_key(name), &KeyBinding::name) != all.end();
}
u64 Automation::tap_cycles(const Session& s, std::string_view name) {
    const auto key = normalized_key(name);
    const auto count = s.machine().profile.tap_cycles();
    if (has_key(s, key))
        return count;
    if (s.machine().board != BoardVariant::fd10_pro && key.size() == 1 && key[0] >= 'A' &&
        key[0] <= 'Z')
        return 2 * count;
    throw Fault("Unknown key: " + key);
}
std::vector<u8> Automation::read_bytes(const Session& s, u32 address, std::size_t count) {
    return s.read_array(address, count);
}
void Automation::write_bytes(Session& s, u32 address, std::span<const u8> data) {
    s.machine().debug_write_array(address, data);
}
u32 Automation::read(const Session& s, u32 address, unsigned width) {
    if (width != 1 && width != 2 && width != 4)
        throw Fault("Expected a width of 1, 2 or 4 bytes");
    u32 value = 0;
    auto bytes = read_bytes(s, address, width);
    if (!s.machine().profile.big_endian)
        std::ranges::reverse(bytes);
    for (auto b : bytes)
        value = (value << 8) | b;
    return value;
}
void Automation::write(Session& s, u32 address, unsigned width, u32 value) {
    if ((width != 1 && width != 2 && width != 4) || (width < 4 && value >= (1u << (8 * width))))
        throw Fault("Value does not fit the requested width");
    std::array<u8, 4> bytes{};
    for (unsigned i = 0; i < width; ++i)
        bytes[s.machine().profile.big_endian ? width - i - 1 : i] = u8(value >> (8 * i));
    write_bytes(s, address, std::span(bytes).first(width));
}
namespace {
u32 sample(const DisplayLayout& layout, std::span<const u8> bytes, unsigned x, unsigned y) {
    if (x >= layout.width || y >= layout.height)
        throw Fault("Pixel coordinates outside the screen");
    switch (layout.format) {
    case PixelFormat::mono1_msb: {
        const auto offset = std::size_t(y) * layout.stride + x / 8;
        if (offset >= bytes.size())
            throw Fault("Invalid screen layout");
        return (bytes[offset] >> (7 - x % 8)) & 1u;
    }
    }
    throw Fault("Unsupported screen format");
}
} // namespace
u32 ScreenCapture::pixel(unsigned x, unsigned y) const {
    return sample(layout, data, x, y);
}
std::string ScreenCapture::hash() const {
    return sha256(data);
}
ScreenCapture Automation::capture(const Session& s) {
    const auto layout = s.machine().profile.display;
    const auto pixels = s.machine().visible_lcd();
    if (pixels.size() != std::size_t(layout.stride) * layout.height)
        throw Fault("Invalid screen layout");
    return {layout, {pixels.begin(), pixels.end()}};
}
u32 Automation::pixel(const Session& s, unsigned x, unsigned y) {
    return sample(s.machine().profile.display, s.machine().visible_lcd(), x, y);
}
std::string Automation::screen_hash(const Session& s) {
    return sha256(s.machine().visible_lcd());
}
std::string_view Automation::series(const Session& s) {
    return s.machine().profile.series;
}
bool Automation::is_on(const Session& s) {
    return s.machine().lcd_display_enabled() && !s.machine().deep_standby();
}
void ScriptControl::pause(bool on) {
    {
        std::lock_guard lock(mutex_);
        paused = on && !stopped;
    }
    wake_.notify_all();
}
void ScriptControl::stop() {
    stopped = true;
    pause(false);
}
void ScriptControl::checkpoint() {
    if (paused) {
        std::unique_lock lock(mutex_);
        wake_.wait(lock, [&] { return !paused || stopped; });
    }
    if (stopped)
        throw Fault("Script stopped");
}
void ScriptControl::append(std::string_view text) {
    std::lock_guard lock(mutex_);
    if (text.size() > limits.output_bytes - output_.size())
        throw Fault("Script output budget exceeded");
    output_.append(text);
}
std::string ScriptControl::output() const {
    std::lock_guard lock(mutex_);
    return output_;
}
bool ScriptControl::dialog(ScriptDialog request) {
    if (!interactive) {
        if (!request.confirm) {
            append(request.text);
            append("\n");
        }
        return false;
    }
    std::unique_lock lock(mutex_);
    answer_.reset();
    dialog_.emplace(std::move(request));
    wake_.wait(lock, [&] { return stopped || (answer_.has_value() && !paused); });
    dialog_.reset();
    if (stopped)
        throw Fault("Script stopped");
    return *answer_;
}
std::optional<ScriptDialog> ScriptControl::take_dialog() {
    std::lock_guard lock(mutex_);
    if (stopped || paused)
        return {};
    return std::exchange(dialog_, std::nullopt);
}
void ScriptControl::reply(bool accepted) {
    {
        std::lock_guard lock(mutex_);
        answer_ = accepted;
    }
    wake_.notify_all();
}
namespace {
struct Job {
    const SessionAccess& access;
    ScriptControl& control;
    bool isolated;
    std::size_t allocated = 0;
    u64 remaining = control.limits.cycles;
    u64 ticks = control.limits.instructions;
    AutomationClock clock{};
    std::optional<std::string> version{};
    std::set<std::string> held{};
    bool tapping = false;
    void advance(u64 n) {
        if (n > remaining)
            throw Fault("Script cycle budget exceeded");
        remaining -= n;
        while (n) {
            control.checkpoint();
            const auto chunk = std::min<u64>(n, 100000);
            u64 elapsed = 0;
            access([&](Session& s) {
                const auto start = s.machine().cpu.cycles;
                Automation::run(s, chunk);
                elapsed = s.machine().cpu.cycles - start;
                if (elapsed < chunk)
                    throw Fault("Execution stopped at a breakpoint");
            });
            // An atomic delay slot can cross a chunk boundary. Charge it once,
            // regardless of where a pause check happened to split the run.
            if (elapsed > n)
                remaining -= std::min(remaining, elapsed - n);
            n -= std::min(n, elapsed);
        }
    }
    u64 rate() const {
        u64 ips = 0;
        access([&](Session& s) { ips = s.machine().profile.model_ips; });
        return ips;
    }
    void press(const std::string& name) {
        if (!held.insert(name).second)
            throw Fault("Key already held: " + name);
        try {
            access([&](Session& s) { Automation::key(s, name, "press"); });
        } catch (...) {
            held.erase(name);
            throw;
        }
    }
    void release(const std::string& name) {
        if (!held.contains(name))
            throw Fault("Key not held: " + name);
        access([&](Session& s) { Automation::key(s, name, "release"); });
        held.erase(name);
    }
    void tap(const std::string& name) {
        u64 count = 0;
        access([&](Session& s) {
            count = Automation::tap_cycles(s, name);
            if (count > remaining)
                throw Fault("Script cycle budget exceeded");
            Automation::key(s, name, "tap");
        });
        tapping = true;
        try {
            advance(count);
        } catch (...) {
            cleanup();
            throw;
        }
        tapping = false;
    }
    void hold(std::span<const std::string> keys, Duration elapsed) {
        if (keys.size() > 64)
            throw Fault("Expected at most 64 keys");
        size_t count = 0;
        try {
            for (const auto& k : keys) {
                press(k);
                ++count;
            }
            auto next = clock;
            advance(next.advance(elapsed, rate()));
            clock = next;
        } catch (...) {
            while (count)
                release(keys[--count]);
            throw;
        }
        while (count)
            release(keys[--count]);
    }
    void cleanup() {
        if (tapping) {
            access([](Session& s) { Automation::key(s, "", "release-all"); });
            tapping = false;
            held.clear();
        } else
            while (!held.empty())
                release(*held.begin());
    }
};
void* allocate(void* opaque, void* ptr, std::size_t old, std::size_t size) {
    auto& used = static_cast<Job*>(opaque)->allocated;
    const auto base = used - (ptr ? old : 0);
    if (size == 0) {
        std::free(ptr);
        used = base;
        return nullptr;
    }
    if (size > static_cast<Job*>(opaque)->control.limits.memory_bytes - base)
        return nullptr;
    auto* result = std::realloc(ptr, size);
    if (result)
        used = base + size;
    return result;
}
Job& job(lua_State* l) {
    return **static_cast<Job**>(lua_getextraspace(l));
}
void hook(lua_State* l, lua_Debug* ar) {
    auto& j = job(l);
    if (ar->event == LUA_HOOKLINE) {
        j.control.line = unsigned(std::max(0, ar->currentline));
        return;
    }
    // Yield out of the top-level resume. A Lua pcall cannot catch cancellation.
    if (j.ticks && !j.control.stopped) {
        --j.ticks;
        try {
            j.control.checkpoint();
            return;
        } catch (const Fault&) {
        }
    }
    if (lua_isyieldable(l))
        lua_yield(l, 0);
    else
        luaL_error(l, "Script interrupted");
}
std::string_view str(lua_State* l, int i) {
    luaL_checktype(l, i, LUA_TSTRING);
    size_t len = 0;
    auto* data = lua_tolstring(l, i, &len);
    return {data, len};
}
u64 integer(lua_State* l, int i, u64 max) {
    if (!lua_isinteger(l, i) || u64(lua_tointeger(l, i)) > max)
        luaL_argerror(l, i, "integer out of range");
    return u64(lua_tointeger(l, i));
}
std::string key_name(lua_State* l, int i) {
    return normalized_key(str(l, i));
}
template <int (*Fn)(lua_State*)> int guarded(lua_State* l) {
    try {
        job(l).control.checkpoint();
        return Fn(l);
    } catch (const std::exception& e) {
        return luaL_error(l, "%s", e.what());
    }
}
int readonly(lua_State* l);
void readonly_view(lua_State* l);
void raw_field(lua_State* l, const char* key);
void push_text(lua_State* l, std::string_view text) {
    lua_pushlstring(l, text.data(), text.size());
}
constexpr const char* duration_type = "Duration";
Duration duration(lua_State* l, int i) {
    return *static_cast<Duration*>(luaL_checkudata(l, i, duration_type));
}
int push_duration(lua_State* l, u64 ns) {
    new (lua_newuserdatauv(l, sizeof(Duration), 0)) Duration(ns);
    luaL_setmetatable(l, duration_type);
    return 1;
}
u64 scaled(lua_State* l, int i, u64 ns, bool divide = false) {
    luaL_checktype(l, i, LUA_TNUMBER);
    if (lua_isinteger(l, i)) {
        const auto factor = integer(l, i, LUA_MAXINTEGER);
        if (divide) {
            if (!factor)
                throw Fault("Cannot divide Duration by zero");
            return ns / factor + u64(ns % factor >= (factor + 1) / 2);
        }
        if (factor && ns > max_ns / factor)
            throw Fault("Duration overflow");
        return ns * factor;
    }
    const auto factor = lua_tonumber(l, i);
    if (!std::isfinite(factor) || factor < 0 || (divide && factor == 0))
        throw Fault("Invalid Duration scalar");
    if (factor == 1)
        return ns;
    const auto result = std::round(divide ? double(ns) / factor : double(ns) * factor);
    if (result >= 0x1p63)
        throw Fault("Duration overflow");
    return u64(result);
}
template <u64 Unit> int make_duration(lua_State* l) {
    return push_duration(l, scaled(l, 1, Unit));
}
template <char Op> int arithmetic(lua_State* l) {
    if constexpr (Op == '*') {
        const bool left = lua_type(l, 1) == LUA_TNUMBER;
        return push_duration(l, scaled(l, left ? 1 : 2, duration(l, left ? 2 : 1).nanoseconds()));
    } else if constexpr (Op == '/') {
        return push_duration(l, scaled(l, 2, duration(l, 1).nanoseconds(), true));
    } else {
        const auto a = duration(l, 1).nanoseconds();
        const auto b = duration(l, 2).nanoseconds();
        if constexpr (Op == '+') {
            return push_duration(l, a + b);
        } else if constexpr (Op == '-') {
            if (b > a)
                throw Fault("Duration cannot be negative");
            return push_duration(l, a - b);
        } else {
            lua_pushboolean(l, Op == '=' ? a == b : Op == '<' ? a < b : a <= b);
            return 1;
        }
    }
}
int duration_field(lua_State* l) {
    if (str(l, 2) != "nanoseconds")
        return 0;
    lua_pushinteger(l, lua_Integer(duration(l, 1).nanoseconds()));
    return 1;
}
int duration_text(lua_State* l) {
    lua_pushfstring(l, "%Ins", lua_Integer(duration(l, 1).nanoseconds()));
    return 1;
}
void install_duration(lua_State* l) {
    const luaL_Reg methods[] = {{"__index", guarded<duration_field>},
                                {"__newindex", readonly},
                                {"__tostring", guarded<duration_text>},
                                {"__add", guarded<arithmetic<'+'>>},
                                {"__sub", guarded<arithmetic<'-'>>},
                                {"__mul", guarded<arithmetic<'*'>>},
                                {"__div", guarded<arithmetic<'/'>>},
                                {"__eq", guarded<arithmetic<'='>>},
                                {"__lt", guarded<arithmetic<'<'>>},
                                {"__le", guarded<arithmetic<'l'>>},
                                {nullptr, nullptr}};
    luaL_newmetatable(l, duration_type);
    luaL_setfuncs(l, methods, 0);
    lua_pushboolean(l, 0);
    lua_setfield(l, -2, "__metatable");
    lua_pop(l, 1);
    const luaL_Reg units[] = {{"ns", guarded<make_duration<1>>},
                              {"us", guarded<make_duration<1000>>},
                              {"ms", guarded<make_duration<1'000'000>>},
                              {"s", guarded<make_duration<1'000'000'000>>},
                              {"min", guarded<make_duration<60'000'000'000>>},
                              {nullptr, nullptr}};
    luaL_newlib(l, units);
    readonly_view(l);
    lua_setglobal(l, "duration");
}
template <bool Confirm> int dialog(lua_State* l) {
    const auto text = str(l, 1), title = lua_isnoneornil(l, 2) ? std::string_view{} : str(l, 2);
    if (text.empty() || text.size() > 4096 || title.size() > 256 ||
        text.find('\0') != std::string_view::npos || title.find('\0') != std::string_view::npos)
        throw Fault(
            "Dialog requires 1..4096 bytes of text and a title of at most 256 bytes without NUL");
    const bool accepted = job(l).control.dialog({Confirm, std::string(text), std::string(title)});
    if constexpr (Confirm)
        lua_pushboolean(l, accepted);
    return Confirm ? 1 : 0;
}
int tap(lua_State* l) {
    job(l).tap(key_name(l, 1));
    return 0;
}
int press(lua_State* l) {
    job(l).press(key_name(l, 1));
    return 0;
}
int release(lua_State* l) {
    job(l).release(key_name(l, 1));
    return 0;
}
int hold(lua_State* l) {
    auto& j = job(l);
    const auto elapsed = duration(l, 2);
    std::vector<std::string> keys;
    if (lua_istable(l, 1)) {
        const auto n = lua_rawlen(l, 1);
        if (!n || n > 64)
            throw Fault("Expected 1..64 keys");
        // rawlen can stop before an extra key beyond a hole. Reject stray
        // indices and named entries before pressing any part of the chord.
        lua_pushnil(l);
        while (lua_next(l, 1)) {
            if (!lua_isinteger(l, -2) || lua_tointeger(l, -2) < 1 || u64(lua_tointeger(l, -2)) > n)
                throw Fault("Expected a dense sequence of key names");
            lua_pop(l, 1);
        }
        for (size_t i = 1; i <= n; i++) {
            lua_rawgeti(l, 1, lua_Integer(i));
            keys.push_back(key_name(l, -1));
            lua_pop(l, 1);
        }
    } else
        keys.push_back(key_name(l, 1));
    j.hold(keys, elapsed);
    return 0;
}
int wait_duration(lua_State* l) {
    job(l).hold({}, duration(l, 1));
    return 0;
}
int run(lua_State* l) {
    job(l).advance(integer(l, 1, LUA_MAXINTEGER));
    return 0;
}
int restart(lua_State* l) {
    auto& j = job(l);
    j.cleanup();
    j.clock = {};
    j.access([](Session& s) {
        s.restart();
        s.machine().enable_gpio_keys();
    });
    return 0;
}
int output(lua_State* l) {
    const int n = lua_gettop(l);
    for (int i = 1; i <= n; i++) {
        if (i > 1)
            job(l).control.append("\t");
        size_t len = 0;
        auto* bytes = luaL_tolstring(l, i, &len);
        job(l).control.append({bytes, len});
        lua_pop(l, 1);
    }
    job(l).control.append("\n");
    return 0;
}
template <unsigned Width> int read_memory(lua_State* l) {
    const auto addr = u32(integer(l, 1, UINT32_MAX));
    u32 v = 0;
    job(l).access([&](Session& s) { v = Automation::read(s, addr, Width); });
    lua_pushinteger(l, v);
    return 1;
}
template <unsigned Width> int write_memory(lua_State* l) {
    const auto addr = u32(integer(l, 1, UINT32_MAX)), v = u32(integer(l, 2, UINT32_MAX));
    job(l).access([&](Session& s) { Automation::write(s, addr, Width, v); });
    return 0;
}
int read_bytes(lua_State* l) {
    const auto address = u32(integer(l, 1, UINT32_MAX)), count = u32(integer(l, 2, 4096));
    std::vector<u8> bytes;
    job(l).access([&](Session& s) { bytes = Automation::read_bytes(s, address, count); });
    lua_pushlstring(l, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}
int write_bytes(lua_State* l) {
    const auto address = u32(integer(l, 1, UINT32_MAX));
    const auto bytes = str(l, 2);
    job(l).access([&](Session& s) {
        Automation::write_bytes(s, address,
                                {reinterpret_cast<const u8*>(bytes.data()), bytes.size()});
    });
    return 0;
}
int screen_pixel(lua_State* l) {
    const auto x = unsigned(integer(l, 1, UINT32_MAX)), y = unsigned(integer(l, 2, UINT32_MAX));
    u32 sample = 0;
    job(l).access([&](Session& s) { sample = Automation::pixel(s, x, y); });
    lua_pushinteger(l, sample);
    return 1;
}
void screen_layout(lua_State* l, const DisplayLayout& layout) {
    lua_pushinteger(l, layout.width);
    lua_setfield(l, -2, "width");
    lua_pushinteger(l, layout.height);
    lua_setfield(l, -2, "height");
    lua_pushinteger(l, layout.stride);
    lua_setfield(l, -2, "stride");
    push_text(l, layout.format_name());
    lua_setfield(l, -2, "format");
}
int captured_pixel(lua_State* l) {
    const auto x = unsigned(integer(l, 1, UINT32_MAX)), y = unsigned(integer(l, 2, UINT32_MAX));
    const auto data = str(l, lua_upvalueindex(1));
    const auto* layout = static_cast<const DisplayLayout*>(lua_touserdata(l, lua_upvalueindex(2)));
    const auto* start = reinterpret_cast<const u8*>(data.data());
    lua_pushinteger(l, sample(*layout, {start, data.size()}, x, y));
    return 1;
}
int captured_hash(lua_State* l) {
    lua_pushvalue(l, lua_upvalueindex(1));
    return 1;
}
int capture(lua_State* l) {
    ScreenCapture frame;
    job(l).access([&](Session& s) { frame = Automation::capture(s); });
    lua_newtable(l);
    screen_layout(l, frame.layout);
    lua_pushlstring(l, reinterpret_cast<const char*>(frame.data.data()), frame.data.size());
    lua_pushvalue(l, -1);
    lua_setfield(l, -3, "data");
    new (lua_newuserdatauv(l, sizeof(DisplayLayout), 0)) DisplayLayout(frame.layout);
    lua_pushcclosure(l, guarded<captured_pixel>, 2);
    lua_setfield(l, -2, "pixel");
    push_text(l, frame.hash());
    lua_pushcclosure(l, captured_hash, 1);
    lua_setfield(l, -2, "hash");
    readonly_view(l);
    return 1;
}
int screen_hash(lua_State* l) {
    std::string hash;
    job(l).access([&](Session& s) { hash = Automation::screen_hash(s); });
    lua_pushlstring(l, hash.data(), hash.size());
    return 1;
}
int names(lua_State* l, std::span<const std::string_view> fields) {
    lua_createtable(l, int(fields.size()), 0);
    lua_Integer pos = 0;
    for (auto name : fields) {
        push_text(l, name);
        lua_rawseti(l, -2, ++pos);
    }
    return 1;
}
int registers(lua_State* l) {
    std::span<const std::string_view> fields;
    job(l).access([&](Session& s) { fields = Automation::registers(s); });
    return names(l, fields);
}
int keys(lua_State* l) {
    std::vector<std::string_view> fields;
    job(l).access([&](Session& s) { fields = Automation::keys(s); });
    return names(l, fields);
}
int has_key(lua_State* l) {
    const auto name = str(l, 1);
    bool present = false;
    job(l).access([&](Session& s) { present = Automation::has_key(s, name); });
    lua_pushboolean(l, present);
    return 1;
}
int tap_cycles(lua_State* l) {
    const auto name = str(l, 1);
    u64 count = 0;
    job(l).access([&](Session& s) { count = Automation::tap_cycles(s, name); });
    lua_pushinteger(l, lua_Integer(count));
    return 1;
}
template <int Index> int cpu_field(lua_State* l) {
    auto name = str(l, Index);
    u32 value = 0;
    job(l).access([&](Session& s) { value = Automation::reg(s, name); });
    lua_pushinteger(l, value);
    return 1;
}
int calc_field(lua_State* l) {
    if (str(l, 2) != "isOn")
        return 0;
    bool on = false;
    job(l).access([&](Session& s) { on = Automation::is_on(s); });
    lua_pushboolean(l, on);
    return 1;
}
int rom_field(lua_State* l) {
    if (str(l, 2) != "version")
        return 0;
    auto& j = job(l);
    if (!j.version)
        j.access([&](Session& s) { j.version = s.baseline_identity().os_version; });
    push_text(l, *j.version);
    return 1;
}
int emu_field(lua_State* l) {
    if (str(l, 2) == "isolated") {
        lua_pushboolean(l, job(l).isolated);
        return 1;
    }
    if (str(l, 2) != "cycles")
        return 0;
    u64 cycles = 0;
    job(l).access([&](Session& s) { cycles = s.machine().cpu.cycles; });
    lua_pushinteger(l, lua_Integer(cycles));
    return 1;
}
int readonly(lua_State* l) {
    return luaL_error(l, "Read-only host property");
}
void object(lua_State* l, lua_CFunction index) {
    lua_newtable(l);
    lua_newtable(l);
    lua_pushcfunction(l, index);
    lua_setfield(l, -2, "__index");
    lua_pushcfunction(l, readonly);
    lua_setfield(l, -2, "__newindex");
    lua_pushboolean(l, 0);
    lua_setfield(l, -2, "__metatable");
    lua_setmetatable(l, -2);
}
// __newindex alone cannot intercept writes to existing fields. Keep those
// fields on the backing table and export a read-only view.
void readonly_view(lua_State* l) {
    lua_newtable(l);
    lua_newtable(l);
    lua_pushvalue(l, -3);
    lua_setfield(l, -2, "__index");
    lua_pushcfunction(l, readonly);
    lua_setfield(l, -2, "__newindex");
    lua_pushboolean(l, 0);
    lua_setfield(l, -2, "__metatable");
    lua_setmetatable(l, -2);
    lua_remove(l, -2);
}
void raw_field(lua_State* l, const char* key) {
    lua_pushstring(l, key);
    lua_insert(l, -2);
    lua_rawset(l, -3);
}
int initialize(lua_State* l) {
    for (auto lib : std::initializer_list<luaL_Reg>{{"_G", luaopen_base},
                                                    {"math", luaopen_math},
                                                    {"string", luaopen_string},
                                                    {"table", luaopen_table},
                                                    {"utf8", luaopen_utf8}}) {
        luaL_requiref(l, lib.name, lib.func, 1);
        lua_pop(l, 1);
    }
    for (auto* name :
         {"loadfile", "dofile", "load", "collectgarbage", "warn", "setmetatable", "rawset"}) {
        lua_pushnil(l);
        lua_setglobal(l, name);
    }
    lua_getglobal(l, "string");
    lua_pushnil(l);
    lua_setfield(l, -2, "dump");
    lua_pop(l, 1);
    const luaL_Reg globals[] = {{"tap", guarded<tap>},
                                {"hold", guarded<hold>},
                                {"wait", guarded<wait_duration>},
                                {"press", guarded<press>},
                                {"confirm", guarded<dialog<true>>},
                                {"message", guarded<dialog<false>>},
                                {"release", guarded<release>},
                                {"run", guarded<run>},
                                {"print", guarded<output>},
                                {nullptr, nullptr}};
    lua_pushglobaltable(l);
    luaL_setfuncs(l, globals, 0);
    lua_pop(l, 1);
    object(l, guarded<emu_field>);

    lua_pushcfunction(l, guarded<restart>);
    raw_field(l, "restart");
    readonly_view(l);
    lua_setglobal(l, "emu");
    install_duration(l);
    MachineProfile profile{};
    std::string_view model, architecture;
    job(l).access([&](Session& s) {
        profile = s.machine().profile;
        model = Automation::model(s);
        architecture = Automation::architecture(s);
    });
    object(l, guarded<calc_field>);
    push_text(l, model);
    raw_field(l, "model");
    object(l, guarded<cpu_field<2>>);
    push_text(l, architecture);
    raw_field(l, "architecture");
    push_text(l, profile.soc);
    raw_field(l, "model");
    lua_pushinteger(l, lua_Integer(profile.model_ips));
    raw_field(l, "frequency");
    lua_pushcfunction(l, guarded<cpu_field<1>>);
    raw_field(l, "register");
    lua_pushcfunction(l, guarded<registers>);
    raw_field(l, "registers");
    readonly_view(l);
    raw_field(l, "cpu");
    object(l, guarded<rom_field>);
    push_text(l, profile.series);
    raw_field(l, "series");
    readonly_view(l);
    raw_field(l, "rom");
    const luaL_Reg keyboard[] = {{"keys", guarded<keys>},
                                 {"hasKey", guarded<has_key>},
                                 {"tapCycles", guarded<tap_cycles>},
                                 {nullptr, nullptr}};
    luaL_newlib(l, keyboard);
    readonly_view(l);
    raw_field(l, "keyboard");
    const luaL_Reg memory[] = {{"read", guarded<read_bytes>},
                               {"write", guarded<write_bytes>},
                               {"read8", guarded<read_memory<1>>},
                               {"read16", guarded<read_memory<2>>},
                               {"read32", guarded<read_memory<4>>},
                               {"write8", guarded<write_memory<1>>},
                               {"write16", guarded<write_memory<2>>},
                               {"write32", guarded<write_memory<4>>},
                               {nullptr, nullptr}};
    luaL_newlib(l, memory);
    lua_pushstring(l, profile.big_endian ? "big" : "little");
    lua_setfield(l, -2, "byteOrder");
    readonly_view(l);
    raw_field(l, "memory");
    const luaL_Reg screen[] = {{"pixel", guarded<screen_pixel>},
                               {"hash", guarded<screen_hash>},
                               {"capture", guarded<capture>},
                               {nullptr, nullptr}};
    luaL_newlib(l, screen);
    screen_layout(l, profile.display);
    readonly_view(l);
    raw_field(l, "screen");
    readonly_view(l);
    lua_setglobal(l, "calc");
    return 0;
}
} // namespace

void Automation::hold(Session& s, std::span<const std::string> keys, Duration duration,
                      AutomationClock& clock) {
    ScriptControl control;
    SessionAccess access = [&](const SessionOperation& op) { op(s); };
    Job j{access, control, false};
    j.clock = clock;
    std::vector<std::string> names;
    for (const auto& k : keys)
        names.push_back(normalized_key(k));
    j.hold(names, duration);
    clock = j.clock;
}
void Automation::tap(Session& s, std::string_view key) {
    ScriptControl control;
    SessionAccess access = [&](const SessionOperation& op) { op(s); };
    Job j{access, control, false};
    j.tap(normalized_key(key));
}
ScriptResult execute_lua(const SessionAccess& owner, std::string_view source, bool isolated,
                         ScriptControl& control) {
    ScriptResult result;
    try {
        control.checkpoint();
        if (control.limits.memory_bytes < 65536)
            throw Fault("Lua memory budget must be at least 64 KiB");
        if (source.size() > script_size_limit)
            throw Fault("Script exceeds 1 MiB");
        if (source.starts_with("\xef\xbb\xbf"))
            source.remove_prefix(3);
        std::optional<Session> copy;
        if (isolated)
            owner([&](Session& s) { copy.emplace(s.fork()); });
        SessionAccess access =
            isolated ? SessionAccess([&](const SessionOperation& op) { op(*copy); }) : owner;
        Job j{access, control, isolated};
        std::unique_ptr<lua_State, decltype(&lua_close)> state(lua_newstate(allocate, &j),
                                                               lua_close);
        auto* l = state.get();
        if (!l)
            throw Fault("Cannot create Lua state");
        *static_cast<Job**>(lua_getextraspace(l)) = &j;
        lua_pushcfunction(l, guarded<initialize>);
        auto status = lua_pcall(l, 0, 0, 0);
        if (status == LUA_OK)
            status = luaL_loadbufferx(l, source.data(), source.size(), "@script.lua", "t");
        if (status == LUA_OK) {
            lua_sethook(l, hook, LUA_MASKCOUNT | LUA_MASKLINE, 1);
            int results = 0;
            status = lua_resume(l, nullptr, 0, &results);
        }
        j.cleanup();
        control.checkpoint();
        if (status == LUA_YIELD || (!j.ticks && status != LUA_OK))
            throw Fault("Lua instruction budget exceeded");
        if (status != LUA_OK) {
            const auto* message = lua_tostring(l, -1);
            throw Fault(message ? message : "Lua error");
        }
        result.success = true;
    } catch (const std::exception& e) {
        result.error = e.what();
        result.cancelled = control.stopped;
    }
    result.line = control.line;
    if (!result.line && result.error.starts_with("script.lua:"))
        std::from_chars(result.error.data() + 11, result.error.data() + result.error.size(),
                        result.line);
    result.output = control.output();
    return result;
}
ScriptResult execute_lua(Session& s, std::string_view source, bool isolated, ScriptLimits limits) {
    ScriptControl control;
    control.limits = limits;
    return execute_lua([&](const SessionOperation& op) { op(s); }, source, isolated, control);
}
} // namespace emu98

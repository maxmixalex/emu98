#include "emu98/automation.hpp"
#include "emu98/debug_tools.hpp"
#include "emu98/storage.hpp"
#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cctype>
#include <set>
#include <lauxlib.h>
#include <lualib.h>

namespace emu98 {
void Automation::run(Session& s, u64 cycles) {
    s.run(cycles);
}
void Automation::key(Session& s, std::string_view key, std::string_view action) {
    s.machine().key(key, action);
}
u32 Automation::reg(const Session& s, std::string_view name) {
    std::string upper(name);
    for (auto& c : upper)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return cpu_register(s.machine().cpu, upper);
}
u32 Automation::read(const Session& s, u32 address, unsigned width) {
    if (width != 1 && width != 2 && width != 4)
        throw Fault("Expected a width of 1, 2 or 4 bytes");
    u32 value = 0;
    for (auto b : s.read_array(address, width))
        value = (value << 8) | b;
    return value;
}
void Automation::write(Session& s, u32 address, unsigned width, u32 value) {
    if ((width != 1 && width != 2 && width != 4) || (width < 4 && value >= (1u << (8 * width))))
        throw Fault("Value does not fit the requested width");
    std::array<u8, 4> bytes{};
    for (unsigned i = 0; i < width; ++i)
        bytes[width - i - 1] = u8(value >> (8 * i));
    s.machine().debug_write_array(address, std::span(bytes).first(width));
}
bool Automation::pixel(const Session& s, unsigned x, unsigned y) {
    if (x >= 128 || y >= 64)
        throw Fault("Pixel coordinates must be in 0..127 and 0..63");
    return (s.machine().visible_lcd()[y * 16 + x / 8] & (128u >> (x % 8))) != 0;
}
std::string Automation::screen_hash(const Session& s) {
    return sha256(s.machine().visible_lcd());
}
std::string_view Automation::series(const Session& s) {
    const auto id = s.machine().profile.id;
    return id == giii_sh4a_research.id                         ? "GIII"
           : id == fx_sh3_boot.id || id == fx_sh3_slim_boot.id ? "G"
                                                               : "GII";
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
    if (text.size() > 65536 - output_.size())
        throw Fault("Script output exceeds 64 KiB");
    output_.append(text);
}
std::string ScriptControl::output() const {
    std::lock_guard lock(mutex_);
    return output_;
}
namespace {
struct Job {
    const SessionAccess& access;
    ScriptControl& control;
    bool isolated;
    std::size_t allocated = 0;
    u64 remaining = 10'000'000'000ULL;
    unsigned ticks = 10000;
    std::set<std::string> held{};
    bool tapping = false;
    void advance(u64 n) {
        if (n > remaining)
            throw Fault("Script cycle budget exceeded");
        remaining -= n;
        while (n) {
            control.checkpoint();
            const auto chunk = std::min<u64>(n, 100000);
            access([&](Session& s) {
                auto start = s.machine().cpu.cycles;
                Automation::run(s, chunk);
                if (s.machine().cpu.cycles - start < chunk)
                    throw Fault("Execution stopped at a breakpoint");
            });
            n -= chunk;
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
            access([&](Session& s) { Automation::key(s, name, "down"); });
        } catch (...) {
            held.erase(name);
            throw;
        }
    }
    void release(const std::string& name) {
        if (!held.contains(name))
            throw Fault("Key not held: " + name);
        access([&](Session& s) { Automation::key(s, name, "script-up"); });
        held.erase(name);
    }
    void hold(std::span<const std::string> keys, unsigned ms) {
        if (keys.size() > 64)
            throw Fault("Expected at most 64 keys");
        size_t count = 0;
        try {
            for (const auto& k : keys) {
                press(k);
                ++count;
            }
            advance(ms * rate() / 1000);
        } catch (...) {
            while (count)
                release(keys[--count]);
            throw;
        }
        while (count)
            release(keys[--count]);
    }
    void cleanup() {
        if (tapping)
            access([](Session& s) { Automation::key(s, "", "release-all"); });
        else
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
    if (size > 16 * 1024 * 1024 - base)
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
    if (j.ticks)
        --j.ticks;
    if (j.ticks && !j.control.stopped) {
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
unsigned parse_duration(std::string_view s) {
    const bool ms = s.ends_with("ms");
    if (!s.ends_with('s'))
        throw Fault("Expected a duration in ms or s");
    s.remove_suffix(ms ? 2 : 1);
    unsigned value = 0;
    auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), value);
    if (error != std::errc{} || value > (ms ? 600000u : 600u))
        throw Fault("Invalid duration");
    s.remove_prefix(std::size_t(end - s.data()));
    if (!ms) {
        value *= 1000;
        if (!s.empty()) {
            if (s.size() < 2 || s.size() > 4 || s.front() != '.')
                throw Fault("Expected up to three decimal places");
            unsigned scale = 100;
            for (auto c : s.substr(1)) {
                if (c < '0' || c > '9')
                    throw Fault("Invalid duration");
                value += (c - '0') * scale;
                scale /= 10;
            }
        }
    } else if (!s.empty())
        throw Fault("Expected whole milliseconds");
    if (value > 600000)
        throw Fault("Duration exceeds 600 s");
    return value;
}
unsigned duration(lua_State* l, int i) {
    if (lua_isinteger(l, i))
        return unsigned(integer(l, i, 600000));
    return parse_duration(str(l, i));
}
std::string normalized_key(std::string_view s) {
    if (s.empty() || s.size() > 64)
        throw Fault("Invalid key name");
    std::string key(s);
    for (auto& c : key)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return key;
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
int tap(lua_State* l) {
    auto& j = job(l);
    auto name = key_name(l, 1);
    auto letter = name.size() == 1 && name[0] >= 'A' && name[0] <= 'Z';
    j.access([&](Session& s) { Automation::key(s, name, "tap"); });
    j.tapping = true;
    j.advance((letter ? 12 : 6) * (j.rate() / 33));
    j.tapping = false;
    return 0;
}
int down(lua_State* l) {
    job(l).press(key_name(l, 1));
    return 0;
}
int up(lua_State* l) {
    job(l).release(key_name(l, 1));
    return 0;
}
int hold(lua_State* l) {
    auto& j = job(l);
    const auto ms = duration(l, 2);
    std::vector<std::string> keys;
    if (lua_istable(l, 1)) {
        const auto n = lua_rawlen(l, 1);
        if (!n || n > 64)
            throw Fault("Expected 1..64 keys");
        for (size_t i = 1; i <= n; i++) {
            lua_rawgeti(l, 1, lua_Integer(i));
            keys.push_back(key_name(l, -1));
            lua_pop(l, 1);
        }
    } else
        keys.push_back(key_name(l, 1));
    j.hold(keys, ms);
    return 0;
}
int wait_ms(lua_State* l) {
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
int screen_pixel(lua_State* l) {
    auto x = unsigned(integer(l, 1, 127)), y = unsigned(integer(l, 2, 63));
    bool on = false;
    job(l).access([&](Session& s) { on = Automation::pixel(s, x, y); });
    lua_pushboolean(l, on);
    return 1;
}
int screen_hash(lua_State* l) {
    std::string hash;
    job(l).access([&](Session& s) { hash = Automation::screen_hash(s); });
    lua_pushlstring(l, hash.data(), hash.size());
    return 1;
}
int cpu_field(lua_State* l) {
    auto name = str(l, 2);
    if (name.size() > 5)
        throw Fault("Unknown register");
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
    if (str(l, 2) != "series")
        return 0;
    std::string_view series;
    job(l).access([&](Session& s) { series = Automation::series(s); });
    lua_pushlstring(l, series.data(), series.size());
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
    const luaL_Reg globals[] = {{"tap", guarded<tap>},      {"hold", guarded<hold>},
                                {"wait", guarded<wait_ms>}, {"down", guarded<down>},
                                {"up", guarded<up>},        {"run", guarded<run>},
                                {"print", guarded<output>}, {nullptr, nullptr}};
    lua_pushglobaltable(l);
    luaL_setfuncs(l, globals, 0);
    lua_pop(l, 1);
    object(l, guarded<emu_field>);

    lua_pushcfunction(l, guarded<restart>);
    raw_field(l, "restart");
    readonly_view(l);
    lua_setglobal(l, "emu");
    object(l, guarded<calc_field>);
    object(l, guarded<cpu_field>);
    raw_field(l, "cpu");
    object(l, guarded<rom_field>);
    raw_field(l, "rom");
    const luaL_Reg memory[] = {{"read8", guarded<read_memory<1>>},
                               {"read16", guarded<read_memory<2>>},
                               {"read32", guarded<read_memory<4>>},
                               {"write8", guarded<write_memory<1>>},
                               {"write16", guarded<write_memory<2>>},
                               {"write32", guarded<write_memory<4>>},
                               {nullptr, nullptr}};
    luaL_newlib(l, memory);
    readonly_view(l);
    raw_field(l, "memory");
    const luaL_Reg screen[] = {
        {"pixel", guarded<screen_pixel>}, {"hash", guarded<screen_hash>}, {nullptr, nullptr}};
    luaL_newlib(l, screen);
    lua_pushinteger(l, 128);
    lua_setfield(l, -2, "width");
    lua_pushinteger(l, 64);
    lua_setfield(l, -2, "height");
    readonly_view(l);
    raw_field(l, "screen");
    readonly_view(l);
    lua_setglobal(l, "calc");
    return 0;
}
} // namespace

void Automation::hold(Session& s, std::span<const std::string> keys, std::string_view duration) {
    ScriptControl control;
    SessionAccess access = [&](const SessionOperation& op) { op(s); };
    Job j{access, control, false};
    std::vector<std::string> names;
    for (const auto& k : keys)
        names.push_back(normalized_key(k));
    j.hold(names, parse_duration(duration));
}
ScriptResult execute_lua(const SessionAccess& owner, std::string_view source, bool isolated,
                         ScriptControl& control) {
    ScriptResult result;
    try {
        control.checkpoint();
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
            lua_sethook(l, hook, LUA_MASKCOUNT | LUA_MASKLINE, 1000);
            int results = 0;
            status = lua_resume(l, nullptr, 0, &results);
        }
        j.cleanup();
        control.checkpoint();
        if (!j.ticks)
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
ScriptResult execute_lua(Session& s, std::string_view source, bool isolated) {
    ScriptControl control;
    return execute_lua([&](const SessionOperation& op) { op(s); }, source, isolated, control);
}
} // namespace emu98

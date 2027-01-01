---@meta

---Press a key and advance six keyboard scans. Letters include ALPHA.
---@param key string
function tap(key) end

---Hold one key or a chord for an emulated interval, then release it.
---@param keys string|string[]
---@param duration integer|string Milliseconds, "600ms" or "2.45s".
function hold(keys, duration) end

---Press a physical key until up() or script exit.
---@param key string
function down(key) end

---Release a key pressed by down().
---@param key string
function up(key) end

---Advance by emulated time, independent of host speed.
---@param duration integer|string Milliseconds, "600ms" or "2.45s".
function wait(duration) end

---Advance the selected calculator by model cycles.
---@param cycles integer
function run(cycles) end

---@class EmuCPU
---@field r0 integer Live unsigned 32-bit register.
---@field r1 integer Live unsigned 32-bit register.
---@field r2 integer Live unsigned 32-bit register.
---@field r3 integer Live unsigned 32-bit register.
---@field r4 integer Live unsigned 32-bit register.
---@field r5 integer Live unsigned 32-bit register.
---@field r6 integer Live unsigned 32-bit register.
---@field r7 integer Live unsigned 32-bit register.
---@field r8 integer Live unsigned 32-bit register.
---@field r9 integer Live unsigned 32-bit register.
---@field r10 integer Live unsigned 32-bit register.
---@field r11 integer Live unsigned 32-bit register.
---@field r12 integer Live unsigned 32-bit register.
---@field r13 integer Live unsigned 32-bit register.
---@field r14 integer Live unsigned 32-bit register.
---@field r15 integer Live unsigned 32-bit register.
---@field pc integer Live unsigned 32-bit register.
---@field pr integer Live unsigned 32-bit register.
---@field sr integer Live unsigned 32-bit register.
---@field gbr integer Live unsigned 32-bit register.
---@field vbr integer Live unsigned 32-bit register.
---@field spc integer Live unsigned 32-bit register.
---@field ssr integer Live unsigned 32-bit register.
---@field mach integer Live unsigned 32-bit register.
---@field macl integer Live unsigned 32-bit register.

---@class EmuROM
---@field series "G"|"GII"|"GIII" Calculator family.

---@class EmuMemory
local memory = {}

---Read a 8-bit big-endian value without bus side effects.
---@param address integer
---@return integer
function memory.read8(address) end

---Write a 8-bit value to mapped RAM. The entire range must be writable.
---@param address integer
---@param value integer
function memory.write8(address, value) end

---Read a 16-bit big-endian value without bus side effects.
---@param address integer
---@return integer
function memory.read16(address) end

---Write a 16-bit value to mapped RAM. The entire range must be writable.
---@param address integer
---@param value integer
function memory.write16(address, value) end

---Read a 32-bit big-endian value without bus side effects.
---@param address integer
---@return integer
function memory.read32(address) end

---Write a 32-bit value to mapped RAM. The entire range must be writable.
---@param address integer
---@param value integer
function memory.write32(address, value) end

---@class EmuScreen
---@field width integer LCD width in pixels.
---@field height integer LCD height in pixels.
local screen = {}

---True for a dark pixel. Coordinates start at the upper left.
---@param x integer 0..127
---@param y integer 0..63
---@return boolean
function screen.pixel(x, y) end

---SHA-256 of the visible 1024-byte LCD bitmap.
---@return string
function screen.hash() end

---@class EmuCalculator
---@field cpu EmuCPU
---@field rom EmuROM
---@field screen EmuScreen
---@field memory EmuMemory
---@field isOn boolean True while the LCD is enabled and the CPU is awake.
calc = {}

---@class EmuSession
---@field cycles integer Current model cycle.
---@field isolated boolean True for a disposable copy.
emu = {}

---Cold restart. Preserves flash and discards volatile RAM.
function emu.restart() end

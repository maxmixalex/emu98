---@meta

---Immutable simulated time. Fractions round to the nearest nanosecond, with ties rounded up.
---@readonly
---@class Duration
---@field nanoseconds integer Elapsed nanoseconds from 0 to 2^63 - 1.
---@operator add(Duration):Duration
---@operator sub(Duration):Duration
---@operator mul(number):Duration
---@operator div(number):Duration
---@operator lt(Duration):boolean
---@operator le(Duration):boolean
---@operator eq(Duration):boolean

---@readonly
---@class EmuDurationFactory
duration = {}

---Create a duration from nanoseconds.
---@param value number
---@return Duration
function duration.ns(value) end

---Create a duration from microseconds.
---@param value number
---@return Duration
function duration.us(value) end

---Create a duration from milliseconds.
---@param value number
---@return Duration
function duration.ms(value) end

---Create a duration from seconds.
---@param value number
---@return Duration
function duration.s(value) end

---Create a duration from minutes.
---@param value number
---@return Duration
function duration.min(value) end

---Tap a key and advance through the release gap. The duration depends on the model.
---@param key string
function tap(key) end

---Hold one physical key or a chord for the specified interval and release it.
---@param keys string|string[]
---@param interval Duration
function hold(keys, interval) end

---Press a physical key until release or script exit.
---@param key string
function press(key) end

---Release a key held by the script.
---@param key string
function release(key) end

---Advance simulated time. Fractional cycles carry to the next wait or hold.
---@param interval Duration
function wait(interval) end

---Advance by model cycles. A breakpoint interrupts the operation.
---@param cycles integer
function run(cycles) end

---Display a message. In headless mode the text goes to script output.
---@param text string
---@param title? string
function message(text, title) end

---Ask for confirmation. Closing the dialog or running without a UI returns false.
---@param text string
---@param title? string
---@return boolean
function confirm(text, title) end

---@readonly
---@class EmuCPU
---@field architecture "sh3"|"sh4a" Processor architecture.
---@field model string Processor model.
---@field frequency integer Model cycles per simulated second.
---@field r0 integer Live SuperH register value.
---@field r1 integer Live SuperH register value.
---@field r2 integer Live SuperH register value.
---@field r3 integer Live SuperH register value.
---@field r4 integer Live SuperH register value.
---@field r5 integer Live SuperH register value.
---@field r6 integer Live SuperH register value.
---@field r7 integer Live SuperH register value.
---@field r8 integer Live SuperH register value.
---@field r9 integer Live SuperH register value.
---@field r10 integer Live SuperH register value.
---@field r11 integer Live SuperH register value.
---@field r12 integer Live SuperH register value.
---@field r13 integer Live SuperH register value.
---@field r14 integer Live SuperH register value.
---@field r15 integer Live SuperH register value.
---@field pc integer Live SuperH register value.
---@field pr integer Live SuperH register value.
---@field sr integer Live SuperH register value.
---@field gbr integer Live SuperH register value.
---@field vbr integer Live SuperH register value.
---@field spc integer Live SuperH register value.
---@field ssr integer Live SuperH register value.
---@field mach integer Live SuperH register value.
---@field macl integer Live SuperH register value.
local cpu = {}

---List the register names available on this processor.
---@return string[]
function cpu.registers() end

---Read a register by name. Unknown names raise an error.
---@param name string
---@return integer
function cpu.register(name) end

---@readonly
---@class EmuROM
---@field series "G"|"GII"|"GIII" Hardware family.
---@field version string Original OS version or an empty string if unknown.

---@readonly
---@class EmuKeyboard
local keyboard = {}

---List the physical keys of this model.
---@return string[]
function keyboard.keys() end

---Test whether a physical key exists. Letter shortcuts are excluded.
---@param key string
---@return boolean
function keyboard.hasKey(key) end

---Return the cycle count for a complete tap, including any letter prefix.
---@param key string
---@return integer
function keyboard.tapCycles(key) end

---@readonly
---@class EmuMemory
---@field byteOrder "big"|"little" Native byte order of scalar reads and writes.
local memory = {}

---Read 1 to 4096 bytes as a binary string in increasing address order.
---@param address integer
---@param count integer
---@return string
function memory.read(address, count) end

---Write 1 to 4096 bytes. The whole range must be mapped RAM.
---@param address integer
---@param data string
function memory.write(address, data) end

---Read an unsigned 8-bit value without peripheral side effects.
---@param address integer
---@return integer
function memory.read8(address) end

---Write an unsigned 8-bit value to mapped RAM.
---@param address integer
---@param value integer
function memory.write8(address, value) end

---Read an unsigned 16-bit value without peripheral side effects.
---@param address integer
---@return integer
function memory.read16(address) end

---Write an unsigned 16-bit value to mapped RAM.
---@param address integer
---@param value integer
function memory.write16(address, value) end

---Read an unsigned 32-bit value without peripheral side effects.
---@param address integer
---@return integer
function memory.read32(address) end

---Write an unsigned 32-bit value to mapped RAM.
---@param address integer
---@param value integer
function memory.write32(address, value) end

---@readonly
---@class EmuImage
---@field width integer Width in pixels.
---@field height integer Height in pixels.
---@field format "mono1-msb" Native pixel format.
---@field stride integer Bytes per row.
local image = {}

---Read a pixel sample. Coordinates start at the upper left at (0, 0).
---@param x integer
---@param y integer
---@return integer
function image.pixel(x, y) end

---Return the SHA-256 digest of the raw frame.
---@return string
function image.hash() end

---@readonly
---@class EmuFrame : EmuImage
---@field data string Immutable raw pixel bytes.

---@readonly
---@class EmuScreen : EmuImage
local screen = {}

---Capture one immutable frame of the visible display.
---@return EmuFrame
function screen.capture() end

---@readonly
---@class EmuCalculator
---@field cpu EmuCPU Processor and registers.
---@field rom EmuROM ROM identification.
---@field keyboard EmuKeyboard Physical keyboard.
---@field screen EmuScreen Live display.
---@field memory EmuMemory Memory access.
---@field model string Hardware profile identifier.
---@field isOn boolean True while the display is enabled and the CPU is awake.
calc = {}

---@readonly
---@class EmuSession
---@field cycles integer Current model cycle.
---@field isolated boolean True when running on a disposable copy.
emu = {}

---Restart, preserving flash and discarding volatile RAM and any fractional cycle.
function emu.restart() end

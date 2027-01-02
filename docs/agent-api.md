# Agent API v1

The optional Python adapter uses only the Python 3.11+ standard library. The C++
core owns every guest state. There is no duplicate emulator and no network listener.
The native executable remains independent of Python. Use one local child per client;
all requests are serialized.

## Launch

From a source checkout, `PYTHONPATH=python python -m emu98_agent --exe build/emu98-cli --rom flash.bin`.
On Windows, use the portable package's `python` directory as `PYTHONPATH` and
`emu98-cli.exe` as `--exe`. Or install the optional SDK with `python -m pip install .`
and invoke `emu98-agent`. The process starts one virtual calculator with its own
baseline. The optional `--model` selects a canonical machine profile. No ROM is included.
With `--nor-timed`, pass `--sd IMAGE` (16 MiB–32 GiB, power-of-two capacities; larger cards use bounded sparse media) or `--sd-empty`.
The corresponding SDK options are `timed_nor=True, sd_image=...` or `sd_empty=True`.
Direct images use `--sd-file IMAGE` / `--sd-file-ro IMAGE`, or SDK `sd_file=...` with `sd_file_writable=True` for explicit persistent writes (default read-only).

Each line is a JSON object with `id` (integer or string), `method` and optional `params`.
Each request receives exactly one `id`-correlated result or error, with no unsolicited
records. `protocol.describe` returns the version and implemented methods. Requests
are limited to 32,768 characters and native commands to 16,384 UTF-8 bytes. Unknown
methods/fields and invalid types are rejected. The child uses a 180-second timeout for Lua, synchronous key and duration operations, main memory and GIII storage requests. Other requests have a 30-second
timeout. Run the service in a trusted local session.
Host paths must be local and under the caller's authority; no shell is invoked.

```jsonl
{"id":1,"method":"machine.run","params":{"cycles":25000000}}
{"id":2,"method":"keyboard.tap","params":{"key":"EXE"}}
{"id":3,"method":"display.capture","params":{"format":"png"}}
{"id":4,"method":"snapshot.save","params":{"path":"menu.e98state"}}
```

| Method | Parameters / result |
| --- | --- |
| `protocol.describe` | version, methods and maximum run budget |
| `machine.info` | canonical profile, SoC, model clock and baseline digest |
| `machine.status` | native JSON state |
| `machine.run` | `cycles` (0–50,000,000); returns state at completion or breakpoint |
| `machine.step` | one scheduler-cycle budget, including an atomic delay slot if applicable |
| `machine.restart` | optional `cut`: unchanged/partial/complete for timed NOR |
| `machine.device` | Board identifier, series, CPU architecture, SoC, model frequency, byte order, register names, physical keys, screen layout and current `is_on` state. |
| `machine.rom_version` | Original OS version string, empty when unknown. |
| `cpu.register` | `name` from `machine.device.registers`. Returns the current integer value. |
| `script.execute` | UTF-8 `source`, explicit Boolean `isolated`, optional `limits` object. Returns `success`, `line`, `output` and `error`. |
| `machine.wait` | `duration` object, e.g. `{"nanoseconds":2450000000}` for 2.45 seconds. |
| `keyboard.keys`, `keyboard.has_key` | List physical key names, or pass one `key` to test membership. |
| `keyboard.tap_cycles` | `key`. Number of model cycles consumed by a complete tap. |
| `keyboard.hold` | `keys` (one name or an array of 1 to 64 names) and `duration`. Releases the chord before returning. |
| `keyboard.tap`, `keyboard.press`, `keyboard.release` | `key`. A tap advances the machine through the release gap. Press and release change the matrix immediately. |
| `keyboard.release_all` | Clear all pressed and queued keys. |
| `display.capture` | Optional `format` (png, pbm or raw). Returns the Base64 image, dimensions, native `pixel_format` and raw row `stride` in bytes. |
| `display.pixel` | Integer sample at zero-based `x` and `y`, measured from the upper left. |
| `debug.watchpoint.add` | `address`, `size` in bytes and `access` (`read`, `write` or `access`). Up to 64 ranges. |
| `debug.watchpoint.list`, `debug.watchpoint.remove` | List returns `watchpoints` in index order. Remove takes a zero-based `index`. |
| `debug.watchpoint.clear`, `debug.watchpoint.resume` | Clear removes all ranges. Resume acknowledges the current hit without advancing the CPU. |
| `memory.read` | Numeric `address`, `count` (1 to 4096 bytes). Returns a `hex` string in increasing address order. |
| `memory.write` | Numeric `address`, `hex` with 1 to 4096 complete bytes. The entire destination must map to RAM. |
| `debug.disassemble` | `address`, `count` (1–256 halfwords); row opcode, mnemonic and PC/breakpoint markers |
| `debug.breakpoint.add`, `debug.breakpoint.remove` | aligned numeric `address` |
| `debug.breakpoint.list`, `debug.breakpoint.clear` | list or clear ordinary instruction breakpoints |
| `debug.breakpoint.condition.add` | aligned numeric `address`, string `expression` |
| `debug.breakpoint.condition.remove` | aligned numeric `address` |
| `debug.breakpoint.condition.list`, `debug.breakpoint.condition.clear` | list or clear the separate conditional set |
| `debug.freeze.set` | `target` (R0..R15 or M8/M16/M32@ADDRESS), numeric `value` |
| `debug.freeze.remove` | zero-based `index` |
| `debug.freeze.list`, `debug.freeze.clear` | list or clear frozen values |
| `debug.port.list` | profile-specific writable MMIO catalog with `address`, `width`, `value`, `name` |
| `debug.port.write` | numeric `address`, `width` in bytes, `value`; modeled writes only |
| `debug.callstack.capture` | Boolean `enabled`. Start or stop collecting native call frames. |
| `debug.callstack.list` | Returns `enabled`, `discontinuities`, `dropped` and `frames`. Each frame has a call site, target, return PC, stack pointer and kind (call, interrupt or exception). |
| `debug.callstack.clear` | Clear the recorded frames. |
| `debug.basic.scalars` | native A–Z numeric variables; exact decimal `value` for real scalars, `complex` object with `real` and `imaginary` strings for complex scalars |
| `debug.basic.edit` | string `name`, exact decimal string `value`; recognized real scalars only |
| `debug.basic.complex.edit` | string `name`, exact decimal strings `real` and `imaginary`; recognized complex scalars only |
| `debug.basic.strings` | recognized native `Str 1`–`Str 20` records: `number`, stored `bytes`, escaped display `value`, exact uppercase `hex` |
| `debug.basic.string.edit` | `number` (1–20), `expected_hex` from the current catalog and `value`; same-length printable ASCII only, no allocation or type changes |
| `debug.basic.arrays` | recognized native list and matrix catalog, ID, list-file number (0 for matrices), rows, columns and complex-storage flag |
| `debug.basic.array.read` | string `id` from catalog; metadata and row-major cells with exact `real` and `imaginary` strings or null |
| `debug.basic.array.edit` | string `id`, 1-based integer `row` and `column`, decimal string `real`, optional decimal string `imaginary` for an existing complex cell; no resizing or type change |
| `debug.basic.programs` | native program catalog, source digest, byte offsets, lines, text, breakable flag |
| `debug.basic.state` | enabled flag, next-armed flag, step mode, current native location, validated frames, pending statement and source breakpoints |
| `debug.basic.enable`, `debug.basic.disable` | bind or release the original BASIC interpreter debugger |
| `debug.basic.breakpoint.add`, `debug.basic.breakpoint.remove` | `program` (name returned by `debug.basic.programs`, including spaces and native minus `−`), numeric byte `offset` |
| `debug.basic.breakpoint.clear` | clear source breakpoints and next-armed flag |
| `debug.basic.next`, `debug.basic.resume` | arm next native statement or resume past current statement; then call `machine.run` |
| `debug.basic.step_over`, `debug.basic.step_out` | arm a depth-aware step from a validated paused BASIC frame; then call `machine.run` |
| `snapshot.save`, `snapshot.load` | `path`, exact baseline required. Saving supports optional `replace: true` to update an existing file. |
| `sd.insert` | `path`, optional `writable` (default false); direct disk image, hot insertion |
| `sd.eject`, `sd.flush` | no arguments; eject or synchronize attached file |
| `sd.export` | `path`; export to a new image |
| `storage.import` | `paths`, a nonempty list of local files. On GII 2.02/2.05, use G1A/G1L/G1N with compatibility NOR. On GIII, import files into the FAT volume |
| `storage.import_main` | `paths`, one or more G1M/G1R/G2M/G2R archives. A batch may combine programs, lists, matrices, vectors, strings, pictures, graph and application data. Optional `conflict` accepts `reject` (default), `skip` or `replace`. Fixed SETUP and ALPHAMEM slots require `replace`. The GII SH4A or GIII guest must be idle and disconnected. Emu98 verifies the selected records before committing the batch. Save a snapshot to retain RAM. |
| `storage.list_main` | Returns `entries` for live RAM. Each entry has `directory` (native category), `name` and `size` in bytes. |
| `storage.export_main` | Use `directory` and `name` exactly as listed, plus a new local `path`. A `.bin` entry contains raw record data. |
| `storage.list` | persisted virtual storage entries and free bytes |
| `storage.export` | `guest_path`, `path`; bounded native export to a new file |

An execution fault suspends further changes until a successful snapshot restore or
cold restart. The error code is `guest_fault` when
applicable. Observation remains available. Memory/disassembly use raw mapped arrays,
not side-effecting MMIO or TLB-translated access. Editable ports are separately enumerated
with `debug.port.list`. Frozen values are cleared on reset or restore; see
[debug workspace](debug-workspace.md#frozen-values-and-mmio-editing). Delayed branches execute atomically;
breakpoints on delay slots are not independently stoppable. See [conditional breakpoint syntax](debug-workspace.md#conditional-instruction-breakpoints). The preview decoder leaves
unrecognized words raw rather than guessing. Virtual USB/SD snapshots use the same
codec; external SD media must match and restores are only supported between host calls.
File staging cold boots the new copy, discarding volatile RAM on success.

`machine.status` reports `lcd_display_enabled` (the guest LCD R0 DP bit).
`display.capture`, CLI `frame`/`shot` and `--frame` capture visible output,
which is blank with DP cleared even if controller RAM retains pixels.
The SDK method `calc.screenshot(path)` uses the file extension to choose PNG,
binary PBM or raw pixels (`.raw` or `.bin`). With no extension it writes PNG.

Native BASIC debugging is experimental; see [native BASIC statement debugger](debug-workspace.md#native-basic-statement-debugger-experimental) for firmware and token coverage. Use a bounded `machine.run` after `debug.basic.next`, `debug.basic.step_over`, `debug.basic.step_out` or `debug.basic.resume`; check `debug.basic.state` to confirm an actual native entry. No source-level execution is simulated outside the guest. `debug.basic.state` also returns `lifecycle_supported` and `completion` (null or a native PRGM exit record with reason, program, last observed source location, return code and optional native error code). A recognized exit disarms a pending step; continuous execution records the exit without stopping. Clients should check `completion` as well as `location` when waiting for a BASIC step. An armed step can remain inside an original statement (for example, a string input prompt). `pending_statement` is the last validated entry in that invocation while a step is armed, not a live stop or proof of an input prompt. Use ordinary calculator key events and bounded runs until the next actual `location` or completion. String monitoring preserves literal quote bytes and escapes unrecognized characters. Editing requires the current exact uppercase hex value, printable ASCII of identical byte length, no active link or overlapping memory freeze, and a native statement boundary if a BASIC invocation is active. It preserves record headers, allocation, terminator and padding.

## Python SDK

Use `Calculator.execute_lua` to run a complete script with the same
[host functions](manual/lua-library.en.md) as the desktop. The SDK takes
the source string. To run a file, read it with `Path.read_text`.

```python
from pathlib import Path
from emu98_agent import Calculator

with Calculator("flash.bin", executable="build/emu98-cli") as calc:
    calc.boot()
    source = Path("check.lua").read_text(encoding="utf-8")
    result = calc.execute_lua(source, isolated=True)
    if not result["success"]:
        raise RuntimeError(f'line {result["line"]}: {result["error"]}')
    print(result["output"], end="")
```

Pass `isolated=False` to operate on the live session. Changes before an error
remain in the session. With `isolated=True` they stay in a disposable fork.
Both modes release keys held by the script at exit. For a series of
independent observations, use the native SDK methods directly.

| SDK call | Result or effect |
| --- | --- |
| `calc.device()` | Board and processor properties, keyboard and display layout |
| `calc.rom_version()`, `calc.is_on()` | Original OS version and current power state. The display must be enabled and the processor awake. |
| `calc.registers()`, `calc.register(name)` | Available register names and current integer values |
| `calc.read_memory(address, width)`, `calc.write_memory(address, value, width)` | Native-endian integer, width in bytes (1, 2 or 4). Writes update mapped RAM and caches. |
| `calc.read_bytes(address, count)`, `calc.write_bytes(address, data)` | Transfer 1 to 4096 bytes. The address range cannot wrap. Reads avoid peripheral side effects. Writes validate the entire RAM range before modifying it. |
| `calc.keys()`, `calc.has_key(name)` | Physical keys of this board. Letter shortcuts can represent multiple physical taps. |
| `calc.press(key)`, `calc.release(key)` | Press or release a physical key without advancing time |
| `calc.wait(duration)`, `calc.hold(keys, duration)` | Advance by simulated time with no extra keys, one key or a chord |
| `calc.tap(key)`, `calc.tap_cycles(key)` | Execute a full tap or query its duration in cycles |
| `calc.queue_tap(key)` | Queue raw input when an external scheduler owns all cycle advances |
| `calc.capture_screen()` | Immutable frame with `width`, `height`, `format`, `stride`, `data`, `pixel(x, y)` and `hash()` |
| `calc.pixel(x, y)`, `calc.screen_hash()` | Read a live sample or the SHA-256 digest of the current raw frame |

Use `calc.device()` or the JSON method `machine.device` to select operations
supported by a particular board. The result contains `model`, `series`,
`architecture`, `soc`, `frequency` (model cycles per simulated second),
`byte_order`, `is_on`, the `registers` and `keys` arrays, and a `screen`
object with `width`, `height`, `format` and `stride`. A board profile can
cover several retail products. The classic and Slim profiles both belong
to series `G`, yet only the Slim exposes `LIGHT` and `HELP`. The FD10
keyboard provides `SIDE_EXE` and lacks `EXP`. Check the key directly
instead of guessing from the family or processor.

For a group of pixel checks, capture once. A frame keeps its original data
after the calculator advances. On a `mono1-msb` display, a dark pixel has
value 1. The leftmost pixel in each byte occupies bit 7.

```python
from emu98_agent import Calculator, Duration

with Calculator("flash.bin", executable="emu98-cli") as calc:
    calc.boot()
    if calc.has_key("EXE"):
        calc.tap("EXE")
    calc.wait(Duration.ms(400))
    frame = calc.capture_screen()
    print(frame.width, frame.height, frame.format, frame.hash())
    calc.screenshot("screen.png")
    calc.save_state("menu.e98state")
    calc.call("debug.disassemble", {"address": 0xA0000000, "count": 16})
```

### Simulated time and resource limits

Construct a `Duration` with `Duration.ns`, `.us`, `.ms`, `.s` or `.min`.
The value stores 0 to 2^63 - 1 nanoseconds. Add, subtract or compare two
durations and scale by a nonnegative number. Division requires a positive
number. Integers use exact arithmetic. Floating-point operations use binary64.
Each operation rounds to the nearest nanosecond with ties rounded up.
Invalid scalars, negative results and overflows raise `ValueError`.
An untyped number or string passed to `wait` or `hold` raises `AgentError`.

```python
from emu98_agent import Calculator, Duration, ScriptLimits

with Calculator("flash.bin", executable="emu98-cli") as calc:
    interval = Duration.s(1) + Duration.ms(250)
    calc.hold(["SHIFT", "7"], interval / 2)
    calc.wait(2 * interval)
    result = calc.execute_lua("run(500)", isolated=True, limits=ScriptLimits(cycles=500))
    assert result["success"], result["error"]
```

A key held by `press` must be released explicitly in the SDK. Pressing the
same key twice, holding a chord that contains an already pressed key, or
releasing an unpressed key raises `AgentError`. On a failed chord, earlier
presses remain in effect. A script releases its own contacts on exit.

A direct SDK wait or hold uses the default budget of 10 billion cycles
per operation. To select a larger budget, execute a Lua script with explicit
limits. The simulator converts elapsed nanoseconds using the selected model's cycle
rate. Fractional cycles carry over to subsequent waits and holds on the same
SDK connection. Each Lua invocation has its own accumulator. A cold restart
or an SDK snapshot restore starts a fresh accumulator. CPU instructions can cross the requested endpoint.
An intervening breakpoint stops the operation early and reports an error.

The optional `limits` object in `script.execute` accepts the same fields as
`ScriptLimits`. Omitted fields default to 10,000,000,000 model `cycles`,
10,000,000 Lua `instructions`, 16,777,216 `memory_bytes` for the Lua heap
and 65,536 `output_bytes`. The minimum heap is 65,536 bytes. A script may
contain at most 1 MiB of UTF-8 source. In both SDK session modes
`confirm` returns false and `message` writes to script output. No host
dialog waits for user input.


## Benchmarks

`python -m emu98_agent.benchmark --exe build/emu98-cli --repeat 3` uses a synthetic
integer loop and reports startup, model cycles per host second, capture, snapshot
and restore times. Supply `--rom` for an owned image. These are host model cycles,
not retired instructions or physical clock accuracy. No performance claims are
made from unrelated machines or workloads. The benchmark is not a timing-based CI gate.

The `methods` in `protocol.describe` reflect the connected native executable and board.
When `machine.status` reports a `watchpoint_hit`, inspect the stopped state, call
`debug.watchpoint.resume` and advance with `machine.run` or `machine.step`.

### Native storage browser

`storage.list` (no parameters) returns `free_bytes` and `entries` with directory,
name and size. `storage.export` accepts `guest_path` (uppercase 8.3, optional
one directory) and `path` (new local output). Both operate on a disposable
virtual machine and refuse unrecognized bootcode/firmware or pending timed NOR
operations. Known 02.02.0201 and 02.05.0201 firmware regions are supported for
browse/export and import. Import uses native virtual USB on a complete running-state
fork for both OS versions. It verifies the catalog and bytes after disconnect.
An unrecognized flash layout requires a separate boot for readback.
It commits the fork without a reset; the original LINK application may take over
the screen. Requires an idle supported guest with initialized, disconnected USB,
compatibility NOR, no breakpoints or other attached devices. Old controllerless
snapshots remain readable but refuse writes. Browse/export never reset or modify
the current session. No real USB device is contacted.
`storage.export` never overwrites a host file. The legacy commands are
`storage-list` and `storage-export GUEST_PATH "LOCAL PATH"`.

## GIII runtime

On the GIII branch, `Calculator(rom)` and `emu98-cli ROM --agent-session`
automatically select the validated board. The earlier `research_giii=True`
and `--research-giii` forms remain available. `protocol.describe` retains
`research_giii: true` and advertises the native BASIC debugger and MSC
storage. GIII has its own timed NOR and no SD slot.

Use `virtual_unit=True` or `--virtual-unit` to start a fresh 3.50 prefix
with a virtual unit record in memory. For fx-9860GIII only,
`port_q="010"` or `--port-q 010` selects an example calibration in
Q2 Q1 Q0 order. Use your own reading. PQDR in `debug.port.list` reports
both the output latch (`value`) and CPU readback (`pins`). A non-default
calibration travels with the snapshot.

On stock 3.50 and 3.71 GIII prefixes, `calc.boot()` advances up to 200 million cycles
in four ordinary requests and stops at a breakpoint or watchpoint. It
leaves the factory diagnostic open. Press EXIT to reach the native menu.
The legacy boot helper retains its 25-million-cycle budget.

```python
from emu98_agent import Calculator

with Calculator("owned-350.bin") as calc:
    calc.boot()
    calc.queue_tap("EXIT")
    for cycles in (50_000_000, 50_000_000, 20_000_000):
        calc.run(cycles)
    print(calc.call("storage.list", {}))
```

When advertised, `storage.list`, `storage.import` and `storage.export`
use the native FAT volume. Names are UTF-8, including spaces. The
`@MainMem` projection is read-only. The default SDK request timeout is
180 seconds for Lua scripts, timed keyboard operations, waits, main memory
and GIII storage operations. Other requests have a 30-second timeout.
An explicit `timeout=` overrides both.

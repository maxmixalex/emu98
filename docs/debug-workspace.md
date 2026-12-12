# Desktop debug workspace

The Debug menu opens independent, dockable tools. Debug control exposes run,
pause, step, step over, step out, run to address, reset and a relative cycle
counter. CPU status, disassembly, breakpoints and data watchpoints retain their
existing engine semantics. Each memory view has its own address, range, search
and RAM editor. A memory visualizer interprets mapped bytes as packed 1-bit
MSB/LSB-first, grayscale 8-bit, or big-endian RGB565 pixels.

Hardware inspection reads copies of the modeled timers, RTC, cached MMIO
registers, interrupt queues and device state. It never reads a FIFO or clears
an interrupt flag. The port monitor optionally records actual guest CPU data
accesses to peripheral addresses, including reads, writes, widths, values and
instruction PCs. Execution trace records actual fetched instructions, including
delay slots. Each trace retains the newest 4096 entries and reports discarded
entries. Trace contents are debugging observations, not snapshot state.

The system stack panel has two tabs: raw mapped 32-bit words at R15 with PR
and SPC, and a native call history. Enable capture to follow completed
BSR/BSRF/JSR instructions, RTS, exception/interrupt entry and RTE, including
delay slots. The newest 256 observed frames are kept. Unmatched returns mark
a discontinuity; no guessed frames are invented. This is execution-based
tracking, not static unwinding of an arbitrary saved state. Snapshot restore,
restart and manual CPU register edits discard prior history. Symbol watches
are user-defined addresses and widths. Native BASIC source stepping is not yet implemented.
Memory editing is intentionally restricted to mapped writable RAM;
flash and MMIO are never written by the array editor.

## Isolated autotester

Open Autotester, load or type a plain-text script, then Run. The current session
is paused and independently forked. The script never commits its modified RAM,
flash, CPU or LCD back to the source session. Disconnect USB/serial and eject
file-backed SD media before starting an isolated run. In-memory SD is forked.

Example (addresses and expected values depend on the loaded program):

```
# Run 100000 simulated cycles and check R0 and four bytes of RAM.
run 100000
assert-reg R0 0000002A
assert-mem 88001000 0000002A
```

Commands: `run <decimal cycles>`, `tap <key>`, `down <key>`, `up <key>`,
`assert-reg <register> <hex>`, `assert-mem <hex address> <hex bytes>`,
`assert-lcd <lowercase SHA-256>`. Key commands use the emulator's normal key
names. At least one assertion is required. Limits: 64 KiB script, 1024 commands,
200 million cycles; cancellation is checked between 100000-cycle batches.

Regression tests cover actual CPU instruction and MMIO tracing, bounded trace
buffers, side-effect-free observation, search and RAM editing, isolated test
success/failure/cancellation, and real Qt docks and memory-image pixels.

## Timer editing and symbol import

Pause execution and disconnect links before editing a selected TMU/ETMU.
The editor applies reload, counter, control and start state through the shared
modeled hardware registers. Other timer start bits are retained; invalid field
values are rejected before writes. SH3 aliases are supported, including its
single extended timer. Underflow status follows write-zero-to-clear semantics.

The symbol watch panel imports GNU `nm -n` records (`HEX_ADDRESS TYPE NAME`)
or explicit `NAME HEX_ADDRESS WIDTH` records, where width is 1, 2 or 4 bytes.
Undefined symbols are skipped; duplicate names, overflow, invalid widths and
malformed input are rejected without replacing the current table. Maximum
4096 defined symbols and 1 MiB per input. The imported values are raw memory
watches, not decoded CASIO BASIC variables.

## Native system variables

The System variables dock resolves the native A–Z scalar table from two
independent pointer structures in the original OS 2.xx, not from a version
or hash allowlist. Records are interpreted only when the real-number metadata
and packed decimal digits match the observed SH3/SH4A formats. Uninitialized
and unsupported records are identified separately. Real scalars are rendered
with all 15 mantissa digits and the decimal exponent, without conversion to
binary floating point. Complex numbers, matrices, lists and other objects
are not decoded. Pause and disconnect links to edit a recognized initialized
real scalar. Edits accept exact decimal or scientific notation, up to 15
significant digits and normalized exponent -99..99, preserving all native
record metadata. Double-click a row to inspect its raw record. Unknown or ambiguous layouts produce no guessed table. Native tests
assign A/B/C/D/Z using original RUN-MAT on isolated session forks and verify
integer, negative fraction, small positive fraction, zero and 15-digit values.
The same native tests edit A to -2.5 and execute the original OS arithmetic
A+1→B, then confirm B=-1.5 and unchanged Z.

## Headless and agent access

Replay supports `call-stack-capture on|off`, `call-stack-list`,
`call-stack-clear`, `basic-scalars` and `basic-scalar-edit A -2.5`.
The Python SDK exposes `debug.callstack.capture` (boolean `enabled`),
`debug.callstack.list`, `debug.callstack.clear`, `debug.basic.scalars` and
`debug.basic.edit` (string `name` and `value`). Lists are structured JSON;
unrecognized BASIC layouts return an empty variable list. Call history is
ordered oldest to newest. Faulted guest sessions allow observation but not
mutation until restored or restarted.

## Conditional instruction breakpoints

In the desktop Breakpoints dock, enter the hexadecimal instruction address and
an optional condition before selecting Set. A condition stops only when that
instruction is about to execute and the comparison is true. Examples:

- `R0 == 5` — equality of a CPU register.
- `SR & 0x1 != 0` — a masked register comparison.
- `M32@0x88001000 == 0x12345678` — a mapped memory value.

Use uppercase register names (R0–R15, PC, PR, SR, GBR, VBR, SPC, SSR, MACH,
MACL), or M8/M16/M32 followed by `@` and a mapped address. Separate the
operators and values with spaces. Numbers are unsigned decimal or `0x` hex;
comparisons are `==` and `!=`, optionally with a nonzero bit mask. The mask and
value must fit the operand width, and the value must fit the selected bits.
Memory uses aligned raw mapped arrays, never MMIO or translated device access.

There is one conditional breakpoint per address (up to 256). Setting it again
replaces that condition; ordinary breakpoints at the same address still stop
unconditionally. The desktop list distinguishes the two kinds and Clear all
removes both. Headless `break-if-add ADDRESS EXPRESSION`, `break-if-remove
ADDRESS`, `break-if-list` and `break-if-clear` manage the conditional set;
legacy breakpoint commands manage only the ordinary set. The agent exposes
`debug.breakpoint.condition.add` with numeric `address` and string `expression`,
`.remove` with `address`, and `.list` and `.clear` without arguments.

Conditions are debugger configuration: they survive snapshot restore and cold
restart within the same session, but are neither encoded in guest snapshots
nor inherited by isolated forks. Single stepping bypasses instruction
breakpoints without deleting conditions. Delay slots remain atomic with their
branches. Interrupt-vector entry is checked before the first handler instruction.

## Frozen values and MMIO editing

Open **Debug → Frozen values** while paused. Set a target (`R0` through `R15`,
`M8@0x88001000`, `M16@0x88001000`, or `M32@0x88001000`) and a hexadecimal
value. Set applies immediately; the same physical target replaces its previous
value. Double-click an existing row to edit it, or remove/clear entries.
Register targets refer to the active register bank. They are enforced before
and after each scheduler execution unit, including interrupt entry; delayed
branches and their slots remain atomic. PC, SR and other control registers are
not freeze targets. RAM freezes act on aligned physical mapped RAM, including
aliases and guest stores (also SH3 SDHI DMA). Partially overlapping freezes,
ROM, MMIO and out-of-width values are refused. Writes to unfrozen bytes are
unchanged; data watchpoints continue reporting the guest's attempted write.
There are at most 128 entries. Freezes are debugger configuration, not part of
save states; restart, restore, machine replacement and isolated forks do not
inherit them. Saved guest RAM/registers retain the actual frozen values.
Clear freezes before USB/serial transfers or native file modifications.

The **Port monitor → Editable registers** tab lists the modeled writable
registers and their native widths. It includes RTC control and interrupt
priorities on both architectures, SH3 GPIO control/data latches, and SH4A
Port Q and key-scanner control. GPIO entries show the output latch rather
than claiming to override physical input levels. Writes use the actual
peripheral handlers and their flag semantics; the debugger never reads FIFO
registers or directly edits the device's cached state. Arbitrary or unknown
MMIO, DMA triggers and communication FIFOs remain non-editable. Pause and
disconnect links before editing. Existing timer controls remain available.

Replay: `freeze-set R0 0x2a`, `freeze-set M16@0x88001000 0x1234`,
`freeze-list`, `freeze-remove 0`, `freeze-clear`, `port-list`, and
`port-write 0xa405013a 1 0x3e`. Replay/Agent values are numeric; freeze memory
addresses accept decimal or `0x` hexadecimal. Agent methods mirror these
operations (`debug.freeze.*`, `debug.port.*`).

## Native BASIC statement debugger (experimental)

Open **Debug → BASIC debugger** after the original OS has initialized main
memory. Select an unprotected program. The table shows its native token-stream
statements, physical source lines, byte offsets and breakpoint markers. Unknown
paired tokens appear as explicit hexadecimal escapes, not invented keywords.
The currently verified token display covers decimal expressions, assignments,
and If/Then/Else/IfEnd. A dash marks a structural Then token consumed by the
original If handler, which cannot have an independent breakpoint.

While paused, select a statement and toggle its breakpoint (or double-click
it). Start/continue the calculator, then run the program in the original PRGM
application. **Next statement** resumes execution until the next observed
native statement entry or end-of-program entry. It follows actual control
flow, including skipping untaken If branches; it is not a separate interpreter
or a fixed number of SuperH instructions. A CPU breakpoint, watchpoint, guest
error or manual pause can interrupt execution first. If a program is waiting
for input, normal calculator keys and ordinary Pause remain available.
**Disable** removes the BASIC binding and all its breakpoints. Disconnect links
before enabling it. BASIC bindings expire on cold restart, snapshot restore or
machine replacement, and are not copied into isolated forks.

The core recognizes a unique native statement classifier, verifies its caller
and decodes the actual source pointer from the original interpreter. It
validates the main-memory directory and object headers before resolving the
pointer to a program. Source breakpoints bind to program name, source digest
and byte offset, rather than a fixed RAM address: adding another program may
relocate an existing one without losing its breakpoints. Editing the source
invalidates the old digest; explicitly rebind a breakpoint to the new source.
No ROM patches, firmware fingerprint allowlists or guessed fallback addresses
are used. Unrecognized layouts refuse debugging.

Replay commands: `basic-programs`, `basic-debug-state`, `basic-debug-enable`,
`basic-debug-disable`, `basic-break-add "D" 8`, `basic-break-remove "D" 8`,
`basic-break-clear`, `basic-next`, `basic-resume`. `basic-next` arms the next
native entry and `basic-resume` continues past the current entry; follow either
with a bounded `wait CYCLES`. Inspect `basic-debug-state` to determine whether
an actual statement was reached. The last source offset can identify program
end, which is not an independently selectable source breakpoint. Other
structural tokens may be consumed internally by the native interpreter.

Local-only integration tests (`-DEMU98_TEST_BASIC_ROMS=...`, a semicolon-separated
list of privately owned complete images) generate BASIC programs using native
keyboard input. Tested SH4A versions: 02.02 and 02.05. Tests cover source offsets,
relocation, edited source identities, native arithmetic, true/false If branches,
and debugger state replacement. SH3 firmware, other firmware revisions,
protected/BASE programs, complete token rendering, BASIC call stacks, step-over/
step-out, and comprehensive control-flow coverage are not yet qualified. The
existing scalar inspector intentionally refuses unrecognized record metadata;
some real PRGM assignment records are currently refused even though their BCD
payload has been verified. No arbitrary scalar edits are enabled for those records.

# Desktop debug workspace

<figure class="emu-screenshot" markdown>
[![Native BASIC source and matrix debugger](assets/screenshots/basic-arrays.png)](assets/screenshots/basic-arrays.png)
<figcaption>Inspecting and editing native complex matrix elements while paused at a BASIC statement breakpoint.</figcaption>
</figure>

The Debug menu opens independent, dockable tools. Debug control exposes run,
pause, step, step over, step out, run to address, reset and a relative cycle
counter. CPU status, disassembly, breakpoints and data watchpoints retain their
existing engine semantics. Edit the disassembly address to suspend PC updates
in that field. Enter jumps to the typed address and Esc resumes following the
PC. The address marker is `*` for a regular breakpoint, `?` for a conditional
breakpoint and `+` for both. The toggle only changes regular breakpoints.
Use the Breakpoints panel to edit or remove conditions. While linked, the
disassembly remains readable and execution controls are disabled. Each memory view has its own address, range, search
and RAM editor. A memory visualizer interprets mapped bytes as packed 1-bit
MSB/LSB-first, grayscale 8-bit, or big-endian RGB565 pixels.

Hardware inspection reads copies of the modeled timers, RTC, cached MMIO
registers, interrupt queues and device state. It never reads a FIFO or clears
an interrupt flag. The port monitor optionally records actual guest CPU data
accesses to peripheral addresses, including reads, writes, widths, values and
instruction PCs. Execution trace records actual fetched instructions, including
delay slots. Each trace retains the newest 4096 entries and reports discarded
entries. The live view shows the latest 512 records. Pause the machine or
turn off capture to inspect the entire buffer. **Clear trace** affects only
the current channel and its overwrite count. Scroll up to review earlier
records while capture continues. Return to the last line to follow new records. Saving a snapshot excludes trace contents.

The system stack panel has two tabs: raw mapped 32-bit words at R15 with PR
and SPC, and a native call history. Enable capture to follow completed
BSR/BSRF/JSR instructions, RTS, exception/interrupt entry and RTE, including
delay slots. The newest 256 observed frames are kept. Turning off capture
freezes the list and records the CPU cycle. Turning it back on starts a
fresh stack because returns during the pause were unobserved. Unmatched returns mark
a discontinuity; no guessed frames are invented. This is execution-based
tracking, not static unwinding of an arbitrary saved state. Snapshot restore,
restart and manual CPU register edits discard prior history. Symbol watches
are user-defined addresses and widths. BASIC source stepping uses the separate
native interpreter debugger described below.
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
watches, not decoded Casio BASIC variables.

## Native system variables

The System variables dock resolves the native A–Z scalar table from two
independent pointer structures in the original OS 2.xx, not from a version
or hash allowlist. The leading complex flag and packed decimal payload are
checked independently of the unused imaginary half of a real scalar. PRGM
may leave stale imaginary or scratch data there, so it is not a type tag.
The three padding bytes of each used component must be zero. Uninitialized
and unsupported records are identified separately. Real and complex scalars are
rendered with all 15 mantissa digits and the decimal exponent of each component,
without conversion to binary floating point. Matrices, lists and other objects
are not decoded. Pause and disconnect links to edit a recognized initialized
scalar. Edits accept exact decimal or scientific notation, up to 15 significant
digits and normalized exponent -99..99. The native numeric type is preserved;
both components of a complex edit are validated before a single record write.
The desktop table separates name, type and value, with the address column hidden
by default. Select a variable and choose Edit or View memory. The complex editor
has separate real and imaginary inputs. Unknown or ambiguous layouts produce
no guessed table. Native tests cover real and complex inspection, pure imaginary
values, stale imaginary data in real records, precise editing, invalid edit
rejection, and subsequent original OS arithmetic.

## Headless and agent access

Replay supports `call-stack-capture on|off`, `call-stack-list`,
`call-stack-clear`, `basic-scalars`, `basic-scalar-edit A -2.5` and
`basic-complex-edit B 4.25 -1.5`.
The Python SDK exposes `debug.callstack.capture` (boolean `enabled`),
`debug.callstack.list`, `debug.callstack.clear`, `debug.basic.scalars` and
`debug.basic.edit` (string `name` and `value`), and `debug.basic.complex.edit`
(string `name`, `real` and `imaginary`). Complex entries in `basic-scalars`
include a `complex` object containing both exact decimal strings. Lists are structured JSON;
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
Display spellings for 1,135 non-ASCII character codes are generated from the
public Cahute fx-9860G character table (including operators, math functions,
commands and glyphs). Common debugger spellings are retained, and the output
marker is shown instead of silently dropped. Unmapped bytes remain hex escapes;
this is a display table, not a complete BASIC grammar or an editable source
round-trip format. A dash marks a structural Then token consumed by the
original If handler, which cannot have an independent breakpoint. See
`third_party/cahute/README.md` for attribution and regeneration.

While paused, select a statement and toggle its breakpoint, or click its
breakpoint cell. The current statement is marked separately with an arrow and
bold source text. Byte-offset columns are hidden by default. Start/continue the calculator, then run the program in the original PRGM
application. **Step into** resumes execution until the next observed
native statement entry or end-of-program entry. It follows actual control
flow, including skipping untaken If branches and repeated loop bodies; it is not a separate interpreter
or a fixed number of SuperH instructions. A CPU breakpoint, watchpoint, guest
error or manual pause can interrupt execution first. If a program is waiting
for input, normal calculator keys and ordinary Pause remain available.

**Step over** stops at the next observed entry at the same or shallower call
depth. **Step out** stops at the next entry in a caller. Both require a
validated current frame; Step out at top level is rejected. Explicit
source breakpoints inside a callee and ordinary CPU debug stops still apply.
The stack table shows the original program frames, most recent first, including
recursive calls to the same program. A caller offset is its saved resume
cursor (often a delimiter), not an invented call-site instruction. SH3 and
SH4A use different dispatcher and depth registers, with the same validated
60-byte frame layout. Unrecognized frames are not fabricated; a depth-based
step stops conservatively at the next recognized entry with an invalid frame.
Clearing the Enable checkbox removes the BASIC binding and all its breakpoints. Disconnect links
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
`basic-break-clear`, `basic-next`, `basic-step-over`, `basic-step-out`,
`basic-resume`. `basic-next` arms the next native entry and `basic-resume`
continues past the current entry; follow a stepping/resume command
with a bounded `wait CYCLES`. Inspect `basic-debug-state` to determine whether
an actual statement was reached. Its `step` and `frames` fields report the
armed stepping mode and live validated native frames. The last source offset can identify program
end, which is not an independently selectable source breakpoint. Other
structural tokens may be consumed internally by the native interpreter.

For recognized native PRGM return paths, `lifecycle_supported` is true.
`completion` is null until a tracked invocation exits. On normal completion,
explicit Stop, an error or AC/ON interruption, the debugger records `reason`,
`program`, `last` (last observed source location), `return_code` and
`error_code` (the native code, or null). The reason may be `unknown` when
an exit was observed without a qualified classification. Error code 3 is
identified as Math error; code 1 was observed for AC/ON interruption. A pending
step stops at the actual interpreter return/error boundary and is disarmed.
A freely running program does not pause solely because it ended. Qt shows
this result in its existing separate status and location fields. The result
is cleared on the next tracked invocation or debugger/session reset. Enabling
the debugger partway through an invocation cannot reconstruct its entry.
This is separate from a source end-marker breakpoint and is not snapshot state.

## Lists and matrices

The System variables dock has separate Scalars, Lists and matrices, and Strings tabs.
Select a native object in the catalog, then select a cell in the grid. Double
click or choose **Edit cell…** while paused. Real and imaginary values have
separate inputs; the grid preserves selection when values change. The list file,
row/column counts and numeric storage type are separate catalog columns.

The core resolves the native `main` object group structurally, using the folder
descriptor count, ordered offsets, object tags, dimensions and exact payload
lengths. Supported IDs are `1LIST1` through `6LIST26` (file and list number) and
`MAT_A` through `MAT_Z`. Real arrays contain 12-byte decimal records; complex
arrays store separate real and imaginary planes. Only the type bit determines
whether an element is complex; unused imaginary entries may be stale. The
inspector refuses unrecognized numeric records, never reinterprets their bytes.
A list is represented by N rows and one column. Matrices are row-major. Row and
column arguments are 1-based. Edits keep the native dimensions, element type and
other object metadata unchanged; both components are validated before a write.
Disconnect links before editing. Overlapping RAM freezes are rejected.
Creation, resizing, changing numeric types, Ans and other main-memory objects
are outside this increment; use the original calculator's menus and BASIC for
those operations. Unknown object layouts are not guessed.

CLI: `basic-arrays`, `basic-array-read 1LIST1`,
`basic-array-edit 1LIST1 2 1 -10.25`,
`basic-array-edit MAT_B 1 1 4.25 -1.5`. The read command returns dimensions,
list-file number (zero for matrices), complex-storage flag and row-major
cells with `real` and `imaginary` exact decimal strings or null. A null real
component indicates an unsupported record. A null imaginary component on a
recognized real value indicates a real cell, even in a complex-backed array.

Local-only integration tests (`-DEMU98_TEST_BASIC_ROMS=...`, a semicolon-separated
list of complete owned images or stock archive prefixes) generate BASIC programs
using native keyboard input. Verified firmware: SH4A 02.02 and 02.05; SH3 classic
02.00 and GII 02.04. Tests cover relocation and edited source identities, native
arithmetic, true/false If branches, repeated For loops, Prog, nested recursion,
explicit Return, depth-aware stepping, callee breakpoint priority, real scalar
and complex scalar inspection and edits, native real and complex array cells,
row-major matrix indexing, refusal without mutation, original array arithmetic
after editing, and debugger state replacement.
The Qt integration tests use these same owned images to exercise actual source
breakpoints, separate status fields, typed variable inspection, the complex
edit dialog, the list and matrix grid and exact cell editing, and native statement
stepping.
The same four ROMs exercise normal completion, explicit Stop, divide-by-zero,
AC/ON interruption, and source token boundaries. Other firmware revisions,
protected/BASE programs, exhaustive token rendering and execution semantics,
other native error codes, other native object layouts and broader GUI
interaction remain unqualified. Unrecognized return paths may require ordinary
Pause; bounded headless runs remain recommended.

## Interactive BASIC and native strings

When a native step is still armed inside a statement, the debugger displays **Step pending** (or **Step paused** after a manual pause), with the last observed program and line. A historical entry is not presented as a live stop or call frame. If the original LCD asks for input, use the calculator normally and the step will stop at the next recognized native statement. The Strings tab lists structurally validated native string records; literal quote bytes are preserved and unknown bytes are escaped. The SDK exposes the exact bytes as hex. While paused, an existing printable ASCII string can be replaced with text of identical byte length. The old value is checked again before writing. This does not create strings or reallocate memory. The compact BASIC preset tabs source and variable docks on short screens; taller and wider screens retain independent panes.

### Source navigation and changed values

Use the search box in the BASIC source pane to find text without hiding or reordering any source rows. The previous and next buttons wrap across matches and preserve original statement byte offsets; Enter advances to the next match. At a native stop the current-statement marker still follows execution. The most recently changed values are emphasized in scalar, list/matrix and string views. Comparing values uses the last observed values, not a trace of every intermediate write. Initial array selections are not treated as changes. The highlight remains through identical refreshes and changes when new values are observed.

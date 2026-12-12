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

The system stack panel displays mapped 32-bit words at R15, with PR and SPC
shown separately; it is not an unwinder. Symbol watches are user-defined
addresses and widths, not enumeration of CASIO BASIC variables. Native BASIC
source stepping, native variable decoding and timer/port editing are not yet
implemented. Memory editing is intentionally restricted to mapped writable RAM;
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

# SuperH Family (0.3 development)

The stable 0.2 machine remains the SH7305 profile. This development stage adds
hardware components before advertising new runnable profiles. A skin does not
select a processor, RAM geometry, or SD controller. A ROM size and CASIOWIN
signature do not establish compatibility with an individual hardware revision.

## SH3 reference MMU

`Sh3Mmu` models the documented SH7709S-class MMU independently of `Machine`,
`Sh4Mmu`, and frontend code. It implements the five MMU registers at the SH3
addresses, four ways by 32 sets, VPN index/ASID XOR index, 1 and 4 KiB pages,
LDTLB replacement, permissions, shared pages, initial writes, TLB flush and
fault register updates. Misses and invalid-tag hits have different exception
vectors. The physical bus interface uses the same canonical P2 alias as SH4A.

The model intentionally rejects multiple simultaneous valid hits (undefined by
the hardware specification). Uninitialized tags are modeled deterministically
as non-matching; loaded invalid tags remain observable after a flush. Indexed
entries can be inspected/set by the component API. The P4 memory-mapped array
interface, cache, silicon-specific errata and MMU pipeline hazards are not
implemented by this component. The 128-entry geometry is a
reference implementation, not an assertion about every SH7337/SH7355 revision.

The `sh3-reference-mmu` test links only the independent component. No ROM is
required. It verifies all privilege/read/write combinations, two page sizes,
ASIDs, shared pages, supervisor mode, collision replacement, flush and fault
metadata. The SH4A permission matrix is tested separately; the previous
privileged-write check incorrectly allowed writes to a PR=10 read-only page.
The fix preserves existing state formats and is covered by the ROM tests.

## SH3 CPU reference execution

`Sh3Cpu<Bus>` connects the shared integer executor to the reference MMU and
SH3 exception registers (TRA/EXPEVT/INTEVT at FFFFFFD0/D4/D8). It owns CPU,
pipeline and MMU state; the physical bus is injected. `Sh3Executor` selects
its architecture at compile time; existing SH4A instantiations retain their
old policy. The SH3 path rejects SH4-only control registers, cache operations,
atomic and unaligned-move encodings and plain-SH3 unsupported DSP/FPU opcodes.
Privileged control instructions trap in user mode. RTE fetches its delay slot
before restoring privilege and bank state. Alignment and translated-memory
faults restore the CPU checkpoint, including predecrement. Guest writes to
PTEH/PTEL/MMUCR and LDTLB drive subsequent translated fetches and reads.
Maskable interrupt entry observes BL and IMASK, saves SSR/SPC, updates INTEVT
and wakes SLEEP; the INTC and NMI/INTEVT2 routing remain SoC-specific.

`sh3-reference-cpu` verifies reset, shared arithmetic, rejected encodings,
user-mode TRAPA and RTE, guest TLB installation, translated fetch and data
access, SLEEP and maskable interrupt entry, and precise alignment/miss exceptions. It is a component fixture, not
a bootable Casio profile. The cache, P4 arrays, DSP, interrupt controller,
manual/double-fault reset and complete delay-slot legality remain unqualified.

## SH3 reference peripherals and reset-to-ISR execution

`Sh3Tmu` implements three 32-bit internal-clock countdown timers at the SH3
MMIO addresses, with TCOR reload, TCNT, TSTR start/stop, TCR prescaling and
write-zero-to-clear UNF. The supported peripheral-clock divisors are
4/16/64/256/1024. The three IPRA fields arbitrate level-sensitive timer
requests; equal priority favors the lower channel number. Acceptance leaves
UNF set until software clears it, and updates both INTEVT and the read-only
INTEVT2 latch. Physical/P1/P2 aliases of INTEVT2 are supported. Unsupported
RTC/external-clock selections and capture modes fail explicitly. The TOCR
latch does not simulate TCLK pin signaling. Prescaler phase is reset on a
start/stop or divisor change, a deterministic reference policy rather than
a measured silicon timing claim.

`Sh3Keyboard` implements the documented Casio SH3 keyboard-facing portion of
PFC: port A reads eight columns, B selects rows 0–7, and M selects rows 8–11.
The control-register pin modes and data latches distinguish active-low driven
rows from inputs. Multiple selected rows combine their pressed columns, and
output pins read their own latch. This is a digital, ideal-switch matrix;
settling delay, ghosting, analog contention, port-specific alternate functions,
key naming and ON interrupt routing still need board-specific qualification.
The model is based on published register and wiring descriptions, not imported
keyboard scanning implementation code.

`Sh3ReferenceSystem<Memory>` composes the CPU, MMU, TMU, timer interrupt
arbitration and keyboard GPIO without changing the SH7305 machine. The caller
supplies the physical memory bus and explicit peripheral-clock intervals; it
must not infer a hardware clock ratio from CPU instruction count. A sleeping
CPU can receive device clocks, and pending requests are presented only at
instruction boundaries. A reference reset clears CPU, MMU, TMU and key state while preserving the
RTC calendar and divider. This reference fixture is not exposed as a supported machine profile.

`sh3-reference-peripherals` tests width-aware MMIO, reset, underflow/reload,
masking, interrupt priority and retriggering, partition-invariant advancement
(including a maximum 64-bit interval), and GPIO scan/release across B/M. A
self-contained synthetic program starts at the CPU reset vector, initializes
SR/VBR, scans an injected key, configures the timer, sleeps, executes a guest
ISR which acknowledges UNF and reads INTEVT2, then returns with RTE and writes
a completion marker. No host register injection is used in that test.

## Experimental full physical board

`Sh3Board` composes the reference CPU, MMU, interrupt/keyboard devices and a
physical memory bus. The initial fx-9860G-era map uses 4 MiB flash at physical
0, 512 KiB RAM at 0x08000000, and byte-wide display select/data ports at
0x14000000/0x14010000, with P1/P2 aliases. These are the documented original
fx-9860G addresses, not proof that all revisions have identical geometry.
Unmapped accesses fail with their address and width instead of returning an
invented value. The default flash is read-only; explicit NOR identification
and geometry can enable the shared timed x16 model on a private in-memory
copy, including small boot sectors. There is no host flash writeback.

The original T6K11 LCD component implements R4/R7, all four counter modes,
20 GRAM pages, separate icon RAM, scroll start and display blanking. It
exports a logical 128x64 viewport (first 16 pages); physical wiring and
CDR/SDR orientation, analog power/contrast, nonstandard duty cycles, icon
rendering and later R8/R10 controller variants are not qualified. Analog
configuration is latched but not simulated. Clock intervals are explicit
reference ticks for TMU/NOR, not measured CPU/peripheral timing.

`sh3-reference-board` boots a complete synthetic flash image at A0000000,
configures the LCD and GPIO, scans a key, writes code to RAM, receives a timer
interrupt that updates the LCD, returns through RTE and executes RAM code.
Separate tests cover address aliases/bounds, GRAM wrap/read/scroll, protected
boot-sector rejection, timed program/erase, and unchanged input flash.

For owned, independently identified SH3 dumps, a bounded research-only CLI
entry starts at reset with read-only flash:

```sh
emu98-cli --sh3-probe owned-sh3.bin --steps 100000 --clocks-per-step 4 --frame lcd.raw
```

Optional repeated `--key ROW,COLUMN` holds matrix keys from reset (rows 0–11,
columns 0–7). `--steps` counts reference step intervals, including time spent
sleeping; default 1000, range 1–10000000. `--clocks-per-step` defaults to 1,
range 1–1024. Output JSON reports budget/fault, last attempted instruction PC,
current PC, cycles, interrupts, exceptions, illegal count, LCD writes and flash
hash. Unsupported device accesses or illegal opcodes stop with exit 1. Exit 0
means only the requested budget completed, not that an OS booted. Input errors
and output collisions exit 2. Frame files are 1024 raw bytes, created exclusively.
The known SH7305 Bootcode fingerprint is rejected even on modified OS images;
unknown images still require explicit user selection. No SH3 profile is exposed
by `--profiles` or Agent API until native acceptance.

## Reference RTC and explicit clock domain

`Sh3Rtc` covers the SH7709S byte-access registers FFFFFEC0–FFFFFEDE:
R64CNT, seven BCD calendar counters, six masked alarm fields and RCR1/RCR2.
It implements leap-day and two-digit-year rollover, START versus RTCEN,
RESET and immediate ADJ rounding, the carry/alarm/periodic flags, and seven
periodic rates from 1/256 second through 2 seconds. It routes ATI/PRI/CUI
(events 480/4A0/4C0 hexadecimal) through IPRA bits 3:0; TMU precedes RTC at
equal priority and RTC chooses alarm, periodic, then carry. Guest ACK clears
pending flags; accepting an interrupt does not clear them. Power-on reset
preserves the modeled battery calendar and divider, clears interrupt controls
and disables alarms. An invalid partially set calendar is kept stopped.

No host wall clock is consulted: the initial date is deterministically
2000-01-01 at midnight (weekday 6). `advance_ticks` supplies 1/256-second
quanta, including the half-cycle phases of R64CNT. An explicit P-clock rate
in 256..1000000000 Hz converts supplied peripheral clocks using an integer
remainder accumulator; rate zero (the default) leaves the RTC undriven.
One advancement call is bounded to one day. These are reference semantics,
not measured Casio clock-tree or oscillator phase behavior. Calendar writes
while START is set and invalid BCD/date values fail explicitly. Alarm checks
are evaluated on calendar-second boundaries and upward adjustment; analog
settling time, exact flag races and battery persistence across process runs
are not modeled. FRQCR, PLL and full standby transitions are still unqualified.

`sh3-reference-rtc` exercises BCD/calendar boundaries, control flags, all
periodic rates, priority and pending-source preservation, clock partition
invariance and RTC wakeup. The full board fixture also boots a separate
synthetic ROM which sets up IPRA and RCR2 itself, sleeps, acknowledges its
RTC interrupt and returns to a RAM completion-marker write with RTE.

The probe now accepts `--peripheral-hz N` to select an explicit reference
clock rate, reports that rate and the BCD seconds / R64CNT values, and
accepts `--trace-depth N` (0..4096, default 0). When enabled, the JSON
`trace` contains the last N pre-step states in chronological order, including
the faulting attempt: step, PC, SR, SP, PR, cycles and sleeping state.
It does not read the guest bus or alter the emulation to capture state.
The trace counts attempted reference step intervals, not retired instructions;
sleeping and interrupt-only intervals can appear. It is not a bus transaction
trace or a supported-machine debug API.

## Reference watchdog and module stop

`Sh3Wdt` implements the SH7709S watchdog and interval timer (manual sections
6.2, 8.2, 8.5, 9.6–9.8). WTCNT/WTCSR are byte-readable; writes require
16-bit transfers with 5A/A5 keys respectively. The eight dividers are
1, 4, 16, 32, 64, 256, 1024 and 4096 P-clock ticks. Wrong keys have no
effect. WOVF/IOVF are hardware-set, software-clear latches. Mode or divider
changes while enabled are rejected as unqualified; divider phase is reset
on start/stop or divider selection changes. ITI (event 0x560) is routed
through IPRB bits 15:12, below TMU and RTC on ties. Watchdog mode records
the reset class selected by RSTS and stops the board at the diagnostic
boundary: it does not substitute a CPU-only reset for a full chip reset.
The final failed step may have partially advanced devices; probe clocks
count only completed board intervals. Reset pulse duration and register
retention for automatic resets are not modeled.

STBCR supports documented bits and module-stop behavior for modeled devices:
MSTP2 clears TSTR and freezes TMU counts; MSTP1 blocks guest RTC register
access while the battery calendar continues. SCI stop is a latched bit only.
Deep standby SLEEP fails explicitly rather than silently entering ordinary
sleep. Wake/oscillator settling, STBCR2, FRQCR and PLL are not implemented.
The SH3 CPU permits sleep cancellation by a higher-priority interrupt even
with SR.BL set, while continuing to enforce IMASK.

The independent WDT suite covers all eight divisors, keyed writes, flags,
maximum intervals, reset classification, module stop, and interrupt entry.
The board fixture configures WDT entirely in guest code, sleeps, acknowledges
ITI in a guest ISR, returns through RTE and writes a RAM marker. The probe
JSON reports WDT counter/control and STBCR alongside the existing RTC and
CPU state; its synthetic reset-mode regression verifies the stop reason.

## Integration gates

- Identify full, owned SH7337/SH7355 flash dumps and document board-specific
  memory maps, register signatures and geometry. Do not infer a CPU from a
  product name or offer an unimplemented profile in `--profiles`.
- Adapt the shared integer interpreter to architecture-specific instruction
  legality, exception registers, alignment and reset behavior; test those
  paths independently before connecting devices.
- Connect the reference GPIO, TMU and timer interrupt routing to actual Casio
  board profiles, qualify the remaining INTC/clock-tree/RTC/LCD/flash paths,
  and boot owned ROMs before registering any new profile.
- Preserve existing SH4A save-state identity and all public interfaces.

## References

- Renesas, *SH7709S Group Hardware Manual*, REJ09B0081-0500, rev. 5.00,
  September 2003, sections 3.2–3.7 and 4.2:
  https://www.renesas.com/en/document/mah/sh7709s-group-hardware-manual
- Renesas, *SH7709S Group Hardware Manual*, sections 4.3, 6.2–6.4, and 12.1–12.3
  (interrupt event registers, priorities and TMU); sections 13.1–13.4 (RTC).
- Published Casio SH3 port A/B/M keyboard wiring and scan behavior:
  https://www.casiopeia.net/forum/viewtopic.php?p=14201
  and https://www.planet-casio.com/Fr/forums/topic15346-1-le-keysc-gestion-du-clavier.html
- gint hardware identifiers (calculator-family and processor distinctions):
  https://classpaddev.github.io/wiki/gint/reference/kernel/hardware/

- gbl08ma et al., *fxReverse* hardware research, chapter 2 (SH3-era memory map):
  https://tny.im/dl/fxReverse2x.pdf
- Toshiba, *T6K11*, 2001-03-13, command definitions and address counters:
  https://dtsheet.com/doc/255057/toshiba-t6k11
- Community documentation of the original vs. later LCD command differences:
  https://www.planet-casio.com/Fr/forums/topic16862-1-outil-pour-rendre-compatible-un-add-in-graph-35-e-ii.html

No third-party implementation is imported. The hardware behavior is derived
from the manual; actual Casio SoC differences still require validation.

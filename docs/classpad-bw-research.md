# Monochrome ClassPad bring-up (cp-bw)

This branch starts hardware research for ClassPad 300, 300 Plus, 330, and
330 Plus. None is admitted as a normal Emu98 calculator session yet.
The older ClassPad updater uses PVOS containers; the 330 Plus updater has
CASIOABS/CASIOWIN markers. Neither establishes fx-series memory maps,
keypads, LCD controller behavior, or peripheral defaults.

| Target ID | Product | CPU/SoC candidate (not board-verified) |
|---|---|---|
| classpad-300 | ClassPad 300 | SH3 / SH7291 |
| classpad-300-plus | ClassPad 300 Plus | SH3 / SH7291 or SH7337 (conflicting reports) |
| classpad-330 | ClassPad 330 | SH3 / SH7291 or SH7337 (conflicting reports) |
| classpad-330-plus | ClassPad 330 Plus | SH4A / SH7305 |

Official product specifications establish the portrait 160x240 display and
stylus input for the 330 family. Earlier models have the same nominal raster.
Exact digitizer bounds (including the printed icons), electrical wiring,
address map, flash chip, installed RAM, and IRQs are still to be verified.
The SoC candidates are provisional community identifications, not automatic
ROM detection or proof of hardware equivalence. The CP330 official manual,
section 16-13, illustrates a CP-Type1 / SH7291 Processor hardware dialog;
the SH7337 assignment in a 2012 forum discussion was explicitly a guess.
Prioritize SH7291 evidence, while retaining unresolved board revisions.
See https://support.casio.com/pdf/004/CP330ver303_Eng.pdf#page=881
and https://www.cemetech.net/forum/viewtopic.php?p=176711 .

Public update archive indices for investigation (not bundled firmware):
- https://tiplanet.org/forum/archives_voir.php?id=19806 (1.24)
- https://tiplanet.org/forum/archives_voir.php?id=343029 (300/330 3.06.4000)
- https://tiplanet.org/forum/archives_voir.php?id=1889845 (330 Plus 3.10.7000)

An update package must not be treated as a complete dump without inspecting
its format and covered address ranges. No proprietary ROM bytes are added.

## Execution, display and pen interfaces

The research executable emu98-cp-bw-probe shares Emu98's SuperH instruction
executor. Its external ROM/RAM mappings, entry point and optional SP are
explicit arguments, not assumptions from an unrelated model. The ROM is
read-only; P1/P2 aliases resolve to physical memory. Unknown bus accesses,
exceptions requiring unmodeled hardware, or ROM writes stop the probe.
It does not continue after a partially executed fault.

    cmake -S . -B build-cp -DEMU98_QT=OFF -DEMU98_WARNINGS_AS_ERRORS=ON
    cmake --build build-cp --target emu98-cp-bw-probe emu98-cp-bw-tests
    ctest --test-dir build-cp -R classpad-bw --output-on-failure
    ./build-cp/emu98-cp-bw-probe models

The probe's help describes explicit map arguments. Exit 3 indicates a
hardware/CPU stop, 2 invalid input, and 0 a budget or guest sleep.
Optional LCD capture reads a caller-identified RAM span and writes P4 PBM
at 160x240, with explicit stride, bit order and polarity. This does not
assert that the real LCD controller uses that layout.

The digitizer provides independent normalized full-panel contact coordinates,
press/drag/release/cancel, generation, and generic ADC sample resolution and
polarity. This preserves the lower touch-icon strip rather than turning it
into keyboard shortcuts or squeezing it into the LCD. The frontend supplies
the measured panel rectangle. Real ADC channels and pen IRQs are not invented;
the actual firmware cannot yet receive these inputs.

## Bring-up gates

1. Acquire and identify local, owned complete dumps or documented firmware
   regions for each revision; establish CPU/reset/RAM/flash maps.
2. Trace actual firmware execution, then implement clocks, interrupt
   controller, timer, flash and LCD peripherals according to observed
   accesses and hardware references. No OS-specific PC skips.
3. Determine touch sensing, calibration and physical icon-strip geometry;
   wire the digitizer to actual guest peripheral accesses and interrupts.
4. Connect framebuffer and input to normal runtime, Qt and automation.
   Verify mouse and real touch, drag, release outside, four-corner
   calibration, original OS and applications.
5. Admit each model to the normal catalog only after real firmware tests.

Synthetic tests use tiny SuperH programs and explicit test-only mappings.
They establish CPU execution and contact/frame semantics, not actual OS
boot or ADC/LCD register compatibility.

## Initial verification (2026-12-14 UTC)

The initial commit's nine relevant source blobs (including shared CPU
headers and executor) were independently copied and verified against their
Git blob SHA-1s. GCC 14.2 compiled the probe and regression executable using
C++20, -Wall -Wextra -Wpedantic -Werror. Core tests passed, including an
ASan/UBSan build. CLI execution on all four research identities produced
identical expected 160x240 PBM output from a synthetic guest instruction
sequence. An unknown MMIO read stopped with the expected address, width,
and PC; an existing output file was rejected. Full repository/Qt regression
and actual ClassPad firmware execution are not established by these tests.

The three update archives above were downloaded to a private research
workspace (12,071,289; 14,549,889; 16,531,636 bytes respectively). No binary
has been committed. Their complete boot coverage and memory maps remain
unverified.


## Updater and reset-path observations (2026-12-14 UTC)

- 3.06.4000 (300/330): InstallShield -> MSI -> SZDD stream (4,598,352
  bytes). Standard SZDD decoding consumes the entire stream and produces
  8,585,296 bytes (0x830050), SHA-256
  225bcef8cddafc216dc78b813d9bcb8f8ee0a79ac76380cac7fa29a787b87ac1.
  CASIOPVOS200U headers at 0 and 0x800, another PVOS header at 0x4000,
  CP430/CP431 and SH7291 Processor strings, code near 0x4800/0x5000,
  CASIO CLASS PAD OS DATA at 0x830000. This is an update container, not a
  reset-vector flash dump. Entry and relocation remain unverified.
- 3.10.7000 (330 Plus): ZIP contains OSupdateDLL.dll. Its RCDATA 3069 and
  3070 (language 1033) contain raw DEFLATE plus CRC32/ISIZE trailers.
  The initial naive decoding (superseded below) failed integrity checks: 3069 length 0x106fa vs 0x106fb,
  CRC df88ac03 vs 6ed8a47e; 3070 length 0xd60003 vs 0xd60000, CRC
  bcc17213 vs cf2116b3. The latter starts with SuperH instructions, has
  CASIOABS at 0x338 and GY437 / RENESAS SH730501 descriptors. Do not
  distribute or admit the suspect decoded bytes as a valid ROM.
- Diagnostic only: executing the 3070 decoded candidate with entry
  0xa0000000, ROM base 0, provisional external RAM at 0x08000000,
  size 0x80000, reaches the first BSC write (0xfec10000, PC 0xa0000016)
  after 11 model cycles in array-only mode. Explicit --sh7305-reset
  allows the limited BSC/CPG/CCR configuration subset and 16 KiB RS RAM;
  execution reaches MMUCR (0xff000010, instruction PC 0xa0000030,
  current PC 0xa0000034) after 24 cycles. Register reset reads not
  established by writes remain strict faults. No bus timing, real clock
  gating, interrupts, MMU or touch-controller behavior claimed yet.
- GCC 14.2 native C++20 warning-as-error regression passes, including
  guest BSC write/readback, CCR invalidate bits, RS RAM byte ordering
  and instance isolation, unsupported widths and addresses, and
  default strict mode. GCC 15.2 Bridge build reproduced the above
  diagnostic on the locally held candidate. Neither is a full OS boot.


### Local payload inspection

    python tools/classpad_bw_firmware.py PATH
    python tools/classpad_bw_firmware.py PATH --output NEW_DIRECTORY
    python tools/test_classpad_bw_firmware.py

PATH is an extracted SZDD stream, OSupdateDLL PE, or ZIP containing that DLL,
not the whole InstallShield installer. The reader locates RCDATA by the
PE directory, bounds input and decompressed data, verifies the DEFLATE
CRC32 and length, and checks SZDD length and complete consumption. PVOS
is labeled as an update container, not a flash image. A failed resource
prevents all output. No proprietary data or installer execution is needed
for the generated-fixture regression. CTest classpad-bw-firmware runs it
when Python is available.


### Shared SH4 MMU integration

The 330 Plus reset mode now reuses Emu98's Sh4Mmu, including MMUCR
invalidate/enable, PTEH/PTEL/PTEA, guest LDTLB and translated reads/writes.
MMU register values must be established before use; a translation fault
stops with virtual address and exception code/vector rather than
dispatching an unimplemented board exception. Synthetic native regression
verifies instruction-driven mapping, P2 alias consistency and invalidation.
The earlier 24-cycle reset diagnostic precedes this change.


## PV-S1600 reference board and native PVOS entry

The archived 2002 PV-S1600 SDK (TI-Planet archive 290007,
https://tiplanet.org/forum/archives_voir.php?id=290007) is a particularly
useful SH7291 reference. SHA-256 of the 11,766,428-byte installer:
c63484902c8202dcbf104422ec70dc0b7f910924a6cf504f2e45c936dfd755b0.
Its appended Microsoft cabinet begins at 0x1fcee; a nested InstallShield
cabinet contains PV-S1600.dlm and initial ROM/NAND/RAM .mem files.
A further CASIO SimSH.CAB contains CPU7291.dll, NandFlash8A.dll,
LCD3027T6C23A.dll and LCDGY502A.dll. These are private reference inputs,
not files distributed with Emu98. No vendor executable was run.

The DLM gives the following **PV-S1600**, not ClassPad, board configuration:

- SH7291, 14.7 MHz crystal, 32768 Hz RTC; 4 MiB ROM at 0xa0000000;
  8 MiB RAM at physical 0x0c000000.
- NAND main 16 MiB, spare 512 KiB, ID 0x9873, 32 pages/block.
  CE/CLE/ALE/RE/WE/WP = J2/J0/J6/J1/J5/J7, power G2, busy M4.
- LCD3027/T6C23 model, left interface at 0x14004000 (physical),
  E1 chip-select, C0 row select, F0 reset, F1 display blanking.
  The PV LCD is 160x160, not the 160x240 ClassPad display.
- Resistive touch interface: M0..M3 = TPO0..TPO3, G6 = TouchOn;
  TXR -> L0, TYD -> L1/L3/H2. The interface DLL labels TPO0 TX enable,
  TPO1 TY enable and TPO2 TY select. These are reference-board signals,
  not yet verified ClassPad GPIO/ADC routing.
- DLSimMem files still need their record format established; the sparse
  containers must not be treated as raw memory dumps.

### Native diagnostic replay

3.06.4000 PVOS image (SHA-256
225bcef8cddafc216dc78b813d9bcb8f8ee0a79ac76380cac7fa29a787b87ac1):
header entry 0x8c024800 corresponds to a real jump stub at container offset
0x4a00. Its literal target 0x8c024f74 resolves to an initialization function
at offset 0x5174. This supports a research mapping (a 0x200 difference
between container and linked offsets), not a qualified flash loader.
Using the same image under each of the three old model identities:

    emu98-cp-bw-probe run-ram MODEL IMAGE 0x8c024800 0x8c024800 0x0c000000 0x1000000 100000 --offset 0x4a00 --length 0x7f5600 --sp 0x8cfff000

All three execute 15 model cycles and stop on a 16-bit read at
0xa4000016, instruction PC 0x8c0563ce. This address is consistent with
IPRC on related SH3 parts (SH7705 Linux register definitions / hardware
manual); SH7291-specific behavior requires verification. RAM extent and
initial SP are provisional. This is one shared firmware experiment, not
three independently qualified hardware revisions or cold boots.

330 Plus: after the SH7305 PFC configuration subset, the same diagnostic
reset candidate executes 37 cycles (previously 31), then stops on a
16-bit write at 0xa4520004 (PC 0xa00003d0), consistent with RWDT control.
This is unchanged with either of the trial external RAM bases.
This earlier candidate failed its compression integrity checks and is
superseded by the verified extraction below. No watchdog, SH7291 interrupt delivery,
ClassPad LCD controller, ADC channel or touch IRQ has been qualified.

GCC 15.2 C++20 warning-as-error builds of the committed probe and native
regression pass, including explicit RAM entry and PFC access-width tests.
Full project and Qt acceptance are not claimed.


## Verified 330 Plus updater reconstruction and SH7291 register evidence

The initial malformed extraction is superseded: the update DLL itself
restores an omitted byte at raw DEFLATE offset 0x2ff6. The related
ClassPad/Graphing Calculator updater format was previously documented at
https://the6p4c.github.io/2018/01/15/hacking-the-gc-part-1.html .
The 330 Plus DLL contains the corresponding x86 immediate stores at file
offsets 0x319b (0xf7) and 0x31d2 (0xab). The offline extractor reads the
constants from PE executable sections, requires a unique CRC32/ISIZE
valid restoration per resource, and refuses invalid data. No vendor code
was executed. Both recovered regions match independently decoded bytes:

| RCDATA | Restored byte | Size | CRC32 | SHA-256 |
|---|---|---:|---|---|
| 3069 | ab | 67323 | 6ed8a47e | bfb0a806c82cac64eebfe24b0981eaa4473c679eb785dd35d762882b4ff2d976 |
| 3070 | f7 | 14024704 | cf2116b3 | bf54256d1a578490d7c30992d39534170f1568bc504cac8c98b7662ec863fc51 |

3070 has CASIOABS at 0x338 and CASIOWIN at 0x20000, OS 03.10.7000.
The CRCs establish updater-region integrity, not complete physical flash
coverage. No firmware bytes are committed.

Static inspection of the original PV-S1600 CPU7291.dll register
descriptors provides independent SH7291 SoC evidence (not proof of
ClassPad board pin wiring). In P2 notation:

| Register group | Addresses | Width |
|---|---|---|
| IPRA/B | fffffee2, fffffee4 | 16 |
| IPRC/D/E | a4000016, a4000018, a400001a | 16 |
| IPRF/G/H | a4080000, a4080002, a4080004 | 16 |
| ICR0/1/2, PINTER | fffffee0, a4000010, a4000012, a4000014 | 16 |
| IRR0/1/2 | a4000004, a4000006, a4000008 | 8 |
| PGCR/PHCR/PLCR/PMCR | a400010c, a400010e, a4000114, a4000118 | 16 |
| PGDR/PHDR/PLDR/PMDR | a400012c, a400012e, a4000134, a4000138 | 8 |
| ADDRA-D | a4000080..a4000086 (step 2) | 16 |
| ADCSR, ADCCSR, ADCUST, ADPCTL | a4000088, a400008a, a400008c, a400008e | 16 |
| NAND controller registers | a44b0000..a44b0028 (step 4) | 32 |
| FLTRCR | a44b002c | 8 |

The explicit --sh7291-init option implements zero-reset interrupt
priorities and idle byte-wide IRR flags (no attached IRQ sources, guest
writes cannot raise flags). It is not an interrupt delivery model.
The SH7305 reset option implements disabled RWDT counter/clock selection
with keyed word writes and byte reads. Starting the watchdog or
performing unsupported status operations still stops.

Replay at f4e3d92, using the verified 3070 region, reaches a 32-bit
read of PLLCR at 0xa4150024 (PC 0xa00003ea) after 47 model cycles.
The shared older PVOS RAM entry reaches IRR0 at 0xa4000004 after
19 cycles with --sh7291-init. The subsequent IRR implementation has
native regression coverage. Three model labels use the same PVOS
image; this does not qualify three distinct boards. Clock/reset
values, actual interrupt sources, touch ADC and pin routing,
LCD/NAND behavior, complete OS startup and normal Qt sessions remain
unverified.

Native GCC 14.2 and Bridge GCC 15.2 warning-as-error targeted
regressions pass for f4e3d92. The four Python updater tests pass,
and local ZIP extraction agrees byte-for-byte with the independent
CRC-verified restoration. The later IRR change passes native targeted
C++ tests. Full-repository and Qt regressions have not been run.


## SH7291 GPIO, pen-detect plumbing and SH7305 clock diagnostics

Static examination of CPU7291.dll's register initialization/write
handlers establishes the following PFC reset values and masks (reference
SoC, not measured ClassPad board straps):

| Port | Control reset | Control mask | Data pins |
|---|---:|---:|---:|
| A/B | 0000 | ffff | ff |
| C | f000 | ffff | ff |
| D | f0cc | ffff | ff |
| E | a0ba | ffff | ff |
| F | 22aa | ffff | ff |
| G | 0200 | ffff | ff |
| H | 3c00 | 3fff | 7f |
| J/K | 0000 | ffff | ff |
| L | 0000 | 00ff | 0f (input only) |
| M | 20aa | 33ff | 5f |
| N | aaaa | ffff | ff |

PLDR has no writable data bits. GPIO reads distinguish output latch,
external input and internal pull-up; unresolved floating inputs stop.
The explicitly configured pen-detect wire exposes press/release
to a GPIO input. It is diagnostic wiring, **not** a qualified ClassPad
touch circuit. Axis conversion and interrupt delivery remain unmodeled.

SH7291 FRQCR reset 0x1003/mask 0x1333, masked interrupt configuration,
and disabled keyed watchdog accesses follow original simulator handler
evidence. Active watchdog operation stops with the write value.
The SH7305 clock experiment uses explicit --pll-seed and --frq-seed
values. It models a provisional 32-cycle busy interval and self-clearing
FRQCR kick; it does not assert actual oscillator frequency, clock
settling time or hardware reset defaults. Without the seed, unknown
clock values still stop. Register references:
https://www.casiopeia.net/forum/viewtopic.php?p=14258
and https://cemetech.gitlab.io/wikiprizm/Technical_Documentation/Peripherals/Clock_Pulse_Generator/.

### Firmware replay

Using the shared 3.06.4000 PVOS RAM entry from above, GPIO alone reaches
34 cycles at PHDR (floating input). With explicit experimental H pin
levels --gpio H:0x7f:0x7f, and the new disabled WDT/INTC/FRQCR model, each
of the three old model identities reaches 64 cycles and stops on the
active WDT write 0xa585 to 0xffffff86, instruction PC 0x8c05634c.
The external levels are a diagnostic hypothesis, not a verified board
strap. The three identities still share one firmware/mapping experiment.

With CRC-verified 330 Plus region 3070, --sh7305-reset --pll-seed 0x5000
--frq-seed 0 (or 0x0f011112), ROM base 0, entry 0xa0000000, physical
RAM base 0x08000000/size 0x1000000, execution reaches 162 model cycles
at the EXPEVT read (0xff000024, PC 0xa0000040). This is a diagnostic
clock configuration, not a qualified cold boot.

GCC 15.2 C++20 warning-as-error build and targeted C++ tests passed on
these exact source files, including pen press/release, GPIO masks,
stopped watchdog and clock seed/settling behavior. Full project/Qt
regressions are not yet established. The optional formatter in the
Bridge environment could not run due to missing shared libraries.


## Timed WDT, ADC and independent boot ROM (2026-12-14 UTC)

SH7291 WDT uses the independently inspected reference divisor table
(1, 4, 16, 32, 64, 256, 1024, 4096), a running counter, keyed writes,
interval overflow and write-zero-to-clear flags. One model cycle is
provisionally treated as one peripheral clock tick; physical clock
ratios, reset dispatch and interrupt dispatch are not qualified.
Pending enabled interrupt/reset conditions stop rather than disappear.

The SH7291 ADC uses the reference register masks and reset values,
single/scan conversion, 10-bit left-aligned samples and nonzero
conversion latency (32 selected peripheral clocks, divider 4/8/16/16).
Custom triggers and IRQ delivery remain strict stops. Explicit analog
channel levels and pen-axis bindings can be configured via --adc-level
and --adc-pen; released levels and polarity are supplied by the caller.
The guest regression starts a conversion with MOV.W, polls ADF and
loads the converted sample. The ClassPad board channel/electrode mapping
and physical calibration have not been established. No fixed wiring is
inferred from the PV-S1600.

The RAM-entry probe can now map an independently supplied read-only Boot
ROM using --boot-rom PATH [--boot-rom-base ADDRESS]. The synthetic
regression calls a genuine ROM instruction sequence from RAM and returns;
overlapping mappings and writes/replacement are rejected. This does not
synthesize the ClassPad Boot ROM or implement its services as host shims.

Native firmware replay with the previous diagnostic GPIO/clock seeds:

- 3.06.4000 PVOS shared RAM-entry experiment: all three older model
  identities execute 4,714 model cycles, including the original WDT
  polling loop. They stop at fetch 0xa0009f00, PR=0x8c056202, R0=0x2a,
  R4=8. Multiple call sites in the PVOS image and the separate
  28,384-byte updater helper (MSI stream 14) use this Boot ROM entry.
  The helper itself calls the missing service; it is not the missing
  ROM. A genuine matching boot region is needed. No service was skipped.
- CRC-verified 330 Plus 3.10.7000 region 3070: architectural EXPEVT
  power-on value and masks, disabled PLL2/SSCG, and diagnostic module
  clock configuration advance execution to 209 model cycles at PFCR
  0xa405010a (PC 0xa0000888). PFCR reset value remains unknown.
  External RAM base 0x08000000, 16 MiB trial size, explicit PLL seed
  0x5000 and FRQ seed 0. The size and oscillator settings remain
  hypotheses. The guest accesses 0x8804ca24 before this point;
  a 0x0c000000-only RAM mapping stops there.

GCC 15.2 C++20 -Wall -Wextra -Wpedantic -Werror builds and targeted
regressions pass. The four touched C++ files were formatted with the
existing wheel-local clang-format and compiled/tested again. No
proprietary firmware bytes are committed. Full project/Qt acceptance
and actual ClassPad OS touch handling remain unverified.

References: SH4A software architecture EXPEVT reset/event semantics
(https://www.renesas.com/en/document/mas/sh-4-software-manual);
SH7305 register inventory (https://www.casiopeia.net/forum/viewtopic.php?p=20681);
the original PV-S1600 SDK CPU7291 register and conversion handlers.


## SH7305 PFC reference, RTC wait, and SDRAM mode initialization

The optional --sh7724-pfc mode reuses the SH7291 GPIO implementation
with a separate 19-port SH7305 register table and neighboring SH7724
reference reset values (REJ09B0560 section 48). SH7305-specific PULCR
reset values are unknown; --pull-seed explicitly supplies a byte seed
for these configuration latches. Their electrical effects are not
qualified. The reference port masks and pulls are not a measured
ClassPad board pinout. Port P is not assigned an invented reset value.

The R64CNT subsecond divider is shared with Machine::rtc_read; the
probe's --rtc-hz sets the model-cycle rate for the running oscillator.
Calendar registers, alarm and interrupt delivery are not implemented.
BSC SDMR2/3 are write-only address-encoded SDRAM mode commands, and
protected refresh configuration words require the 0xa55a key.
Actual DRAM geometry, refresh timing and retention are unqualified.
References: https://www.casiopeia.net/forum/viewtopic.php?p=14588 ,
https://prizm.cemetech.net/Technical_Documentation/Peripherals/Real-Time_Clock/ ,
https://www.renesas.com/en/document/apn/sh7705-group-sh7720-group-sdram-interface-application-note
(table 3.1, related SoCs).

Using verified CP330+ region 3070 (3.10.7000), the following reference
experiment advances through the genuine RTC wait and SDRAM mode write:

    emu98-cp-bw-probe run classpad-330-plus IMAGE 0 0xa0000000 0x08000000 0x1000000 10000000 --sh7305-reset --pll-seed 0x5000 --frq-seed 0 --sh7724-pfc --pull-seed 0 --rtc-hz 30000000

Both pull seeds 0 and 255 reached the SDMR3 write after 703145 model
cycles before that command was implemented. With the command model
the seed-0 run reaches 703157 cycles, stopping at EXPMASK
(0xff2f0004, PC 0xa000047c, value zero). This is not a complete
boot; the provisional clock rate, pull reset, RAM extent, SDRAM
behavior and ClassPad board signals are not qualified.

The original PV-S1600 SDK DLSimMem containers use sequential raw and
repeat records, with a zero-length terminator. The ROM records expand
to 4 MiB but non-fill sections remain encoded; their content at offset
0x9f00 is not verified executable code. The loader at 0x10008136 in
DLSim32A.dll dispatches data to the device callback. No ROM substituted
for the missing ClassPad Boot ROM. The older PVOS path remains blocked
on that real boot dependency.

Targeted GCC 15.2 -Werror core and CLI builds and C++ regressions passed
for the applied patch. Full project/Qt testing is not established.

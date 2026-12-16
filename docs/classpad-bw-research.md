# Monochrome ClassPad bring-up (cp-bw)

For the current 330 Plus Qt, CLI and Agent instructions, see
[ClassPad B&W](classpad-bw.md). The following notes record earlier
bring-up experiments. Later measurements supersede earlier stops.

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
explicit arguments, not assumptions from an unrelated model. The input image stays
read-only. By default, P1/P2 aliases resolve to physical memory. Unknown bus accesses,
exceptions requiring unmodeled hardware, or unmodeled ROM writes stop the probe.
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
the measured panel rectangle. The diagnostic ADC and pen-detect GPIO can receive these inputs.
Physical channel assignments, pen IRQ wiring and OS calibration remain open.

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

## 330 Plus native display and storage initialization

Use the verified **3.10.7000 RCDATA 3070** region described above.
The updater region ends at physical 0x00d60000. With the options below
but no erased extension, execution stops at the first absent read,
0xa1000000 after 8,060,397 model cycles. This is the expected result for
the partial image. No OS entry point, return value or instruction is patched.

To test a blank tail and save the guest's boot splash, use a fresh output
filename. The script checks the size and SHA-256 of the input, runs twice
with opposite port R input levels and compares the complete binary P4 frames.

    python3 tests/classpad_bw_boot.py ./build-cp/emu98-cp-bw-probe IMAGE --save splash.pbm

The same test is available in CTest by configuring
`-DEMU98_TEST_CP330_PLUS_REGION=/absolute/path/to/IMAGE`. It is opt-in.
A direct probe invocation for the second run is

    ./build-cp/emu98-cp-bw-probe run classpad-330-plus IMAGE 0 0xa0000000 0x08000000 0x1000000 22571523 \
      --sh7305-reset --pll-seed 0x5000 --frq-seed 0 --sh7724-pfc --pull-seed 0 \
      --rtc-hz 30000000 --sh7305-boot 14745600 --nor-x16 --erased-to 0x2000000 \
      --gpio R:255:255 --panel-pbm panel.pbm

At this checkpoint the guest has written 24,962 display data bytes.
The panel shows the four icons and ClassPad logo. The PBM hash is
`dfdf1a799065ad9f20e9cdb0d11a0232e95fbd9fb9515e06af275c624deb2d3d`.
The panel is reconstructed from bus traffic. PR4 selects address vs data
on the 8-bit port at 0xb4008000. The guest issues low then high address
bytes, performs a dummy read before pixel reads and increments the cursor
on data. The 160x240 MSB-first window begins at byte 10 with a 30-byte
pitch. See guest routines near 0x800366fc, 0x80036c2e and 0x80036c94.
This is independent of the earlier RAM capture option. Scrolling, contrast,
panel power and the complete extent of controller memory are unverified.

The clock rates, RAM extent, PFC reset and pin levels are hypotheses.
`--sh7305-boot` takes a trial peripheral clock and requires `--rtc-hz`
(model cycles per second). It enables these specific experiments:

- SH4A priority/mask routing, saved interrupt context, periodic RTC,
  BCD calendar, CMT wait counter, three TMUs and six extended timers.
  RTC alarms and full standby power transitions remain open.
- DSP memory ranges and configuration latches, synchronous fixed-source
  32-byte-unit DMA on channel 4, SCIF and a disconnected USB controller.
  This does not establish audio playback or USB transfer support.
- Masked one-shot keyboard scans with raw matrix coordinates and ADC
  single/scan conversions including the observed custom four-channel scan.
  Use `--adc-level`, `--adc-pen`, `--pen-pin` and `--pen` only with explicit
  test wiring. A guest interrupt test checks vector entry independently
  of the firmware. The specific pen trial below requires separate opt-in.

### Volatile storage trials

The input file never receives writes. `--nor-x16` permits non-command
stores in read-array mode and stops on unlock or CFI queries.
`--erased-to 0x2000000` appends 0xff in a private in-memory array.
This is an experiment with missing flash contents, not a recovered dump.
With port U also driven high (`--gpio U:255:255`) and a longer run:

- Without programming enabled, the first unlock stops at 25,119,061 cycles.
- Adding `--nor-buffer` allows contiguous 16-word-line buffered writes in
  the extension only. The guest issues AA/55/25, count, data, then 29.
  It writes a CASIOMEMDATA header at 0x00d80000. After 27 commits,
  autoselect stops the run at 25,640,503 cycles.
- Using `--s29gl256p` instead enables a **reference** 32 MiB x16 device
  with a 64-byte write buffer and 128 KiB sectors. It implies the preceding
  command options but still requires explicit erased extension. The guest
  reads ID words 0, 1, 14 and 15 and CFI words 0x28 and 0x2a. The values
  come from the reference part's datasheet. The actual board chip remains
  unidentified. Only the volatile tail can be programmed or sector-erased.
  Operations complete synchronously. Busy timing, wear and persistence
  across invocations are outside this trial.

At 100,000,000 cycles, the reference device trial shows the guest's
“DRV0 INITIALIZE / Now Formatting...” screen with 55,684 panel writes
and five interrupt entries. Two input sets gave identical frames, one
with R and U high, the other with both low and ADC levels 0, 0, 453, 0.
The P4 SHA-256 is
`ef247c8a3e2d82686b6764f1475c531fc4f16e23d7ada7e6823454dc7c735ef9`.

The PVOS 3.06.4000 RAM-entry experiments on 300, 300 Plus and 330
still stop at 4,714 cycles on the absent Boot ROM fetch at 0xa0009f00.
Do not substitute 330 Plus code for that boot service.

References for the register and flash trials:

- [SH7724 hardware manual](https://www.renesas.com/en/document/mat/sh7724-users-manual-hardware), section 5, EXPMASK.
- [gint SPU register inventory](https://classpaddev.github.io/wiki/gint/reference/kernel/mpu/spu/).
- [SH7305 register notes](https://www.casiopeia.net/forum/viewtopic.php?p=14258).
- [S29GL-P family datasheet](https://www.infineon.com/assets/row/public/documents/10/49/infineon-s29gl01gp-s29gl512p-s29gl256p-s29gl128p-1-gbit512256128-mbit-3-v-page-flash-with-90-nm-mirrorbit-process-technology-datasheet-en.pdf), autoselect and CFI device geometry tables.

### Original OS calibration page

For the reference part, the probe allows up to one billion model cycles.
The following command stops at the first guest SLEEP after initializing
the volatile storage area:

    ./build-cp/emu98-cp-bw-probe run classpad-330-plus IMAGE 0 0xa0000000 0x08000000 0x1000000 570000000 \
      --sh7305-reset --pll-seed 0x5000 --frq-seed 0 --sh7724-pfc --pull-seed 0 \
      --rtc-hz 30000000 --sh7305-boot 14745600 --s29gl256p --erased-to 0x2000000 \
      --gpio R:255:255 --gpio U:255:255 --gpio Q:255:255 \
      --adc-level 2:453 --adc-level 0:0 --adc-level 1:0 --adc-level 3:0 --panel-pbm crosses.pbm

At 516,494,337 cycles the guest has completed 80 sector erases and
8,804 program operations, entered 27 interrupts, and written 153,610
panel data bytes. The four-cross PBM SHA-256 is
`dea1d033c8f441502ba34d1b32c16771288c9e749927ce9de17b2d436d65cb4f`.
These counts include single-word, unlock-bypass and buffered programming
and describe one fresh in-memory session. No pre-formatted disk is supplied.

The optional `--follow-sleep` advances the sleeping CPU to the next
scheduled peripheral deadline or the end of the requested interval. An
enabled interrupt can resume SLEEP while BL is set. Vectoring waits for
the guest to restore SR. `--cp330-pen` enables the trial PL0 active-low
contact and IRQ0 press latch. The handler at 0x800583ac masks IRQ0 and
calls 0x8007015c, which samples PL0 five times. The custom ADC path at
0x8002a466 reads channels 2/3 then 0/1. Code at 0x8002a2fe checks that
each pair sums to 1023 within 64 counts. Code at 0x8002a256 computes X
from channels 0/1 and Y from 2/3. Model each pair as complementary 10-bit
readings. Normal channel 2 remains a separate supply input even while
the pen is down. Actual electrical bounds and noise are unmeasured.

Repeat `--contact CYCLE:X:Y:DOWN` in increasing absolute cycle order.
X and Y are normalized 0..65535, DOWN is 1 for press or drag and 0
for release. Set `--follow-sleep` to deliver events beyond the first SLEEP.

### First-run setup and application launch

The optional firmware suite replays actual stylus events through the
input devices. Use the probe built above and a locally extracted region:

    python3 tests/classpad_bw_boot.py ./build-cp/emu98-cp-bw-probe IMAGE --storage
    python3 tests/classpad_bw_boot.py ./build-cp/emu98-cp-bw-probe IMAGE --calibrate --save contrast.pbm
    python3 tests/classpad_bw_boot.py ./build-cp/emu98-cp-bw-probe IMAGE --menu --save menu.pbm
    python3 tests/classpad_bw_boot.py ./build-cp/emu98-cp-bw-probe IMAGE --main --save main.pbm

Each invocation starts from a new blank tail. The test fixture maps the
four cross centers through a trial 160x270 digitizer with a 10% margin
on each ADC rail. This is an input stimulus, not a measured panel size.
It releases the stylus between crosses, accepts the displayed contrast,
English, QWERTY and alkaline settings, confirms the battery prompt and
opens Main. None of those choices, screen coordinates or cycle numbers
live in the CPU or device models. The operating system performs the
calibration, setup and drawing. The hash checks cover the entire screen.

| Checkpoint | Model cycles | Interrupt entries | Panel data writes |
|---|---:|---:|---:|
| Contrast after calibration | 667,100,000 | 154 | 204,250 |
| Application menu | 875,100,000 | 271 | 351,202 |
| Main editor | 913,700,000 | 296 | 419,194 |

All three end in ordinary interruptible sleep with zero CPU exceptions
and zero illegal instructions. The step totals include idle time.
The elapsed time is not a benchmark for a physical ClassPad.

The decimal routines at 0x8059bb48 and 0x8059c800 use the second
0xa4cb0010 register window. The probe shares the packed BCD adder,
subtractor and carry/borrow chain with the existing SH4A machine.
This does not qualify numeric accuracy across all applications.

### Application checks and soft keyboard

`--app NAME` selects an individual cold-start regression. The available
names are listed by `python3 tests/classpad_bw_boot.py --help`. For example:

    python3 tests/classpad_bw_boot.py ./build-cp/emu98-cp-bw-probe IMAGE --app geometry --save geometry.pbm
    python3 tests/classpad_bw_boot.py ./build-cp/emu98-cp-bw-probe IMAGE --app system --save system.pbm
    python3 tests/classpad_bw_boot.py ./build-cp/emu98-cp-bw-probe IMAGE --calculate --save result.pbm

The six optional CTest stages are splash, storage, calibrate, menu,
main and calculate. Individual app checks are separate so a default
firmware test run does not repeat the blank-disk initialization 17 more
times. The input is never distributed with the test suite.

The 17 application start screens were captured from copies of one
in-memory menu state. All reached interruptible sleep with no CPU
exceptions. The lower group uses a scroll before opening the app.
eActivity first shows a loading dialog and needs a longer interval.
Checks repeated from cold start include Main, Graph & Table, eActivity
and System. Opening an application does not exercise all of its features.

| Menu group | Observed initial screens |
|---|---|
| First page | Main, eActivity, Statistics, Spreadsheet, Graph & Table, 3D Graph, Geometry, Conics, DiffEqGraph, NumSolve |
| After scrolling | Sequence, Financial, Program, Presentation, E-Con EA200, Communication, System |

Additional touch checks placed points A and B in Geometry and selected
B10 in Spreadsheet. In Main, a tap below the LCD opens the system menu.
Selecting Keyboard brings up the OS soft keyboard. The calculation
regression taps 2, +, 3 and EXE and checks the full frame showing 5 at
999,300,000 cycles. A further session entered 2 squared and displayed 4.

Remaining gates include an actual flash/board capture, persistent user
storage and restart, physical key mapping, standby power, USB and sensor
I/O, broad numeric and document testing, and normal runtime and Qt
integration. The trial applies only to the specified 330 Plus image.


## Runtime and suspend/resume follow-up

See [ClassPad B&W](classpad-bw.md) for the current Qt, CLI and Agent paths.
On 3.10.7000 the KEYSC interrupt handler reads KIUSTATEREG bit 0 after
acknowledging an edge. The standby task samples the same bit repeatedly
at 0x8003ab88. Automatic scanning must report release when no enabled
contact is held, including after a masked key changes. In this mode the
model separates the level from the write-one-to-clear interrupt flags.

The firmware saves the unused chip-select latches and the MMU context
before the SLEEP at 0x8006bb1c. The clocked board seeds unused CS4–6
latches and undefined MMU fields with zero. This is a deterministic
choice for this virtual board. See Renesas SH-4A Core Extended Functions
R01UH0450EJ0200 section 7.2 for register widths and reset semantics.

The opt-in Agent test also runs a CLI replay. It compares the full panel
after 2+3, ON/OFF twice, 7×6 and another suspend/resume. Each resumed
frame must match the corresponding worksheet, and both suspended frames
must match the firmware's farewell bitmap.

## SH7291 bus and port initialization after the boot service

The PV-S1600 SDK CPU7291 device describes the SH7291 bus controller at
physical 0x04fd0000. The probe models the CMNCR, eight CS BCR and WCR
pairs and SDCR configuration latches. WCR writable fields depend on the
corresponding BCR memory type. The observed 32-bit store at 0xa4fd5440
is an area-3 SDRAM mode command. It does not modify RAM. The same device
descriptors give the six SC pins (probe port S), secondary pin registers,
standby control and keyed UCLKCR/FCLKCR writes. Timing, module gating and
the serial data path are separate from these configuration latches.

The 3.06.4000 entry calls service 0x2a at 0xa0009f00 through a stub at
0x8c07f698, then compares the low 16 bits of its result to 0x0200.
Unmodified runs of all three SH7291 profiles still stop at the missing
fetch after 4,714 cycles. For peripheral tests only, isolated local
experiments supplied synthetic service returns of zero (with J driven
low) and 0x0200. Both paths reached the firmware's context-switch code
at 0x8c0259ea with no CPU exceptions. These experiments neither identify
the board version nor establish a real boot. No substitute service is
included in the emulator.

For RAM-entry experiments, `--entry-sr VALUE` explicitly specifies the
processor state handed off by a loader. It requires `--sh7291-init` and
`run-ram`. An omitted value retains the CPU reset state. A trial SR of
0x400000f0 changes the bank used by context-switch code but leaves the
initial task pointer unresolved. Use an independently obtained boot ROM
to evaluate the actual loader contract.

## SH7291 periodic interrupts and OS initialization

Combining `--sh7291-init` and `--rtc-hz HZ` enables the RTC and its
auxiliary timer. HZ is a model-cycle frequency, not the quartz frequency.
The PV-S1600 CPU7291 descriptors place the calendar and divider at
0xfffffec0 and the auxiliary timer at 0xa44c0030. The periodic interrupt
uses IPRA[3:0]. The 3.06.4000 timer initializer at 0x8c03e7a0 sets the
low nibble at 0xa4080000 to 13 and sets RTCCOR and RTCCNT to 0x333.
The table at 0x8c02d5d8 maps events 0x4a0 and 0xf00 to 0x8c025a3c and
0x8c03ec14. The latter clears bit 1 of RTCCR. The auxiliary counter uses
a 32768 Hz clock hypothesis. Tests run guest code through both interrupt
vectors, including masked pending events, acknowledgements and reload.

The first OS delay routine executes **before** scheduler initialization.
At 0x8c0259f0 it inspects the inactive R6 bank and at 0x8c0259f8 it
tests bits selected by 0xdf3f. A zero value takes the task-save path
before a current task exists. In a separate synthetic handoff experiment,
SR 0x400000f0, R6_BANK 1, a constant 0x0200 return and 30 million
cycles/s reached the NAND controller (byte write to FLTRCR, 0xa44b002c,
at 0x8c060d38). This diagnoses a loader dependency. It neither establishes
the actual service ABI nor supplies the missing boot ROM. The original
three profiles still stop on the first absent service with no substitute.

## Empty NAND and the SH7291 LCD error screen

The probe accepts `--nand-9873 RAW` with `--sh7291-init`. Use an interleaved
raw image of 32,768 pages (512 data bytes plus 16 spare bytes per page).
This selects the PV-S1600 reference geometry explicitly. No NAND is supplied
by default. FLCTL implements synchronous reset, ID and aligned read-only FIFO
transfers for this configuration. Program, erase and hardware ECC are not
implemented. The 16-bit CMT at 0xa4000070 uses the reference divisors with
P-clock equal to the model frequency. Display-clock registers are latches.

The OS routine at 0x8c040ae4 selects each of 20 columns at 0xb4004000,
then writes 240 bytes at consecutive addresses starting at 0xb400c000.
Each byte holds eight horizontal pixels. The captured 160 by 240 LCD
uses this bus traffic, without reading the OS framebuffer.

Run `python tests/classpad_pvos.py PROBE PVOS --save new-directory` or
set `EMU98_TEST_CP_PVOS` at configure time. Each profile first has to
stop on its missing boot ROM. The second run uses an isolated test fixture
with a synthetic service return, all other boot bytes erased, J low, G high
and an empty reference NAND. After 23 million cycles, 17,600 panel writes
and one interrupt, the guest displays **Data ERROR! / FLASH INITIALIZE /
No boot block**. All three use the same image and board hypothesis.
This tests the OS failure path, not three separate hardware dumps or
successful boots. No fixture is used by the production CLI or Qt.

## Mapped PVOS diagnostic and first-format prompt

The same opt-in test now also builds a temporary identity-mapped image.
The block scan at 0x8c05f8fa reads the first eight spare areas, tests the
mark at offset 10 and assembles a big-endian logical block index from bytes
8 and 9. The experiment places the first 8 MiB of PVOS at logical block
zero with 32 pages per block. The rest of the reference part stays erased.
This is an input hypothesis, not a raw flash dump. The synthetic boot area
is padded to 256 KiB with 0xff. Its only code is the isolated handoff stub.
No user image is modified.

Sector mode 0x021d uses a page index and delivers main data and spare
words through separate FIFOs. It does not correct ECC errors. The probe
uses the shared SH3 MMU for TLB loads, permissions, ASIDs, invalidation
and fault selection. It also models TMU0..2, four-channel ADCUST scans,
SCIF2 register access and alarm configuration latches. P-clock equals
the model clock in this experiment. RTC alarm interrupts and a complete
SH7291 serial link are not established by this test.

The mapped test drives ports D and S high and supplies ADC values
0, 0, 900 and 0. The 3.06.4000 OS draws the loading screen, then asks
for EXP + division + ON/OFF to format drive 0 (Fugue Area). At 45 million
cycles it has performed 22,400 panel writes and taken two interrupts with
zero CPU exceptions and zero illegal instructions. The expected LCD hash
is in `tests/classpad_pvos.py`. The prompt does not establish writable
storage, keypad wiring or a working desktop. The test never formats media.

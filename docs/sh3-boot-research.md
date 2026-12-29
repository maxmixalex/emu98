# Experimental SH3 reset and boot research

This is an explicitly selected, incomplete machine model, not full SH3 support.
Use `--model fx-sh3-boot-experimental` for the SH7337 classic board,
`--model fx-sh3-gii-experimental` for SH7355 GII, or
`--model fx-sh3-slim-experimental` for Slim.
The desktop still admits the qualified SH7305 machine only. SH3 firmware
cannot silently run as SH4A. The ROM layout detector identifies an SH3
candidate and uses an unambiguous SH735501 boot record as a GII hint.
Classic and Slim share boot identifiers: select Slim explicitly. Never infer
the physical board or compatibility from a filename or legacy CPU string alone.

The model shares the integer SuperH executor, but selects a different reset
memory map (including internal RAM at 0xa5600000), RTC register mapping,
BSC, clock, port, interrupt-configuration and cache-control reset latches,
and keyed interval-mode watchdog. The cache and TLB reset sweeps support
invalid tags only. The following OS-stage peripherals are now modeled:

- Keyed UCLKCR (16-bit writes with high byte 0xa5, 8-bit readback).
- SH3 TMU0–2 and RTC-clock ETMU0 address layouts, countdown/reload, underflow
  flags, and priority-controlled IRQs with INTEVT2 reporting.
- Software-triggered single ADC conversions with a nominal sample and
  conversion interval, completion flag and interrupt.
- Disconnected SCIF2 control/status, absent-card SDHI initialization, and
  additional RTC/port configuration latches.
- GPIO keyboard scanning through Port B/M outputs and Port A inputs;
  PINT0–7 level status and priority-based wake through the native vector.
- SH7337 USB byte-register initialization in the disconnected state. Empty
  FIFO status is read-only, configuration survives snapshots, and unsupported
  endpoint activity/active FIFO-empty IRQs and wide accesses remain faults.
- Separate SH7355 word-oriented disconnected USB configuration, including
  the original PHY clock/reset sequence and control-endpoint idle state.

Register locations and interrupt fields were cross-checked against public
SH7337/SH7355 reverse-engineering notes and gint's SH3 interrupt mappings:

- https://www.casiopeia.net/forum/viewtopic.php?p=14258
- https://www.casiopeia.net/forum/viewtopic.php?p=20681
- https://github.com/Insoft-UK/gint/blob/main/include/gint/mpu/intc.h
- https://github.com/Insoft-UK/gint/blob/main/src/intc/intc.c
- https://github.com/Insoft-UK/gint/blob/main/src/keysc/iokbd.c (GPIO matrix)
- https://www.renesas.com/en/document/apn/sh7705-group-usb-function-module-application-note
  (reference SH7705 byte-register layout and FIFO status; not an SH7355 manual)

These are scoped behavioral models, not a calibrated hardware specification.
Clock ratios, ADC voltage, conversion duration, reset defaults and interrupt
wake rules are provisional. The SD/SCIF/USB implementations admit only absent/disconnected states, not
actual data transfers. The keyboard model uses ideal pulled-up inputs and profile-specific named-key
layouts; electrical ghosting and full standby clock gating are not qualified. Active SH3 MMU,
watchdog reset/interrupt, attached USB/serial/SD and
storage transfers remain unsupported. No unknown-register
catch-all, guest PC jump, bootcode modification or forced display is used.

## Native regression (2026-12-10)

Three original 2.00 archive prefixes from the Planète Casio firmware archive
(`fx9860/os/2.00.bin`, `fx9860_g2/os/2.00.bin`,
`fx9860_slim/os/2.00.bin`) were independently obtained, verified by SHA-256
and stock OS checksum, and padded with 0xff only in disposable memory.
The entire flash image remains unchanged. No ROM is distributed.

| Original model | Bootcode ID | Native checkpoint | LCD writes | IRQs |
|---|---|---|---:|---:|
| fx-9860G | SH733701 | LCD off, STBCR=0x80, SLEEP at PC 0x8003b4fc (next instruction) | 2648 | 1 |
| fx-9860GII | SH735501 | Strict stop at USB controller write 0xa4480000, PC 0x80068af6, cycle 5304189 | 2640 | 0 |
| fx-9860G Slim | SH733701 | LCD off, STBCR=0x80, SLEEP at PC 0x80049ac4 (next instruction) | 2648 | 1 |

Previously all three started at 0xa0000000, passed the UCLKCR stop (~3.57M
cycles), and executed the original OS's LCD initialization, with zero
illegal instructions and CPU exceptions. The classic and Slim reach an
original LCD-off standby sequence after ~5.34M executed cycles. An
additional two modeled seconds leave their display disabled, CPU asleep
and executed-cycle count unchanged. That historical checkpoint predated the GPIO keyboard model.

## GPIO wake and disconnected USB follow-up

On the original classic/Slim standby path, the firmware selects B0 as an
active-low scan line, sets Port A input direction, enables PINT0–7 and sets
IPRD priority 5. Initial native experiments using the old ADC sample woke
through the PINT vector with SR.BL set and drew the stock CASIO logo, then
returned to standby. Inspection of the classic CDHD battery-check code found
an unsigned 10-bit comparison against 0x200; the previous 0x7140 left-aligned
sample was only 0x1c5. The new nominal healthy sample is 0x9000 (0x240).
It is not a physically measured battery voltage. No guest instruction,
program counter, or display content is patched to pass the check.

After the correction the classic and Slim no longer enter low-battery
standby on cold boot. Both proceed through the original SH7337 USB byte
register initialization and its RTC-based wait. At 20,000,000 cycles they
have 3,672 LCD writes and at least five accepted interrupts, display on,
zero illegal instructions/exceptions, and unchanged stock flash. The
SH7355 GII still requires a 16-bit write at 0xa4480000 followed by a 32-bit
access at 0xa4480100, which the documented SH7705-style byte-register model
must not silently accept. That checkpoint had no verified main menu or calculation.

The GPIO/PINT synthetic test checks row selection, active-low input, mask
and priority gating, BL-set SLEEP vector entry, saved SSR/SPC, IRR byte/word/
long accesses, scheduled key releases, snapshot independence, and refusal
of unsupported USB operations. `AC/ON` uses the same matrix interface as
other keys, not a host override of the CPU sleeping flag.

Synthetic tests run without private firmware and cover keyed writes, TMU
and ETMU underflow, ADC conversion/IRQ masking, vector entry, independent
snapshot timing and absent-SD snapshot/reset. For the three exact local
0x250000-byte archive prefixes, configure:

    cmake -S . -B build -DEMU98_QT=OFF -DEMU98_TEST_SH3_CLASSIC=/path/to/classic.bin -DEMU98_TEST_SH3_GII=/path/to/gii.bin -DEMU98_TEST_SH3_SLIM=/path/to/slim.bin
    cmake --build build --target emu98-sh3-boot-tests
    ctest --test-dir build -R 'sh3-boot' -V

## Native MAIN MENU and RUN-MAT milestone (2026-12-11)

Tracing the original classic firmware at 0x8003a26a showed that the first
boot descriptor check succeeds, while the Port E board check returns zero.
That check requests PE7 as an input and reads PEDR (0xa4000128); the old
output-latch-only model returned zero. The original OS then deliberately
entered OSUpdate. The observed RTC-based USB retry delay actually completed
normally. Do not fake an attached USB host or patch the firmware checks.

The classic profile now models external PE7/PE3/PE2 input levels (0x8c),
while the explicit Slim profile uses 0x80 and its own named-key wiring.
These levels are derived from original firmware branch conditions and the
public SH3 hardware-identification observations; physical measurement is
still pending. Output-configured pins retain their programmed latch values.
The SH3 RTC now raises the periodic event 0x4a0 using IPRA's low nibble;
PEF latches independently of masking and is cleared by software writing
zero. This does not claim complete calendar/alarm/standby emulation.

The SH3 decimal unit at 0xa44c0010/14/18/1c is modeled separately from SH4A.
It implements packed eight-digit decimal addition and subtraction, command
bits 0–2 and carry/borrow in status bit 12, based on the published legacy
hardware observations. Unsupported commands and non-decimal operands fail
explicitly. State is contained in the existing register snapshot map.

Additional reference: https://www.cemetech.net/forum/viewtopic.php?postdays=0&postorder=asc&start=60&t=6067

The native regression starts each unmodified local archive at the hardware
reset vector with strict MMIO, pads the missing storage with erased bytes in
memory, and checks stock firmware checksum and SHA-256. Classic and Slim
reach the original “Optimization was stopped” dialog. The test then presses
F6, EXE, MENU, EXE, 2, +, 3, EXE (25M initial cycles and 15M after each key).
Initialization applies only to the disposable virtual instance. The native
LCD frame checks verify the original storage-cleared dialog, main menu, and
RUN-MAT result 5. All pixels are generated by the original firmware. The
entire 4 MiB virtual flash remains byte-identical, so this is **not** a claim
of persistent native flash/storage qualification. No original ROM is written.

| Model | Cycles | LCD writes | IRQs | Result |
|---|---:|---:|---:|---|
| fx-9860G | 145,000,000 | 39,860 | 57 | MAIN MENU / 2+3=5 |
| fx-9860G Slim | 145,000,000 | 39,860 | 57 | MAIN MENU / 2+3=5 |
| fx-9860GII SH3 | 5,304,188 | 2,640 | 0 | strict stop at wide USB write |

All three have zero illegal instructions and CPU exceptions. The first two
also have zero unknown MMIO accesses. Main-menu LCD SHA-256 is
`e93b627753fc1104e20cf63d43ed00fb29cc27c63456db6f7e16e6d4d6aef665`;
RUN-MAT result LCD SHA-256 is
`a13de1945f85423a67fe8cf9e9a53de2380ebacdd0044629740d3040222d4aac`.
Synthetic regression additionally checks both board straps, output latches,
Slim physical key/fork, BCD carry/borrow/chaining and invalid commands, RTC
flag/IRQ and mask gating. The opt-in native test passes for the two exact
2.00 samples; it intentionally retains the SH7355 blocker rather than
claiming complete compatibility. Desktop admission, full application
coverage, native storage persistence, link/USB/SD and full standby/calendar
qualification remain pending. The earlier OS-stage checkpoints above are
historical, not the current native test assertions.


## SH7355 native boot and three-board power-cycle regression (2026-12-11)

The GII 2.00 driver configures a word-oriented USB bank at 0xa4480000,
including a 32-bit PHY register at 0xa4480100. The classic/Slim USB byte
bank is not interchangeable with it. The SH7355 implementation admits only
observed configuration bits and idle status: detached line, empty CFIFO,
control endpoint NAK and no bus events. No attachment, endpoint transfer,
FIFO data or host mode is implemented; unknown accesses fail in strict MMIO.
The extended register semantics are provisional, derived from original
firmware traces rather than a complete SH7355 manual. Port L control
readback also now distinguishes the 0x00ff and 0x0fff writable masks.

The original GII boot check at 0x8003cd0e requires PE7 low, unlike the
classic SH7337 board. Model its independent input strap (0x0c), leaving
output pins under software control. Do not modify Bootcode, OS or checksums,
force the LCD, or bypass OSUpdate. Existing SH7337 profile IDs retain their
behavior; GII has its own profile ID, which survives snapshots. A validated,
unambiguous SH735501 boot record is a GII *candidate* hint only after SH3 reset
layout detection. SH4A firmware can contain the same legacy string.

All three exact 2.00 archive prefixes now run the same native regression:
25M initial cycles, then 15M after each key event. The original initialization
and MAIN MENU LCD hashes remain the same; RUN-MAT now checks `2+3=5`,
`6*7=42`, `8/2=4`, then SHIFT AC/ON (OFF) and AC/ON. GII's cursor timing
produces distinct deterministic LCD hashes. Verify the entire 4 MiB flash
stays byte-identical, with strict MMIO and no CPU exceptions/illegal opcodes.
A snapshot fork at OFF remains asleep and executes zero guest instructions
over two nominal seconds. A digit cannot resume the OFF context; AC/ON
wakes the fork independently. The original context also resumes with the
calculation history retained.

| Model | Cycles | LCD writes | IRQs | Native result |
|---|---:|---:|---:|---|
| fx-9860G | 310,000,000 | 52,516 | 134 | MAIN MENU / 5, 42, 4 / OFF-ON |
| fx-9860GII SH3 | 310,000,000 | 55,778 | 174 | MAIN MENU / 5, 42, 4 / OFF-ON |
| fx-9860G Slim | 310,000,000 | 52,516 | 134 | MAIN MENU / 5, 42, 4 / OFF-ON |

The previous SH7355 USB blocker is superseded for this tested archive and
configuration only. Synthetic tests additionally cover the independent
register bank, access-width rejection, masks, detached status, host-mode
and FIFO rejection, model detection conflicts, and snapshot isolation.
Full USB and SD data paths, persistent storage, other OS builds, additional
applications/Add-ins, cycle-accurate clocks and Qt desktop admission remain
unqualified. The source archive contains no original firmware binaries.

The historical storage and Add-in restrictions above are superseded by the
[SH3 development checkpoint](sh3-parity-checkpoint.md) for the eight qualified
stock boot/OS pairs. The original complete-flash equality assertion was also
replaced: native OFF legitimately writes its main-memory backup sector.
The earlier disconnected-only SCIF and storage optimization restrictions are
also superseded by the native eight-firmware LINK and optimization regressions
in that checkpoint. Connected USB, SD and full parity remain open.

### Slim input and scanout

A matrix sweep in RUN-MAT on stock Slim 2.00 selects the help category
screen at B6/A2 and toggles the port D bit 5 output at B6/A1. The former
is HELP and the latter LIGHT. The desktop follows the output only while
PD5 is configured as an output. No host timer determines the lamp state.
The native test checks both transitions and the HELP screen.

The classic and GII firmware write R0 = 0x0F, while Slim uses R0 = 0x03
for the same initialization bitmap. The two scan directions are relative
to that panel wiring. The [Toshiba T6K11 data sheet](https://dtsheet.com/doc/255057/toshiba-t6k11)
(pp. 22–28) describes R0, R1, R4, R5 and R7. RAM includes 20 pages and
a separate icon row. Only pages 0 through 15 of normal RAM drive pixels
in the 128×64 view. The tests cover data reads and writes, address wrap,
Z scrolling, scan direction, icon selection and snapshot continuation.
This does not model analog drive waveforms or external icon glass.

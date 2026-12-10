# Experimental SH3 reset and boot research

This is an explicitly selected, incomplete machine model, not full SH3 support.
Use `--model fx-sh3-boot-experimental` in the CLI. The desktop still admits the
qualified SH7305 machine only. SH3 firmware cannot silently run as SH4A.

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
actual data transfers. The keyboard model uses ideal pulled-up inputs and the
standard named-key layout; electrical ghosting, Slim-specific named-key
mapping and full standby clock gating are not qualified. Active SH3 MMU,
watchdog reset/interrupt, SH7355 wide USB accesses, attached USB/serial/SD and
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
must not silently accept. No verified main menu or calculation yet.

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

Passing `native-sh3-boot` currently proves only these bounded OS-stage
checkpoints, not successful complete boots. Next research: original USB startup retry, SH7355 wide USB controller,
Slim-specific key mapping, model-specific memory and clock geometry, and
RTC/interrupt accuracy.

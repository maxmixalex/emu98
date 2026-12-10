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

Register locations and interrupt fields were cross-checked against public
SH7337/SH7355 reverse-engineering notes and gint's SH3 interrupt mappings:

- https://www.casiopeia.net/forum/viewtopic.php?p=14258
- https://www.casiopeia.net/forum/viewtopic.php?p=20681
- https://github.com/Insoft-UK/gint/blob/main/include/gint/mpu/intc.h
- https://github.com/Insoft-UK/gint/blob/main/src/intc/intc.c

These are scoped behavioral models, not a calibrated hardware specification.
Clock ratios, ADC voltage, conversion duration, reset defaults and interrupt
wake rules are provisional. The SD/SCIF implementations admit only the
absent/disconnected states, not actual data transfers. Active SH3 MMU,
watchdog reset/interrupt, electrical keyboard/AC-ON wake, USB, attached
serial/SD and storage transfers remain unsupported. No unknown-register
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

All three start at 0xa0000000, pass the previous UCLKCR stop (~3.57M
cycles), and execute the original OS's LCD initialization, with zero
illegal instructions and CPU exceptions. The classic and Slim reach an
original LCD-off standby sequence after ~5.34M executed cycles. An
additional two modeled seconds leave their display disabled, CPU asleep
and executed-cycle count unchanged. The current profile has not qualified
SH3 wake sources or established why the archived OS enters that sequence.
It has not rendered a verified main menu or performed a calculation.
The GII's USB controller is intentionally still a strict MMIO blocker.

Synthetic tests run without private firmware and cover keyed writes, TMU
and ETMU underflow, ADC conversion/IRQ masking, vector entry, independent
snapshot timing and absent-SD snapshot/reset. For the three exact local
0x250000-byte archive prefixes, configure:

    cmake -S . -B build -DEMU98_QT=OFF -DEMU98_TEST_SH3_CLASSIC=/path/to/classic.bin -DEMU98_TEST_SH3_GII=/path/to/gii.bin -DEMU98_TEST_SH3_SLIM=/path/to/slim.bin
    cmake --build build --target emu98-sh3-boot-tests
    ctest --test-dir build -R 'sh3-boot' -V

Passing `native-sh3-boot` currently proves only these bounded OS-stage
checkpoints, not successful complete boots. Next research: native SH3
standby wake and pin-level keyboard behavior, GII USB initialization,
model-specific memory and clock geometry, and RTC/interrupt accuracy.

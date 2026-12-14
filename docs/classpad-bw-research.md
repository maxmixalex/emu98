# Monochrome ClassPad bring-up (cp-bw)

This branch starts hardware research for ClassPad 300, 300 Plus, 330, and
330 Plus. None is admitted as a normal Emu98 calculator session yet.
The ClassPad OS is not CASIOWIN; the fx-series signature checks, memory map,
keypad, LCD controller and peripheral defaults are not evidence for ClassPad.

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

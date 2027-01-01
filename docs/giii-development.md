# GIII development (giii)

This branch runs unmodified fx-9860GIII, fx-9750GIII and Graph 35+E II
firmware. Qt, `emu98-cli ROM` and Python's `Calculator(rom)` all recognize
the three boards from validated firmware. Qt selects the corresponding skin.
The fx-9750GIII default, White and Sakura Pink share a board and OS.

The 3.50 and 3.71 test inputs are 0x3b0000-byte boot + OS prefixes. Open the
original and press EXIT to leave factory diagnostics, or use the CLI
`--create-giii-image INPUT OUTPUT` to prepare a separate 8 MiB test
image and open it in Qt. The CLI's `--virtual-unit` flag and Python's `virtual_unit=True`
create the same baseline in memory. Reuse that option when restoring a
state or load the state against the equivalent saved unit. Save a state
to retain subsequent changes. The input file is never written.

**Scope.** The desktop storage dock and the SDK use the OS's native USB
mass-storage mode. Use **Storage and connectivity → Mount storage to system**
to edit a staged VHD. See [host mounting](#host-mounted-msc-staging-disk-experimental)
for attachment and writeback details. The fx-7400GIII and Graph 25+E II
have skins only. The tests use guest firmware, a virtual UART and model
cycles. They do not measure electrical signals or wall-clock accuracy. The
historical observations below describe earlier development stages.

## Open the 3.71 Windows update offline

Use the [CASIO fx-9860GIII Series OS update](https://edu.casio.com/download_service/graph/download/)
for your model. Use the original Windows installer locally. Python 3.11+
can read this exact release without installing or executing it. Choose
one model and an unused destination outside the repository.

```sh
python tools/extract_giii_371.py fx_9860GIII_GRAPH35_Series_OS_Ver.3.71_Update.exe fx-9860giii ../9860.bin
emu98-cli --identify ../9860.bin
emu98-cli ../9860.bin --virtual-unit --cycles 300000000 --frame menu.pbm
```

| Model argument | Board | Prefix SHA-256 |
| --- | --- | --- |
| `fx-9860giii` | 837A | `af66d764cdfecf16822040a08f5ae537c9614004342117be2d2737ad6a02624c` |
| `fx-9750giii` | 838A | `c1823c9984f153ee29c6d4fdb14070948b4fb6b065b7a4dec888e184508eaf19` |
| `graph35e-ii` | 835A | `d65d6667ee437a0b45b709224488a4b98b9ea3b7b284215aab9d19fa06b82552` |

The supported EXE has SHA-256
`72bb826c1202dd715d1c13811eaaaeaa14a2655efe7282e63b9cafe93466cc3c`.
The matching MSI and OSupdateDLL.dll are also accepted. The reader checks
the container identities, gzip CRC and length, board and full prefix hash.
Each 64 KiB boot region matches the same board's 3.50 boot region. All
three OS headers say `03.71.0000`. Keep the unit record and storage
specific to each image. Never write emulator images to a physical device.

The BASIC debugger matches the interpreter's two stack displacements as
a pair. Version 3.71 uses a different pair from 3.50. The same program
tests exercise completion, errors, Stop and AC interruption on both.

The Python debugger locates a unique SuperH bytecode dispatcher and checks
the runtime stack frame, code-state pointer, instruction pointer, object types
and qstr pool before binding a script. It follows the
[MicroPython 1.9.4 code-state format](https://github.com/micropython/micropython/blob/v1.9.4/py/bc.h)
and the firmware’s compressed line table. Offsets in the stack pane are
relative to the bytecode prelude following the code information. The debugger counts a
dispatch when the interpreter stores the bytecode pointer and reaches the
opcode fetch. An interrupt return to the fetch alone leaves the current
line unchanged. A jump back to the same bytecode executes the store again.
The native test covers both a single-instruction loop and line stepping on
the 3.50 and 3.71 interpreters. Only instructions of the selected script
participate in stepping. Guest imports
continue to run. The firmware discards names of non-argument fast locals.
Simple source assignments supply labels when the mapped STORE_FAST executes,
and ambiguous slots use numeric labels. Reads are bounded to flash and RAM.
Only tagged small integer bindings can be edited, at a verified interpreter
stop. Breakpoints and the source listing belong to the debugger and do not
enter guest snapshots.

## Reproduce the 3.50 and 3.71 acceptance tests

Use fresh stock prefixes you have permission to use. Keep them outside the
source tree. The list can contain any subset of these three boards.

```sh
git lfs pull
cmake -S . -B build-giii -DCMAKE_BUILD_TYPE=Release -DEMU98_REQUIRE_QT=ON \
  -DEMU98_WARNINGS_AS_ERRORS=ON \
  '-DEMU98_TEST_GIII_ROMS=/path/9860.bin;/path/9750.bin;/path/graph.bin'
cmake --build build-giii --config Release
ctest --test-dir build-giii -C Release --output-on-failure
```

Python 3.11+ drives the optional native tests. Without local firmware the
ordinary synthetic suite still runs. To test the separate GPIO Add-in as
well, set `-DEMU98_TEST_GIII_Q_ADDIN=/path/to/E98Q.G1A` after building
[the probe](https://github.com/maxmixalex/emu98/blob/main/tools/giii-probe/README.md). Each supplied image adds these tests.

| Test | What it verifies |
| --- | --- |
| `native-giii-gpio` (optional Add-in) | G1A registration, two GPIO readings, reference LCD, pin readback and native USB export |
| `native-giii-sdk` | SDK boot, EXIT, RUN-MAT or CALCUL 2+3, exact per-app LCD digest, MENU, exact CLI continuation from an SDK snapshot |
| `native-giii-storage` | Three separate processes for import and rollback, file and directory rename and copy, cold export and deletion. Checks free space, CPU, NOR and firmware integrity |
| `native-giii-mount` | Independent host FAT12 writer, manual VHD commit, new-process cold readback, isolation of host metadata |
| `qt-native-giii` | Actual faceplate controls, LCD split, desktop file dialogs, VHD discard and commit, byte comparison after export |
| `native-giii-basic` | Guest editor, program discovery, semantic stops and variables |
| `native-giii-python` | Script import, repeated line stops, calls, tagged value editing, containers, returns and uncaught exceptions |
| `qt-native-giii-python` | Python workspace, script selector, shared program editor step, argument edit and returned value |
| `qt-native-giii-basic` | Qt BASIC debugger on the guest program |
| `native-giii-serial` | Two native LINK applications exchange a program and compare its contents |
| `native-giii-tty` (POSIX) | Host sends an 8,193-byte file and receives it from LINK after a cold restart |
| `native-giii-exam` | Standby, exam entry, board-specific lamp, data isolation, LINK exit and data recovery |

Run just these firmware tests with
`ctest --test-dir build-giii -C Release -R native-giii -j1 --output-on-failure`.

The Qt tests use detached images on every platform. They never attach a
drive to the test host. They do not certify drive-letter assignment or
Explorer integration on Windows.

## Additional fx-9860GIII Add-in check

Build [E98Probe](https://github.com/maxmixalex/emu98/blob/main/tools/giii-probe/README.md) and import the resulting
`E98PROBE.G1A` into a disposable 837A session via `--msc-import`. Acknowledge
the stock Add-in registration prompt with EXE and the completion dialog
with EXIT. From the main menu, open the new Add-in and press EXE. The
3.50 run reported WRITE, SIZE and READ of 8, CLOSE of 0 and PASS. Exit
the Add-in and save the state. Restart from that state and acknowledge
any repeated registration prompts. On the factory diagnostic screen
press EXIT to reach the menu.

Capture the volume with `--msc-read disk.img` in the restarted session.
In a separate process, `emu98-cli --msc-get disk.img E98NAT.bin result.bin`
returned exactly eight bytes, `E98-GIII`. The guest BFile calls created
the file. This manual check is separate from the CTest suite.

## Product matrix

| Product | Bundled appearance | USB | User program memory | Storage memory |
| --- | --- | --- | ---: | ---: |
| fx-9860GIII | `9860-giii` (silver) | yes | 62,000 B | 3 MB |
| fx-9750GIII | `9750-giii`, `9750-giii-white`, `9750-giii-pink` | yes | 62,000 B | 3 MB |
| Graph 35+E II | `graph35e-ii` | yes | 62,000 B | 3 MB |
| fx-7400GIII | `7400-giii` | no | 20,000 B | none |
| Graph 25+E II | `graph25e-ii` | no | 20,000 B | none |

CASIO lists the first three together in the OS update and emulator family.
The entry-level fx-7400GIII and Graph 25+E II are separate research targets.
A community Graph 25+E II teardown reports a 2 MiB EN29LV160C NOR and an
unpopulated USB connector; neither board is admitted by the 8 MiB intake.
All five are monochrome 128×64 calculators with a 3-pin connection. Case
finishes do not create new CPU or firmware profiles. The seven original v5
faceplates use a common 320 × 672 canvas (the 83.5 × 175.5 mm body proportions),
photo-referenced housing, recessed F-key strip, low contoured caps, faceted
rocker, per-model key legends, and named-key hit contours. French legends and
exam hardware are distinguished from international models; lower models do
not inherit unavailable template or undo legends. The vector paths for the
finite printed strings are derived from Liberation Sans/DejaVu Sans (with
Noto Sans fallback if needed), retained in `tools/giii_lettering.json` so no
font file or host font is required. Colors, subtle bevels, and exam-light
placement are visual estimates rather than measurements of physical units.
The LCD glass is 244 × 141 on the 320 × 672 canvas; the active 128 × 64
raster uses a separate 228 × 114 field at (46, 83), with margins on all
four sides, based on the [official fx-9750GIII frontal image](https://www.casio.com/ca-en/scientific-calculators/product.FX-9750GIII/)
and [Graph 35+E II real display photo](https://www.planet-casio.com/storage/staff/g35peII-front.jpg).
The six physical function keys retain their observed wider pitch, so the
outer keys are not forced into exact center alignment with the six software
menu cells. Manufacturer logo artwork is omitted. All geometry and visible
silkscreen artwork remain package-defined; no manufacturer photographs are
distributed. The cosmetic selection does not assert electrical keyboard
compatibility.

## Firmware identification

`emu98-cli --profiles` lists the 8 MiB GIII profile with its stable
`giii-sh4a-research` ID. `--identify ROM` reports execution support only
for a recognized board with a 03.xx OS header and valid boot and OS
checksums. Boot-only dumps and unstructured marker candidates are
inventory inputs only. The available archive contains the following files.

| Archived model/version | Bytes | Boot date | Observed board code | Boot/OS additive checks |
| --- | ---: | --- | --- | --- |
| Graph 35+E II 3.00 | 0x400000 | 2018.1016.1201 | 835A | valid / valid |
| Graph 35+E II 3.10 | 0x3b0000 | 2019.0318.1507 | 835A | valid / valid |
| Graph 35+E II 3.50 | 0x3b0000 | 2019.0318.1507 | 835A | valid / valid |
| fx-9860GIII 3.50 | 0x3b0000 | 2019.0318.1507 | 837A | valid / valid |
| fx-9750GIII 3.50 | 0x3b0000 | 2019.0318.1507 | 838A | valid / valid |

All five archived images have the native boot descriptor at 0x300, CASIOWIN at 0x10000,
a 64 KiB boot region, and the OS additive checksum at 0x3afff8 (summing
0x10000..0x3afff7), rather than the 02.xx checksum at 0x24fff8. Both standalone
Graph 35+E II bootcodes exactly match the corresponding archived prefixes.
The 3.00 prefix additionally contains CASIOMEM sectors at 0x3c0000 and
0x3d0000, but none of these files contains the upper 4 MiB of physical flash.

--identify reports observed board code, boot date, image length, version,
SHA-256 of the original bytes and separately of boot/OS regions, and checksums.
A 4 MiB GIII prefix cannot be opened by forcing a GII profile.
An 8 MiB image with only a provisional sector-aligned CASIOWIN marker still
reports no invented metadata. Input lengths and additive checks do not prove
that the remaining storage is complete, that a ROM is authentic, or that a
machine is qualified. The high bit of the first board-code byte observed in
the international 3.50 prefixes is normalized only for display.
No copyrighted firmware is bundled in the repository.

## Initial stock cold-start observation

A separate local diagnostic (not the normal runnable Machine profile) mapped
each archived firmware prefix at physical zero in an 8 MiB flash array.
Missing bytes were filled with 0xff in memory, guest NOR writes were refused,
and the original firmware bytes were not modified. The diagnostic reused
existing SH7305 devices with a candidate 512 KiB RAM map and provisional
59,000,000 model IPS.

Strict MMIO stopped all five images at 0xfec15040 after 1,382,830 executed
cycles for the 2018 bootcode or 1,382,829 for the 2019 bootcode. No illegal
instructions, CPU exceptions, LCD writes or NOR writes were observed. The
program counter was 0xa0000aa6 or 0x8000084e respectively. This is an initial
hardware observation, not proof of full boot, clock accuracy or complete
flash contents. The next hardware-model gap is the SDRAM mode-register
command; see the [SH7305 hardware observations](https://egadget.blog.fc2.com/?m2=res&no=825&page=6&sp=1)
and [2019 Graph 35+E II hardware study](https://www.planet-casio.com/Fr/forums/topic15717-1-test-de-la-graph-35e-ii-partie-3-systeme-et-add-ins.html).

All seven downloaded archive files passed read-only identification: all seven
boot checksums and all five available OS checksums matched. The two standalone
bootcode files have no OS checksum. None is a complete 8 MiB flash dump.

## NOR device geometry

The Graph 35+E II teardown identifies S29GL064S70TFI04. The Spansion
S29GL064S data sheet (revision 02, pp. 3 and 17) identifies option 04 as
bottom boot: 8 MiB total, eight 8 KiB sectors at the bottom followed by
127 64 KiB sectors. The 256-byte write buffer and actual board protection
levels and timings still need qualification.

The shared timed NOR model now accepts explicit CFI geometry for 4 or 8 MiB
and checks the backing array capacity. Both capacities are tested with uniform,
top-boot, and bottom-boot synthetic layouts. The machine selects its own
capacity; the legacy 4 MiB default is unchanged and no default 8 MiB
identification is fabricated. This is a device-level capability, not a
runnable GIII machine or a captured chip-ID/CFI record.

## Display and clock evidence

The 2019 Graph 35+E II board report and independent gint/monochromelib
compatibility reports distinguish the newer monochrome LCD from the previous
T6K11-derived controller. The 128x64 framebuffer and select/data MMIO
apertures are shared, but row setup and data register semantics differ.
The GIII research path now uses a separate ML9801A device. Observed native
initialization addresses 24 byte columns and rows 0..64; public drivers use
column 4 for the first visible byte. A provisional 24-by-65-byte controller
array retains the hidden columns/row without aliasing the 128x64 visible
window. Control bytes are retained in full. The observed active R0 value
0x2c enables a research preview, not a claim about the actual display-enable
bit. Status, readback/increment, wrap, electrical power and DMA behavior
still need qualification. The existing predecessor LCD behavior is unchanged.

The early hardware report suggests SH7305 at roughly 58-59 MHz by
default, with a revised RAM allocation and different filesystem. These are
board observations, not a verified reset clock or complete physical memory
map. The explicit research configuration uses provisional parameters only.

## 2026-12-14 cold-boot experiment

The shared SH4A model now accepts the observed area-3 SDRAM mode-set
addresses for CL2/CL3 (address-encoded mode, not data-encoded). SDRAM
bus timing is not modeled. Cmod clock-control registers are available
independently of the board's optional exam LED; the additional observed
DDCLKR2/DDCS_CNTR accesses are latches, not an electrical output model.

A private diagnostic used the existing interpreter and provisional SH7305
board parameters (59 MHz, 512 KiB external RAM, 8 MiB virtual NOR). It
loaded the acquired stock firmware prefixes into private, initially
erased arrays. The original files were never modified. The S29GL064S
model-04 CFI and manufacturer/device ID parameters were taken from the
data sheet, not a hardware capture. Neither this configuration nor the
probe is a qualified public GIII runtime profile.

- Graph 35+E II 3.00 first reached its native filesystem-error dialog.
  F1 twice invoked the original initialization, and the device displayed
  the native completion prompt, "Complet! Appuyer:[EXIT]".
- The CFI-enabled timed NOR now supports the documented write-buffer
  transaction (up to 128 words / 256 bytes on S29GL064S). Count, same-sector
  and same-page validation, duplicate address loads, last-word status
  polling, deferred programming, cut outcomes and snapshot continuation
  are covered. Operation latency and partial cut outcomes are deterministic
  approximations; invalid load sequences still raise a strict model fault
  instead of implementing the full hardware abort-status/reset protocol.
- All five firmware prefixes completed 65 native sector erases and
  90,284 programmed words with no rejected NOR commands, CPU exceptions,
  illegal instructions or unknown MMIO. The original bootcode and OS
  prefix (0x000000..0x3affff) was preserved. OS 3.00 changed 104,407
  bytes relative to the initial padded image; the other four changed
  92,538 bytes each.
- Following EXIT on the 3.00 completion prompt, all five prefixes are
  observed in the native OSUpdate display, not the main menu. Cold reset
  of the initialized 3.00 and 3.50 copies preserved the entire 8 MiB
  virtual flash byte-for-byte for 200 million cycles, with no erase or
  program operation repeated; the OSUpdate screen remained. The precise
  reason for the updater state and the missing factory/storage tail
  remain unqualified.
- Raw LCD controller RAM contains legible native dialog pixels. The
  normal displayed frame is still incorrectly blank because ML9801A
  display-control semantics are not yet modeled. Do not count the raw
  framebuffer as a qualified LCD result.

The earlier updater observations were made with the inherited GII GPIO
configuration. Subsequent same-model research, using the corresponding
retail Graph 35+E II board observations from TI-Planet, reached the original
factory diagnostic and then the main menu without any guest code changes.

## Graph 35+E II native boot and calculation

The 03.00 and 03.10 native BASIC scalar tables have an auxiliary literal
at base + 0x2cc. The corresponding 03.50 literal is at base + 0x3bc.
The debugger checks both descriptor pools before exposing any A–Z values.
A match on the older GII offset alone does not identify a GIII table.

The 3.00 archive reaches the main menu after the native filesystem
initialization and its completion EXIT. The 3.10 and 3.50 archives initialize
the filesystem, reach the native factory diagnostic, and enter the same main
menu using its normal EXIT. All three versions run RUN-MAT, evaluate 2+3=5 using ordinary key events
and return to the main menu with identical frames. In the explicit CLI
research entry, 3.00 also returns directly to the same menu after cold
restart without additional NOR erase or program operations.
No CPU exceptions, illegal instructions, unknown MMIO or rejected NOR
commands were reported. The archived input files remained unchanged.
The initialized virtual 3.10 and 3.50 flash arrays survived cold restart,
with the original factory diagnostic still presented on restart.

An explicit headless research entry now reproduces the tested board
configuration without a temporary source modification:

    emu98-cli --research-graph35e2 owned-rom.bin --cycles 200000000 --key EXIT --cycles 120000000 --frame menu.pbm

This is the observed 3.10/3.50 factory-diagnostic sequence, not a universal
boot script. For the 3.00 archive, follow its visible native initialization
dialog instead. Research arguments run in order: --cycles (up to 500 million
model cycles per operation), --key, --frame, and --restart. Firmware input is
read-only; the missing tail is erased in a disposable in-memory copy.
The explicit Graph option requires the Graph 35+E II descriptor and valid
additive checksums. These checks cannot authenticate firmware. This is not cross-model
emulation or a change to the guest's own hardware verification. The normal CLI admission gate is unchanged; the Qt desktop now opens matching
supported research boards. GIII storage uses native USB mass storage. All three research boards support
v14 snapshots with the ML9801A controller state, retail board, exact padded
flash baseline and existing NOR/CPU/peripheral state. Use ordered
`--save-state FILE` and `--load-state FILE` options to save and restore
without modifying the input firmware. A snapshot from the other retail board
or a different baseline is rejected.

The missing complete physical ROM tail, exact clock/power and LCD behavior
remain unqualified. Do not treat first-boot initialization or basic
calculation as proof of all applications, USB or daily-use correctness.

## fx-9750GIII board research

The [2021 TI-Planet retail comparison](https://tiplanet.org/forum/viewtopic.php?p=262345)
reports the same CY835 board layout and 8 MiB S29GL064S70 NOR on Graph 35+E II
and fx-9750GIII, but distinct Q diagnostic values: 010 and 110 respectively.
The international retail model does not have the French exam LED hardware.
The two explicit research entries share the SH7305, NOR and ML9801A models,
while selecting their own observed GPIO straps and matching ROM descriptors
(835A and 838A). The new entry is:

    emu98-cli --research-fx9750giii owned-rom.bin --cycles 200000000 --frame boot.pbm

The strap selection is a board property, not an OS version check or a guest
patch. The same provisional clock, incomplete flash-tail and LCD
limitations apply to all three boards.

Stock fx-9750GIII 3.50 was verified using its unchanged 0x3b0000-byte archive
(SHA-256 b6cbf893c3b15d4e00386db0adc058e9eb7a7f36e497e3a4c16f35a7659adf6a).
At 200 million model cycles the original English factory diagnostic was
visible. EXIT and 120 million more cycles entered the native main menu.
The following native key sequence opened RUN-MAT, evaluated 2+3=5, and
returned to the identical main-menu frame:

    emu98-cli --research-fx9750giii owned-rom.bin --cycles 200000000 --key EXIT --cycles 120000000 --key 1 --cycles 30000000 --key 2 --cycles 30000000 --key + --cycles 30000000 --key 3 --cycles 30000000 --key EXE --cycles 60000000 --frame result.pbm --key MENU --cycles 30000000 --frame menu.pbm

The 530-million-cycle run performed 65 native NOR sector erases and 90,284
word programs, with zero CPU exceptions, illegal instructions, unknown MMIO
and rejected NOR commands. A separate cold restart of initialized flash
returned to the identical English factory diagnostic after 200 million
cycles, with no further sector erases or word programs. The input ROM hash
was unchanged. Synthetic admission tests also passed for the initial two
board codes, checksum mismatch, cross-model rejection and reset strap
preservation, alongside all seven skin packages. This is a headless
boot/calculation result, not full desktop, application or USB qualification.

## fx-9860GIII board research

The 837A descriptor selects the silver fx-9860GIII faceplate and the new
v14 board tag 3. The existing 835A and 838A tags remain 1 and 2.
The immutable baseline selects the board during save and restore. A
mismatched tag is rejected even with a recomputed payload digest.
An explicit `--research-fx9860giii` also rejects the other two boards.

The unmodified 3.50 prefix used here has SHA-256
`04770f1b8236de74123ceafa468f5cdc60f79936e806d4e50f66bc16d43d0fbb`.
A local board experiment held the firmware and all other parameters
constant. At 200 million cycles, Q0-high configurations remained on
OSUpdate. All four Q0-low configurations reached CY837A MAIN and displayed
their own Q readings. After EXIT and a further 120 million cycles, all four
produced the same 128×64 PBM menu (SHA-256
`52b37741eb6da4ea357b7449e9b54d659ef573402334826653561ce79b024704`).
The 837A default **100** is a hypothesis, not a retail measurement. On
3.50, the board checks at 0x80056a1e and 0x80056a32 use Q0. The firmware
also tests Q2 at 0x80056698 and selects an input bit at 0x80056b18.
The diagnostic routine at 0x80034d62 renders the pins in reverse order.
We have no independent evidence for Q1 beyond that display.

The [E98Q Add-in](https://github.com/maxmixalex/emu98/blob/main/tools/giii-probe/README.md) samples Q without
switching the pins, accessing files or entering factory diagnostics.
Compare the three digits on screen to the low bits of PQDR's `pins` in
`port-list` or `debug.port.list`. The editable `value` is the output latch.
The Qt port table shows both, and ROM information shows the configured inputs.

Supply a measured value in **Q2 Q1 Q0** order immediately after the ROM.

    emu98-cli fx9860.bin --port-q 100 --save-state unit.e98state

837A accepts 000, 010, 100 and 110. Other boards retain their own straps.
A non-default calibration travels with the unit through restart, duplication
and snapshot v15. Default configurations still write v14. Loading checks
both the original flash identity and the permitted inputs for that board.
Board selection
never uses Q values, filenames or a patched guest. The same 3.50 RUN-MAT
frame matched the other two boards and the CLI and SDK agreed byte-for-byte
on the resulting snapshot.

## CLI and SDK

The legacy `--research-giii ROM` entry is equivalent to opening the ROM
directly. Existing explicit board options remain
available and still reject mismatches. The normal GII/SH3 ROM admission is
unchanged. Ordered `--lua FILE.lua [--isolated]` and exclusive `--agent-session` use the
shared CLI/session implementation, including native key input, CPU and memory
inspection, breakpoints, LCD capture, restart and v14 snapshots.

    from emu98_agent import Calculator
    with Calculator("owned-rom.bin", virtual_unit=True) as calc:
        print(calc.info())
        calc.boot()
        calc.screenshot("boot.png")
        calc.save_state("boot.e98state")

The Python JSON Lines service accepts the same virtual unit and Q options.

    python -m emu98_agent --exe emu98-cli --rom owned-rom.bin --virtual-unit

The agent capability response explicitly marks GIII research, and the SDK
advertises only available methods. The native BASIC debugger uses the guest dispatcher and scalar table.
SD and GII Protocol 7 storage are unavailable. Qt supports the same three boards.

All three 3.50 boards were verified across fresh CLI and
SDK processes: restore the 320-million-cycle menu snapshot, continue through
RUN-MAT and 2+3=5 to 500 million cycles, and compare LCD frames and v14
snapshot bytes against uninterrupted CLI execution. All three boards produced
identical results for their own baseline, including canonical snapshot
round trips. Menu snapshots were 4,999,814 bytes and calculation snapshots
4,999,846 bytes. SDK memory inspection, disassembly, and unsupported-operation
refusals passed without changing either ROM or the running guest state.

## Qt desktop research runtime

Qt opens checksum-valid firmware prefixes and full virtual flash images for
the three matching boards through the ordinary Open ROM, startup, recent-file,
and file-drop paths. The board descriptor selects the stock faceplate even
when the filename is ambiguous; only a matching fx-9750GIII cosmetic hint
can choose its pink or white variant. The original input remains read-only.
The status bar identifies GIII (SH4A), and ROM information uses the running
board profile for clock, RAM and Q inputs.

CPU and memory debugging, LCD display and capture, speed controls, restart,
state save/load and independent state forks are available. The native BASIC debugger and
serial link operate on the selected GIII board. GII storage and SD
attachment/import are disabled for this profile. Ordinary storage uses
FAT12 over the guest USB controller.

The synthetic desktop test and all three stock 3.50 native desktop runs passed
using the actual faceplate buttons. Each native test reached the main menu,
evaluated 2+3=5 with the same LCD digest as the CLI, returned to the original
menu, restored a v14 state, split the LCD, and confirmed zero CPU exceptions,
illegal instructions and unchanged input firmware. Reproduce the native run
in an empty output directory with:

    emu98-qt --self-test-giii owned-350-rom.bin output-directory

The full Qt self-test and snapshot regression passed on the Linux offscreen
backend. This does not yet qualify native Windows rendering, all guest apps,
or hardware clock/LCD accuracy.

## Native USB mass-storage research

The stock 3.50 OS on all three supported boards exposes its storage
through SCSI Bulk-Only USB (class 08/06/50). After entering the native
main menu, capture the complete logical disk using the explicit CLI
research entry:

    emu98-cli --research-giii owned-rom.bin --cycles 200000000 --key EXIT --cycles 120000000 --msc-read disk.img
    emu98-cli --msc-list disk.img
    emu98-cli --msc-get disk.img 'PATH/FILE' output.bin

The host discovers its endpoint mapping from descriptors and validates
CBW/CSW tags, lengths, status and residue. Reads are bounded to eight
512-byte sectors per command; larger native requests have returned
nonzero residue in experiments and are not accepted. No physical host
USB device is accessed. Capture runs entirely on a disposable session
fork: the original ROM and live session are not changed by the guest's
Main Memory export or USB interaction.

All three stock images returned 6,177 logical sectors (3,162,624 bytes).
The native MBR has a FAT12 partition of 6,148 sectors at LBA 29, with
eight sectors per cluster, five reserved sectors, two FATs of three
sectors each and 512 root entries. These are observations, not hardcoded
filesystem parameters. The captured-image browser reads packed FAT12
allocation entries, including entries crossing sector boundaries. It
supports nested catalogs and read-only extraction through the existing
FAT directory/long-name parser. SD card editing remains FAT16/FAT32-only.
The initial fx-9750GIII and Graph 35+E II captures were listed and their
native `@MainMem/ALPHAMEM.g1m` (772 bytes) and `@MainMem/SETUP.g2m` (176 bytes)
were extracted at their exact catalog sizes. Allocatable capacity was
3,125,248 bytes and free capacity 3,112,960 bytes on each initialized
volume. A synthetic regression also exercises a packed odd-numbered FAT12
entry crossing a FAT-sector boundary and rejects cyclic/truncated chains.
The shared transactional FAT editor now supports captured FAT12 volumes,
including mirrored packed entries crossing sector boundaries. Synthetic
tests cover import, nested directories, long names, rename, deletion,
collision refusal and cancellation. Native SD media admission remains
FAT16/FAT32-only.

The explicit research CLI now supports importing an ordinary storage file:

    emu98-cli --research-giii owned-rom.bin --cycles 200000000 --key EXIT --cycles 120000000 --msc-import E98TEST.PY E98TEST.PY --save-state imported.e98state

The session stages edits on a private native USB connection. It sends
single-sector WRITE(10) commands and checks each changed sector again with
a fresh read cache after the last write. It reads the resulting FAT catalog
and requests native START STOP UNIT eject. The firmware can remove the USB
pull-up before sending the final CSW. Emu98 checks persistence again after
detach by rebuilding the file tree directly from the NOR page map. Each
64 KiB block has 15 data pages of 4 KiB. The last page holds their 64-byte
descriptors. For each logical page Emu98 selects the largest generation
after undoing its bitwise inversion. It checks the three copies of the
block sequence and compares all persistent paths and payloads, including
empty folders. Unknown maps require a separate native readback. Only an
eject may end without the final CSW. An
attached device that never completes the command times out. The guest must
disconnect cleanly with NOR idle, unchanged firmware and no new CPU faults.
Ordinary edits cannot target the reserved @MainMem projection. Failure
discards the private copy. The separate persistence tests reboot from the
saved flash to verify paths, directories and payloads.

The initial fx-9750GIII and Graph 35+E II runs imported a 12-byte Python
file containing print(2+3) followed by CRLF. After safe removal and
independent cold readback, both accepted the running-state fork and
exported exactly the same file through a new USB capture. Both original
Main Memory files were preserved. Each adopted guest had zero CPU
exceptions, illegal instructions, unknown MMIO and rejected NOR
commands, with the USB cable detached and NOR idle. The original
completion dialog is retained for native EXIT acknowledgement.

The common Session storage API now dispatches catalogs, batch import/export,
directory creation, rename, deletion and copy to native MSC FAT storage for
GIII. The old G/GII path remains unchanged; ordinary edits cannot target
the native @MainMem projection. Native FAT capacity, UTF-8 names and
nested paths use the existing Qt storage dock, rather than a separate
frontend. SD and legacy optimization remain unavailable on GIII.

All three 3.50 boards passed SDK storage.list/import/export, including
a long filename containing a space, byte-identical export after snapshot
restore in a new process, and rejection of an existing filename without
changing the running state. SDK capability discovery advertises storage
when the native executable exposes it. Actual Qt Open/Save dialogs,
import preview, capacity refresh, read-only Main Memory selection and
file export passed on all three boards.
The storage test takes an empty output directory.

    emu98-qt --self-test-giii-storage owned-350-rom.bin output-directory

The optional native suite also checks nested imports, a 4,097-byte file,
duplicate refusal, non-empty directory protection, cancellation at the
verification stage, same-directory renames, batch copy and deletion.
Add-in compatibility varies by program. The MSC host drains ready
continuous-transfer FIFO packets immediately
and only advances the guest when a new packet is not ready. In a local
same-state before/after comparison, complete 3,162,624-byte reads took
29.331 / 5.143 seconds (fx-9750GIII) and 27.565 / 4.744 seconds
(Graph 35+E II); both captured disks were byte-identical. The unchanged
full write / eject / independent cold readback transaction completed
in 21.720 and 14.046 seconds respectively, with 747,940,000 guest cycles
on the adopted fork rather than the earlier 2,602,560,000. These are
indicative sandbox wall times, not physical USB throughput measurements.
Both optimized transactions passed fresh-process extraction and original
ROM digest checks. These figures predate the incremental mount verification
described below.
The USB image contains guest file data and is not distributed in the
repository.

## Standby, exam mode and LINK on 3.50

Factory prefixes with erased unit records normally boot into diagnostics.
To exercise normal power-on and exam entry, create a separate emulator image:

    emu98-cli --create-giii-image stock.bin virtual.bin
    emu98-qt virtual.bin

The command fills the erased eight-byte unit record at 0xffd0 with
`EMU98SIM` and pads the copy to 8 MiB. It preserves the boot and OS checksum
regions, refuses a populated record or existing output and leaves the source
unchanged. Use this image only in the emulator. Never flash it to hardware.

1. Store 73 in A. Press SHIFT then AC/ON to enter standby.
2. Hold COS, 7 and AC/ON through the wake scan (40 million model cycles in
   the test), release, then confirm with F1, F2 and EXIT.
3. Check that A is cleared, then store 42 in A. Only the Graph 35+E II
   presents a blinking physical indicator. The firmware controls both edges.
4. On each unit open LINK (E) and choose F4, F2 for the three-pin cable.
   On the exam unit press F2. Connect the units. On the normal unit press
   F3, F1, F1. Dismiss the prompt on the exam unit with EXIT.
5. Check that the original menu and A = 73 return. The test also checks
   both UART directions, dropped bytes and guest exceptions.

For host-controlled file retrieval, use `--msc-export GUEST HOST` from a
booted session. This reads the native USB volume on a fork and creates a
new host file. For example, with a previously saved virtual unit state,

    emu98-cli stock.bin --virtual-unit --load-state menu.e98state --msc-export TEST.py copy.py

For serial file retrieval use the calculator's LINK send operation.
The 3.50 and 3.71 receivers can respond with metadata followed by Receive ERROR
for a host-initiated single-file request (0x44). The POSIX round-trip
test uses host upload followed by calculator-initiated download. It checks
the payload independently of any on-screen success message.

## Physical hardware evidence

- Confirm the fx-9860GIII Q inputs on a retail diagnostic screen and compare
  flash geometry and LCD behavior across hardware revisions.
- Measure clock rates and validate serial, power and exam behavior on hardware.
- Collect independent board and firmware evidence for fx-7400GIII and
  Graph 25+E II before enabling execution on those models.

## Sources

- CASIO [international download catalog](https://edu.casio.com/intl/support/downloads/)
  and [official emulator family](https://edu.casio.com/intl/software/emulators/product/fxmgr_plus/).
- CASIO [fx-9860GIII](https://www.casio.com/intl/scientific-calculators/product.FX-9860GIII/),
  [fx-9750GIII black](https://www.casio.com/us/scientific-calculators/product.FX-9750GIII/),
  [white](https://www.casio.com/us/scientific-calculators/product.FX-9750GIII-WE/),
  [Sakura Pink](https://www.casio.com/us/scientific-calculators/product.FX-9750GIII-PK/),
  [Graph 35+E II](https://www.casio.com/fr/scientific-calculators/product.GRAPH35PLUSEII/),
  [fx-7400GIII](https://www.casio.com/intl/scientific-calculators/product.FX-7400GIII/),
  [Graph 25+E II](https://www.casio.com/fr/scientific-calculators/product.GRAPH25PLUSEII/).
- CASIO [hardware manual](https://www.casio.com/content/dam/casio/global/support/manuals/calculators/pdf/004-en/f/fx-9860GIII_9750GIII_7400GIII_Hard_EN.pdf)
  (key layout, port and dimensions); [MyCalcs variants](https://my.calcs.quest/variants)
  (secondary cosmetic reference).
- Community [Graph 35+E II teardown](https://www.planet-casio.com/Fr/forums/topic15677-1-tournee-pedagogique-2019-ou-la-graph-35e-ii-prend-lair.html)
  and [gint filesystem notes](https://classpaddev.github.io/wiki/gint/reference/kernel/bfile/).

- Spansion [S29GL064S data sheet, rev. 02](https://www.mouser.com/datasheet/2/100/Spansion_S29GL064S_00-1161305.pdf) (sector geometry and ordering code, pp. 3, 17).
- Planete Casio [GIII LCD driver compatibility discussion](https://www.planet-casio.com/Fr/forums/topic16862-1-outil-pour-rendre-compatible-un-add-in-graph-35-e-ii.html) and cnCalc [ML9801A/T6K73 compatibility discussion](https://www.cncalc.org/forum.php?mod=viewthread&tid=25560) (community LCD observations).

- Planète Casio Bible firmware archives: [Graph 35+E II](https://bible.planet-casio.com/common/casio/os_boot_setup/g35pe2/), [fx-9860GIII](https://bible.planet-casio.com/common/casio/os_boot_setup/fx9860_g3/os/), [fx-9750GIII](https://bible.planet-casio.com/common/casio/os_boot_setup/fx9750g3/os/). The older 2.xx entries in these directories are not GIII firmware.

- Infineon [S29GL064S rev. K, section 8.9](https://www.infineon.com/assets/row/public/documents/10/49/infineon-s29gl064s-64-mbit8-mbyte3-datasheet-en.pdf) (write-buffer command and polling semantics).

- TI-Planet [Graph 35+E II / fx-9750GIII retail hardware comparison](https://tiplanet.org/forum/newspage.php?archive=07_2021&f=51) (same-model hardware observations).

## Host-mounted MSC staging disk (experimental)

On Windows, from an administrator terminal, a booted GIII session can
attach its captured logical USB disk through the operating system's native
fixed-VHD provider:

    emu98-cli --research-giii owned-rom.bin --load-state menu.e98state --msc-mount --save-state edited.e98state

Emu98 creates a temporary VHD automatically. The CLI also accepts an explicit path to a new staging file. The guest session is suspended while
the host edits the staging disk. Close every file and Explorer window on
the drive, then type `commit` in the terminal to apply changes. Emu98 locks
and flushes the staging volume, dismounts it, detaches the VHD, and reopens
the file exclusively. It reconstructs ordinary FAT file and directory
changes on the original captured logical disk, writes changed sectors via
the guest's native USB device and reads back those sectors with a fresh
USB cache. After native eject, Emu98 compares every persistent folder and
file with the staged tree, decoding NOR pages independently. Unknown page
layouts fall back to a full read on a fresh guest connection. A failed check
discards the private machine. No live guest flash is shared with the host.
Existing files may be replaced if explicitly modified during the mount.
Emu98 refuses changes to the partition, disk geometry or protected
@MainMem contents. Invalid FAT allocation also cancels the transaction. Newly generated
host-only System Volume Information and $RECYCLE.BIN directories are ignored;
host timestamps, attributes and disk identifiers are not synchronized.
The staging VHD is deleted after readback or discard, including on error.
Only a confirmed and verified transaction changes the guest.

The portable `--msc-mount-manual` variant creates the same VHD but leaves
mounting and safe detachment to the host operator. Detach it before typing
commit. On POSIX, the image lock is advisory and does not replace safe
unmounting of an OS loop device. The Qt action uses the same
staging backend and pauses emulation. It keeps an unmodified copy of the
original USB volume and the private connection for the duration of the
mount. Both the snapshot and the original volume must still match before
commit. A changed session cancels the operation. On Linux and macOS, mount the VHD
manually, then detach it before confirming. Discarding changes removes the
VHD and leaves the guest state intact.

The portable msc-mount test covers container integrity, metadata isolation,
file replacements, recursive directory changes and protected-file refusal.
The dedicated `msc-windows-vhd` test attaches two new, synthetic FAT12
disks through the same Windows backend as the CLI and Qt. It checks the
mounted file contents before writing, exercises apply and discard, and
reads the detached VHD exclusively. It runs on GitHub-hosted Windows
workers. For a local run, configure with `-DEMU98_TEST_WINDOWS_VHD=ON`
and run `ctest --test-dir build -C Release -R msc-windows-vhd -V`
from an elevated terminal. The ordinary Qt self-test never attaches a disk.

The independent host FAT12 writer in tests/native_giii_mount.py can exercise
the complete transaction with an owned stock 3.50 firmware:

    python tests/native_giii_mount.py path/to/emu98-cli path/to/owned-350-rom.bin

Graph 35+E II, fx-9750GIII and fx-9860GIII pass this native cold-readback test.

# CG family bring-up (research branch)

This branch reuses the SH4A interpreter and starts at the guest's reset vector. No
firmware patches, host syscall substitution or OS-version-dependent LCD shortcuts
are used. Qt, CLI and the SDK use the same explicit product IDs.
The results here apply to the tested OS images and original R61524 panel.

| Board | Candidate full NOR | Physical RAM | Boot region |
| --- | --- | --- | --- |
| CG10 / CG20 | 32 MiB | 2 MiB at 0x08000000 | 0x20000 |
| CG50 and CG100 | 32 MiB | 8 MiB at 0x0c000000 | 0x20000 |

## Product selection

The [MyCalcs catalog](https://my.calcs.quest/calculators?a=1) lists ten CG
products in these board families. Use the ID for CLI `--model` or SDK `model=`.
The Qt dialog uses the product name. The two School Property finishes share
the underlying product ID. The touch-screen fx-CG500 belongs to ClassPad II.

| Product | ID | Board | Additional finish |
| --- | --- | --- | --- |
| fx-CG10 (Prizm) | `cg10` | CG10 | School Property |
| fx-CG20 (Prizm) | `cg20` | CG20 | |
| fx-CG20AU | `cg20au` | CG20 | |
| fx-CG20CN | `cg20cn` | CG20 | |
| fx-CG50 | `cg50` | CG50 | School Property |
| fx-CG50AU | `cg50au` | CG50 | |
| Graph 90+E | `graph90e` | CG50 | |
| fx-CG100 | `cg100` | CG100 | |
| GRAPH MATH+ | `graphmathplus` | CG100 | |
| fx-1AU GRAPH | `fx1au` | CG100 | |

For the seven earlier products we exercised reset, setup, MENU and 1+2 in
Run-Matrix with shared 03.11 or 03.81 updater images. The 755F and 810F
resources booted with 4,739,072 free bytes on fx-CG20AU and fx-CG50AU. Qt
suggests these models only for matching paired descriptors. The 755A and
810A images are shared and do not identify a specific retail product. This
does not qualify Chinese or French factory content on earlier models. Existing snapshots keep their original model ID, including snapshots
created with a regional skin on a generic profile.

The CG10/20 area-0 NOR and area-2 DRAM chip-select regions are 64 MiB;
unconnected address lines mirror the 32 MiB and 2 MiB devices, respectively.
The early CG layout, GPIO straps, clock pacing, and sector geometry still need
independent native captures. A matching size and CASIOWIN signature are necessary
for this probe but do not identify the physical board or establish compatibility.

Build the CLI normally and run:

```sh
emu98-cli --cg-probe private-full-flash.bin --model cg50 --cycles 1000000 --strict-mmio --frame frame.ppm
```

The probe prints existing machine diagnostics, including the reset fetch audit,
and exports the actual 396x224 RGB565 controller framebuffer as PPM (black when
display is disabled). It never writes the input ROM. For a breakpoint use
`--break 0xa0001234`. Use `--reset-event CODE` only to explicitly investigate the reset-time EXPEVT
value. The CG50 reference reports a boot-time 0x0a02 hypothesis; it is not
a measured silicon reset value. The probe otherwise retains the shared core's
reset defaults and does not add a CG-specific exception override.
Real firmware is not included in this repository.

## Private updater-image research

Official CG100 02.20, CG50 03.81 and CG10/20 03.11 updater resources can be decoded locally.
The installer uses raw DEFLATE without the GZIP header and supplies a missing
compressed byte at offset 0x2ff6 (0x3000 including the ten-byte header).
Validate the original trailer's CRC32 and uncompressed length (0xb60000 bytes)
before using any image. A stream that merely inflates can be corrupted, including
the OS entry and branch targets. In the verified resources the CASIOWIN
magic is at 0x20000. Do not repair guest instructions or insert an artificial OS
checksum. For a private bring-up image, pad the intact payload to 32 MiB with
0xff; this does not create a real physical Flash backup or factory storage state.

The SDMR2/3 address windows accept aligned halfword mode commands; no register
readback or external bus timing is manufactured. CG clock-output register
latches are tracked separately from the mono Graph E exam indicator. The
existing SH4A USB controller is present but disconnected from reset. These
functional models are not claims of electrical or USB protocol qualification.

## Native OS interactive checkpoint

CRC-verified CG50 03.81 and international CG10/20 03.11 updater images, padded
with erased bytes, completed first-start setup, entered the native main menu,
opened Run-Matrix and evaluated 1+2=3 under strict MMIO. CG10 and CG20 were tested
as explicit profiles with the same early-CG updater image, not separate physical
backups. All three completed 2,260,000,000 model cycles with zero illegal
instructions, exceptions or unknown MMIO. The CG50 run used the shared reset
default; early CG runs explicitly selected EXPEVT zero. These are functional
observations, not physical reset-value or timer calibration.

The named keyboard bindings reuse the documented portrait KEYSC coordinates,
and the GPIO keyboard scan is enabled for these color profiles. Input is
delivered through the emulated hardware, not through guest key queue writes.

Use the ordinary CLI or the research probe for repeatable interaction:

```sh
emu98-cli private-full-flash.bin --model cg50 --strict-mmio --cycles 2000000000 --replay setup.txt
```

For an erased-tail updater image at the first-start language screen, use one
`tap F6` followed by `wait 20000000` for each of the first three settings.
Then repeat that pair for F1, F1, F6, EXE, MENU, EXE, 1, +, 2, EXE (replace F6
with the corresponding key). Use `shot result.ppm` to save the actual RGB frame.
The shared reset default is zero; the research probe also allows `--reset-event 0` as in the observed run. A real backup may
start in a different UI state. The replay supports status/profile, wait/step,
step-cycle, tap/down/up/release-all, frame/shot, peek, break/clear-break and
flash-save, snapshots, restart, generic CPU debugging and qualified CG root-file
operations. BASIC source debugging requires a recognized dispatcher. Unsupported storage
operations are rejected.
Output files are exclusively created and cannot overwrite existing files.

The first hardware slice comprises profile-specific RAM, the 16-bit R61524
register/GRAM port, horizontal/vertical window and entry-mode addressing,
display enable, and fixed-destination SH4A auto-request burst DMA.
Existing monochrome profiles retain their original LCD device. The LCD window
alias span and GPIO RS selection are based on CG50 research, not separately
verified on every CG revision. No GRAM read latency, electrical backlight, LCD
timing, or alternative controller revision is claimed. CG timed NOR and automatic board identification remain unavailable. The synthetic test exercises
real reset instructions, RAM aliases, LCD access, and 165888-byte DMA transfer;
it is not an original OS boot test. A second synthetic program runs real SH
MOV.B/MOV.W instructions from reset to program the GPIO and panel; early-CG
chip-select mirrors are checked on fetch, data read/write and debugger paths.

Hardware references:
- https://hexbinoct.github.io/casio-cg50/ (CG50 hardware and LCD/DMA research)
- https://prizm.cemetech.net/ (Prizm hardware documentation)
- https://prizm.cemetech.net/Technical_Documentation/Peripherals/Bus_State_Controller/ (early CG address decoding)

## CG100 and GRAPH MATH+

Use `cg100`, `graphmathplus` or `fx1au` for the original panel. The tested input came
from the [Casio Japan updater catalog](https://support.casio.jp/download.php?cid=004&pid=1067).
The shared 02.20.0000 resource (3070, CRC32 65b24bbf) starts in French on
the erased-tail image. Its padded 32 MiB SHA-256 is
`2032107b759025abe7b0117b0e9a38ef422cf470565543d980b93bc3bda44a59`.
A full backup already carries a product descriptor. When both copies agree,
Qt suggests the corresponding model and asks for confirmation. Opening a ROM
never changes its region. Snapshot IDs are separate even for identical ROMs.

For local testing only, the optional command below accepts the exact decoded
shared 02.20 resource or its erased-tail image with the above digest. It creates
a new private 32 MiB image and refuses to overwrite files. It initializes the
product code in the two data descriptors at 0x300 and 0xb5fe80. Guest instructions
and the original input stay unchanged. These are fixtures, not retail dumps.
See also the [regional comparison](https://tiplanet.org/forum/viewtopic.php?t=26913).

```sh
emu98-cli --cg-init fx1au shared-0220.bin au.bin
emu98-qt --model fx1au au.bin
```

| Model | Product code | First-run NEXTTAB count | Python tile on HOME |
| --- | --- | --- | --- |
| GRAPH MATH+ | 875 | 3 | 6 |
| fx-CG100 | 876 | 4 (includes Country) | 12 |
| fx-1AU GRAPH | 877 | 3 | 14 |

The Australian HOME places Prob Sim fourth. After `1 / 2 EXE`, FORMAT switches
between the fraction and 0.5 directly. These behaviors come from the original
OS. The same shared image opened unchanged retains its French menu.

For the French fixture, wait two billion cycles, then tap each key with 50
million cycles in between. `EXE EXE` selects English from the initial list.
`NEXTTAB NEXTTAB NEXTTAB OK OK NEXTTAB` accepts the power and battery settings
and reaches HOME. Press OK to enter Calculate and save an idle snapshot.
A restored calculator may already have completed these steps.

| Action | Calculator keys | Qt host default |
| --- | --- | --- |
| Open HOME or go back | HOME, BACK | Home, Esc |
| Confirm or execute | OK, EXE | Space, Enter |
| Change tabs | PREVTAB, NEXTTAB | F3, F4 |
| Change pages | PAGEUP, PAGEDOWN | Page Up, Page Down |
| Use menus | SETTINGS, CATALOG, VARIABLE, TOOLS | F1, F2, F5, F9 |
| Change format | FORMAT | F6 |
| Clear or switch on | AC, ON | End, F10 |

The [scan matrix](https://github.com/PointOfPressure/cg100-sdk/blob/main/lib/cg.h)
has dedicated SQRT and EXPFUN keys. EXP remains the scientific notation key.
Use SHIFT then XTT for the assignment arrow. Letter taps use the CG100 ALPHA
coordinate. From Calculate, open HOME and start at the first tile.
Use `DOWN RIGHT OK` on GRAPH MATH+, `DOWN DOWN RIGHT RIGHT RIGHT OK` on
fx-CG100 or `DOWN DOWN DOWN RIGHT OK` on fx-1AU GRAPH to open Python. `NEXTTAB 1 + 2 EXE` evaluates 3 in the guest MicroPython shell.
The BASIC program debugger is disabled for this model. A–Z variable support
uses two independent ILRAM references specific to the newer layout.

The tested firmware leaves the older Bfile dispatcher entry blank. Storage
commands therefore use native USB Flash on an isolated copy and select
option 1. The reported 32,915-sector disk contains a 9,309-sector FAT12
partition at LBA 29. File operations fetch metadata and allocated clusters.
A full `msc-read` still returns every sector. The generated `@MainMem`
directory is accessible for export and protected from edits.

Writes check each updated sector, including zero-filled sectors in newly
allocated clusters, then compare the mounted file tree. The guest processes
virtual cable removal and acknowledges its completion screen. A separate
reset-vector boot must remount and reproduce all ordinary files before the
live copy can be adopted. The verification boot can repeat initial setup on
a disposable copy if USB was unavailable. Its regenerated main memory view
may differ. A failed transfer or comparison discards the writer. The original
ROM file on the host remains unchanged.

```sh
PYTHONPATH=python python tests/native_cg100.py build/emu98-cli flash.bin idle.e98state --usb
build/emu98-qt --self-test-cg-rom cg100 flash.bin idle.e98state captures
PYTHONPATH=python python tests/native_cg100.py build/emu98-cli au.bin au-idle.e98state --model fx1au --usb
```

The FAT editor, UTF-16 path handling and packed FAT12 regression are shared
with giii at `a0a850c`. The CG controller, boot workflow and disconnection
checks are specific to this branch.

### Later display hardware (December 2026)

A [December 5, 2026 community report](https://www.cemetech.net/forum/viewtopic.php?p=320948)
identifies a later CG50/CG100 display revision associated with bootcode DateA
2025.0304.1404. Add-in authors report distinguishing the newer controller by
reading command 0xDA (observed responses 0x32 or 0x52) and selecting pixel
write command 0x2C instead of the R61524's 0x0202. Earlier and newer CG50
hardware can run OS 3.81, so the OS version alone does not identify the panel.
The [2025 CG100 boot/OS report](https://tiplanet.org/forum/viewtopic.php?p=279544)
also records the revised bootcode generation.

These reports are evidence for a separate panel model, not verification that
the newer part shares every register, address window, orientation or DMA
behavior with the R61524. Do not synthesize a newer ID or accept 0x2C as an
alias in the legacy model. Capture a real initialization sequence, ID read,
window setup, color ordering, partial updates and DMA completion before
qualifying a new controller. Retain the old model and existing snapshots;
a new controller must have an explicitly identified machine configuration
and its own serialized state. The `cg100` results above exercise only the
original controller selected by the guest.

## Color CLI and SDK

Select the [product ID](#product-selection) explicitly. The normal CLI and Python SDK
use the same machine and snapshot codec as the research probe. CG frames are
396 by 224 RGB888 PPM on the CLI; SDK capture supports raw RGB888, PPM and
PNG. Monochrome machines keep their packed 1-bit raw/PBM/PNG output.

```python
from emu98_agent import Calculator

with Calculator("private-full-flash.bin", model="cg50", strict_mmio=True) as calc:
    calc.boot()  # bounded requests totaling 2 billion model cycles for CG
    calc.screenshot("screen.png")
    calc.save_state("screen.e98state")
```

CG snapshots now use E98STATE v18. They retain the panel registers, all
396×224 RGB565 pixels, the controller cursor, flash deltas and processor
state, including pending erase deadlines and optional battery settings.
Restore with the same profile and original flash. USB must be disconnected
when saving. The reader also accepts v15 files from the earlier CG branch.
The GIII v15 format is separate and uses a different flash size.

The compatibility NOR model uses a one-millisecond sector erase interval
on CG. The OS first checks the toggle bits after a delay (about 9,000 model
cycles on CG50). Completing the erase before this check caused initial setup
to report a file system error. Repeated reads do not advance the deadline.
This timing is a functional approximation.

## Workbench and program editor

The CG100, GRAPH MATH+ and fx-1AU GRAPH key layout has a dedicated
`fx-cg100.e98hotkey` preset. Select it independently of the classic
function-key layout. Keyboard macros can branch on `Calc.Rom.Series`
using `CG100` for these three models or `CG` for the earlier models.
Presets that rely on the monochrome system menus are hidden on CG.

- On CG10, CG20 and CG50 firmware with a recognized BASIC interpreter,
  open an existing main-memory program to inspect its source, export a
  program archive or start it with F5. Uploading replacement BASIC
  programs to CG main memory is unavailable.
- On CG50-family 03.81 and CG100-family 02.20, edit and send Python
  scripts. The debugger checks the interpreter before enabling F5.
  Use a root-level script for automatic launch. Nested scripts on the
  newer models can be edited and saved in their original folders.
- CG100-family firmware uses USB Flash for ordinary files. Mounting
  storage creates a temporary VHD. Safely detach it before applying changes.
  The virtual `@MainMem` directory is protected. On earlier CG boards use
  the root-file operations instead.

To reproduce these checks with private inputs, start in Run-Matrix or
Calculate and disconnect the virtual cable.

```sh
build/emu98-native-program-launch-tests cg50 cg50.bin cg50.e98state
build/emu98-native-program-launch-tests fx1au au.bin au.e98state
build/emu98-native-cg-msc-tests fx1au au.bin au.e98state
```

## Native CG storage and G3A

The session's storage-list/import/export/rename/delete operations invoke the original Prizm
Bfile dispatcher (0x80020070), validate its instruction sequence and syscall
targets, and use a native sleeping OS context with MMU disabled. No host-side
FTL editing, firmware hook or direct insertion into the Add-in menu is used.
A disposable writer imports files, checks the complete root catalog and
contents, rebuilds the native Add-in index, compares all Flash below 0xc80000,
and verifies the resulting files through a separate reset-vector cold boot
before adopting the still-running writer. Read-only operations use a disposable
reader. The input Flash image remains unchanged. Renames use native
copy/readback/delete on the writer; batch deletion preflights all requested
files before issuing any removal. The complete root contents, not just the
changed names, must survive verification.

Initial support is root-only, plain ASCII filenames, 1..16 files per import
and up to 2 MiB per file. The writer rejects duplicate names, malformed G3A
headers/checksums, directories in the existing root, and active debugging or
USB/serial transfers. Root file rename and batch deletion are available through
`storage-rename OLD NEW` and `storage-delete FILE [FILE ...]`, or SDK methods
`storage.rename` (guest_path, new_path) and `storage.delete` (guest_paths).
Folder manipulation, optimization, SD, hardware USB transfer and timed NOR
are not qualified. This is functional
native storage, not physical NOR timing or power-loss qualification.

Private CG20 03.11 and CG50 03.81 updater-image tests imported and byte-verified
a public 63952-byte ALUProbe G3A and the original 33028-byte E98Probe generated
by tests/native_cg_storage.py. The E98Probe SHA-256 is
3b3e4de0a02db0f199c2bd170dc1b351e506bc68affbcd0ea46c1549393f22e9.
Both native menus launched the latter at 0x00300000, handled a code-page TLB
miss, and reached the debugger at 0x00301006 with R0=0x12345678,
R1=0x08101000, exactly one exception, no illegal instruction or unknown MMIO.
Both refused duplicate import without changing CPU status or the LCD, and
retained the file across cold restart and original OS directory/readback.
The extended private acceptance passed on CG10, CG20 and CG50: rejected a batch
deletion containing a nonexistent file without modifying the source session,
renamed the G3A with exact content readback, deleted it, and retained an
unrelated 4096-byte file unchanged. Each successful write now cold-boots a
separate verifier before commit.
CG20 entered ALUProbe code, but full ALUProbe functionality is not qualified.
CG50 ALUProbe accessed unmapped 0x880f0040; its behavior is consistent with
gint identifying an updater image with an erased product ID as the Manager
emulator. This has not been qualified on an actual full-board backup, and
no artificial device-ID patch or additional RAM alias has been added.

For a matching private idle Run-Matrix snapshot with an empty storage root:

```sh
PYTHONPATH=python python tests/native_cg_storage.py build/emu98-cli private-flash.bin cg50 idle.e98state
```

Use cg20 or cg10 for the corresponding early model. This is an opt-in
private-input regression; no proprietary firmware, saved state or
third-party Add-in is checked into the repository. The original caller's
ROM and snapshot are never modified.

## BASIC and desktop runtime

CG20 03.11 and CG50 03.81 both entered the stock Program application through
matrix keys, created a program T containing 1+2, saved it in main memory
(the list reported 36 bytes) and executed it through F1. Both displayed 3,
with zero CPU exceptions, illegal instructions and unknown MMIO. The source debugger has an independent regression below.

SessionRuntime now publishes immutable, shared 396x224 RGB565 visible frames
for color machines. Consumers can retain an observation across panel updates,
LCD off/on and snapshot restore. Unchanged frames reuse the same allocation;
monochrome observers keep their original packed 1024-byte LCD array. The
runtime test verifies hidden GRAM writes, visible color updates, snapshot
rollback, and replacing a color machine with a monochrome one. The Qt model selector, faceplate and detached display share the same profile.

## Qt color desktop (initial integration)

Open a user-owned 32 MiB flash image with an explicit model selection, or pass
`emu98-qt --model cg50 path/to/backup.bin` (substitute any ID above).
Model identity is taken from the selected profile; a shared ROM header is not
proof of a physical board. The normal v5 skin packages now include twelve CG vector faceplates
using the shared named-key interface. School Property is a cosmetic selection.

The native 396 x 224 RGB565 panel is passed through immutable runtime
observations, and the joined and detached LCD use the same full-panel image.
Monochrome palette and GIF recording are not offered for color profiles.
Generic instruction, register and memory debugging remains available.
CG10/20/50 support BASIC stepping and transactional root Bfile operations.
All ten profiles expose the scalar inspector. Physical USB acquisition, serial cables
and SD remain unqualified.

`--self-test-cg` tests each board with synthetic color corner pixels, skin
selection, snapshot restore and detached display rotation. A private-input
`--self-test-cg-rom MODEL FLASH STATE OUTPUT_DIR` uses the matching native
state to capture the actual faceplate and LCD without distributing firmware.

## BASIC source debugging

Pause in Program and open the BASIC debugger. A breakpoint follows a program's
name, source digest and byte offset. The CG interpreter passes a pointer to the
cursor in R4 and reads the cursor into R5. The resolver checks the branch
destination, token classifier and caller together. It observes the outer
application return independently, so stepping past a final statement can report
completion even without an explicit end token. Unrecognized bindings fail closed.
The debugger never inserts a guest instruction or replaces a statement.

CLI replay example for a saved program D selected in the native list:

```text
basic-programs
basic-break-add D 0
tap F1
wait 20000000
basic-debug-state
basic-next
wait 20000000
basic-debug-state
basic-resume
wait 20000000
basic-debug-disable
```

The SDK exposes the corresponding `debug.basic.programs`, `debug.basic.state`,
breakpoint, step and resume methods. The nested test enters D from A using
the native Prog instruction. It checks both frames before stepping out to
the next line of A.

### A–Z variables

Open **Variables → Scalars** or use `basic-scalars`. Two independent OS
literal pools must agree on the ILRAM table. Missing or ambiguous signatures
return no rows. The real-number editor only changes recognized, initialized
slots. Use `basic-scalar-edit A 5` or
`calc.call("debug.basic.edit", {"name": "A", "value": "5"})` while paused.
The native regression stores 12345 and 67890 in A and B using Run-Matrix,
changes A to 5 through the SDK, then executes A+B→C and reads back 67895.
CG complex, list, matrix and string editing remain disabled.

## USB capture on CG10, CG20 and CG50

Pause at an idle Run-Matrix screen with debugging and other links off. Use
**Storage and connectivity → Export USB disk image…**, replay
`msc-read "CASIO.img"`, or call
`calc.call("usb.volume.export", {"path": "CASIO.img"})`. Choose a new filename.
Allow time for the entire disk to travel through the virtual USB controller.
The SDK default for this operation is 300 seconds. An explicit timeout overrides it.

The operation forks the live session, connects the virtual cable and selects
F1 after the display changes and the calculator returns to idle. It runs USB
enumeration and SCSI Bulk-Only Transport, checks capacity, reads up to eight
512-byte blocks per command, validates CSW status, tag and residue, then ejects.
Qt cancellation discards the copy. The original machine stays disconnected.
The result includes the OS-generated `@MainMem` view. Treat the image as private.
The tested disks have 32,915 sectors and an MBR partition at LBA 29.
The Australian 755F and 810F images expose 9,309 sectors formatted as FAT12,
whereas the international images use FAT16. The private test derives the FAT
width from the cluster count and checks the mirrored tables and payload.
The public export is read-only. Use the transactional Bfile commands for root
file changes. There is no host drive mounting or automatic write-back on CG.

After a USB transfer, the OS may leave its `@MainMem` directory visible to
Bfile even after reset. The catalog recognizes this directory and still allows
ordinary files to be exported. Files marked with the FAT archive attribute
appear as native type 0x41 instead of 0x01. Both are recognized as files.
The existing root-only transaction guard refuses
edits in the presence of any directory, including this one.

The shared transport and packet fixtures derive from the giii branch at
`3ba8a2a`. Reconcile the host factory's profile gate when merging those branches.
Keep the different board-specific USB connection and snapshot rules.

### Reproduce with private inputs

Supply the matching original 32 MiB image and an idle Run-Matrix snapshot with
empty storage and program list. Each test creates its program using calculator
keys. It stops at three statements (byte offsets 0, 4 and 8), checks the native
frame, steps through completion, enters and leaves a subprogram and tests division by zero. The optional
USB phase imports a 6,145-byte file through Bfile, walks the resulting USB
partition and compares both FAT copies and the payload across clusters.

```sh
PYTHONPATH=python python tests/native_cg_debug.py build/emu98-cli private-flash.bin cg50 idle.e98state --usb
build/emu98-native-cg-msc-tests cg50 private-flash.bin idle.e98state
```

The second command tests low-level writes only on a disposable machine. It
locates a unique 1,537-byte probe in the guest volume, changes its second sector
with WRITE(10), sets its FAT archive bit, reads both sectors back immediately,
disconnects the virtual cable,
acknowledges the guest and checks the entire file through Bfile after a cold
boot. This tests cable removal. A separate CG50 trial returned SCSI command
failure on START STOP UNIT after a write despite successful sector readback.
Do not treat that response as a successful eject or publish the modified copy.

Repeat with `cg10` and `cg20` and their respective snapshots. The early profiles
shared one international 03.11 updater resource in this run. CG50 used 03.81.
These checks do not validate electrical timings or identify a physical unit.

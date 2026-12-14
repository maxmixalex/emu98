# CG family bring-up (research branch)

This branch reuses the SH4A interpreter and starts at the guest's reset vector. No
firmware patches, host syscall substitution or OS-version-dependent LCD shortcuts
are used. CG10/20/50 are explicit board candidates, not qualified desktop models.

| Board | Candidate full NOR | Physical RAM | Boot region |
| --- | --- | --- | --- |
| CG10 / CG20 | 32 MiB | 2 MiB at 0x08000000 | 0x20000 |
| CG50 | 32 MiB | 8 MiB at 0x0c000000 | 0x20000 |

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

Official CG50 03.81 and CG10/20 03.11 updater resources can be decoded locally.
The installer uses raw DEFLATE without the GZIP header and supplies a missing
compressed byte at offset 0x2ff6 (0x3000 including the ten-byte header).
Validate the original trailer's CRC32 and uncompressed length (0xb60000 bytes)
before using any image. A stream that merely inflates can be corrupted, including
the OS entry and branch targets. In all four verified resources the CASIOWIN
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
operations. Firmware-specific BASIC debugging and other unsupported storage
operations are rejected.
Output files are exclusively created and cannot overwrite existing files.

The first hardware slice comprises profile-specific RAM, the 16-bit R61524
register/GRAM port, horizontal/vertical window and entry-mode addressing,
display enable, and fixed-destination SH4A auto-request burst DMA.
Existing monochrome profiles retain their original LCD device. The LCD window
alias span and GPIO RS selection are based on CG50 research, not separately
verified on every CG revision. No GRAM read latency, electrical backlight, LCD
timing, or alternative controller revision is claimed. CG timed NOR,
normal desktop exposure, automatic ROM identification and USB transport
qualification are intentionally not yet advertised. The synthetic test exercises
real reset instructions, RAM aliases, LCD access, and 165888-byte DMA transfer;
it is not an original OS boot test. A second synthetic program runs real SH
MOV.B/MOV.W instructions from reset to program the GPIO and panel; early-CG
chip-select mirrors are checked on fetch, data read/write and debugger paths.

Hardware references:
- https://hexbinoct.github.io/casio-cg50/ (CG50 hardware and LCD/DMA research)
- https://prizm.cemetech.net/ (Prizm hardware documentation)
- https://prizm.cemetech.net/Technical_Documentation/Peripherals/Bus_State_Controller/ (early CG address decoding)

CG100 / Graph Math+ need separate physical evidence, especially for later LCD
revisions. Do not assign these models a CG50 profile based solely on software
compatibility.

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
and its own serialized state. A CG100/Graph Math+ profile also needs its own
keyboard matrix, boot, storage and USB qualification.

## Color CLI and SDK

Select `cg10`, `cg20` or `cg50` explicitly. The normal CLI and Python SDK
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

CG snapshots use E98STATE v15, wrapping the existing clock/peripheral schema.
They retain panel registers, all 396x224 RGB565 GRAM pixels, the current index
and address counter state, flash deltas and CPU/peripheral state. Loading
requires the exact original flash and same explicitly selected CG board.
Only disconnected USB and no SD/timed NOR are supported. Existing monochrome
snapshot versions are unchanged. Version 15 is reserved here to avoid the
parallel GIII branch's v13/v14 allocation; reconcile when integrating branches.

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
The extended private acceptance passed on CG20 and CG50: rejected a batch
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
with zero CPU exceptions, illegal instructions and unknown MMIO. This is
native BASIC execution, not CG-specific source debugger qualification.

SessionRuntime now publishes immutable, shared 396x224 RGB565 visible frames
for color machines. Consumers can retain an observation across panel updates,
LCD off/on and snapshot restore. Unchanged frames reuse the same allocation;
monochrome observers keep their original packed 1024-byte LCD array. The
runtime test verifies hidden GRAM writes, visible color updates, snapshot
rollback, and replacing a color machine with a monochrome one. The full Qt
model selector, color faceplate and LCD widget integration are not yet enabled.

## Qt color desktop (initial integration)

Open a user-owned 32 MiB flash image with an explicit model selection, or pass
`emu98-qt --model cg50 path/to/backup.bin` (`cg10` / `cg20` also supported).
Model identity is taken from the selected profile; a shared ROM header is not
proof of a physical board. The normal v5 skin packages now include nine independent vector faceplates
using the shared named-key interface. School Property and regional variants
are cosmetic selections, not independently qualified hardware profiles.

The native 396 x 224 RGB565 panel is passed through immutable runtime
observations, and the joined and detached LCD use the same full-panel image.
Monochrome palette and GIF recording are not offered for color profiles.
Generic instruction/register/memory debugging remains available; the
mono-specific advanced workspace, BASIC debugger, USB acquisition, serial
cables, SD and storage directory creation are not yet qualified for CG.
Native root file operations use the existing transactional Bfile interface.

`--self-test-cg` tests each board with synthetic color corner pixels, skin
selection, snapshot restore and detached display rotation. A private-input
`--self-test-cg-rom MODEL FLASH STATE OUTPUT_DIR` uses the matching native
state to capture the actual faceplate and LCD without distributing firmware.

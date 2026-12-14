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
flash-save, snapshots, restart and generic CPU debugging. Unsupported mono storage
and firmware-specific BASIC debugging operations are rejected.
Output files are exclusively created and cannot overwrite existing files.

The first hardware slice comprises profile-specific RAM, the 16-bit R61524
register/GRAM port, horizontal/vertical window and entry-mode addressing,
display enable, and fixed-destination SH4A auto-request burst DMA.
Existing monochrome profiles retain their original LCD device. The LCD window
alias span and GPIO RS selection are based on CG50 research, not separately
verified on every CG revision. No GRAM read latency, electrical backlight, LCD
timing, or alternative controller revision is claimed. CG timed NOR,
normal desktop exposure, automatic ROM identification, USB and storage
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

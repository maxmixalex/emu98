# ClassPad II

The color profiles share the SH7305 interpreter and have their own 320 × 528
display. The ids are `fx-cp400`, `fx-cg500`, and `fx-cp400+e`. A shared updater
cannot identify the physical SKU. Auto-detection chooses fx-CP400 and reports
all three ids. Use `--model` to select one explicitly. These profiles are
experimental and currently exercise the original OS from reset through first-use setup, the menu and calculations in Main.

## Open an image

Use an independently supplied CAS color graphic series 02.01.5000,
02.01.6000, or 02.01.7000 through 02.01.7003 Windows updater. No installer code needs to run. Both the classic InstallShield container and the newer ISSetupStream layout are supported. The MSI reader
uses the optional olefile module. Extracted OSupdateDLL.dll files work
without it. The output directory must be new.

```sh
python -m pip install olefile
python tools/classpad_bw_firmware.py update.exe --output local
emu98-cli --identify local/rc3070-1033.bin
emu98-qt local/rc3070-1033.bin --model fx-cp400+e
emu98-cli local/rc3070-1033.bin --model fx-cg500 --cycles 23800000
```

The executable checks the full 21 MiB region against the reference hashes.
The input stays read-only. A 64 MiB flash file with the same OS prefix is
also recognized. The 21 MiB region and older 32 MiB captures get an erased
tail up to 64 MiB. Monochrome profiles and
color profiles reject each other's images. Color snapshots also bind the
selected model id, including when two machines share the same OS bytes.

## Automation

```python
from emu98_agent import Calculator

with Calculator("local/rc3070-1033.bin", executable="emu98-cli",
                model="fx-cp400", timeout=360) as calc:
    print(calc.setup_classpad())
    calc.screenshot("menu.png")
    calc.touch(143, 72)  # Main
    calc.run(50_000_000)
    for key in ("2", "+", "3", "EXE"):
        calc.tap(key)
        calc.run(12_500_000)
    calc.run(36_000_000)
    calc.screenshot("answer.png")
```

On a fresh region, `boot()` advances to the language selector at 1,115,000,000
model cycles. `setup_classpad()` from reset selects English, QWERTY and
alkaline cells with four EXE key presses. The initial format takes time.
Use `run(23_800_000)` from reset for the earlier logo checkpoint. Capture returns PNG by default, and supports `ppm` or `raw`
(row-major RGB888). CLI replay `shot` writes P6 PPM and `frame` writes raw
RGB888. The image is always 320 × 528. Touch input uses x 0–319 and
y 0–575, including the printed icon panel at y 528–575. The CLI profile
reports both `height` and `panel_height`. In Python, `calc.touch_height`
also works with the previous 528-row transport. The Agent test checks bounds,
contact state, the native menu and the rasterized expression and result.
Qt sends pointer events to all four setup dialogs and checks the menu frame.
The R5 contact line and IIC0 command 0x84 supply single-contact samples
using the default OS calibration. Pressure is fixed. Multi-touch, regional
key differences, and exam restrictions remain unqualified.
The color keyboard maps Shift to F2, Backspace to DEL and Power/Clear to
CLEAR. The CLI accepts BACKSPACE and ON/OFF aliases on these models.

## Faceplate and input

The initial skin follows the selected model. Use **Skin** to switch the
appearance without restarting or changing the profile used for snapshots.
**Open skin…** accepts a ClassPad II v5 SVG package. All three built-in
packages in `data/skins` use the same 34 scanned key names. The faceplate,
rocker targets and active display scale together. F1 opens the keyboard,
F2 is Shift, and Return operates EXE. Pressed keys light up for both
pointer and keyboard input.

Use `pen-tap X 552` or `calc.touch(X, 552)` to operate the icon panel.
After each tap, advance the guest to let the application process it.

| Icon | Settings | Menu | Main | Resize | Swap | Rotate | Esc |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| X | 23 | 68 | 114 | 160 | 206 | 250 | 297 |

The guest handles rotation and window operations. Screenshots contain
only LCD pixels. The printed icons stay on the faceplate.

The generator in `tools/generate_classpad_skins.py` emits SVG artwork and
XML hit targets together. The printed strings in `tools/classpad_lettering.json`
are outlines from Liberation Sans. The build needs no installed typeface.
The case proportions, key placement and finishes were checked against the
[fx-CP400](https://www.casio-intl.com/asia/en/calc/products/ClassPadIIfx-CP400/),
[fx-CG500](https://www.casioeducation.com/graphing-calculators/fx-cg500-cas)
and [fx-CP400+E](https://www.calcuso.com/fr/casio-fx-cp400-e-classpad-ii.html)
product photos. The French exam marking is part of the artwork.

## Files and sessions

Use File → Save state to resume in the current application. Load the state
with the same profile and original input. File → Export flash writes the
nonvolatile 64 MiB image. Reopening that image starts at reset, skips the
format if already initialized, and can show the language selector again.
The Agent checks each wizard page before sending EXE and verifies the resulting menu.

From the menu choose Virtual USB → Connect cable, then touch USB Flash on
the guest. Wait for the connection screen and open Virtual USB → Storage.
The color OS exposes a 49,532-sector FAT16 device. USB Flash reports
07cf:6102 on 02.01.6000 and 07cf:6103 on 02.01.7003. File operations go
through the guest and check both FAT copies. After transfer eject USB Flash
and disconnect the virtual cable. This is an in-process USB host, not an
operating-system drive letter. No physical USB device is used.

### Test

Enable the opt-in firmware regression with
`-DEMU98_TEST_CP_COLOR_REGION=/path/to/rc3070-1033.bin` and run
`ctest --test-dir build -R classpad-color --output-on-failure`. With Qt
enabled it also exercises the offscreen frontend. Test images stay local.

## Hardware observations

The reference versions execute from reset with RAM mapped at 0x0c000000.
Their DMA initialization clears a region larger than the 330 Plus uses.
The LCD uses port R bit 4 for command selection and the 16-bit data port
at 0xb4000000. Commands 2A and 2B set inclusive column and row bounds,
and 2C starts a memory write. The boot code clears 360 × 640 twice,
then 320 × 528, followed by a CPU pixel transfer. The visible region starts
at column 40. At the checkpoint all 798,720 pixel writes are counted.
C1, C3, B9 and DA (panel ID) have a dummy read followed by register parameters.
IIC0 uses the SH7724 register and interrupt layout as a reference.
The model handles the observed initialization commands on address 0x40
and reports missing peripherals with a negative acknowledgement.

The copied NOR driver addresses sectors up to the end of a 64 MiB window.
The reference GL512P model exposes 512 sectors, 128 KiB each. Erase status
shows DQ3 high and DQ7 low before returning to array mode. The fresh
02.01.6000 setup formats DRV0 and FLS0 with a total of 303 sector erases.
The IIC delay, erase interval and undriven CS2 read value are model
assumptions. No guest code or reset vector is patched.

- [GL-P family geometry and status bits](https://dtsheet.com/doc/406947/spansion-s29gl512p11tfir12)
- [Color key masks](https://github.com/ClasspadDev/hollyhock-3/blob/08a6ccb/sdk/include/sdk/calc/calc.h)
- [ClassPad Dev memory map](https://classpaddev.github.io/wiki/dev/notes/)
- [SH7724 interrupt assignments](https://github.com/torvalds/linux/blob/master/arch/sh/kernel/cpu/sh4a/setup-sh7724.c)
- [SH Mobile I2C register definitions](https://github.com/torvalds/linux/blob/master/drivers/i2c/busses/i2c-sh_mobile.c)
- [02.01.5000 archive listing](https://tiplanet.org/forum/archives_voir.php?id=1679753)
- [02.01.6000 archive listing](https://tiplanet.org/forum/archives_voir.php?id=2172743)
- [02.01.7000 archive listing](https://tiplanet.org/forum/archives_voir.php?id=2629650)
- [02.01.7001 archive listing](https://tiplanet.org/forum/archives_voir.php?id=2680090)
- [02.01.7002 archive listing](https://tiplanet.org/forum/archives_voir.php?id=3309384)
- [02.01.7003 archive listing](https://tiplanet.org/forum/archives_voir.php?id=5032905)

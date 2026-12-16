# ClassPad II bring-up

The color profiles share the SH7305 interpreter and have their own 320 × 528
display. The ids are `fx-cp400`, `fx-cg500`, and `fx-cp400+e`. A shared updater
cannot identify the physical SKU. Auto-detection chooses fx-CP400 and reports
all three ids. Use `--model` to select one explicitly. These profiles are
experimental and currently exercise the original reset and startup display.

## Open an image

Use an independently supplied CAS color graphic series 02.01.5000 or
02.01.6000 Windows updater. No installer code needs to run. The MSI reader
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
The input stays read-only. A 32 MiB flash file with the same OS prefix is
also recognized. A new region gets an erased tail. Monochrome profiles and
color profiles reject each other's images. Color snapshots also bind the
selected model id, including when two machines share the same OS bytes.

## Automation

```python
from emu98_agent import Calculator

with Calculator("local/rc3070-1033.bin", executable="emu98-cli",
                model="fx-cp400", timeout=360) as calc:
    print(calc.boot())
    calc.screenshot("startup.png")
```

The SDK boot checkpoint on color models is the startup logo at 23,800,000
model cycles. Capture returns PNG by default, and supports `ppm` or `raw`
(row-major RGB888). CLI replay `shot` writes P6 PPM and `frame` writes raw
RGB888. Touch input uses x 0–319 and y 0–527. The Agent test checks bounds
and contact state. Firmware-level touch response, model-specific keyboards,
exam restrictions and file exchange on color devices are unqualified.
The 330 Plus initial setup script does not apply here.

Enable the opt-in firmware regression with
`-DEMU98_TEST_CP_COLOR_REGION=/path/to/rc3070-1033.bin` and run
`ctest --test-dir build -R classpad-color --output-on-failure`. With Qt
enabled it also exercises the offscreen frontend. Test images stay local.

## Hardware observations

Both reference versions execute from reset with RAM mapped at 0x0c000000.
Their DMA initialization clears a region larger than the 330 Plus uses.
The LCD uses port R bit 4 for command selection and the 16-bit data port
at 0xb4000000. Commands 2A and 2B set inclusive column and row bounds,
and 2C starts a memory write. The boot code clears 360 × 640 twice,
then 320 × 528, followed by a CPU pixel transfer. The visible region starts
at column 40. At the checkpoint all 798,720 pixel writes are counted.
C1, C3 and B9 have a dummy read followed by register parameters.
IIC0 uses the SH7724 register and interrupt layout as a reference.
The model reports missing peripherals with a negative acknowledgement.

- [ClassPad Dev memory map](https://classpaddev.github.io/wiki/dev/notes/)
- [SH7724 interrupt assignments](https://github.com/torvalds/linux/blob/master/arch/sh/kernel/cpu/sh4a/setup-sh7724.c)
- [SH Mobile I2C register definitions](https://github.com/torvalds/linux/blob/master/drivers/i2c/busses/i2c-sh_mobile.c)
- [02.01.5000 archive listing](https://tiplanet.org/forum/archives_voir.php?id=1679753)
- [02.01.6000 archive listing](https://tiplanet.org/forum/archives_voir.php?id=2172743)

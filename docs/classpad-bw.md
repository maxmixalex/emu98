# ClassPad B&W on the cp-bw branch

See also the [ClassPad II color profiles](classpad-color.md).

## Run a ClassPad 330 Plus

Use an independently obtained OS 3.10.7000 updater ZIP, or its OSupdateDLL.dll.
The extractor verifies the resource streams. The runtime accepts the decoded
RCDATA 3070 region with SHA-256
`bf54256d1a578490d7c30992d39534170f1568bc504cac8c98b7662ec863fc51`
or a 32 MiB virtual flash with that exact prefix. A fresh region gets an
erased tail. The original input stays read-only.

```sh
python tools/classpad_bw_firmware.py update.zip --output local
emu98-cli --identify local/rc3070-1033.bin
emu98-qt local/rc3070-1033.bin
```

Qt also accepts Open ROM and drag-and-drop in the workbench. The portrait
window provides the LCD, a separate seven-icon touch strip, a keypad,
pause and step, CPU registers, disassembly and address breakpoints.
Use the mouse or one touch point. Calibrate on the four crosses. The
printed strip is outside the 160 × 240 LCD. Click Menu to select an
application, or Main to calculate. F1 toggles Keyboard, Home opens Menu,
Enter presses EXE, Esc clears, and Backspace deletes. A window losing focus
releases its inputs.

Use ON/OFF to suspend and resume without losing the current worksheet.
The firmware writes its own "See You" screen, saves the bus and MMU
configuration, then enters standby. The ordinary idle loop also uses SLEEP,
so a true `sleeping` status alone does not identify standby. In a CLI replay,
use `tap ON/OFF`, `wait 300000000`, `tap ON/OFF`, then `wait 200000000`
to exercise both transitions. The waits specify simulated cycles.

## Replay and automate

Run the supplied first-use replay from the repository root with a fresh
region. It selects English, QWERTY and alkaline cells, starts Main, and
enters 2 + 3 using the hardware key matrix. It creates a new PBM in the
working directory. Choose a fresh output name on subsequent runs.

```sh
emu98-cli local/rc3070-1033.bin --replay tests/classpad_calculate.txt
```

Panel coordinates are zero based. X ranges from 0 to 159. Y ranges from
0 to 239 on the LCD and 240 to 269 in the icon strip. Use `pen-tap X Y` or
`pen-down X Y`, `wait N`, `pen-move X Y`, `wait N`, `pen-up`. A tap advances
3,600,000 model cycles down and 5,400,000 released. The same timing applies
to `tap KEY`. Use `down`, `up` and `release-all` to control holds explicitly.
These timings and the 160 × 270 digitizer geometry are simulation parameters.

```python
from emu98_agent import Calculator

with Calculator("local/rc3070-1033.bin", model="classpad-330-plus", timeout=180) as cp:
    cp.setup_classpad()
    cp.touch(34, 38)
    cp.run(29_600_000)
    for key in ("2", "+", "3", "EXE"):
        cp.tap(key)
    cp.run(7_400_000)
    cp.screenshot("answer.png")
    cp.save_state("answer.e98state")
```

The JSON Lines adapter takes the same `--model classpad-330-plus`. Query
`protocol.describe` for the methods on the running board. `machine.setup`
performs the explicit first-use sequence. `touch.tap`, `touch.down`,
`touch.move` take x and y, while `touch.up` takes no parameters.
`display.capture` returns raw (4,800 bytes before base64), PBM or PNG.
`keyboard.tap` accepts the keypad labels, using * and / for multiplication
and division, NEG for unary minus and KEYBOARD for the soft keyboard.
Read RAM and flash without device side effects through `memory.read`.
A breakpoint stops before the instruction. Step once before resuming.

`flash-save PATH` or `flash.save` exports a separate flash image. Restart
preserves the programmed tail and resets volatile hardware, including RAM.
Expect the setup wizard again after a hard reset. For exact continuation,
use snapshot save/load with the same initial image. ClassPad states contain
a baseline digest, timestamped input and reset history and a checksum.
Loading re-executes the original firmware, so elapsed time depends on
session length. Debugger breakpoints are local to each session.
The replay format supports one hour of accumulated simulated time, 64
cold restarts and up to 16 MiB of state. Save and load enforce the same
bounds. `machine.status` includes `held_keys` and `pen_down`.

## Virtual USB Flash

With the 330 Plus running in Main, choose Virtual USB → Connect cable
and tap USB Flash in the firmware dialog. Choose Identify USB Flash,
then Save sector to inspect a 512-byte block. Use Eject USB Flash before
Disconnect cable. The controller runs entirely inside the emulator.
Connecting the virtual cable does not mount anything on the host.

The same operation in a CLI replay starting in Main is

```text
usb-connect on
wait 45000000
pen-tap 75 104
wait 55000000
usb-enumerate
usb-read 0
usb-eject
wait 55000000
usb-connect off
wait 25000000
```

| Agent method | Parameters | Effect |
| --- | --- | --- |
| `usb.connect` | `attached` boolean | Raise the cable edge in the emulated interrupt controller |
| `usb.enumerate` | none | Read descriptors, configure the device and return usable sector count and size |
| `usb.read` | `sector` integer | Return 512 bytes in the `hex` field |
| `usb.write` | `sector` integer, `hex` string | Send one 512-byte block to the guest |
| `usb.eject` | none | Send SCSI START STOP UNIT with eject set |

The SDK limits each `machine.run` to 50 million cycles, so split the
55 million cycle waits into 50 million and 5 million. Clear breakpoints
before transactions. The controller needs the guest CPU running to service
each USB request. Do not use the other connection modes for block I/O.

Raw writes (`usb-write LBA HEX` or `usb.write`) can damage the virtual
filesystem. Work on a copy. The input file stays read-only, and a state
saved after a write contains the transmitted bytes. On fresh 3.10.7000
media the MBR identifies a FAT partition at sector 29, 14,036 sectors
long. The host bounds access to sectors 0–14,064, including the MBR.
The larger range advertised by READ CAPACITY returned stale data outside
the partition during testing.

### Manage files from Qt, CLI or Agent

In Main choose **Virtual USB → Connect cable**, tap **USB Flash** on the
calculator, then open **Virtual USB → Storage** (Ctrl+Shift+S). Open a folder
by double-clicking. **Back** goes up one level. **Import** adds up to 16
files to the displayed directory. **Export** copies the selected file to a
new local path. **Cancel** discards a pending transfer. Close the browser,
eject in the Virtual USB menu, and disconnect. Use **File → Export flash**
to keep the changes for a cold restart.

With the same USB Flash screen active, file operations enumerate the device
on demand. For example, a CLI replay can include the following lines after
the cable and screen selection steps above, before ejecting.

```text
storage-list
storage-list AUTOIM~1
storage-import "CHECK.TXT" "MULTI.BIN"
storage-export MULTI.BIN "read back.bin"
```

The Agent exposes the same commands in Python and JSON Lines.

```python
print(cp.call("storage.list", {}))
cp.call("storage.import", {"paths": ["CHECK.TXT", "MULTI.BIN"]})
cp.call("storage.export", {"guest_path": "MULTI.BIN", "path": "read back.bin"})
```

Use `storage-import --directory DIR PATH...` or the optional `directory`
parameter on `storage.import` and `storage.list` to use an existing folder.
The firmware may process files in AutoImport on eject. Use the root for
ordinary file transfers. The catalog reports free bytes, short names,
sizes and `is_directory`. Qt also displays validated long names. Use short
names in paths. New files use ASCII 8.3 names with letters, digits and
underscores. There is no overwrite or automatic document conversion.

All three frontends use the same FAT12 implementation over the running
guest's USB controller. It checks both FAT copies and validates allocation,
directory slots and filenames before a batch. It writes data, then FATs,
then directory entries, verifying each write and the resulting files.
A failed transfer restores the device and its snapshot event log. Qt runs
the transaction on a private copy so the original stays available for
repainting and cancellation. For an opt-in browser test on a fresh region,
run `emu98-qt --self-test-classpad-storage local/rc3070-1033.bin files.png`.

### Standalone Python sector utility

Use Python 3.11 or later. From a distribution directory set
`$env:PYTHONPATH = "python"` in PowerShell, or `export PYTHONPATH=python`
in a POSIX shell. Substitute the paths to your CLI, local OS region and a
small host file. The first command lists the root. The second creates a
file and saves a **new** flash image. The third starts a separate session
from that flash and retrieves the file.

```sh
python -m emu98_agent.classpad_usb local/rc3070-1033.bin --exe ./emu98-cli --screens captures
python -m emu98_agent.classpad_usb local/rc3070-1033.bin --exe ./emu98-cli --path CHECK.TXT --put input.txt --save-flash new.bin
python -m emu98_agent.classpad_usb new.bin --exe ./emu98-cli --path CHECK.TXT --out readback.txt
```

On Windows use `.\emu98-cli.exe` for `--exe`. Each command performs a cold
boot and first-use setup, connects the virtual cable, selects USB Flash
and ejects before closing. The CLI child drives the guest during SCSI
transfers. No disk is attached to the host. Compare the returned SHA-256
values or the original and retrieved files. The optional screenshots
directory and all output files must be new.

The standalone Python reader accepts nested paths using the short names shown by
the directory listing. Creation accepts new root files with ASCII 8.3
names (letters, digits and underscores). It checks both FAT copies, writes
the data before the directory entry, reads back the sectors and verifies
the file before export. This copies bytes without converting a document
or importing it into a ClassPad application. Existing images and files
are never replaced. Use a backup of your own data.

## Verification

Set `-DEMU98_TEST_CP330_PLUS_REGION=/absolute/path/to/rc3070-1033.bin`
when configuring CMake. Run `ctest --test-dir build -R classpad --output-on-failure`.
To capture the actual Qt window after touch input, use
`emu98-qt --self-test-classpad local/rc3070-1033.bin window.png`.
Firmware is never included in the repository or needed by public CI.

## Inspect a legacy ClassPad installer

For the 300, 300 Plus and 330 OS 3.06.4000 Windows download, the extractor
can read the original InstallShield executable or an extracted MSI. It
does not launch Windows code, install software or connect to a calculator.
The optional Python dependency is used only for MSI streams. The 330 Plus
ZIP and DLL paths still use the standard library alone.

```sh
python -m pip install olefile
python tools/classpad_bw_firmware.py update.exe --output pvos-local
python tests/classpad_pvos.py build/emu98-cp-bw-probe pvos-local/pvos.bin --save captures
```

Use new directories for both outputs. The diagnostic first checks the
unassisted boot boundary, then exercises the display with synthetic boot
and NAND inputs. It does not recover the missing boot firmware.

The 300, 300 Plus and 330 share a PVOS update format. The updater lacks
the boot service reached at 0xa0009f00. These three remain probe targets.
Do not use a 330 Plus image as a substitute. See the
[hardware experiments](classpad-bw-research.md) for the RAM-entry commands,
board assumptions, original firmware traces, and limits of the device models.
The ClassPad frontends expose their own display and memory model. The
CASIOWIN BASIC symbol maps, fx-series storage formats and transfer protocols
are not applicable to this firmware.

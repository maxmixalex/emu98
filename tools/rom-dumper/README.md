# Emu98 ROM capture companion (experimental)

This experimental add-in streams the complete 4 MiB flash of an SH7305-based
fx-9860GII family calculator to the host, using gint's USB bulk interface and
the Emu98 native receiver. It does not flash firmware, write storage, enter recovery, or read RAM.
Installing the add-in itself is a normal storage write; the dump is the state
after installation. It can contain personal files. Keep the dump private.
The companion has its own cross-build workflow; a successful build is not physical validation.
Do not use it on SH3, G-III, color, or other unsupported models.

Version 00.05.0001 adds an original 30x17 monochrome menu icon showing a
Flash chip sending data to a desktop computer. It changes no capture code.
The fxSDK build embeds `menu.png` in the G1A header, and CI verifies all 68
icon bytes. The native OS handles menu selection and inversion.

Version 00.05.0000 uses cancellable non-DMA asynchronous USB writes with
stable buffers and callback storage. On cancellation or timeout it masks
USB interrupts, clears the pinned gint SDK's transfer descriptors, and
closes USB normally without waiting for an absent host. The result screen
supports F1 Retry and EXIT Close; the host must start a fresh acquisition.

Version 00.04.0000 uses the emu98 wordmark in the transfer header, drains
keyboard events before checking EXIT (including short presses), waits for
release before accepting a result-screen acknowledgement, and enables
relaunching the same add-in from the menu.

Version 00.03.0000 loads the original CASIOWIN mini glyphs through the
read-only 0x137 syscall before opening USB. The glyphs are copied into a small
RAM cache and drawn with their native proportional advances. No font files
are included; unsupported hardware or an invalid glyph response uses the
gint diagnostic fallback. No OS world switches occur during capture.

Version 00.02.0000 accepts both bare and HW_LOADED-marked gint hardware
values for the exact supported Flash geometry and CASIOWIN filesystem.
If it refuses a device, the LCD shows the raw CPU, model, ROM and filesystem
values with pass/fail marks. A native-size English UI shows Link/Send/Done,
transferred KiB, percentage, segmented progress, and distinct cancel/error
screens. The host still verifies the received CRC. The public workflow now
runs a firmware-free test of the actual companion's gate and LCD bounds.
If the previous E98DUMP.G1A is installed, remove that old add-in manually
before acquisition; the host deliberately never overwrites a different file.

## Build and use

1. In the desktop ROM setup, use **Save dump program** to export the bundled
   E98DUMP.G1A. For manual builds, install [fxSDK](https://github.com/lephe/Fx-SDK) with gint and the SuperH
   toolchain. Alternatively, use the experimental cross-build artifact from
   the repository's **Experimental ROM dumper** workflow. Its BUILD.txt records
   the source revision and exact SDK container digest; it is not a release.
2. From this directory, run `fxsdk build-fx`. The standalone CMake project
   generates `E98DUMP.G1A`. No calculator firmware is required to build it.
   The cross-build workflow checks G1A header/length and the SuperH ELF header
   before uploading the companion and SHA-256 manifest. It exposes no private ROM
   to the SDK container. The SDK image is pinned to the digest resolved by the first cross-build.
3. Back up important user files. Connect a supported calculator in its ordinary
   DataTrans mode. Select **Acquire ROM** in Emu98. The receiver identifies the
   SH4 GII and uploads the bundled E98DUMP.G1A if needed; an identical existing
   copy is reused. A different file with that name is never overwritten. The
   progress display separates checking, installation, readback verification,
   and receipt of the ROM. When prompted, open E98Dump from the calculator menu.
   Keep the same USB connection
   (reconnect at the same port if the calculator requires it). The add-in waits
   for USB and starts sending without another key press. Hold EXIT to cancel.
   If automatic installation is unavailable, save the G1A and install normally.
   No updater, bootcode, or arbitrary remote execution command is used.
4. Select **Save ROM** to store the raw backup and open it in Emu98.
   The CLI can also use `emu98-cli --unpack-rom CAPTURE.bin OUTPUT.bin`.
   Existing output files are never overwritten.

Raw dumps produced by other trusted read-only dumpers can still be opened
normally. Protocol 7's optional flash-backup commands are not generally supported
by the target SH4 calculators; a native flash backup is not the same as an FA-124
file archive. No ROM or USB driver is included. The experimental binary is included in the desktop CI package, with the matching source and BUILD.txt.

## Capture protocol

One fxlink message application `emu98`, type `rom`, payload 4,194,324 bytes:
8-byte magic `E98ROM1` followed by NUL, 32-bit big-endian base 0x80000000,
32-bit big-endian length 0x00400000, raw flash bytes, CRC32/IEEE of the raw
bytes (big-endian). The receiver verifies all fields and the checksum; a
checksum verifies transport integrity, not model or firmware compatibility.
The helper copies the uncached read-only flash window into a small RAM buffer
and sends it in 512-byte chunks with bounded USB write timeouts. The exact
streaming routine is exercised by the host `rom-capture` test, including cancellation
and a failed write; this does not simulate gint USB or the physical calculator.

## Native host receiver

Desktop builds with libusb development files support direct reception.
The ordinary DataTrans interface (`ff/00/ff`) shares the same bounded Protocol 7
file implementation as the virtual USB host. Device information must identify
an SH4 GII with 4 MiB flash before any file write. Only ordinary file transfer
is used. The receiver then waits on the same physical USB port for the capture
interface (`ff/77/00`) and reads it without sending bulk OUT data. Multiple
matching interfaces are refused; kernel drivers are not detached. Reads and
installation are bounded and cancellable. Installation changes storage and
may leave the add-in or an incomplete file if interrupted. No automatic
cleanup deletes existing calculator files. It checks the fxlink message version, application/type and exact
length before accepting the inner ROM frame and CRC32. No output file is
created until the user saves the verified capture. Linux may need USB access
permissions; Windows may require WinUSB on the active add-in interface. Do not
replace the normal FA-124 driver indiscriminately. The Windows portable build
includes the verified upstream libusb DLL and corresponding source/license.
Existing raw or framed files can be opened through the standard file dialog. The fxlink message format is an internal wire format, not a desktop dependency.
Physical transfers must still be tested on supported calculators.

Local integration tests: configure with `EMU98_TEST_ROM`, `EMU98_TEST_ROM_202` and
`EMU98_TEST_DUMPER` pointing to the owned ROMs and a compiled G1A, then run
`ctest -R native-dumper`. They exercise the original DataTrans firmware in the
emulator, not a physical USB device.

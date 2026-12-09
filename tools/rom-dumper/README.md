# Emu98 ROM capture companion (experimental)

This experimental add-in streams the complete 4 MiB flash of an SH7305-based
fx-9860GII family calculator to the host, using gint's USB bulk interface and
the Emu98 native receiver. It does not flash firmware, write storage, enter recovery, or read RAM.
Installing the add-in itself is a normal storage write; the dump is the state
after installation. It can contain personal files. Keep the dump private.
The companion has its own cross-build workflow; a successful build is not physical validation.
Do not use it on SH3, G-III, color, or other unsupported models.

## Build and use

1. Install [fxSDK](https://github.com/lephe/Fx-SDK) with gint and the SuperH
   toolchain. Alternatively, use the experimental cross-build artifact from
   the repository's **Experimental ROM dumper** workflow. Its BUILD.txt records
   the source revision and exact SDK container digest; it is not a release.
2. From this directory, run `fxsdk build-fx`. The standalone CMake project
   generates `E98DUMP.G1A`. No calculator firmware is required to build it.
   The cross-build workflow checks G1A header/length and the SuperH ELF header
   before uploading the companion and SHA-256 manifest. It exposes no private ROM
   to the SDK container. The SDK image is pinned to the digest resolved by the first cross-build.
3. Back up important user files, install the G1A normally with FA-124 or Cahute,
   disconnect, and run the add-in. In Emu98 open the ROM wizard and select
   Acquire ROM. Connect the cable and press EXE on the calculator, then select
   **Receive via USB**. Press EXE again after the host has connected. Do not use
   an OS updater. Hold EXIT during transfer to cancel at the next chunk.
   The native receiver shows progress and validates the complete capture in memory.
4. Select **Save ROM** to store the verified raw backup and review the firmware.
   The CLI can also use `emu98-cli --unpack-rom CAPTURE.bin OUTPUT.bin`.
   Output files are never overwritten. Compare the SHA-256 of two independent
   captures when possible, especially for previously unknown firmware.

Raw dumps produced by other trusted read-only dumpers can still be opened
normally. Protocol 7's optional flash-backup commands are not generally supported
by the target SH4 calculators; a native flash backup is not the same as an FA-124
file archive. No ROM or USB driver is included. The experimental binary is distributed separately from the main desktop release, after a successful cross-build.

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

Desktop builds with libusb development files support direct reception. The receiver matches USB `07cf:6101`, interface `ff/77/00`,
and a pair of bulk endpoints. It refuses multiple matching interfaces, does
not detach kernel drivers, sends no bulk OUT data, and uses bounded reads with
cancellation. It checks the fxlink message version, application/type and exact
length before accepting the inner ROM frame and CRC32. No output file is
created until the user saves the verified capture. Linux may need USB access
permissions; Windows may require WinUSB on the active add-in interface. Do not
replace the normal FA-124 driver indiscriminately. The Windows portable build
includes the verified upstream libusb DLL and corresponding source/license.
Existing raw or framed files can be opened through the source-selection page. The fxlink message format is an internal wire format, not a desktop dependency.
Physical transfers must still be tested on supported calculators.

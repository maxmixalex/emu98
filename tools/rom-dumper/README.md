# Emu98 ROM capture companion (experimental)

This experimental add-in streams the complete 4 MiB flash of an SH7305-based
fx-9860GII family calculator to the host, using gint's USB bulk interface and
fxlink. It does not flash firmware, write storage, enter recovery, or read RAM.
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
   disconnect, and run the add-in. Launch a native fxlink installation with
   `fxlink -i -w` in a fresh private directory (or use the ROM wizard's receiver).
   Do not use an OS updater. Confirm EXE when requested and again after the host
   has connected. Hold EXIT during the transfer to cancel at the next chunk.
   The host saves a binary blob whose name contains `emu98-rom`.
4. In Emu98, use File > ROM wizard > Acquire from calculator, then load the
   captured blob, or use `emu98-cli --unpack-rom CAPTURE.bin OUTPUT.bin`.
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

# Emu98

A portable full-system emulator for Casio SuperH graphing calculators, designed for users, developers, and automation agents.

**Status: 0.1-dev, storage and I/O migration checkpoint — not a complete 0.1 release.** Current verified target: one privately supplied 4 MiB CASIOWIN 2.05 SH7305 (SH4A) image. No firmware or proprietary ROM assets are included. No physical device connection or flashing is performed.

## Build

C++20 and CMake 3.20+; Qt 6 Widgets is optional. The core and CLI have no Qt, Go, or operating-system-specific dependencies.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DEMU98_QT=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Enable `EMU98_QT=ON` for the experimental desktop frontend when Qt 6 Widgets is installed. The previous headless checkpoint passed Linux, Windows and macOS CI. Qt compile CI is configured for Linux; interactive GUI behavior is not yet verified. On multi-config generators binaries are usually under `build/Release/`.

## Run

Supply your own full 4 MiB flash backup. The emulator copies it into private instance memory and never opens the original for writing.

```sh
./build/emu98-cli /path/to/owned-flash.bin --cycles 25000000 --frame menu.raw
./build/emu98-cli /path/to/owned-flash.bin --replay -
```

The second command takes line-oriented commands from stdin (no GUI, no network server):

```
wait 25000000
status
tap EXE
wait 12000000
tap 2
wait 12000000
tap +
wait 12000000
tap 3
wait 12000000
tap EXE
wait 12000000
status
shot result.pbm
```

`status` returns JSON including registers, PC, SR, model cycles, interrupts, exceptions, and unknown MMIO counts. Output frames are 128×64 MSB-first, 16 bytes per row; `shot` writes PBM. `down`, `up`, `release-all`, `break`, `clear-break`, `peek ADDRESS WIDTH`, `flash-save PATH` and `wait CYCLES` are also supported. `step N` currently advances N model cycles rather than exactly N retired instructions. Close stdin to terminate. Existing output files are not overwritten. Faults are reported as JSON to stderr with nonzero exit status; `--strict-mmio` turns otherwise recorded unknown MMIO accesses into faults. Strict mode is not yet a complete boot mode.

## Virtual storage and I/O

The compatibility NOR model is the default. `--nor-timed` enables the aligned x16 timed model; `--nor-program-cycles` and `--nor-erase-cycles` change the model time, not physical timings. Explicit ID/CFI captures and sector protection are available through the C++ `NorProfile` API. No real chip identity is inferred. `cold-restart` reconstructs the machine using the current virtual flash; during a busy operation `cold-restart unchanged`, `partial` or `complete` selects a deterministic power-cut outcome.

For the tested OS fingerprint, `--import FILE` (repeat up to 16 times, each at most 128 KiB) stages G1A/G1L/G1N files using native Bfile services in a disposable machine. The input ROM remains read-only. A name collision, validation error or failed readback discards the staged copy. This is a host-assisted native Bfile path, distinct from the guest USB path.

```sh
./build/emu98-cli /path/to/owned-flash.bin --nor-timed --import EMU98.G1A --replay -
```

With `--nor-timed`, virtual USB can communicate with the actual guest OS through the in-process controller and bounded Protocol 7 host. Example replay for the tested 2.05 image, starting from reset (host files and output paths must exist/be writable as appropriate; paths cannot contain spaces in this simple replay syntax):

```
usb-enable
wait 25000000
usb-connect on
wait 20000000
tap F1
wait 12000000
usb-enumerate
usb-free
usb-mkdir EMUTEST
usb-put EMUTEST/DEMO.BIN demo.bin
usb-get EMUTEST/DEMO.BIN demo-readback.bin
usb-list
usb-end
usb-connect off
wait 20000000
flash-save staged.bin
```

Existing guest files are not overwritten; protocol failure invalidates the session. This is a virtual transport, not a physical USB connection. `gpio-keys` selects the optional bootcode GPIO contact model, and `audit-boot-fetches` tracks instruction fetches outside bootcode. Both are opt-in replay commands. `--sd IMAGE` attaches a read-only 32 MiB SDSC image; `--sd-empty` models no card. Both require timed NOR mode. Native FAT mounting is not established.

## Layout

- `include/emu98/` — machine interface and state, independent of frontends
- `core/` — interpreter, memory bus, peripherals, NOR, SDHI, USB device/host and native Bfile staging
- `frontend/cli/` — deterministic replay, JSON observations, screenshots, breakpoints
- `frontend/qt/` — initial Qt 6 calculator display and keys
- `tests/` — synthetic tests and opt-in owned-ROM regression

Run the image-specific legacy differential test separately:

```sh
python3 tests/rom_replay.py --exe build/emu98-cli --rom /path/to/owned-flash.bin
```

The replay checks seven raw LCD hashes, including Roadstar's home screen. Add `--nor-timed` to verify six supported frames and the inherited strict-NOR Roadstar rejection (not a passing Roadstar workload).

Run the optional native storage/recovery integration test with your own exact historical baseline:

```sh
cmake -S . -B build-rom -DCMAKE_BUILD_TYPE=Release -DEMU98_QT=OFF -DEMU98_TEST_ROM=/path/to/owned-flash.bin
cmake --build build-rom --config Release
ctest --test-dir build-rom -C Release --output-on-failure
```

Four synthetic tests run without a ROM; the fifth test covers native Bfile/USB, cold persistence, G1A execution and bootcode recovery. Never submit the ROM or its directory contents to CI or Git.

This is a particular historical development image, not a claim of general compatibility across all OS builds or calculators.

## Scope and provenance

The first milestone is functional-equivalence migration from the CASIOWIN zh-CN 0.34 Go research emulator. This is a native C++ implementation informed by the existing code and tests; it is **not** claimed to be clean-room. No other emulator is needed at build or runtime. The MIT notices for hexbinoct's casio-cg50 and José Rodrigues's emuCasioCalc lineage are retained under `licenses/`. The project does not include firmware, user data, localization/IME hooks or device-writing tools. See [migration status](docs/migration-status.md) for remaining parity gaps.

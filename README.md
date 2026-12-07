# Emu98

A portable full-system emulator for Casio SuperH graphing calculators, designed for users, developers, and automation agents.

**Status: 0.1-dev, native rewrite checkpoint — not a complete 0.1 release.** Current verified target: one privately supplied 4 MiB CASIOWIN 2.05 SH7305 (SH4A) image. No firmware or proprietary ROM assets are included. No physical device connection or flashing is performed.

## Build

C++20 and CMake 3.20+; Qt 6 Widgets is optional. The core and CLI have no Qt, Go, or operating-system-specific dependencies.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DEMU98_QT=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Enable `EMU98_QT=ON` for the experimental desktop frontend when Qt 6 Widgets is installed. Qt source is included but was not compiled in the initial Linux environment. Windows/macOS builds are not yet verified. On multi-config generators binaries are usually under `build/Release/`.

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

## Layout

- `include/emu98/` — machine interface and state, independent of frontends
- `core/` — interpreter, memory bus, mono peripherals, countdown timers
- `frontend/cli/` — deterministic replay, JSON observations, screenshots, breakpoints
- `frontend/qt/` — initial Qt 6 calculator display and keys
- `tests/` — synthetic tests and opt-in owned-ROM regression

Run the image-specific legacy differential test separately:

```sh
python3 tests/rom_replay.py --exe build/emu98-cli --rom /path/to/owned-flash.bin
```

The replay checks seven raw LCD hashes, including Roadstar's home screen. This is a particular historical development image, not a claim of general compatibility across all OS builds or calculators.

## Scope and provenance

The first milestone is functional-equivalence migration from the CASIOWIN zh-CN 0.34 Go research emulator. This is a native C++ implementation informed by the existing code and tests; it is **not** claimed to be clean-room. No other emulator is needed at build or runtime. The MIT notices for hexbinoct's casio-cg50 and José Rodrigues's emuCasioCalc lineage are retained under `licenses/`. The project does not include firmware, user data, localization/IME hooks or device-writing tools. See [migration status](docs/migration-status.md) for remaining parity gaps.

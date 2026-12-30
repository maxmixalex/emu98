# CLI, build and technical reference

A portable full-system emulator for Casio SuperH graphing calculators, designed for users, developers, and automation agents.

**Status: 0.3.0 development build.** A version string or CI artifact is not a formal release; use the published [GitHub Releases](https://github.com/maxmixalex/emu98/releases) for stable distribution. Current release scope: SH3 and SH4A machines running supported CASIOWIN 01.00, 02.xx and 03.xx firmware, with qualification limited to the tested boot/OS and hardware combinations. No firmware or proprietary ROM assets are included. Physical communication remains experimental; no firmware flashing is performed.

## Downloads

Open a successful [Native build workflow run](https://github.com/maxmixalex/emu98/actions) and download the `Emu98-0.3.0-Windows-x64` artifact (when present). Extract the entire ZIP, launch `emu98-qt.exe`, and select your compatible flash backup. The package includes Qt runtime DLLs, platform plugins, and `emu98-cli.exe`. The Qt executable uses the Windows GUI subsystem; the CLI remains a console application. No Qt SDK or compiler is required; if needed install the [Microsoft VC++ x64 redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe). CI builds are unsigned release candidates. No ROM is included. The matching QtBase, QtSvg and QtTools sources (from the Qt online installer) are separate artifacts in the same run. Linux and macOS headless builds are staged as architecture-labelled tar archives when their CI jobs pass. See [release procedure](release.md) for exact-commit verification and release assets. Native CI treats compiler warnings as errors on every host, including MSVC `/WX`.

On Windows, keep `runtime/`, `resources/` and `data/` beside both executables. The desktop loads its UI and libraries from `runtime/` in one process. `data/` mirrors the personal library of skins, layouts, LCD palettes and keyboard macros. The offline manual and ROM dump programs live under `resources/`. Third-party licenses are in `NOTICES.zip` beside the executables. The optional Python client ships as a separate wheel in the `Emu98-0.3.0-Python` artifact.

See [0.2.1 acceptance checklist](acceptance-0.2.1.md) before testing another ROM or exchanging data.

## Code quality

The native checks follow [nZATO](https://github.com/zyf722/nZATO) and [nSpire II](https://github.com/maxmixalex/slay-the-nspire-2): LLVM formatting (4 spaces, 100 columns), clang-tidy analyzer/bug-prone/performance checks with diagnostics treated as errors, strict compiler warnings, ASan/UBSan, ThreadSanitizer on the runtime, and Ruff plus strict mypy for Python regression tooling.

```sh
cmake -S . -B build-quality -G Ninja -DCMAKE_CXX_COMPILER=clang++-18 -DEMU98_QT=ON -DEMU98_WARNINGS_AS_ERRORS=ON
cmake --build build-quality --target format-check tidy
cmake --build build-quality
ctest --test-dir build-quality --output-on-failure
python -m pip install "ruff==0.15.22" "mypy==2.3.1"
ruff check tests python tools
ruff format --check tests python tools
mypy
```

Use `cmake --build build-quality --target format` to apply the formatter locally. CI also runs instrumented core tests and a separate five-repeat ThreadSanitizer runtime test. The exact-ROM tests remain opt-in and must run locally; never upload private firmware to CI. The strict native job requires Qt 6 development headers to include the desktop frontend in analysis.

## Desktop Workbench

Each window now owns an independent native execution thread. A dockable Storage tree lists and exports files through native virtual USB on an isolated flash copy; imports run asynchronously. The core `MemoryBus` owns physical memory and the guest clock loop is in `core/scheduler.cpp`. `Sh4Mmu` owns SH4A UTLB state and translation; physical key identities are shared by the core and skin loader. CLI and Agent replay remain deterministic.

See [Desktop Workbench](desktop-workbench.md) for the grouped keypad, independent windows, persistent preferences, debugger docks, file staging and execution controls. Save states and running-state forks now use the same portable codec in Qt and CLI; see [Save states](snapshot.md). Save states preserve attached virtual USB and SD controllers; Read-only SD media and directly attached disk images are referenced by content identity; writable copy-backed media is embedded in save states. The Qt frontend provides 35 built-in appearances grouped by CPU generation, model and finish, with scalable vector artwork and validated ZIP/XML/SVG `.e98skin` v5 packages (with optional CSS colors and v4 compatibility); legacy external JSON skins remain readable. Appearance selection never changes the guest hardware profile. The artwork omits manufacturer logos. The LCD color schemes include classic green, paper white, a configurable solid-color backlight (SHIFT then OPTN), and user-defined palettes. The desktop interface supports seven languages. See [Skin format](skins.md). New hardware profiles remain a separate milestone.

## Machine profiles and Agent API

`emu98-cli --profiles` enumerates available hardware profiles. `emu98-cli --identify ROM`
reports the candidate profile, SHA-256 and whether the image exactly matches the historical
verified reference. `--model ID` selects the canonical profile; unsupported IDs are rejected.
SH7305 remains the qualified desktop profile. The experimental SH3 profiles now
support eight tested stock boot/OS pairs, including fx-9860G, AU, Slim and SH3 GII.
[The SH3 development checkpoint](sh3-parity-checkpoint.md) describes native
storage transactions and cold persistence, original G1A loading, MMU snapshots,
and the validated native applications. Native storage optimization and same-/mixed-clock
3Pin LINK have local stock-firmware regression coverage, including bidirectional
SH3/SH4A file round trips. SH3 SDHI DMA is now implemented, with native bidirectional FAT16 transfers on
GII SH3 OS 2.00, 2.01 and 2.04. SD image operations are available across profiles;
actual card access follows the guest firmware. SH3 ROM loading does not require a
known fingerprint, and native Bfile transactions use structural idle/ABI checks
and independent readback. Native virtual USB round trips are verified on eight
SH3 boot/OS pairs using the SH7337 and SH7355 controllers. BASIC source-level
debugging is verified on SH3 2.00/2.04 and SH4A 2.02/2.05. This is not a
claim of complete SH3 feature parity. Physical communication and additional
board/OS combinations remain unqualified. [GIII setup](giii-development.md) covers OS 03.xx.

### FD10 Pro and legacy firmware archives

Use `emu98-cli --identify ROM` to read the original file digest, checksums,
`sd_known` and `sd_enabled`. A recognized GII archive must have a boot
descriptor and valid OS checksum. Check the boot checksum separately
when using a modified image. FD10 Pro 1.00 requires valid boot, OS and
auxiliary checksums. Emu98 fills omitted flash with erased bytes in
memory and leaves the input unchanged.

The FD10 Pro uses the replay commands `storage-list`, `storage-import`
and `storage-export` over USB Flash. The local acceptance test accepts
a clean archive and the optional [surveying package](desktop-workbench.md#fd10-pro-controls).

    python tests/native_fd10.py build/emu98-cli ROM PREINST.g1m

### GIII

Open a verified prefix directly with `emu98-cli ROM`. Add `--virtual-unit`
immediately after a fresh 3.50 prefix to boot with an in-memory unit
record. On fx-9860GIII, optional `--port-q BITS` takes three digits in
Q2 Q1 Q0 order. The following commands run in the order supplied.

    emu98-cli stock.bin --virtual-unit --cycles 300000000 --save-state menu.e98state
    emu98-cli stock.bin --virtual-unit --load-state menu.e98state --msc-import host.py TEST.py --save-state changed.e98state
    emu98-cli stock.bin --virtual-unit --load-state changed.e98state --msc-export TEST.py copy.py

To update an existing snapshot, use `--replace-state FILE` on the virtual unit, `snapshot-replace PATH` in a replay, or `calc.save_state(path, replace=True)` in Python. The JSON request `snapshot.save` accepts the same boolean `replace` option. Emu98 writes a temporary file beside the destination and renames it after closing it. Ordinary saves still report a name conflict. The Python screenshot method also accepts `replace=True`.

Host output paths must be new. The explicit `--research-giii ROM` syntax
remains available for existing scripts.

The optional Python 3.11+ SDK uses the native child transport (`--agent-session`), with a
versioned local JSON Lines service, PNG/PBM/raw capture, bounded execution, multiple
instruction breakpoints, read-only disassembly, snapshots, transactional resource import and
read-only native storage browse/export.
There is no network listener. See [Agent API](agent-api.md). Existing replay scripts still work.

See [platform validation](platform-validation.md) for the CPU port, thread ownership and compatibility boundaries.

### Main memory and watchpoints in replay scripts

On GII SH4A and GIII, run `main-list` to read the live RAM directory. At an
idle guest menu, `main-import "samples.g1m" "extra.g2m"` imports all records in
one transaction. G1R and G2R backups use the same archive layout. Programs,
lists, matrices, vectors, pictures, strings, graph data, setup and application
records may appear together. By default any name collision cancels the batch.
Use `main-import --skip "data.g1m"` to keep existing values, or
`main-import --replace "data.g1m"` to apply the last incoming value per slot.
SETUP and ALPHAMEM always occupy their slots. Use the exact category and
filename from `main-list`, for example
`main-export "PROGRAM" "DEMO.g1m" "local demo.g1m"`. Each output path must be new.
Save a snapshot to keep RAM across sessions.

`watch-add 0x88001000 4 write` stops on writes overlapping those four bytes.
Access modes are `read`, `write` and `access`. Use `watch-list` to see ranges,
`watch-remove 0` to remove the first range or `watch-clear` to remove them all.
`watch-resume` clears the pending hit. The next `wait` advances execution.

## Build

For desktop builds on Debian or Ubuntu, install `qt6-base-dev qt6-svg-dev qt6-tools-dev qt6-documentation-tools libqt6sql6-sqlite`. On Windows, install the QtBase, QtSvg and QtTools archives from the same Qt kit.

The desktop build converts the English and Chinese Markdown pages in `docs/manual/` to HTML with Qt's Markdown reader. It generates a Qt Help project and compiles it with `qhelpgenerator`. The HTML and project stay in the build's `desktop-assets/` directory. Only `resources/manual.qch` ships. The application reads it through `QHelpEngineCore` using a temporary collection, so the program directory may be read-only. No external Qt Assistant installation is needed.

Use `[[key:EXE]]` for a key on the active skin and `[[model:Graph 35+E II]]` for a named calculator in prose or table cells. A model reference uses the built-in skin catalog's `menu-model` spelling. Its label stays searchable even when no matching artwork is installed. Capture manual illustrations at 2× scale and link the PNG from `images/` using Markdown image syntax. The reader fits the illustration to its column. Clicking it opens the original pixels.

The first heading supplies the page title. Second-level headings populate the sidebar and Qt Help table of contents. Inline code matching a calculator key name, such as `EXE` or `MENU`, uses a key image rendered from the current skin. The same label remains searchable with **Ctrl+F**. Unknown names stay as text.

C++20 and CMake 3.20+; the desktop is optional. The core and CLI have no Qt, Go, or operating-system-specific dependencies.
The desktop icon assets are stored in Git LFS. After cloning, run `git lfs pull` before
building the Qt frontend. Source checkpoint ZIPs include the actual icons.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DEMU98_QT=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Enable `EMU98_QT=ON` for the experimental desktop frontend when Qt 6 Widgets, SVG, Help, the SQLite plugin and Qt Help Generator are installed; set `EMU98_REQUIRE_QT=ON` to fail rather than silently build headless only. Run `emu98-qt /path/to/owned-flash.bin` to open it. The desktop frontend runs the same core and never saves to the input ROM; use File → Save virtual flash copy to export to a new file. The previous headless checkpoint passed Linux, Windows and macOS CI. Linux and Windows Qt CI build the desktop frontend and execute a synthetic offscreen display/key smoke test; Windows additionally tests the deployed binaries with the native Windows platform plugin and without the Qt SDK on PATH; the optional exact-ROM desktop test runs locally. Full interactive cross-platform GUI verification remains outstanding. On multi-config generators binaries are usually under `build/Release/`.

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

`status` returns JSON including registers, PC, SR, model cycles, interrupts, exceptions, and unknown MMIO counts. For `--frame`, `frame` and `shot`, the suffix selects the output format. Use `.png` for PNG, `.pbm` for binary PBM or `.raw` and `.bin` for 128×64 pixels packed MSB-first, 16 bytes per row. Unknown extensions are rejected. CLI replay is a line-oriented command stream separate from e98 BASIC files. `down`, `up`, `release-all`, `break`, `clear-break`, `peek ADDRESS WIDTH`, `flash-save PATH` and `wait CYCLES` are also supported. `step N` currently advances N model cycles rather than exactly N retired instructions. Close stdin to terminate. Existing output files are not overwritten. Faults are reported as JSON to stderr with nonzero exit status; `--strict-mmio` turns otherwise recorded unknown MMIO accesses into faults. Strict mode is not yet a complete boot mode.

## Virtual storage and I/O

For physical ROM acquisition, see the [experimental ROM dump companion](https://github.com/maxmixalex/emu98/blob/main/tools/rom-dumper/README.md). The ROM setup opens an existing raw or framed backup directly or guides native USB acquisition. Desktop CI builds the native CASIOWIN companion for SH3/SH4A and the legacy gint FF-Bulk companion; the wizard prefers the native build and can save a copy for installation. Physical acquisition is not hardware-validated. The CLI also supports `--unpack-rom CAPTURE OUTPUT` (no overwrite).

For research on verified firmware only, `--bfile-inspect ROM` resolves the syscall table from the native dispatcher, and `ROM --import-bfile --import FILE` explicitly selects the offline Bfile backend. The desktop and default CLI still use USB Protocol 7. Dynamic resolution does not establish ABI compatibility with arbitrary firmware; execution is gated by known firmware, and Bfile writes are checked via an independent native USB cold-boot readback.

The compatibility NOR model is the default. `--nor-timed` enables the aligned x16 timed model; `--nor-program-cycles` and `--nor-erase-cycles` change the model time, not physical timings. Explicit ID/CFI captures and sector protection are available through the C++ `NorProfile` API. No real chip identity is inferred. `cold-restart` reconstructs the machine using the current virtual flash; during a busy operation `cold-restart unchanged`, `partial` or `complete` selects a deterministic power-cut outcome.

For the verified 2.02 and 2.05 firmware fingerprints, repeating `--import FILE` stages G1A/G1L/G1N files in a disposable machine. Both use the original OS via virtual USB Protocol 7, including catalog checks and file readback. After LINK disconnects, Emu98 verifies the staged flash directly when it recognizes the allocation layout. Other layouts require an independent boot for readback. Running-session imports and storage edits perform the transfer on a complete state fork and adopt it without restarting the guest; the original LINK app may take over the screen. Both require the recognized Bootcode. The input ROM remains read-only. A name collision, validation error or failed readback discards the staged copy. G1A files must have a valid header, match the stored length and fit the available volume capacity. The former `--large-addin` flag is still accepted for compatibility. Other files must fit in available storage. A 160 KiB synthetic G1A passed Protocol 7 import and byte-for-byte export on GII 2.05.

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

For SH3, connect the cable after boot, then enter the native LINK receive screen
with `MENU`, `E`, `F4`, `F1`, `F2` (allow key processing between actions), before
`usb-enumerate`. Both the SH7337 classic/AU/Slim byte USB controller and SH7355
GII pipe controller support native Protocol 7 file transfers and attached
snapshots. Eight stock SH3 archives pass native round trips. See
[SH3 parity checkpoint](sh3-parity-checkpoint.md).

Existing guest files are not overwritten; protocol failure invalidates the session. This is a virtual transport, not a physical USB connection. `gpio-keys` selects the optional bootcode GPIO contact model, and `audit-boot-fetches` tracks instruction fetches outside bootcode. Both are opt-in replay commands. To inspect a damaged OS image with the known intact Bootcode, use `--recovery` (timed NOR is enabled and a validated Bootcode fingerprint is required). The `usb-recovery-info` replay command performs the read-only Bootcode information exchange and emits only the protocol version. The ordinary image loader remains unchanged. Recovery entry and information exchange are not a full OS updater or a guarantee of physical recovery. `--sd IMAGE` attaches a read-only card, `--sd-rw IMAGE` attaches a writable copy, and `--sd-empty` models no card. `--sd-create-mib N` creates a formatted card. SH3 uses timed NOR; SH4A native SD file transfers currently require the compatibility NOR model. Capacities are 16 MiB through 32 GiB (powers of two); cards above 128 MiB use bounded sparse storage, with SDHC/FAT32 above 2 GiB. Portable RAW IMG is the standard persistent SD format; optional fixed VHD supports native Windows disk mounting. Direct file attachments use `--sd-file` / `--sd-file-ro`, `--create-sd-image MIB OUTPUT.img` creates an independent formatted image, and `--convert-sd-image INPUT OUTPUT` converts and verifies RAW / fixed VHD without a ROM. See [Persistent SD disk images](file-backed-sd.md). Native SH4A 2.05 read/write round trips are verified through 32 GiB, including file allocation above the 32-bit byte-offset boundary; the strict-NOR SD driver initialization fault is unresolved. See [SD media checkpoint](sd-media-checkpoint.md).

## Layout

- `include/emu98/` — machine interface and state, independent of frontends
- `core/` — interpreter, memory bus, peripherals, NOR, SDHI, USB device/host and native Protocol 7 transfers
- `frontend/cli/` — deterministic replay, JSON observations, screenshots, breakpoints
- `frontend/qt/` — Qt 6 calculator display, input, pause/restart and copy/screenshot export
- `tests/` — synthetic tests and opt-in owned-ROM regression

Run the image-specific legacy differential test separately:

```sh
python3 tests/rom_replay.py --exe build/emu98-cli --rom /path/to/owned-flash.bin
```

The replay checks seven raw LCD hashes, including Roadstar's home screen. Add `--nor-timed` to check the same frames with timed NOR and verify that both program operations complete without rejected commands.

Run the optional native storage/recovery integration test with your own exact historical baseline:

```sh
cmake -S . -B build-rom -DCMAKE_BUILD_TYPE=Release -DEMU98_QT=OFF -DEMU98_TEST_ROM=/path/to/owned-flash.bin
cmake --build build-rom --config Release
ctest --test-dir build-rom -C Release --output-on-failure
```

The public test suite covers CPU/MMU, runtime, peripherals, snapshots, version reporting, debugger, persistent CLI and Agent sessions; Python 3.11+ is required for the latter two (CI requires it explicitly). Opt-in native tests cover live USB transfers, RUN-MAT state preservation, cold persistence, G1A execution, intact/damaged/erased OS recovery and native snapshots. With Qt installed, an offscreen synthetic test and an optional native ROM frontend test are added. Never submit the ROM or its directory contents to CI or Git.

This is a particular historical development image, not a claim of general compatibility across all OS builds or calculators.

## Scope and provenance

The first milestone is functional-equivalence migration from the CASIOWIN zh-CN 0.34 Go research emulator. This is a native C++ implementation informed by the existing code and tests; it is **not** claimed to be clean-room. No other emulator is needed at build or runtime. The project does not include firmware, user data, localization/IME hooks or device-writing tools. See [migration status](migration-status.md) for remaining parity gaps.

## License

Emu98 is distributed under the GNU General Public License, version 3 (GPL-3.0-only).
Third-party components retain their applicable notices in `licenses/`.
Emu98 is an independent project, not affiliated with or endorsed by CASIO.

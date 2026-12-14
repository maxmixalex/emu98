# Release procedure

Emu98 0.2.1 covers the existing SH3/SH4A machine platform and CASIOWIN 02.xx
compatibility workbench. Qualification is per tested firmware/board/operation,
not a blanket claim for every calculator or full SH3 parity. GIII and OS 03.xx
are 0.3 work; e98skin v5 is included in 0.2.1. See [platform validation](platform-validation.md).

## Gate

1. On the candidate commit, require all ten required CI jobs to succeed (three headless
   operating systems, two Qt builds, native/Python quality, ASan/UBSan, TSan
   and the ROM companion build).
   A queued, cancelled or skipped job is not a pass.
2. Run the exact-ROM native tests and both LCD replay modes locally, with the
   original ROM SHA-256 unchanged. Do not upload firmware or private snapshots.
   Include the applicable SH3 USB/storage/SD matrix, SH4A SDHC and high-LBA
   tests, native BASIC, Graph E, serial and Qt regressions. Record the tested
   commit, test counts and fixture identities. Strict NOR SD initialization
   and physical communication remain open; do not silently waive them.
3. Fast-forward `main` only after its head and the candidate are checked.
   Create the `v0.2.1` tag on the verified commit. The tag triggers the same CI
   matrix; its release job runs only after all required jobs succeed and creates
   a **draft**, never an automatically public release.
4. Inspect the draft assets, checksums and license notices, and publish only
   after the exact-ROM evidence and release notes have been reviewed.
   Do not move a published version tag or overwrite release assets.

The release assembler takes artifacts from the tag's own successful CI run,
checks their build identities and archives, and emits SHA-256 digests. The draft
contains a portable Windows Qt+CLI ZIP, Linux and macOS CLI archives labelled
with runner architectures (macOS 15 ARM64), tracked source ZIP, matching QtBase and QtSvg 6.8.3 sources
archive and `SHA256SUMS.txt`. No Linux/macOS desktop binaries are promised by
this release. Windows builds are unsigned and require a compatible VC++ runtime.
Linux CLI packages are built on Ubuntu 24.04, with an enforced maximum required
GLIBC symbol version of 2.39. BUILD.txt records the actual required GLIBC and
GLIBCXX symbol versions. Other Linux distributions need compatible runtimes.
Keep the Qt corresponding source with the binaries in the published release,
not solely in expiring Actions artifacts.

## Local acceptance

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DEMU98_QT=OFF \
  -DEMU98_WARNINGS_AS_ERRORS=ON -DEMU98_REQUIRE_PYTHON_TESTS=ON \
  -DEMU98_TEST_ROM=/path/to/owned-flash.bin
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
python3 tests/rom_replay.py --exe build/emu98-cli --rom /path/to/owned-flash.bin
python3 tests/rom_replay.py --exe build/emu98-cli --rom /path/to/owned-flash.bin --nor-timed
```

Use the optional fixture settings in CMakeLists.txt and the SH3/SD checkpoint
documents to select the other native tests; a skipped opt-in test is not a pass.
The timed-mode replay expects six matching LCD frames and the explicitly
unsupported Roadstar workload. For Qt acceptance add `-DEMU98_QT=ON
-DEMU98_REQUIRE_QT=ON` when Qt is installed. For a local CLI distribution use
`cmake --install build --config Release --prefix /path/to/empty-stage`.

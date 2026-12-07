# Release procedure

Emu98 0.2.0 is the first candidate for a versioned Machine Platform release.
The verified hardware scope is still the owned 4 MiB SH7305 CASIOWIN 2.05
baseline, not the whole fx-9860 family. See [platform validation](platform-validation.md).

## Gate

1. On the candidate commit, require all nine CI jobs to succeed (three headless
   operating systems, two Qt builds, native/Python quality, ASan/UBSan and TSan).
   A queued, cancelled or skipped job is not a pass.
2. Run the exact-ROM native tests and both LCD replay modes locally, with the
   original ROM SHA-256 unchanged. Do not upload firmware or private snapshots.
   Record the tested commit, test counts and any known limitations.
3. Fast-forward `main` only after its head and the candidate are checked.
   Create the `v0.2.0` tag on the verified commit. The tag triggers the same CI
   matrix; its release job runs only after all required jobs succeed and creates
   a **draft**, never an automatically public release.
4. Inspect the draft assets, checksums and license notices, and publish only
   after the exact-ROM evidence and release notes have been reviewed.
   Do not move a published version tag or overwrite release assets.

The release assembler takes artifacts from the tag's own successful CI run,
checks their build identities and archives, and emits SHA-256 digests. The draft
contains a portable Windows Qt+CLI ZIP, Linux and macOS CLI archives labelled
with runner architectures (macOS 15 ARM64), tracked source ZIP, matching QtBase 6.8.3 source
archive and `SHA256SUMS.txt`. No Linux/macOS desktop binaries are promised by
this release. Windows builds are unsigned and require a compatible VC++ runtime.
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

The timed-mode replay expects six matching LCD frames and the explicitly
unsupported Roadstar workload. For Qt acceptance add `-DEMU98_QT=ON
-DEMU98_REQUIRE_QT=ON` when Qt is installed. For a local CLI distribution use
`cmake --install build --config Release --prefix /path/to/empty-stage`.

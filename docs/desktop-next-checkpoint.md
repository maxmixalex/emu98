# Desktop integration checkpoint

Base: upstream `403e16b4b303548851c3bd4010c0047e30f27825` on `codex/desktop-workspace`. This is an unreleased local working tree, not a Windows-ready release. The existing version string is unchanged.

## Changes

- Protocol 7 upload/readback reports acknowledged payload bytes. After a successful ROM save, optional cleanup asks the user to reconnect the same physical calculator to the same USB port in DataTrans mode. The port is not a unique device identifier. Cleanup verifies model and complete companion bytes before deletion; failure does not invalidate the saved backup.
- Native storage import tries the alternate original LINK key action on a disposable snapshot if the initial connection is not ready. The reported intermittent failure has not been reproduced deterministically.
- Export supports canonical escaped non-ASCII catalog names and reads their original bytes. Import permits generic validated ASCII 8.3 names; `.G1A` also has signature/length validation and metadata preview. Limits remain: 768 KiB per export, 64 files/4 MiB per batch, 128 KiB per ordinary import (larger G1A is restricted to the research interface). Host output uses safe escaped names. Display encoding and USB path bytes are separate.
- Optimize invokes the original CASIOWIN command, compares file contents and catalog, and cold-boots a separate copy to verify persistence before committing. The live source and owned ROM remain protected by the existing transaction model.
- Qt changes: File > Preferences and toolbar gear; seven categories; vertical LCD/keypad splitter; configurable storage units/encoding and GIF FPS/scale; persistent capacity summary; import/export context actions; severity-filtered session logs; calculator-focused event handling for arrows; G1A icon/metadata preview. These require a real Qt build and GUI verification.
- Existing two GII skin labels receive SH4 suffixes. Six additional appearance presets share GII geometry (GII SH3, GII SD SH3, Graph 75 SH3/SH4, Graph 75+, Graph 75+E); these are provisional artwork, not assertions of emulated CPU support. Remaining requested models require dedicated artwork/layout validation.
- SD: unchanged existing read-only SDHI/SDSC controller regression. No new desktop attachment, native FAT read/write, or persistence implementation is claimed.

## Verification and gaps

23/23 public headless CTest cases passed with warnings as errors. Local original 2.05 ROM checks: dumper installation, Bfile, native serial and native host serial passed; earlier live-storage regression passed. Four encoded names exported successfully in an independent probe; a native optimize probe verified 717728 -> 726704 free bytes after test-file deletion. A subsequent combined private-ROM test run exceeded its execution budget; remaining tests are not certified. `native-storage-next-205` is an additional compiled local regression entry, not yet recorded as passing. No physical USB, Qt SDK build, or Windows package was verified for this checkpoint. The 33 additional skin requests are not complete (6 provisional, 27 not implemented). No changes to upstream have been claimed.

Build headless with `cmake -S . -B build -DEMU98_QT=OFF -DEMU98_WARNINGS_AS_ERRORS=ON`, then `cmake --build build` and `ctest --test-dir build --output-on-failure`. For the desktop, enable `EMU98_QT`, `EMU98_REQUIRE_QT`, and `EMU98_REQUIRE_HOST_USB`, with Qt6 Widgets and libusb installed (Iconv on Unix). The original CI pipeline remains the release gate. Private owned ROMs may be supplied locally via `EMU98_TEST_ROM`; never include them in public artifacts.

# 0.2.1 private-corpus acceptance checkpoint

December 14, 2026. This is an incremental acceptance record, **not a complete compatibility certification or a release decision**. The GIII branch is excluded. The owner's complete reference SH4A flash (CASIOWIN 02.05.0201) and third-party sample archive remain local; neither ROM nor sample binaries are distributed here.

## Desktop fixes

Dock descriptions are now shown on the dock title area instead of inherited by its contents. Individual control tips remain. Layout previews use a separate non-activating offscreen host and bounded geometry; changing the preview is checked against the actual workbench geometry and window state. The storage capacity chart is clipped and sized to available space within a scrollable dock. SD drops still dispatch to the real storage widget. The GUI presents the hardware family instead of the internal profile ID.

A GCC / Qt 6.11.1 Release build passed the complete Qt synthetic frontend self-test, including repeated preview changes and SD drag feedback, after the drag-routing correction. This does not independently verify the Windows taskbar or a live Windows fullscreen repaint; Windows acceptance remains necessary.

## Native firmware and SDK

- Reference Bootcode and OS identity checks: valid.
- Native BASIC regression: passed arithmetic, conditional control flow, loops, calls and recursion, statement stepping, scalar/list/matrix inspection and editing.
- Native storage regression: passed multi-file create/write/readback, no-overwrite, native add-in entry and return, independent cold-boot verification, USB/P7, and Bootcode-only recovery handshake.
- Native Qt BASIC test: passed source display, breakpoints, stepping and scalar/array edits.
- Native Qt general ROM test: passed after correcting the snapshot acceptance comparison. The initial failure was reproduced with the SDK: LCD and every reported state field except `shadow_mmio` were identical. Shadow access counters are intentionally excluded from guest snapshots. The corrected Qt check compares the remaining state and LCD and separately requires cleared telemetry; it also verifies snapshot drag-and-drop.
- Public headless CTest: 25 of 26 passed in the local sandbox. The remaining large SD image test was terminated by the sandbox file-size limit (SIGXFSZ), after the RAW lock/eject, write, PC FAT16 edit, reinsertion and read-only checks passed.

## Supplied corpus

The supplied archive contains 416 files, including 89 G1A files (87 byte-distinct), seven nonempty G1M files and ten empty G1M placeholders. One G1A-extension file uses a different platform's container identifier and is not counted as a monochrome G1A compatibility failure. The seven nonempty G1M groups contain 24 program records.

All seven G1M groups completed the original OS's SD-to-main-memory import workflow using CLI-created FAT images, SDK key input and native MEMORY. The original PRGM screens show imported names, including names the SDK does not recognize. The initial debugger catalog reported only 13 records. A follow-up corrected names containing ASCII spaces and the native subtraction glyph (0x99, represented by U+2212 in CLI/SDK/Qt), preserving exact original frame-name bytes and protected-program restrictions. All seven groups were imported again through native MEMORY and the debugger catalog now reports all 24 programs.

Four recognized groups were exercised at native PRGM entry. The observed output includes a completed program and a game title; another sample displayed the native Go ERROR dialog. Entry smoke tests are not verification of the entire program or its prerequisites.

Three distinct compatible G1A samples completed verified native import/readback (two large files through the CLI, one game through the SDK); the game reached its original gameplay board. The latter run recorded one CPU exception and no illegal instructions; full gameplay is not qualified. The broad batch hit the 240-second execution limit. The other 83 distinct compatible G1A files do not yet have completed native import/run results. Format checks alone are not counted as execution passes.

## Remaining acceptance gates

- Actual Windows taskbar/fullscreen behavior and full CI on the final source.
- BASIC names with spaces/native character tokens and a deeper workload/expected-result matrix.
- Remaining add-ins, including interaction and return paths; distinguish app-level requirements from emulator defects.
- The full large-SD test on a host without the sandbox file-size constraint.

The original fixture and archive are read-only inputs. No user-supplied program, firmware image, or private LCD capture is committed.

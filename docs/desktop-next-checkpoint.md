# Desktop integration checkpoint

Development checkpoint on `codex/desktop-workspace`; version string remains 0.2.1. Includes the recovered desktop work and the subsequent Qt, storage, appearance and SH7305 integration. It is not a physical-device certification.

## Changes in 0.3.0

Storage operations now accept batches without a file-count limit. The GII
importer accepts G1A files up to 768 KiB by default. Selected data
must fit the calculator's available storage. SD copy transactions stage up
to 64 MiB of file data to keep room for rollback sectors. On GII SH4A and
GIII, the main memory importer accepts mixed G1M/G2M archives and their
G1R/G2R backup forms. Existing slots can be retained or replaced. The
importer verifies the resulting guest records before committing. See
[Main memory](desktop-workbench.md#main-memory) for the current workflow.

## Implemented scope in 0.2.1

- Protocol 7 upload/readback reports acknowledged payload bytes. After a successful ROM save, optional cleanup asks the user to reconnect the same physical calculator to the same USB port in DataTrans mode. The port is not a unique device identifier. Cleanup verifies model and complete companion bytes before deletion; failure does not invalidate the saved backup.
- Native storage import tries the alternate original LINK key action on a disposable snapshot if the initial connection is not ready. Two consecutive generic imports and live-state preservation have been verified on owned OS 2.05.
- Export supports canonical escaped non-ASCII catalog names and reads their original bytes. Import permits generic validated ASCII 8.3 names; `.G1A` also has signature/length validation and metadata preview. Version 0.2.1 limited batches to 64 files and ordinary imports to 128 KiB. Host output uses safe escaped names. Display encoding and USB path bytes are separate.
- Optimize invokes the original CASIOWIN command, compares file contents and catalog, and cold-boots a separate copy to verify persistence before committing. The live source and owned ROM remain protected by the transaction model.
- Qt: File > Preferences and toolbar gear; seven categories; vertical LCD/keypad splitter; configurable storage units/encoding and GIF FPS/scale; persistent capacity summary; import/export context actions; severity-filtered session logs; calculator-focused event handling for arrows; G1A icon/metadata preview.
- All 35 requested built-in appearance presets have been exercised in the Qt renderer with validated key hitboxes. Artwork is procedural and grouped by geometry family, not a set of pixel-accurate scans. Choosing an SH3 appearance does not emulate an SH3 processor.
- SD: desktop image creation, attachment, explicit export and removal; 32 MiB SDSC/FAT16; read-only or writable working copy. The polled SDHI controller supports block writes, and snapshots preserve the working image. No SDHC/SDXC or general DMA claim. Native storage transactions still reject a nonempty attached SD image, and the normal NOR compatibility model is used for the native FAT remount check. The separate timed-NOR remount experiment encountered an unsupported 32-bit control write.

## Port Q compatibility

PQDR (0xA405013A) combines the configured input pins from the board profile with the output latch according to PQCR (0xA405011A). The default GII SH4A profile presents Q0 high. Output pins keep their latch values. No instruction, bootloader or firmware verification bypass is introduced. The model follows the experimental hardware finding in casiowin-zh commit `e3add444ac1161bf160a82101abec741b26530fc`; physical strap levels remain unmeasured. The experimental Bfile admission changes from that project are not imported.

Independent local comparison: seven distinct official SH4A updater samples (five OS 2.09 and two OS 2.11) were reconstructed using the supplied local ROM's storage tail and the original updater boot/OS. The updater ZIP SHA-256 was `423bf8c894d138c7f65108f6fdbcda59949cd66eddaccfbdf67f2ddd6cc2eea6`. Only offline extraction was used; the updater executable was not run. The previous core reached OSUpdate for all seven. With Q0 modeled, all seven reached original factory self-test, then entered the main menu on a normal EXIT key press. All seven evaluated 2+3 in RUN-MAT, returned to the main menu, reported zero CPU exceptions and illegal instructions, and retained byte-identical flash. These are seven self-test-exit passes, not seven direct cold-boot-to-menu passes. The eight direct-menu passes and broader fifteen-sample report from casiowin-zh have not been independently rerun here.

## Local verification

26/26 public CTest tests passed with Qt6 and warnings as errors. The original 2.05 ROM passed native Qt, live storage, and extended storage checks; four encoded names exported, two consecutive generic imports verified, native optimize verified (716944 -> 726704 free bytes). Original native Memory Manager mounted a blank FAT16 card, created a directory, and recognized it after exporting and remounting the image. No proprietary ROMs, updater payloads, or private storage contents are included in the repository. Physical USB, SD hardware, and board input measurements remain unverified. Refer to the exact commit's CI run for cross-platform build results.

Build headless with `cmake -S . -B build -DEMU98_QT=OFF -DEMU98_WARNINGS_AS_ERRORS=ON`, then `cmake --build build` and `ctest --test-dir build --output-on-failure`. For the desktop, enable `EMU98_QT`, `EMU98_REQUIRE_QT`, and `EMU98_REQUIRE_HOST_USB`, with Qt6 Widgets and libusb installed (Iconv on Unix). Private owned ROMs may be supplied locally via `EMU98_TEST_ROM`; never include them in public artifacts.

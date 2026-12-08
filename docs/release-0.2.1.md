## Emu98 0.2.1 — SH4A maintenance

- Correct SH4A UTLB protection for supervisor writes to read-only user pages. Test all 16 privilege, access and protection combinations.
- Improve GII and GII SD faceplate typography with explicit font families, width fitting and isolated painter state. Fonts are supplied by the host; no manufacturer wordmark or font files are bundled.
- Keep the 0.2.0 SH4A-only CPU executor, machine profiles, save-state format and Agent protocol. Experimental SH3 code stays on its separate development branch.
- Retain the two GII skins, seven UI languages, LCD palettes, simulated backlight and Windows GUI subsystem.

### Downloads and verification

The unsigned Windows x64 package contains the Qt desktop and CLI. Linux x64 and macOS ARM64 packages contain the CLI. The source archive, corresponding QtBase source and SHA-256 checksums accompany the builds. Supply your own complete 4 MiB SH7305 flash backup; no ROM is bundled. See [acceptance checklist](acceptance-0.2.1.md) for manual testing and [release procedure](release.md) for automated gates.

### Compatibility limits

The reference remains the owned CASIOWIN 2.05 SH7305 image. SH3 and GIII, native SD FAT mounting, complete USB updater transactions and exhaustive ISA/timing accuracy are not established. The SD-style faceplate is appearance only. Strict timed NOR still rejects the known unsupported Roadstar workload. The original ROM is never written by the emulator; export modified virtual flash to a separate path. Save states contain private guest data.

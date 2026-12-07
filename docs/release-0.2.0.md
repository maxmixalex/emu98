## Emu98 0.2.0 — Machine Platform

- Standalone C++20 SuperH execution port, machine profiles, MMU, memory bus and virtual scheduler.
- Qt desktop workbench: independent execution threads, multiple windows, configurable skins, native storage browser, debugger docks and compact controls.
- Save and fork running machines using `.e98state` (read v1–v3); active virtual USB/SD state is supported, with SD media verified by external hash.
- Local JSON Lines Agent API and Python SDK, deterministic replay, disassembly and multiple instruction breakpoints.
- Strict native and Python checks, sanitizers, ThreadSanitizer and reproducible performance benchmarks.

### Downloads

Windows x64 includes Qt and CLI. Linux and macOS packages provide the CLI and optional Python SDK. The matching QtBase source and SHA-256 checksums are provided alongside the binaries. No ROM is included; supply your own backup. CI builds are unsigned.

### Compatibility

Verified against the historical SH7305 4 MiB CASIOWIN 2.05 image; SH3, GIII and other firmware/hardware combinations are not established. Roadstar remains unsupported in timed NOR mode. Native SD FAT mounting, exhaustive ISA accuracy and full USB updater transactions are not established. Save states contain private RAM and storage and require the matching original ROM and any external media. See `docs/platform-validation.md` and `docs/snapshot.md` for details.

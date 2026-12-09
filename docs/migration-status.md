# 0.1-dev — recovery and downstream integration checkpoint

The goal is equivalent migration of the existing CASIOWIN 0.34 research emulator into a standalone portable C++ core, not new CPU or machine support. This checkpoint is not the final 0.1 release.

| Scope | Evidence and remaining boundary |
| --- | --- |
| SH4A, MMU/TLB, interrupts, LCD, keyboard, RTC, ADC, DMA, BCD, ETMU/TMU | Seven original-OS/resident Add-in LCD regression frames match the legacy golden hashes in compatibility mode. Full ISA, MMU protection, cache and hardware accuracy remain unverified. |
| NOR | Timed aligned x16 program/erase, busy polling, optional explicit CFI/autoselect geometry and protected sectors, deterministic unchanged/partial/complete power cut, private flash cold restart; synthetic tests pass. Timings and power-cut outcomes are model assumptions, not physical guarantees. |
| Roadstar | Home frame matches in compatibility mode. Timed mode rejects a byte write at PC `800554fe` (offset 0, width 1, value 1), also reproduced on the archived Go strict model. Six other LCD frames match in timed mode. Do not silently relax NOR rules to pass this case. |
| Bfile/G1A | Historically native OS Bfile create/write/readback on a disposable copy; current imports use virtual USB Protocol 7 instead; exact tested OS fingerprint, bounded 8.3 names and resource types, no overwrite; opt-in large G1A staging (up to 768 KiB) preserves the default 128 KiB limit. Test G1A reaches native loader entry, executes a synthetic SH instruction and returns to OS. |
| USB | Virtual device controller and in-process host enumerate the native OS and speak Protocol 7; root/one-level list, free capacity, mkdir, put/get, end, reconnect, cold persistence and native G1A launch tested. No host USB driver or physical connection. This is a bounded subset, not a general PC-link implementation. |
| Bootcode | GPIO key chord, recovery LCD hash, boot-only instruction fetch audit, USB enumeration and Protocol 7 handshake on the intact original image. Intact, missing signature and erased OS cases now enter native recovery, enumerate USB, read P7 protocol 7.00 and disconnect with no outside-Bootcode fetches or flash changes. Explicit recovery loader requires the intact known Bootcode fingerprint. Full updater transactions and interrupted recovery writes remain unverified. |
| SDHI | Polled read-only 32 MiB SDSC model, command and sector transfer tests, absent-card handling. Original OS FAT mount not established (also a legacy limitation); no writes or DMA. |
| Headless | Line replay, JSON state, frames/PBM, peek, breakpoints, virtual flash export, resource staging, USB commands and cold restart. No stable C ABI or persistent full-state snapshot format. |
| Qt | Optional Qt 6 GUI now has a complete key grid, keyboard shortcuts, aspect-correct pixel rendering, pause/restart, flash-copy and screenshot export. Linux CI is configured to run an offscreen synthetic key/display test. Private ROM UI test is opt-in; no local Qt installation available. |
| Portability | Previous headless commit `61e1e01` passed Linux/Windows/macOS CI. This checkpoint tested locally on Linux; new CI must pass independently. |
| Localization | No localization or IME hooks in core; external, privately rebuilt 0.26 installer with its exact source-locked digest ran native install and uninstall in the C++ emulator. Installed firmware matched the expected old overlay digest; storage remained unchanged; uninstall restored the full staged flash byte-for-byte. Both cold boots matched the original menu. No localization code or assets are included. Full interrupted installation, live user-file matrix and Chinese UI coverage remain outstanding. |
| Other architectures | SH3 and new machine profiles are outside the initial migration scope. |

## Verification

- Four public synthetic CTest targets (`core`, `timed-nor`, `sdhi`, `usb-controller`), plus opt-in `native-storage` and `native-recovery` on the exact owned historical 2.05 flash. The Qt targets are optional; public CI must verify the synthetic frontend smoke test separately.
- Native integration exercises a 777-byte synthetic resource and a generated 800-byte G1A via historical Bfile staging and virtual USB (current staging uses virtual USB only). It checks data identity after cold restart, duplicate rejection, native SH execution/return, Boot/OS prefix preservation and boot-only recovery execution. No private directory listing or image data is published.
- `tests/rom_replay.py` matches 7/7 compatibility-mode LCD frames; `--nor-timed` matches 6/6 supported frames and explicitly checks the inherited Roadstar rejection. The latter is NOT a seventh successful strict workload.
- Model time is not cycle-accurate. Compatibility mode permits otherwise recorded unknown MMIO. Strict-MMIO and timed-NOR are separate options. A full physical hardware compatibility claim is not made. Performance is not yet proven superior to the Go reference.

The public tree contains source and synthetic tests only. Golden digests identify historical regression inputs and observations; ROM-dependent tests are opt-in and local. Keep private ROMs, filesystem contents and LCD captures out of source control. Retain the upstream MIT lineage notices under `licenses/`.

Downstream transaction validation is an offline private integration test with synthetic NOR identification, not evidence of real chip identity or a hardware deployment recommendation. The archived standalone candidate had a different hash from the source-locked build; the verified round trip used the rebuilt source-locked candidate.

# 0.1-dev acceptance boundary

The purpose of this checkpoint is to establish the native architecture and recover existing full-system behavior. It is not an emulator release or a guarantee of hardware accuracy.

| Scope | Checkpoint status |
| --- | --- |
| SH4A integer execution, delay slots, SR banks, interrupts | Verified on one cold-boot ROM path; full ISA coverage not established |
| MMU/TLB and exception recovery | Verified on tested original OS and Roadstar paths; incomplete protection and cache behavior |
| NOR | Basic private-copy program/erase and polling verified by synthetic tests; strict timed model, ID/CFI, power-failure and installer parity outstanding |
| LCD, keyboard, RTC, ADC, interrupt controller, DMA, BCD, ETMU/TMU | Behavioral models; exact LCD regressions for seven scenarios; remaining hardware details unverified |
| Roadstar resident Add-in | Home screen matches the legacy image; other functions not tested |
| Generic G1A import, original Bfile and storage transactions | Not migrated |
| USB / protocol 7 / SD | Not migrated |
| Headless | CLI, replay, JSON state, frame capture, peek, breakpoints, flash image export |
| Qt | Source prototype, not locally built or tested |
| Stable C ABI, full debugger, snapshots | Not implemented |
| Host portability | Linux native build verified; Windows/macOS CI configured, not yet confirmed |
| SH3 and other machine variants | Out of scope for this initial checkpoint |

The default hardware model permits some unknown MMIO reads/writes, returning a logged placeholder. It is deliberately not advertised as strict hardware emulation. Model time is 30 million instruction opportunities per second and not cycle-accurate. Original 0.34 Go code remains an external behavioral reference only. C++ execution is not yet shown to be faster; the full seven-screen replay remains slower in the initial measured environment than the Go test.

The public tree contains no original flash image or localization-specific patches. ROM-dependent tests are opt-in and local; never place private images or LCD frame captures in source control. The raw LCD golden hashes are regression metadata only.

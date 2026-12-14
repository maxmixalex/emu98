---
hide:
  - toc
---

<div class="emu-hero" markdown>

# Emu98

**Original calculator OS. Native desktop workbench. Programmable from the CLI.**

A full-system emulator for the CASIO SuperH family, with one C++ execution core and three ways to work.

[Get started](getting-started.md){ .md-button .md-button--primary }
[Download](https://github.com/maxmixalex/emu98/releases){ .md-button }
[源代码 / GitHub](https://github.com/maxmixalex/emu98){ .md-button }

</div>

<div class="grid cards" markdown>

-   **Desktop workbench**

    Native Qt UI, vector faceplates, flexible docks and independent windows.

    [Open the desktop guide →](desktop-workbench.md)

-   **Automation**

    Deterministic CLI replay and a local Python SDK. Capture screens, run bounded workloads and inspect guest state.

    [Explore the Agent API →](agent-api.md)

-   **Storage and snapshots**

    Transfer files through the original OS, attach disk images and restore portable save states.

    [Storage →](file-backed-sd.md) · [Snapshots →](snapshot.md)

-   **Development and debugging**

    Instruction and BASIC breakpoints, disassembly, variable inspection and hardware regression tooling.

    [Debugger →](debug-workspace.md) · [Validation →](platform-validation.md)

</div>

!!! note "0.2.1 release scope"
    SH3 and SH4A with supported CASIOWIN 02.xx. Hardware and firmware combinations vary in coverage. GIII/03.xx research is not part of 0.2.1. No proprietary ROM is included.

## Start with your own calculator

[Installation and first boot](getting-started.md) explains compatible flash images, downloads and preserving your original ROM. For detailed options, see the [CLI and build reference](cli-reference.md).

## Help and contribution

[Manual acceptance](acceptance-0.2.1.md) · [Release procedure](release.md) · [Open an issue](https://github.com/maxmixalex/emu98/issues).

Emu98 is an independent GPL-3.0-only project, not affiliated with CASIO.

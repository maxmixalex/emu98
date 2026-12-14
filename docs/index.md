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

<figure class="emu-screenshot" markdown>
[![Native BASIC debugging in the Emu98 desktop](assets/screenshots/basic-debugger.png)](assets/screenshots/basic-debugger.png)
<figcaption>Actual Emu98 0.2.1 desktop: original BASIC execution, source breakpoints, call stack and editable complex variables.</figcaption>
</figure>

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

## Make it your own

<div class="emu-skin-gallery" markdown>

<figure markdown>
[![Rendered fx-9860GII](assets/screenshots/calculator.png)](assets/screenshots/calculator.png)
<figcaption>fx-9860GII</figcaption>
</figure>

<figure markdown>
[![Rendered fx-9860GII SD](assets/screenshots/calculator-sd.png)](assets/screenshots/calculator-sd.png)
<figcaption>fx-9860GII SD</figcaption>
</figure>

<figure class="emu-skin-wide" markdown>
[![LCD color scheme manager](assets/screenshots/lcd-palettes.png)](assets/screenshots/lcd-palettes.png)
<figcaption>Live LCD color preview</figcaption>
</figure>

</div>

Emu98 renders the complete calculator, including the live LCD, keycaps and legends. Change the appearance independently of the emulated hardware. Graph examples use a synthetic LCD test pattern. [Browse actual screenshots](screenshots.md) · [Customize skins](skins.md).

## Start with your own calculator

[Installation and first boot](getting-started.md) explains compatible flash images, downloads and preserving your original ROM. For detailed options, see the [CLI and build reference](cli-reference.md).

## Help and contribution

[Manual acceptance](acceptance-0.2.1.md) · [Release procedure](release.md) · [Open an issue](https://github.com/maxmixalex/emu98/issues).

Emu98 is an independent GPL-3.0-only project, not affiliated with CASIO.

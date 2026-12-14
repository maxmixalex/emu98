## Emu98 0.2.1 — SH3/SH4A compatibility and desktop workbench

Release candidate; not yet published. The target is supported CASIOWIN 02.xx
firmware, with compatibility limited to the tested configurations.

- SH4A UTLB protection fixes and experimental SH7337/SH7355 machine profiles;
  eight tested SH3 boot/OS pairs, with native virtual USB round trips.
- Native storage transactions, independent cold readback, cancellation rollback,
  and same-/mixed-clock virtual 3Pin LINK.
- Original BASIC source debugger, call stack, conditional breakpoints, and
  scalar, complex, list and matrix inspection/editing in Qt, CLI and Agent.
- 35 built-in appearances, generation/model/finish selection, seven UI languages,
  LCD palettes, simulated backlight and Windows GUI subsystem.
  Distributed personalization resources, v5 SVG skins and
  declarative workspace presets, retaining v4 loading compatibility.
- Native SH3 GII FAT16/DMA regression and SH4A compatibility-NOR SDHC tests up to
  32 GiB, including high-LBA native allocation and readback.
- Graph E native examination entry/exit, data restoration and LED observation
  in the tested virtual USB and 3Pin configurations.

### Downloads and verification

The unsigned Windows x64 package contains the Qt desktop and CLI. Linux x64
and macOS ARM64 packages contain the CLI. The Linux build uses Ubuntu 24.04
as its build baseline, with a GLIBC 2.39 symbol-version ceiling; consult
BUILD.txt for the actual GLIBC and GLIBCXX requirements. The source archive, corresponding
QtBase and QtSvg sources and SHA-256 checksums accompany the builds. Supply your own
compatible complete flash backup; no ROM is bundled. See
[acceptance checklist](acceptance-0.2.1.md) and [release procedure](release.md).

### Compatibility limits and scope

Reference evidence includes SH4A 2.02/2.05 and eight stock SH3 boot/OS pairs.
See the [SH3 checkpoint](sh3-parity-checkpoint.md) and
[SD checkpoint](sd-media-checkpoint.md) for exact tested combinations.
Full SH3 parity, arbitrary firmware/boards, strict NOR SD initialization,
cache/DMA timing accuracy, physical ROM acquisition and physical serial/USB
communication remain unqualified. The known strict-NOR Roadstar rejection is
not a supported workload. A skin changes appearance only. The original ROM
is never written; export virtual flash to a separate path. Save states may
contain private guest data.

Do not treat these limitations as completed release gates. GIII and OS 03.xx
remain deferred to 0.3. Built-in LCD schemes, all 35 skin definitions and all
four workspace recipes are external resources. Shipped v5 skins now use
standard SVG faceplates, XML input and LED geometry, and optional CSS color
variables, with shared dynamic keycap primitives. Authors can
also supply completely independent housing and key artwork with contour-based
input. Legacy template packages remain loadable. The resource migration and
cross-platform qualification are not a release by themselves.

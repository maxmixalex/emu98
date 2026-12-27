<p align="center">
  <img src="frontend/qt/icons/emu98-128.png" width="96" alt="Emu98 application icon">
</p>
<h1 align="center">Emu98</h1>
<p align="center"><strong>Your calculator, on your desktop.</strong><br>
A native C++ full-system emulator for CASIO SuperH graphing calculators.</p>
<p align="center">
  <b>English</b> · <a href="README.zh-CN.md">简体中文</a>
</p>
<p align="center">
  <a href="https://github.com/maxmixalex/emu98/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/maxmixalex/emu98/ci.yml?branch=main&label=CI&logo=githubactions" alt="CI"></a>
  <a href="https://github.com/maxmixalex/emu98/releases"><img src="https://img.shields.io/github/v/release/maxmixalex/emu98?label=release" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-blue" alt="GPL-3.0"></a>
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599c?logo=cplusplus" alt="C++20">
  <img src="https://img.shields.io/badge/desktop-Qt%206-41cd52?logo=qt" alt="Qt 6">
</p>
<p align="center">
  <a href="https://github.com/maxmixalex/emu98/releases"><b>Downloads</b></a> ·
  <a href="https://maxmixalex.github.io/emu98/"><b>Documentation</b></a> ·
  <a href="docs/agent-api.md"><b>Python SDK</b></a> ·
  <a href="docs/platform-validation.md"><b>Compatibility</b></a> ·
  <a href="https://github.com/maxmixalex/emu98/issues"><b>Report an issue</b></a>
</p>

<p align="center">
  <a href="docs/assets/screenshots/basic-debugger.png"><img src="docs/assets/screenshots/basic-debugger.png" width="100%" alt="Emu98 desktop with native BASIC breakpoints, source navigation and live complex variables"></a>
</p>
<p align="center"><sub>Actual Emu98 0.2.1 desktop · Original BASIC execution, source breakpoints and variable editing.</sub></p>

> **CG branch** · Choose one of ten CG models with your matching 32 MiB image. Use `emu98-cli --profiles` for product names and IDs, including `fx1au` (fx-1AU GRAPH) and `graphmathplus` (GRAPH MATH+). The [CG guide](docs/cg-research.md) covers tested firmware, BASIC breakpoints, real variables, G3A storage and USB disk export. The 4 MiB requirement below applies to the monochrome release.

> [!IMPORTANT]
> **[0.3.0 development build](docs/release-0.3.0.md).** The stable distribution is the published GitHub release, not a version string or a CI artifact. Bring your own compatible flash backup. No ROM or proprietary firmware is distributed with Emu98.

## Three ways to use Emu98

| Desktop | Command line | Python SDK |
| --- | --- | --- |
| Native Qt workbench, customizable skins, LCD palettes, seven interface languages and independent calculator windows. | Deterministic replay, raw/PBM frames, breakpoints and virtual media. No GUI required. | Local child-process automation, JSON Lines, screenshots, BASIC inspection and snapshots. |
| [Desktop guide](docs/desktop-workbench.md) | [CLI reference](docs/cli-reference.md) | [Agent API](docs/agent-api.md) |

The desktop includes a dockable native debugger, BASIC source stepping on qualified firmware, virtual storage management, independent SD images, and portable save states. The CLI, SDK and Qt frontend share one C++ execution core.

## See it in action

<p align="center">
  <a href="docs/assets/screenshots/calculator.png"><img src="docs/assets/screenshots/calculator.png" width="30%" alt="Complete fx-9860GII calculator"></a>
  <a href="docs/assets/screenshots/graph35e.png"><img src="docs/assets/screenshots/graph35e.png" width="30%" alt="Complete Graph 35+E appearance"></a>
  <a href="docs/assets/screenshots/fx9860g-slim.png"><img src="docs/assets/screenshots/fx9860g-slim.png" width="30%" alt="Complete fx-9860G Slim appearance"></a>
</p>
<p align="center"><sub>Complete fx-9860GII, Graph 35+E and fx-9860G Slim appearances. The graph is a synthetic LCD test pattern; the other two show the same booted SH4A OS with different skins.</sub></p>

<details>
<summary>Native BASIC matrix debugging and LCD color manager</summary>

[![Native BASIC matrix inspection and editing](docs/assets/screenshots/basic-arrays.png)](docs/assets/screenshots/basic-arrays.png)

[![Live LCD palette preview](docs/assets/screenshots/lcd-palettes.png)](docs/assets/screenshots/lcd-palettes.png)

</details>

[More screenshots and capture details](docs/screenshots.md)

## Getting started

1. Download a published release, or use a successful [CI run](https://github.com/maxmixalex/emu98/actions) for candidate builds. On Windows extract the **entire** portable ZIP and start `emu98-qt.exe`.
2. Select your own complete compatible flash image. The ROM is copied into the virtual machine; the input file is never opened for writing.
3. Run the original calculator OS. Use **File → Save virtual flash copy** to preserve changes separately.

See the [installation guide](docs/getting-started.md), [ROM acquisition companion](tools/rom-dumper/README.md), and [0.2.1 acceptance checklist](docs/acceptance-0.2.1.md).

## Compatibility

| Hardware family | 0.3.0 scope |
| --- | --- |
| SH4A / SH7305 | Qualified combinations of CASIOWIN 02.xx; full-system execution, native storage and debugging |
| SH3 | Tested stock classic, AU, Slim and GII combinations; native applications, USB, SD and BASIC coverage vary by model |
| GIII / OS 03.xx | [GIII setup](docs/giii-development.md) · Automatic board selection in Qt, CLI and Python for fx-9860GIII, fx-9750GIII and Graph 35+E II (3.50 and [3.71](docs/giii-development.md#open-the-371-windows-update-offline)) |
| fx-FD10 Pro | [OS 1.00](docs/desktop-workbench.md#fd10-pro-controls), 38 front keys and 3 side keys. Native boot, USB Flash, SD card and ANGLE verified. |

Internal profile IDs are stable technical identifiers, not user-facing product names. See [platform validation](docs/platform-validation.md) and the [SH3 checkpoint](docs/sh3-parity-checkpoint.md) for exact limitations. Physical links and ROM acquisition are still experimental; Emu98 does not flash hardware firmware.

## Build from source

Requires C++20 and CMake 3.20+. The CLI is independent of Qt.

```sh
git clone https://github.com/maxmixalex/emu98.git
cd emu98
git lfs pull
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DEMU98_QT=ON -DEMU98_REQUIRE_QT=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

For the desktop, install Qt 6 Widgets, SVG, Help, the SQLite driver and Qt Help Generator. The offline manual opens from **Help → User manual**. Set `-DEMU98_QT=OFF` for a headless build. See the [complete reference](docs/cli-reference.md#build) for quality checks, local firmware regressions, and packaging.

## Automate your calculator

```python
from emu98_agent import Calculator

with Calculator("flash.bin", executable="emu98-cli") as calc:
    calc.boot()
    calc.screenshot("screen.png")
    print(calc.status())
```

Install the optional SDK with `python -m pip install .` (Python 3.11+). No network service is started. The native firmware performs calculations; this is not a separate BASIC interpreter.

[API and examples →](docs/agent-api.md)

## Documentation and development

- [User guide](docs/index.md) · [Storage and SD images](docs/file-backed-sd.md) · [Save states](docs/snapshot.md)
- [Debugger](docs/debug-workspace.md) · [Skin format](docs/skins.md) · [Release procedure](docs/release.md)
- Build the documentation locally: `python -m pip install -r requirements-docs.txt`, then `zensical serve`.

Emu98 is GPL-3.0-only. Third-party notices are retained in [licenses/](licenses/). This project is independent and is not endorsed by CASIO. See [provenance](docs/cli-reference.md#scope-and-provenance).

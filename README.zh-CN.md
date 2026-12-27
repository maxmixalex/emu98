<p align="center"><img src="frontend/qt/icons/emu98-128.png" width="96" alt="Emu98"></p>
<h1 align="center">Emu98</h1>
<p align="center"><b>在电脑上使用你的图形计算器。</b><br>面向 CASIO SuperH 图形计算器的原生 C++ 整机模拟器。</p>
<p align="center"><a href="README.md">English</a> · <b>简体中文</b></p>
<p align="center"><a href="https://github.com/maxmixalex/emu98/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/maxmixalex/emu98/ci.yml?branch=main&label=CI" alt="CI"></a> <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-blue" alt="GPL-3.0"></a></p>
<p align="center"><a href="https://github.com/maxmixalex/emu98/releases">下载</a> · <a href="https://maxmixalex.github.io/emu98/">文档</a> · <a href="docs/agent-api.md">SDK</a> · <a href="docs/platform-validation.md">兼容性</a></p>

<p align="center">
  <a href="docs/assets/screenshots/basic-debugger.png"><img src="docs/assets/screenshots/basic-debugger.png" width="100%" alt="Emu98 原厂 BASIC 工作台：断点、源码、实时复数变量"></a>
</p>
<p align="center"><sub>Emu98 0.2.1 实际运行界面 · 原厂 BASIC 断点、源码导航和变量编辑。</sub></p>

> **CG 分支** · 请自备匹配的 32 MiB 镜像，打开时从 10 款机型中选择。运行 `emu98-cli --profiles` 可查看型号与参数名，包括 fx-1AU GRAPH（`fx1au`）和 GRAPH MATH+（`graphmathplus`）。[CG 使用说明](docs/cg-research.md)列出了已验证的系统版本、BASIC 断点、实数变量编辑、G3A 存储和 USB 磁盘导出方法。CG100、GRAPH MATH+ 和 fx-1AU GRAPH 的 2.20 系统已接入原厂 Python、独立键盘和 USB 文件管理。

**[0.3.0 开发版](docs/release-0.3.0.md)。** 正式发行以 GitHub Releases 为准。请使用自己合法获得的完整 Flash 备份；本项目不附带原厂固件，也不会改写原始 ROM。

## 功能

| 桌面工作台 | CLI | Python SDK |
| --- | --- | --- |
| 原生 Qt 6、矢量外观、可停靠调试器、存储管理、多窗口 | 确定性回放、断点、截图、虚拟介质 | 本地进程控制、JSON Lines、BASIC 调试与快照 |
| [使用说明](docs/desktop-workbench.md) | [命令参考](docs/cli-reference.md) | [API](docs/agent-api.md) |

支持经验证的 SH3、SH4A CASIOWIN 02.xx 组合。主线还支持 fx-9860GIII、fx-9750GIII 和 Graph 35+E II 的 3.50 和 3.71 原厂固件。Qt、`emu98-cli ROM` 和 Python 的 `Calculator(rom)` 会自动识别主板。在出厂自检页按 EXIT 进入主菜单。也可用 `emu98-cli ROM --virtual-unit` 在内存里直接正常开机。可用 [3.71 提取工具](docs/giii-development.md#open-the-371-windows-update-offline)离线读取 Windows 更新包。详见 [GIII 机型、USB 挂载与验收](docs/giii-development.md)。具体限制见[平台验证](docs/platform-validation.md)。外观选择不改变模拟的硬件。

[fx-FD10 Pro](docs/desktop-workbench.md#fd10-pro-controls) 归入 fx-9860GII 系列（SH4），可直接打开 1.00 固件，支持 38 枚正面按键和 3 枚侧键。已验证原厂启动、USB 闪存、SD 卡和 ANGLE 测量程序。

## 实际界面

<p align="center">
  <a href="docs/assets/screenshots/calculator.png"><img src="docs/assets/screenshots/calculator.png" width="30%" alt="Complete fx-9860GII calculator"></a>
  <a href="docs/assets/screenshots/graph35e.png"><img src="docs/assets/screenshots/graph35e.png" width="30%" alt="Complete Graph 35+E appearance"></a>
  <a href="docs/assets/screenshots/fx9860g-slim.png"><img src="docs/assets/screenshots/fx9860g-slim.png" width="30%" alt="Complete fx-9860G Slim appearance"></a>
</p>
<p align="center"><sub>完整的 fx-9860GII、Graph 35+E 与 fx-9860G Slim 外观。图形为合成 LCD 测试图案，另外两张展示同一原厂 SH4A 系统切换皮肤后的效果。</sub></p>

<details>
<summary>原厂 BASIC 矩阵调试与液晶配色管理</summary>

[![原厂 BASIC 矩阵查看与复数编辑](docs/assets/screenshots/basic-arrays.png)](docs/assets/screenshots/basic-arrays.png)

[![液晶配色实时预览](docs/assets/screenshots/lcd-palettes.png)](docs/assets/screenshots/lcd-palettes.png)

</details>

[更多实际截图及其来源](docs/screenshots.md)

## 快速开始

1. 从[发行页](https://github.com/maxmixalex/emu98/releases)下载正式版本，或在[CI](https://github.com/maxmixalex/emu98/actions)获取候选构建。
2. 完整解压便携包，启动 `emu98-qt.exe`，选择自己的 ROM。
3. 通过原厂系统运行计算、BASIC、add-in；需要保存时使用“保存虚拟 Flash 副本”。

## 从源码构建

编译需要 C++20、CMake 3.20+ 和 Git LFS。桌面版还需要 Qt 6 Widgets、SVG、Help、SQLite 驱动和 Qt Help Generator。可从“帮助 → 用户手册”打开离线手册。

```sh
git clone https://github.com/maxmixalex/emu98.git
cd emu98
git lfs pull
cmake -S . -B build -DEMU98_QT=ON -DEMU98_REQUIRE_QT=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

只使用 CLI 时将 `EMU98_QT` 设为 OFF，并省略 `EMU98_REQUIRE_QT`。详细操作见[完整参考](docs/cli-reference.md)。

## 文档

[入门](docs/getting-started.md) · [工作区](docs/desktop-workbench.md) · [调试器](docs/debug-workspace.md) · [存储和 SD](docs/file-backed-sd.md) · [快照](docs/snapshot.md) · [发行验收](docs/acceptance-0.2.1.md)。

使用 Zensical 构建文档：`python -m pip install -r requirements-docs.txt`，再运行 `zensical serve`。

GPL-3.0-only；第三方授权保留于 [licenses/](licenses/)。本项目与 CASIO 无关联。

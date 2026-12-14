<p align="center"><img src="frontend/qt/icons/emu98-128.png" width="96" alt="Emu98"></p>
<h1 align="center">Emu98</h1>
<p align="center"><b>在电脑上使用你的图形计算器。</b><br>面向 CASIO SuperH 图形计算器的原生 C++ 整机模拟器。</p>
<p align="center"><a href="README.md">English</a> · <b>简体中文</b></p>
<p align="center"><a href="https://github.com/maxmixalex/emu98/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/maxmixalex/emu98/ci.yml?branch=main&label=CI" alt="CI"></a> <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-blue" alt="GPL-3.0"></a></p>
<p align="center"><a href="https://github.com/maxmixalex/emu98/releases">下载</a> · <a href="https://maxmixalex.github.io/emu98/">文档</a> · <a href="docs/agent-api.md">SDK</a> · <a href="docs/platform-validation.md">兼容性</a></p>

<table align="center"><tr>
<td align="center" width="33%"><img src="resources/skins/gii-sh3.svg" height="248" alt="SH3"><br>经典 SH3</td>
<td align="center" width="33%"><img src="resources/skins/fx9860gii-sd.svg" height="248" alt="fx-9860GII SD"><br>fx-9860GII SD</td>
<td align="center" width="33%"><img src="resources/skins/graph35e.svg" height="248" alt="Graph 35+E"><br>Graph 35+E</td>
</tr></table>

**0.2.1 候选版本。** 正式发行以 GitHub Releases 为准。请使用自己合法获得的完整 4 MiB Flash 备份；本项目不附带原厂固件，也不会改写原始 ROM。

## 功能

| 桌面工作台 | CLI | Python SDK |
| --- | --- | --- |
| 原生 Qt 6、矢量外观、可停靠调试器、存储管理、多窗口 | 确定性回放、断点、截图、虚拟介质 | 本地进程控制、JSON Lines、BASIC 调试与快照 |
| [使用说明](docs/desktop-workbench.md) | [命令参考](docs/cli-reference.md) | [API](docs/agent-api.md) |

支持经验证的 SH3、SH4A CASIOWIN 02.xx 组合；GIII/03.xx 属于独立研发范围，不进入 0.2.1。具体限制见[平台验证](docs/platform-validation.md)。外观选择不改变模拟的硬件。

## 快速开始

1. 从[发行页](https://github.com/maxmixalex/emu98/releases)下载正式版本，或在[CI](https://github.com/maxmixalex/emu98/actions)获取候选构建。
2. 完整解压便携包，启动 `emu98-qt.exe`，选择自己的 ROM。
3. 通过原厂系统运行计算、BASIC、add-in；需要保存时使用“保存虚拟 Flash 副本”。

## 从源码构建

需要 C++20、CMake 3.20+、Git LFS；桌面还需要 Qt 6 Widgets 和 SVG。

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

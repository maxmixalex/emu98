# Installation and first boot

## Download

Use [GitHub Releases](https://github.com/maxmixalex/emu98/releases) for formal releases. For 0.3.0 candidate packages, open a successful [Native build run](https://github.com/maxmixalex/emu98/actions) and select the matching platform artifact. Do not confuse a CI build with a published release.

=== "Windows"
    Extract the entire portable ZIP before opening `emu98-qt.exe`. Keep the `runtime/`, `resources/` and `data/` directories beside the two executables. Open **Help → User manual** for the offline [first steps](manual/en.md). If needed, install the [VC++ x64 redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe).

=== "Linux / macOS"
    Extract the matching headless artifact when available, or [build locally](cli-reference.md#build) with Qt 6 Widgets, SVG, Help, the SQLite driver and Qt Help Generator for the desktop.

## Open a flash backup

Emu98 does not provide ROMs. From the welcome screen, open a complete flash backup for your calculator model. Read [platform validation](platform-validation.md) before selecting a different hardware/OS combination. The original file is read-only; changes exist in the virtual machine until you explicitly export a new copy.

For compatible hardware, the [ROM acquisition companion](https://github.com/maxmixalex/emu98/tree/main/tools/rom-dumper) documents the experimental readback workflow. This is not a firmware-writing tool.

## First use

- Run the original MAIN MENU and select RUN-MAT.
- Test an ordinary calculation before importing programs.
- Use Storage to manage supported resources, or attach a virtual SD image through the media controls.
- Save a virtual Flash copy or a [save state](snapshot.md) into a separate file.

In **Help → User manual**, choose a topic in **Contents** or look up a key in **Index**. **Ctrl+F** opens **Search**. A search for `EXE` finds the key even when the manual shows a picture of it.

Read the [desktop workbench guide](desktop-workbench.md) for key mappings, layout controls and display palettes.

## Command line

```sh
emu98-cli flash.bin --cycles 25000000 --frame menu.raw
```

The CLI reports the modeled state as JSON. The [complete reference](cli-reference.md#run) covers deterministic replay, virtual USB, SD, import and error boundaries.

## 简体中文

将 Windows 便携包完整解压，保留与主程序同级的 `runtime/`、`resources/` 和 `data/` 目录。启动 `emu98-qt.exe`，选择自己的计算器闪存备份。打开“帮助 → 用户手册”即可离线阅读[入门指南](manual/zh_CN.md)。在“目录”中选择章节，或在“索引”中查找按键。按 Ctrl+F 搜索 `EXE` 也能定位到正文中的按键图片。原始 ROM 保持只读，改动可以另存为状态文件或导出闪存副本。详见 [中文 README](https://github.com/maxmixalex/emu98/blob/main/README.zh-CN.md)。

# Installation and first boot

## Download

Use [GitHub Releases](https://github.com/maxmixalex/emu98/releases) for formal releases. For 0.2.1 candidate packages, open a successful [Native build run](https://github.com/maxmixalex/emu98/actions) and select the matching platform artifact. Do not confuse a CI build with a published release.

=== "Windows"
    Extract the entire portable ZIP before opening `emu98-qt.exe`. The archive contains the runtime DLLs and Qt plugins. If needed, install the [VC++ x64 redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe).

=== "Linux / macOS"
    Extract the matching headless artifact when available, or [build locally](cli-reference.md#build) with Qt 6 Widgets and SVG for the desktop.

## Open a flash backup

Emu98 does not provide ROMs. Open your own full 4 MiB compatible backup from the welcome screen. Read [platform validation](platform-validation.md) before selecting a different hardware/OS combination. The original file is read-only; changes exist in the virtual machine until you explicitly export a new copy.

For compatible hardware, the [ROM acquisition companion](https://github.com/maxmixalex/emu98/tree/main/tools/rom-dumper) documents the experimental readback workflow. This is not a firmware-writing tool.

## First use

- Run the original MAIN MENU and select RUN-MAT.
- Test an ordinary calculation before importing programs.
- Use Storage to manage supported resources, or attach a virtual SD image through the media controls.
- Save a virtual Flash copy or a [save state](snapshot.md) into a separate file.

Read the [desktop workbench guide](desktop-workbench.md) for key mappings, layout controls and display palettes.

## Command line

```sh
emu98-cli flash.bin --cycles 25000000 --frame menu.raw
```

The CLI reports the modeled state as JSON. The [complete reference](cli-reference.md#run) covers deterministic replay, virtual USB, SD, import and error boundaries.

## 简体中文

先下载完整便携包，解压后运行桌面程序，选择自己合法获得的 4 MiB Flash 备份。0.2.1 的支持范围为经过验证的 SH3/SH4A CASIOWIN 02.xx 组合。原始 ROM 不会被写入；请另存虚拟 Flash 副本或快照。详见 [中文 README](https://github.com/maxmixalex/emu98/blob/main/README.zh-CN.md)。

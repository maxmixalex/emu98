# Emu98 0.2.1 — Manual acceptance

Use the complete Windows x64 portable ZIP, extracted to a fresh directory. Check `BUILD.txt`, run `emu98-cli.exe --version`, and start `emu98-qt.exe` directly. Supply your own complete 4 MiB SH7305 (SH4A) flash backup; record its SHA-256 before testing. Keep originals and snapshots backed up. No real calculator connection is needed. See [desktop-workbench.md](desktop-workbench.md) for the precise operations and limitations.

| Test | Expected |
| --- | --- |
| Start GUI | No persistent console window; open the owned ROM and reach the original menu. |
| ROM setup | Open a supported raw ROM directly; cancelling selection or opening an invalid file leaves setup available. Check native USB acquisition: automatic DataTrans installation/reuse, open E98Dump on the calculator, automatic transfer and save. Export the bundled program for manual installation if necessary. ROM information and About contain no checksum or unnecessary CPU/debug fields. Physical acquisition still requires a supported calculator and USB permissions (WinUSB if needed). |
| RUN-MAT | 2+3=5; scientific operations, cursor, DEL and EXIT behave normally. |
| GRAPH | Plot a simple function; navigate between menus and graphs. |
| Input | Click and hold keys; F1–F9, arrows, digits, Enter, Escape, Home and End work. |
| Appearance | Both GII skins and resize work; legends do not overlap; no manufacturer wordmark. |
| LCD | Green, white and blue palettes; SHIFT then OPTN toggles backlight and restores the prior palette. Create, edit, rename and delete a custom scheme; reopen the program to check persistence. |
| Language | Select each of the seven languages under View and check menus and dialogs without restarting. Guest OS language remains independent. |
| Runtime | Pause/resume, step, reset and speed settings; two windows remain independent. |
| Snapshots | Save in RUN-MAT; change RAM state; restore with the same ROM and compare. Fork a running state and change one window only. |
| Storage | Browse/export a known small file and compare bytes. Import disposable G1A, G1L and G1N files on verified 2.02 or 2.05. Create an empty directory, import into it, rename a file and the folder, export multiple files, then delete a test file and the empty folder. Store a RUN-MAT variable and recall it after transfers; LINK may take over the screen but there must be no guest reset. Duplicate names must fail without changing the session. Export modified flash to a new path and reopen it. |
| Debugger | Inspect registers, memory and disassembly; set and remove an instruction breakpoint. |
| Regression | Open a compatible older state with its original ROM and any required external media. Verify the input ROM SHA-256 is unchanged. |

For failure reports include version and commit from BUILD.txt, host OS, model, firmware version, ROM SHA-256 (not the ROM itself), steps, expected/actual results and a screenshot or log without private guest data. Distinguish a fault, hang, input problem, visual defect and unsupported hardware. The SD faceplate is not native SD hardware support. Do not interpret unsupported SH3/GIII, full OS updater transactions or native SD FAT mounting as already implemented.

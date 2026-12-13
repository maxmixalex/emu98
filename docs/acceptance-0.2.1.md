# Emu98 0.2.1 — Manual acceptance

Use the complete Windows x64 portable ZIP, extracted to a fresh directory. Check `BUILD.txt`, run `emu98-cli.exe --version`, and start `emu98-qt.exe` directly. Supply your own compatible complete 4 MiB SH3 or SH4A flash backup; record its SHA-256 before testing. Keep originals and snapshots backed up. Virtual tests need no real calculator; physical acquisition and link checks are separate and remain unqualified. See [desktop-workbench.md](desktop-workbench.md) for the precise operations and limitations.

| Test | Expected |
| --- | --- |
| Start GUI | No persistent console window; open the owned ROM and reach the original menu. |
| ROM setup | Open a supported raw ROM directly; cancelling selection or opening an invalid file leaves setup available. Check native USB acquisition: automatic DataTrans installation/reuse, open E98Dump on the calculator, automatic transfer and save. Export the bundled program for manual installation if necessary. ROM information shows separate Bootcode and OS checksum status where recognized; invalid or unknown checksums are not repaired. Physical acquisition still requires a supported calculator and USB permissions (WinUSB if needed). |
| RUN-MAT | 2+3=5; scientific operations, cursor, DEL and EXIT behave normally. |
| GRAPH | Plot a simple function; navigate between menus and graphs. |
| Input | Click and hold keys; F1–F9, arrows, digits, Enter, Escape, Home and End work. |
| Appearance | All 35 built-in skins and resize work; generation/model/finish menus, legends and curved hit regions are correct; Mode Examen and School Property retain their original wording in every language; no manufacturer wordmark. |
| LCD | Green, white and blue palettes; SHIFT then OPTN toggles backlight and restores the prior palette. Verify the scheme preview shows the current guest LCD; create, edit, rename and delete a custom scheme; reopen the program to check persistence. |
| Language | Select each of the seven languages under View and check menus and dialogs without restarting. Guest OS language remains independent. |
| Workspace | Debug is between Emulation and View. Separate LCD and keypad, independently float/redock both, and close one to rejoin. Select each View layout preset; storage and all debugger panels are accessible from View. |
| About | Formal independence/trademark notice, clickable seven-character build commit leading to the full GitHub commit. |
| Runtime | Pause/resume, step, reset and speed settings; two windows remain independent. |
| Snapshots | Save in RUN-MAT; change RAM state; restore with the same ROM and compare. Fork a running state and change one window only. |
| Storage | Select internal and SD folders/files and confirm the static capacity panel follows the selected volume. Browse/export a known small file and compare bytes. Import disposable G1A, G1L and G1N files on verified 2.02 or 2.05. Create an empty directory, import into it, rename a file and the folder, export multiple files, then delete a test file and the empty folder. Store a RUN-MAT variable and recall it after transfers; LINK may take over the screen but there must be no guest reset. Duplicate names must fail without changing the session. Export modified flash to a new path and reopen it. |
| Debugger | Inspect registers, memory and disassembly; exercise conditional breakpoints, BASIC source stepping, calls and numerical editing on a qualified ROM. |
| Virtual LINK | Transfer a file through virtual USB and between two 3Pin sessions; compare the data and confirm independent clocks resume after unplugging. |
| Host serial | The opt-in POSIX TTY regression must complete a native 8193-byte file round trip and an independent cold export. For physical checks use a compatible calculator three-pin interface, not raw RS-232 levels. A disposable uniquely named file should round trip through original LINK; verify both directions and clean disconnect. Unplug the adapter while paused and verify the session detaches without advancing guest cycles; reconnect to a valid port. A TTY regression is not a physical pass. |
| SD | On a qualified SD-capable ROM, exercise read-only and writable media, native copies and independent cold readback. SH4A strict NOR is not qualified for this operation. |
| Graph E | Verify the original examination lifecycle and LED behavior in a qualified virtual configuration. |
| Regression | Open a compatible older state with its original ROM and any required external media. Verify the input ROM SHA-256 is unchanged. |

For failure reports include version and commit from BUILD.txt, host OS, model, firmware version, ROM SHA-256 (not the ROM itself), steps, expected/actual results and a screenshot or log without private guest data. Distinguish a fault, hang, input problem, visual defect and unsupported hardware. An SD faceplate alone does not establish SD hardware support. Record the actual firmware/board and media combination. Do not infer physical communication, complete SH3 parity, full USB updater support or strict-NOR SD support from virtual tests. GIII/OS 03.xx remain out of scope for 0.2.1; SVG e98skin v5 and resource migration are included.

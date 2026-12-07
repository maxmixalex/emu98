# Desktop Workbench (0.2 development)

Emu98 opens to a welcome page. Open an owned complete 4 MiB SH4A flash backup,
or start with its path on the command line. New window opens an independent
calculator; Duplicate flash starts a separate cold-boot copy, not a state
snapshot. The host image remains read-only. Recent paths and window preferences
are stored locally using QSettings.

The calculator groups function, directional, scientific and numeric keys.
Mouse and host keyboard input support press/release and combinations. F1–F6
are the soft keys, F7 is SHIFT, F8 is ALPHA, F9 is OPTN; Home is MENU, End is
AC/ON, Enter is EXE, Escape is EXIT. Digits and basic operators map directly.
Ctrl+P pauses/resumes, Ctrl+T steps one model-cycle budget (a delayed branch
can execute its slot), Ctrl+R cold-restarts. Speed targets are 25–400% of the
experimental model clock, not measured hardware clock speed.

View → Developer workspace arranges live register, memory and log panels to the right,
keeping the complete calculator keypad accessible at the default window size.
View → Calculator only restores a compact calculator window. Panels are dockable. Up to 256 aligned instruction breakpoints can be added, selected and removed
in the register panel. Step uses a model-cycle budget without deleting them.
Disassembly follows PC or an entered address; `>` marks PC and `*` a breakpoint.
Unknown instruction encodings are shown as `.word`. Memory inspection is explicitly side-effect-free array
memory, not a complete debugger-side virtual address translation or MMIO view.

File → Import calculator files supports 1–16 G1A/G1L/G1N files, up to 128 KiB
each, on the previously validated 2.05 Bfile ABI. It verifies a disposable
flash copy and cold-restarts the result only on success. It cannot overwrite
existing guest files, does not retain volatile RAM on success, and refuses
unrecognized OS images. The first implementation runs the bounded import
synchronously; the emulation timer is paused. No G1M support is claimed.
Export virtual flash writes a new file only, never overwrites. Closing or
replacing a modified virtual flash prompts for export/discard/cancel. LCD
screenshots and clipboard copies are the actual 128×64 pixel image.

The Qt and CLI frontends share the new C++ Session lifecycle. This is the first
0.2 checkpoint, not a release. Execution remains cooperatively scheduled on
the Qt event loop; USB/SD-attached save states, independently threaded sessions,
profile expansion, virtual USB file manager, complete ISA disassembler and structured
Agent protocol are not yet implemented. The legacy replay protocol remains
compatible. Public CI uses a synthetic ROM and verifies real widget events
and read-only inspector behavior; owned ROM regression remains local.

## Save states and drag-and-drop

See [Save states](snapshot.md) for exact-baseline restore, independent running-state forks,
keyboard release, and desktop/CLI workflow. Drop local backups, state files or supported
native resource batches onto the window. The original flash file stays read-only.

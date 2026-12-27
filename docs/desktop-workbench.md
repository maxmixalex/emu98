# Desktop Workbench (0.3)

<figure class="emu-screenshot" markdown>
[![Complete calculator and native BASIC workspace](assets/screenshots/basic-debugger.png)](assets/screenshots/basic-debugger.png)
<figcaption>Actual three-column BASIC workspace with source and variable docks.</figcaption>
</figure>

[More application screenshots](screenshots.md).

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
can execute its slot), Ctrl+R cold-restarts. Speed targets range from x0.25 to x4.0.
The status bar shows the achieved multiple of the model clock.

**Emulation → Battery** uses the active board's analog input. The firmware
chooses when to sample the voltage, how to display the level and when to
switch off. **Manual ADC input** keeps a constant ten-bit reading. On a
Graph 35+E II cold start, try 453, 490 and 567 for one, two and three bars.

**Alkaline** and **Nickel-metal hydride (NiMH)** use remaining charge,
rated capacity in mAh and average current in mA. Charge falls with elapsed
calculator time, including simulated sleep. Pausing freezes discharge.
A 1,000 mAh pack at 10 mA uses one percentage point per emulated hour.
Restart preserves charge and snapshots include battery settings and elapsed
time. Menu settings apply to the current calculator only.

The voltage curves approximate room-temperature discharge of
[Energizer EP92](https://data.energizer.com/pdfs/EP92_Max_Plus_AP.pdf) and
[NH12-800](https://data.energizer.com/pdfs/nh12-800.pdf) cells. The board
profile scales cell voltage relative to a nominal 1.50 V reading. Temperature,
ageing, load transients and variations between individual units are outside
this model.

The ROM dialog and automatic skin selection use the boot descriptor for the
physical SD slot when the installed OS reports a different configuration.

View → Layouts → Developer workspace arranges disassembly above the register and memory tools,
keeping the complete calculator keypad accessible at the default window size.
View → Layouts → Calculator only restores a compact calculator window. Layout
changes preserve fullscreen or maximized state. On wider developer layouts,
split LCD and keypad occupy the middle column between Storage and the debugger.
Layout previews use native Qt docks and tabs. Panels are dockable. Up to 256 aligned instruction breakpoints can be added, selected and removed
in the register panel. Step uses a model-cycle budget without deleting them.
Disassembly follows PC or an entered address; `>` marks PC and `*` a breakpoint.
Unknown instruction encodings are shown as `.word`. Memory inspection is explicitly side-effect-free array
memory, not a complete debugger-side virtual address translation or MMIO view.

The Memory inspector also provides data breakpoints: enter a virtual address
and byte count, choose read, write or both, and select Watch range. A matching
CPU access stops after the current atomic instruction (including its delay
slot) and logs the instruction address, accessed address, width and value.
Host inspection and instruction fetches are excluded; DMA and physical-address
alias matching are not covered. Run resumes after the hit, leaving the watch
configured. The watchpoint list is live debugger configuration, survives a
restart or snapshot restore in the same session, and is not embedded in guest
snapshots or copied into independent forks. The existing linked-runtime
restriction on independent debugger stops applies to data breakpoints too.
Headless replay supports `watch-add HEX_ADDRESS LENGTH read|write|access`,
`watch-list`, `watch-remove INDEX`, `watch-clear` and `watch-resume`; `status`
reports the most recent hit (or null).

**Storage and connectivity → Import files** opens a preview for up to 16
files. On GII SH4A, selecting storage memory transfers files over the
guest's USB Protocol 7 connection. The guest must be idle, with no active
debugger stops or attached cable. Save unfinished editor work before
importing. LINK can take over the screen. Press MENU to return.
Storage memory writes use compatibility NOR and are verified on a
separate cold-boot copy. A failed transfer leaves the session unchanged.
For G1M programs see [Main memory](#main-memory).

Export virtual flash writes a new file only, never overwrites. Closing or
replacing a modified virtual flash prompts for export/discard/cancel. LCD
screenshots and clipboard copies are the actual 128×64 pixel image.

The Qt and CLI frontends share the C++ Session lifecycle. This is a development
checkpoint, not a release. The local JSON Lines protocol is documented in
[Agent API](agent-api.md). Additional machine profiles, GUI SD attachment,
watchpoints and complete ISA disassembly remain outstanding. The legacy replay
protocol remains compatible. Public CI uses synthetic images; owned-ROM regression
remains local.

## Tools and keyboard macros

**Tools** groups screenshots, clipboard capture, LCD GIFs and **Keyboard macros**.
The macro submenu lists the last five macros played. Choose **Record keyboard
macro**, use the calculator, then **Stop and save macro**. **Play keyboard
macro** opens a picker. Stop playback or pause execution to release the keys.

Open **Manage keyboard macros** to browse the built-in and user lists. The
preview has one row per source line, including comments, conditional blocks
and skipped instructions. Repeated operations show the time of their first
execution in guest milliseconds and an execution count. The totals include
all iterations of the active branches. Double-click a row to jump to that
line. Switching back to the preview selects the line under the cursor.

Use **Save as** on the editor toolbar to copy a read-only built-in before
editing. The editor shows line numbers and highlights instructions, keys and
comments. Press **Ctrl+G** to go to a line. Suggestions appear as you type
a command, condition or key. Press **Ctrl+Space** to open the list manually,
**Tab** or **Enter** to accept a suggestion, and **Esc** to dismiss it.
Key suggestions use the current calculator's keyboard.
The editor checks the script before playback. Keys missing on the current
calculator disable playback.

Start built-ins from the main menu or standby. Examination mode and RESET
ALL stop at the guest confirmation. For instance, on Graph 35+E II, choose
**F1**, **F2** and **EXIT** in the native screens to complete examination
mode entry. OS ERROR cold-restarts the guest and uses the boot GPIO scanner.
Diagnostic mode stops at the native confirmation. GIII self-test requires the
destructive factory sequence and asks for confirmation first. Only play macros
you trust.

### Writing an .e98macro file

Each library has a `macro` directory. Scripts are UTF-8 text, with one
instruction per line. Keywords and physical key names are case-insensitive.
An apostrophe starts a comment. Old JSON recordings (versions 1 and 2) open
as scripts. Their original files remain unchanged until you save.

```basic
' From the RUN-MAT entry line, type 77 and evaluate it.
REPEAT 2
    TAP 7
    WAIT 300
NEXT
TAP EXE
```

| Instruction | Behavior |
| --- | --- |
| `TAP 1 + 2 EXE` | Queue individual taps in order. |
| `PRESS COS 7 AC/ON` | Press three keys simultaneously. |
| `WAIT 1300` | Wait 1,300 emulated milliseconds. The range is 0 through 600,000 per instruction. |
| `RELEASE COS 7 AC/ON` | Release a chord. Each press needs a matching release. |
| `IF AWAKE THEN`, `ELSE`, `END IF` | Choose a branch at playback start. Conditions are `AWAKE`, `SH3` or `GIII`. The alternative branch is optional. |
| `REPEAT 3`, `NEXT` | Run a block a fixed number of times. |
| `RESTART` | Ask to cold-restart with existing flash before sending keys. |
| `CONFIRM FACTORY` | Require confirmation of a destructive factory test before sending keys. |
| `NAME Examination mode` | First-line translation key for built-ins. Personal macros use the filename. |

Nesting is limited to eight levels. The expanded script allows 4,096 key
events and 8,192 total steps. The language has no file, network or shell
commands.

## Leaving examination mode

On SH4A GII and GIII, return to the main menu and choose **Emulation → Exit
examination mode**. Disconnect any active serial session first. GII uses the
native USB Protocol 7 connection and disconnect. GIII receives a three-pin
LINK exchange from a temporary calculator booted with the same firmware.
The OS decides which pre-exam data to restore and discards exam changes.
Emu98 stages the exchange on a copy of the current exam session. It keeps
the original if communication fails or the OS remains in exam mode.
The storage manager suspends catalog reads while the exam is active. The
CLI replay command is `exit-exam`. The `status` field `examination_mode`
is independent of the French exam LED.

## Main memory

On GII, refresh **Main memory** in the storage manager to read the RAM directory.
Expand **PROGRAM** for BASIC programs and **SYSTEM** for system records such
as REPLAY and RUN2D. Other categories appear when their data is available.
Select a file to export it. Normal BASIC programs and ALPHAMEM use G1M.
SETUP, SYSTEM and add-in records such as @RDSTAR/RD.CFG use G2M. Other
named records retain their native binary format (.bin). Empty categories
have no files to export.

On GII SH4A and GIII, drop G1M archives on the calculator window. The
preview lists each program and its size. **Main memory** is selected by
default. Select **Storage memory** to keep the archives as files instead,
including archives with mixed object types. A main memory import accepts
up to 16 archives (128 KiB total) of unprotected normal BASIC programs.
If names conflict, **Skip existing programs** keeps the original or the
first copy in the batch. **Replace existing programs** uses the last copy.

In the storage manager, select **Main memory → PROGRAM** on GII SH4A or
**@MainMem → PROGRAM** on GIII. Use the context menu to copy programs,
paste a G1M archive or delete selected programs. Pasting a program back
into the same directory asks for a new name. The system records in
**@MainMem** remain read-only. Save a snapshot to preserve changes to RAM.

The CLI command `main-import "A.g1m" "B.g1m"` rejects duplicate names.
GII SH4A uses USB Protocol 7. GIII transfers individual program archives
through its native USB disk. Both perform the operation on a copy of the
session and verify the resulting RAM directory before applying changes.

## FD10 Pro controls

Open a full 4 MiB dump or the 1.00 boot and OS archive (2,490,368 bytes).
A fresh archive opens at Power Properties. Press **F6**, choose the battery
type (**F1** for alkaline), confirm with **F1**, then press **F6**.
The archive omits personal storage. To restore the surveying programs:

1. Extract `PREINST.g1m` from [CASIO's basic programs](https://support.casio.jp/download.php?cid=004&model=fx-FD10+Pro&pid=1067).
2. Drop the file on the calculator and import it to the storage root. Wait
   for **Complete!** and press **EXIT**. Leave USB Flash mode before copying.
3. From the main menu choose **5** (MEMORY), **F2** (storage), highlight
   `PREINST.g1m`, then **F1** (select), **F2** (copy), **1** (main memory).
4. Press **EXIT**, **MENU**, **2** and run **ANGLE**. Enter 0, 0, 0, 1,
   pressing **EXE** after each number. The distance is 1. Press **EXE**
   again to see the bearing of 90 degrees.

Save a state or save the full flash to keep the installed programs.

The [CASIO user guide](https://www.casio.com/content/dam/casio/global/support/manuals/calculators/pdf/004-ja/f/fx-FD10_Pro_JA.pdf)
shows the front and side layouts on pages 2-1 and 2-2 and the Getkey
chart on page 6-19. The right-side up, down and execute keys have their
own contacts. The CLI names are `SIDE_UP`, `SIDE_DOWN` and `SIDE_EXE`.
Their default host keys are Page Up, Page Down and Insert. The P, D,
A and S keys send PROG, DMS, Ans and square. SHIFT then ALPHA controls
the backlight. Use the calculator's ALPHA menu to select letters.
Key preferences for this board are stored separately.

## Save states and drag-and-drop

See [Save states](snapshot.md) for exact-baseline restore, independent running-state forks,
keyboard release, and desktop/CLI workflow. Drop a local ROM backup (`.bin`, `.rom`, `.raw`,
`.flash`, `.dump`, `.img`, `.e98rom`; raw or checksummed capture content must pass the normal
ROM loader) or an `.e98state` onto the main window. Native files including `.g1a`, `.g1l`, `.g1n`, `.g1m`, `.g1r` and `.g2m` import
into internal storage. `.e98skin`, `.e98layout`, and `.e98lcd` files import into the user resource
library and offer immediate application. Extensions are case-insensitive. Mixed personalization
files can be imported together; ROM and state drops must be single files. In the storage tree,
hover over a folder to highlight and expand it, drop onto a file to use its parent, or drop on
empty space to use the current selection. A writable SD card accepts ordinary files; internal
storage uses the same native file validation as the import dialog. Drops always copy files and use the existing import
confirmation and transaction paths. The original flash and host files stay read-only.

## Desktop runtime and storage (0.3)

Each window now owns a `SessionRuntime`. A single native thread serializes machine
execution and commands between bounded model-cycle slices. The GUI paints copied
LCD/register/breakpoint observations, not live machine pointers. Pause is a
barrier; input, debugger commands, snapshots and flash replacement use the same
owner queue. Owner callbacks cannot recursively submit commands to any runtime;
this avoids self-deadlock and cross-owner wait cycles. Speed is a wall-clock pacing target.
The independent runtime retains at most 50 ms of overdue work across short execution
slices, so late host timer wakeups do not silently slow the guest. Physical serial
pacing is unchanged; excessive catch-up debt is dropped. Ordinary CLI replay runs deterministically without this runtime;
serial-pair replay uses the shared linked runtime with manual cycle advances.

The Storage panel lists persisted virtual Flash files and free capacity. Browse and
export use native Protocol 7 on a separate, disposable machine; neither the
original ROM nor the current session's CPU, RAM or Flash is modified. The known
02.02.0201 and 02.05.0201 firmware regions and the bounded uppercase 8.3 path
subset (one optional folder, nonempty files up to 768 KiB) are supported for
export. The 2.02 cold boot may update its metadata sector in the disposable
clone; subsequent USB enumeration, browsing, export and disconnect must leave
that clone unchanged. The original live session and ROM must remain unchanged. Other entries can
be displayed but cannot be exported. Import supports the same two verified
firmwares, with the above root-file restrictions and a cold restart on success.
Storage browsing/export and import execute on the owner
thread while the GUI event loop stays responsive; controls that would conflict
with a transaction are disabled until it finishes. A short synchronous command
may still wait for the current execution slice. Large snapshot serialization,
ROM opening and host file I/O are not yet fully asynchronous.

## Skins

The desktop starts with the developer workbench until you save a different
layout. Skin previews use the same glass margins and active LCD area as the
live faceplate. ROM information reports the SD slot capability from the OS
descriptor, falling back to the boot descriptor when necessary. A missing
descriptor is shown as unknown. The filename can then suggest an SD skin
for firmware shared by two models. A card need not be inserted.

View → Skin selects the standard fx-9860GII or navy fx-9860GII SD faceplate,
or a local `.e98skin` definition through Manage skins. The skin library previews the current LCD and physical faceplate, imports validated packs into the user `data/skins/` directory. Removing a managed pack deletes that copy only; external originals are left untouched. The two built-in grid skins have been retired;
old saved grid selections fall back to the physical skin. See
[skin format](skins.md). The faceplate preserves the physical GII key positions,
colored secondary legends, circular REPLAY pad and LCD proportions at different
window sizes. Selection changes only appearance and keypad layout, not the
guest or its ROM. Host-held keys are released when changing layouts.

On Windows the desktop executable uses the GUI subsystem, so opening it does
not start a console window. Use `emu98-cli.exe` for console and scripted use.

### LCD colors and backlight

Use **View → LCD colors** to select Classic green, Paper white, Skin colors,
or a saved custom scheme. **Manage color schemes…** groups built-in and user
schemes and edits foreground, background and backlight colors for user entries.
Export all and Import save or replace the complete user library in a versioned
`.e98lcd` bundle, validated before replacing the current library. The preview
uses the current guest LCD bitmap at integer scale. Presets are immutable;
changes are committed only with OK. Schemes are independent `.e98lcd` files;
QSettings stores the selection and backlight preference, not the palette payload.

**SHIFT then OPTN** (host F7 then F9), or **View → Backlight**, toggles the
selected scheme’s solid backlight color independently of palette selection.
The old Blue backlight preset is migrated to the previous palette with the
backlight enabled. This is presentation only: the original guest key events
still pass to the calculator. Raw LCD data remains unchanged. Display controls
are in View rather than duplicated in Preferences.

### Personalization resource libraries (0.2.1 migration)

The executable's `data/` directory supplies distributed resources. The user
configuration directory has a separate `data/` tree. The two locations use the
same category names and formats: `lcds/*.e98lcd`, `skins/*.e98skin`, and
`layouts/*.e98layout`. Resource references identify their origin and filename,
not an installation-specific absolute path. All shipped LCD schemes, 35 skins and four workspace presets now load from
files. Saved layouts and imported skins are individual user resources. The
v5 skin format uses standard SVG faceplates with live Qt input and optional
CSS color variables; legacy template packages remain supported.

Native QSettings remains the preferences/history store. On Linux, the personal
`data/` tree is beside the native configuration file; on Windows and macOS it
is under Qt's application configuration directory, since their native settings
need not be a file in that directory. **Preferences → Personalization** shows
the actual location and opens it. Existing valid LCD and layout entries migrate
out of QSettings. Previously imported skin files are copied, not deleted;
saved selections are updated to the managed copy when migration succeeds.

Export personal data writes a versioned `.e98data` archive of native application
settings and regular files in the entire user `data/` tree, including future
resource categories. The archive preserves typed settings and file bytes, not
filesystem metadata or empty directories. ROMs and save states located outside
that tree are not copied; history contains their paths. The archive is not
encrypted. Import validates paths, sizes and SHA-256 file hashes, then stages
replacement for the next application startup. Close all Emu98 instances before
restarting. A recovery archive and the previous data directory are retained.
Symlinks, unsafe paths and oversized files cause export/import to fail rather
than silently omitting data. Current bounds are 512 files, 8 MiB per file and
64 MiB total resource bytes. This is a replacement restore, not a merge.

### Declarative workspace presets

The four shipped `data/layouts/*.e98layout` files use version 2, with a `name`
and a `variants` array. Each variant declares minimum usable screen width and
height (`min_width`, `min_height`), a preferred `window` size, and an `areas`
array. The first variant must have minimum size 0×0. The last matching variant
is selected. Each area has `side` (left/right/top/bottom), `size`, optional
`reserve`, and ordered `groups`. A group contains `docks` (stable dock object
names) and `size`; multiple groups split the area, and multiple docks in one
group are tabs. The first dock is selected. `reserve` allows a compact preset
to leave room for the calculator. See `04-developer.e98layout` for an example.

Users may copy a version 2 preset to their own `data/layouts/` folder and
change its name, grouping and sizing. The same menu, preview and apply path
loads both origins. Version 1 layout files captured by Manage layouts still
restore their original Qt dock state, geometry and extra memory views.

### Interface language

Use **Settings → Language** to choose English, Español, Deutsch, Français,
Português, 简体中文, or 日本語. Existing main windows update immediately without resetting their sessions.
New dialogs use the active language. Existing diagnostic log messages and host-native dialogs are not translated retroactively. The initial language
follows a supported host locale, otherwise English. This localizes Emu98's own
menus, dialogs, controls, statuses and frontend validation messages. The ROM's
language, CPU/ISA data, core diagnostic payloads, file names and OS-native dialogs
remain independent. Catalogs are embedded in the executable and do not require
Qt Linguist at runtime.


## Desktop workflow refresh

The welcome page has Start and Recent ROMs sections. File > ROM wizard opens a
small setup dialog with two choices: open an existing backup or acquire a ROM
from a calculator. A structurally supported raw 4 MiB backup opens directly;
there is no extra review page or checksum confirmation. A framed capture is
checked automatically and saved as a new raw backup before opening. The desktop
package includes the experimental E98DUMP.G1A companion; Save dump program
exports a copy for manual installation if needed. Selecting Acquire ROM starts
USB discovery and ordinary DataTrans installation automatically. Open E98Dump
from the calculator menu when prompted; it sends the backup automatically.
The acquisition page shows separate checking, installation, verification and
receipt stages, with byte-based progress during receipt, and allows cancellation.
Physical transfers have not yet been hardware-validated.
File > ROM information lists the file, family, processor and known OS version.
Unknown OS versions can be opened; internal compatibility gates for native
storage and Bfile remain separate. The CLI retains detailed ROM identification
for research. The most recently closed valid ROM is reopened on startup by
default; disable this under Settings. This is a cold boot, not automatic
save-state recovery. A missing file falls back to the welcome page.

The setup interaction is inspired by CEmu's [ROM selection](https://github.com/CE-Programming/CEmu/blob/master/gui/qt/romselection.cpp)
and [Qt layout](https://github.com/CE-Programming/CEmu/blob/master/gui/qt/romselection.ui).
The native About dialog follows the project/version/credits approach of
[Firebird](https://github.com/nspire-emus/firebird/blob/master/fbaboutdialog.cpp)
and [CEmu](https://github.com/CE-Programming/CEmu/blob/master/gui/qt/mainwindow.cpp).
These are design references, not imported source code.

Settings > Keyboard shortcuts assigns two optional host keys per physical key,
rejects duplicate or multi-stroke bindings, and persists mappings. Ctrl, Alt and
Meta are reserved for menu accelerators. View > Separate LCD and keypad moves
both the screen and keypad into independent movable, floatable docks, initially
stacked in one column with the LCD above the keypad. They share the same session
and display palette. Closing either rejoins the calculator.
Storage and connectivity contains the Storage window; Debug contains the
execution commands and Debug windows submenu. View > Layouts groups eight
presets and Manage layouts. The layout manager saves named window geometry,
dock placement, additional memory view settings, split state and a screenshot of the current desktop.
Developer workspace shows disassembly above a small group of essential data
panels, with Storage in a separate column on wider desktops. On very short
work areas the two debugger groups share tabs. CPU debugging, Hardware analysis,
Memory and variables, and Tracing and testing make additional debugger tools
available in task-specific groups, with all tools included in compact variants.
Every tool remains accessible from its own menu, and docks remain independently movable.
Storage and connectivity > Storage opens a tree with toolbar actions. The
static capacity panel follows the selected volume, including SD descendants,
and retains its blue used-space segment when the window is inactive. Internal
storage uses nominal capacity and firmware-reported free space; SD usage
counts FAT16/FAT32 data clusters. The yellow segment defaults to allocated
bytes belonging to deleted Bfile records, read without running the optimizer.
The bounded parser verifies the sector table, record groups, non-overlapping
extents and native file sizes. Unsupported metadata reports unknown. The
actual space recovered by optimization can differ from these obsolete allocations,
including on SH3. The desktop does not run a separate optimizer measurement.
Optimize storage shows a cancellable modal progress dialog while the original OS
performs the operation. FAT releases deleted clusters immediately. Unknown SD filesystems
show media capacity without guessed usage. SD file edits report the number of
staged requests and a verification phase in a cancellable modal dialog; streamed
exports report bytes. Cancellation before media publication preserves the card.
Auto refresh observes write and media-change events and reads the catalog once
the relevant devices are idle. Disable it to refresh manually. On supported
GII SH4A flash layouts the emulator validates the sector and directory records
before reading a file directly. Other layouts use native transfer. Writes still
run through LINK. A fresh boot verifies the complete directory and file bytes.
GIII opens the calculator's USB disk on a private copy. A refresh or export
can reuse that connection only while the complete source snapshot is identical.
Edits transfer changed sectors and a separate cold boot reads every directory
and file. A mounted raw volume still gets the complete disk image.
The filter searches case-insensitive guest paths without running the guest.
Refreshing the catalog retains the selected paths and expanded folders that still
exist; failed refreshes clear stale entries. When auto refresh is enabled, a visible storage dock refreshes after successful import and other storage changes. Select multiple files with Ctrl/Shift or select a
folder to include its filtered descendants; duplicates are removed. Export
uses one isolated Protocol 7 transaction for up to 64 files and 4 MiB total.
Single-file exports choose a local filename. Multi-file exports create a new
`Emu98-export-*` directory in the chosen parent, preserving guest directories
and never overwriting existing files. A failed batch returns no guest data to
the UI, and a failed host write removes the new batch directory. Unsupported
8.3 paths, empty files, and reserved Win32 device names are not exportable.
Directory markers are rendered as folders, including empty directories. The
Manage menu and tree context menu support creating root-level directories,
deleting explicitly selected files, deleting a single empty directory, and
renaming one file or root-level folder (including its files).
Recursive deletion is deliberately disabled, and hidden selections are refused.
Directory names are 1–8 uppercase ASCII letters, digits or underscores; file
deletion currently shares the conservative exportable-path restrictions.
The confirmation dialog lists targets and notes the native LINK application
may take over without restarting. Changes run on a complete running-state
fork; the entire expected catalog is checked again in an independent cold-boot
verifier before committing the running fork. Failure preserves the live state.
These operations work on the verified 2.02 and 2.05 images without direct FAT
access. Rename uses native copy, byte verification and deletion in an isolated
transaction rather than a guessed rename ABI. It needs temporary free space for
each copied file, supports up to 64 files / 4 MiB total, and checks the new names
and bytes again after cold boot. Nested folders, unsupported names and zero-length
files are refused. File contents are preserved, not unverified filesystem metadata.

Import in the storage toolbar targets a selected folder or selected file's parent;
no selection or the storage root means root-level import. Multiple or hidden
selections are refused, including mixed visible and hidden selections. Filtering
cannot silently change a selected import target to the root. The confirmation
and tooltip identify the destination.
Known 2.02 and 2.05 both support root and directory import through Protocol 7.
Import still accepts only the
supported G1A/G1L/G1N formats and existing size limits. Import into a directory
validates file contents and persistence but does not guarantee that an add-in
stored outside the root appears in the original OS application menu.
Settings > Status bar selects processor, profile, ROM filename, firmware,
PC, cycles and speed. The profile is a candidate family, not a verified retail
model or hardware serial number. Help includes About Emu98 and About Qt.

Tools → Record LCD GIF records the logical 128 x 64 display at a nominal 10 fps,
using the currently selected foreground and background colors per frame. Stop
recording from the same action; recordings automatically stop at five minutes
or on closing/changing the ROM. Existing files are never overwritten. Repeated
frames are merged. GIF output is intentionally a clean LCD capture, not a video
of the calculator housing or simulated optical illumination. The native PNG
screenshot and clipboard remain available in Tools.

Bundled skins use [skin packages](skins.md). The GIII
[system mount](giii-development.md) uses a temporary fixed VHD.
**Storage and connectivity → 3Pin serial link** can connect two
loaded windows without rebooting or use a physical serial port.
See [serial transport](serial.md) for supported configurations.
Physical USB ROM acquisition uses the separate companion.

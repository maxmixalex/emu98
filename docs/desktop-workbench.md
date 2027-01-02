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
are stored in `Emu98.ini` in your personal data directory.

The calculator groups function, directional, scientific and numeric keys.
Mouse and host keyboard input support press/release and combinations. F1–F6
are the soft keys, F7 is SHIFT, F8 is ALPHA, F9 is OPTN; Home is MENU, End is
AC/ON, Enter is EXE, Escape is EXIT. Digits and basic operators map directly.
Ctrl+P pauses/resumes, Ctrl+T steps one model-cycle budget (a delayed branch
can execute its slot), Ctrl+R cold-restarts. Speed targets range from x0.25 to x4.0.
The status bar shows the achieved multiple of the model clock. The battery
indicator shows remaining charge where the board has an analog battery input.
Hover for the ADC channel and raw reading. A manual ADC override shows the
reading directly because a voltage alone cannot determine remaining charge.

**Emulation > Battery** defaults to **Off (always full)**. This fixes the active
board’s analog input at its full-charge value. The firmware
chooses when to sample the voltage, how to display the level and when to
switch off. **Manual ADC input** keeps a constant ten-bit reading. On a
Graph 35+E II cold start, try 453, 490 and 567 for one, two and three bars.

**Alkaline** and **Nickel-metal hydride (NiMH)** use remaining charge,
rated capacity in mAh and average current in mA. The graph plots estimated
cell voltage against hours at that current and marks the present charge.
Charge falls with elapsed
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

View > Layouts > Developer workspace arranges disassembly above the register and memory tools,
keeping the complete calculator keypad accessible at the default window size.
View > Layouts > Calculator only restores a compact calculator window. Layout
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
For headless use, [SDK watchpoints](agent-api.md) expose
`debug.watchpoint.add`, `.list`, `.remove`, `.clear` and `.resume`.

**Storage and connectivity > Import files** opens a preview for the selected files. On GII SH4A, selecting storage memory transfers files over the
guest's USB Protocol 7 connection. The guest must be idle, with no active
debugger stops or attached cable. Save unfinished editor work before
importing. LINK can take over the screen. Press MENU to return.
Storage writes are checked on a private copy before commit. A failed
transfer leaves the session unchanged.
For G1M and G2M archives see [Main memory](#main-memory).

Export virtual flash asks before replacing an existing file. Closing or
replacing a modified virtual flash prompts for export/discard/cancel. LCD
screenshots and clipboard copies are the actual 128×64 pixel image.

The Qt and CLI frontends share the C++ Session lifecycle. This is a development
checkpoint, not a release. The local JSON Lines protocol is documented in
[Agent API](agent-api.md). Public CI uses synthetic images. Owned-ROM
regressions run locally.

## Lua scripts and recording

Choose **Tools > Lua scripts > Record keyboard macro as script**. Start
on a familiar calculator screen, enter a short key sequence, then choose
**Stop and save script**. The **Lua scripts** panel on the right shows the
keys as you record them. Save the recording as a UTF-8 `.lua` file in
`data/script/` under your personal data directory.

The recorder writes short, separate keystrokes as `tap`, longer ones as
`hold`, and overlapping keys as pairs of `press` and `release` calls.
A delay such as `wait(duration.ms(600))` advances the virtual clock.
The [recording guide](manual/lua-record.en.md) explains how to replace
recorded delays with checks on the calculator.

Open **Manage Lua scripts** to read the selected source. Choose **Save as**
to make an editable copy of a built-in script. For your own scripts,
**Edit** opens the program editor while the attached menu also offers the
external editor configured under **Preferences > Editor**. The manager
stays open while you edit.

In the manager or the **Lua scripts** panel, use the arrow next to
**Execute** to choose how to run a script. Selecting an entry starts it
immediately. Clicking the main button repeats the selected mode.

- **Run in current session** applies every action to the open calculator.
  A failed assertion ends the script and leaves earlier changes in place.
- **Run in isolated session** starts with a copy of the calculator's current
  state. Changes to the copy disappear when execution ends.

For a first run, open a ROM and try this script in an isolated session.
It advances the calculator by a quarter of a second, checks that simulated
time advanced, then prints the model and the captured screen dimensions.

```lua
local before = emu.cycles
wait(duration.ms(250))
assert(emu.cycles > before)
local image = calc.screen.capture()
print(calc.model, image.width, image.height)
```

The **Lua scripts** panel shows the source, current line and console output.
Execution opens a hidden panel on the right. Pause to inspect progress,
resume to continue or stop to end the run. Emu98 releases keys held by the
script on exit. Under **Preferences > Emulation > Lua scripts**, choose
whether to disable manual input during execution. **Execution limits**
sets the per-run budgets for CPU cycles, Lua instructions, memory and
console output. See the [Lua manual](manual/lua.en.md) for the available
libraries and host API.

**Save screenshot** and **Copy screenshot** capture the current LCD.
For an animation use **Tools > Record LCD GIF**. The **GIF recording**
panel opens on the right and displays recording progress.

## Leaving examination mode

On SH4A GII and GIII, return to the main menu and choose **Emulation > Exit
examination mode**. Disconnect any active serial session first. GII uses the
native USB Protocol 7 connection and disconnect. GIII opens its native LINK receiver. Emu98 acts as the sending peer,
waits for the receiver to initialize, opens a Protocol 7 session at the
initial baud rate and closes it without transferring a file.
The OS decides which pre-exam data to restore and discards exam changes.
Emu98 stages the exchange on a copy of the current exam session. It keeps
the original if communication fails or the OS remains in exam mode.
The storage manager suspends catalog reads while the exam is active. The
`status` field `examination_mode`
is independent of the French exam LED.

## Program editor

Open **Tools > Program editor** or double-click a program in Storage.
Use the **New** menu to choose Lua, Casio BASIC or MicroPython, or drop a supported file
onto the editor. Local editing works without a ROM. Running MicroPython on
the calculator requires firmware with a MicroPython interpreter.
The editor accepts G1M and G2M archives plus text files (`.bas`, `.py`
and `.lua`). Tabs show the file name and a language icon. Hover over a tab
for its full path. The left-hand archive tree
lists the programs in a bundle. Choose a name to open it in a separate
tab. Saving a program in the archive keeps the other programs in place. **Save as…** can also export the selected BASIC program
as text. The BASIC symbol strip inserts native operators such as `→` and
`◢`. An escape such as `\x{F7FF}` preserves a token with no unambiguous text
representation. Left, Right, Backspace and Delete act on whole BASIC tokens.
Use **Ω…** to search by character or native hexadecimal code. When Emu98
recognizes the standard font in the active ROM, the palette and editor use
its bitmap glyphs. Offline editing uses the text representation.
The Python strip inserts Python expressions. Add
`import math` before using `math.pi` or `math.sqrt`.

Python and Lua blocks indent automatically. In Python, type `math.`,
`random.` or `casioplot.` for module members. **Ctrl+Space** brings up
completions. Hover over a name for its signature,
an example or its value at a debugger stop. While entering arguments,
**Ctrl+Shift+Space** shows the call signature and highlights the current
parameter. Use **Alt+Up** and **Alt+Down** to inspect other signatures and
**Esc** to dismiss the hint. Hold **Ctrl** and roll the mouse wheel to change
the font size. **Ctrl+0** restores the initial size.

Use **F12** to jump to a
definition, **Ctrl+G** for a line and **Ctrl+/** to comment a selection.
**Open in external editor** creates a temporary text copy and reads edits
back into Emu98. Save in Emu98 to commit them to the file or calculator.

**Save** writes to the location you opened. **Send to calculator**
(**Ctrl+Enter**) copies the selected BASIC program to main memory or the
Python script to the root of storage memory. Existing programs require
confirmation. Keep your own backup of the virtual flash or session.

Use **F9** or the gutter to toggle a breakpoint. **F5** sends the program
and opens its debugging layout. Emu98 navigates PRGM or Python using the
emulated keyboard and checks which program the interpreter actually opened.
If navigation fails, return to the calculator's main menu and try F5 again.
For a local Python file, F5 follows `import` and `from … import` statements
recursively through neighboring `.py` files. Keep the modules in one directory.
The calculator imports files from the storage root. Emu98 skips unrelated
scripts, uses modules already on the calculator when a local file is absent,
and leaves dynamic imports to the interpreter. To stop inside an imported
function, set its breakpoint first, then open the entry script and press F5.

With no breakpoints, execution pauses at the first statement. Use **F10**
to step over, **F11** to step into, **Shift+F11** to step out and **F5**
to continue. **Shift+F5** interrupts a running program with the calculator’s
AC/ON key and detaches the debugger. Closing the editor leaves the debug
session open in its dock.

To launch a program directly from the BASIC debugger, select its name and
check **Enable BASIC debugging**. **Step into** starts the program and
pauses at its first statement. **Continue** runs to the next breakpoint or
the end of the program. Breakpoints in subprograms remain active.

### Editor preferences and language services

The gear on either editor toolbar opens **Preferences > Editor**.
Select a separate theme for Lua, Casio BASIC and MicroPython.
**OK** applies the choices to open editors. **Cancel** leaves the selections
unchanged.

**Manage editor color schemes…** opens a two-pane library. Select a preset
and choose **New…** to make an editable copy. Choose a color and toggle
bold, italic, underline or strikethrough for each syntax or symbol role.
The **Text** row chooses the editor font from those installed on this computer.
Leave a row at **Use text font** to inherit it. For example, change just
**Comments** to a proportional font or **Inlay hint text** to another fixed
font. A missing font falls back to the text font and stays in the scheme file.
Casio BASIC uses the calculator's ROM glyphs by default. An explicit text or
category font overrides them for characters with a Unicode spelling.
Switch the preview language to check the result. **Save** commits changes to
the library. Return to Preferences to choose where to use your theme.

An `.e98editor` file uses the TextMate XML property list format. The first
settings dictionary supplies the foreground, background, selection, line
highlight and gutter. Named scopes such as `variable.parameter` and
`entity.name.function` define syntax and symbol colors. The manager also
imports `.tmTheme` files. For each of `foreground`, `fontStyle` and the
Emu98 extension `fontName`, it uses the most specific matching dotted scope
from comma-separated selectors. An empty `fontStyle` clears inherited styles.
An empty `fontName` resets the scope to the document font.
Nested scope selectors are unsupported.

The 21 built-in themes include 11 adapted from Pygments, all four
[Catppuccin](https://catppuccin.com/palette/) flavors and the three
[Rosé Pine](https://rosepinetheme.com/palette/) variants.
The desktop app reads the packaged XML directly. Maintainers can generate
the Pygments XML and notice with Pygments 2.21.0 and
`python tools/generate_editor_themes.py`. Use
`python tools/generate_palette_themes.py palette.json palette.lua` with
the upstream files identified in `licenses/Catppuccin.txt` and
`licenses/RosePine.txt` to reproduce the other seven adaptations.

The editor uses a shared language server client. Casio BASIC uses the
calculator token table. Lua uses EmmyLua (`emmylua_ls`) with declarations
for the Emu98 host API. MicroPython uses [Astral ty](https://docs.astral.sh/ty/).
The Windows portable build includes ty and EmmyLua in `runtime/`. Local builds
look in that directory first and then on PATH. To install the verified
language servers in a Linux x86-64 build, run both commands below. Use
`build-qt/Release/runtime` for a Windows Release build.

```sh
python tools/stage_ty.py build-qt/runtime
python tools/stage_lua_ls.py build-qt/runtime
```

Press F1 in the program editor or use the question mark on either toolbar to
open the matching language reference. Ctrl+click an underlined symbol for its
definition. Local Python scripts can refer to neighboring modules. For scripts
opened from storage, Emu98 collects the Python modules at the calculator root in
a private temporary directory. Reopen the script after changing other modules.
Analysis does not run the program. The calculator OS supplies the interpreter,
so a desktop library recognized by the type checker may be absent at run time.

External editors can use `emu98-qt --lsp` over standard input and output with
the language IDs `casio-basic`, `casio-python` and `lua`. This gateway
supports UTF-16 positions, full document synchronization, pull diagnostics,
completion, hover, definition, document symbols, semantic tokens and signature
help.

## Python workspace

The debugger follows the calculator’s own MicroPython interpreter. To debug an
existing script, pause the emulation, choose **Python workspace** in Layout,
then **Select script…**. This lists `.py` files at the root of storage memory.
Selecting a script enables debugging. Click the left column to set a line
breakpoint. **Continue** starts the selected script in the calculator’s
Python app and runs to a breakpoint or the end of the script. **Step into**
starts it and pauses on the first executable line. The interpreter skips
blank lines and comments. A loop can revisit the same line.

**Step into** follows calls, **Step over** waits for the next line at the
same or a shallower depth, and **Step out** returns to the caller. An
explicit breakpoint takes priority. **Open in program editor** opens the
selected source line and shares the debug session. This also works from the
BASIC debugger.

The second panel distinguishes globals, arguments, ordinary locals and
captured locals. Inside a closure, the scope column names the function
that originally bound each captured variable. Double-click a small integer
at a source stop to change its value. Editing a captured value updates the
shared cell seen by the other closures from that invocation.
Containers have bounded previews. Select a frame to inspect its module,
source line and local variables. Selecting a caller leaves execution paused in
the current frame. Select the top frame to return to the current instruction. An uncaught runtime exception stops execution and shows its type.
Disable debugging to release breakpoints before editing storage.

To attach to the next script without selecting a file, check **Enable
Python debugging** and use **Step into**. Start any script on the
calculator. The debugger reports its file, line, stack and values.

## Main memory

On GII, refresh **Main memory** in the storage manager to read the RAM directory.
Expand **PROGRAM** for BASIC programs and **SYSTEM** for system records such
as REPLAY and RUN2D. Other categories appear when their data is available.
Select a file to export it. Programs, lists, matrices, pictures and ALPHAMEM
use G1M. Strings, vectors, SETUP, SYSTEM and add-in records such as
@RDSTAR/RD.CFG use G2M. An unrecognized object retains its native binary
format (.bin).

On GII SH4A and GIII, drop G1M, G1R, G2M or G2R files on the calculator
window. Select **Main memory** to import the listed records. A single file
can contain BASIC programs, lists from several list files, matrices, vectors,
strings, pictures, graph data, settings and application records. Native
groups include STAT, RECURSION, EQUATION, TABLE, S-SHEET and CONICS.
Application records keep their original folder and filename. The data
selected after conflict resolution must fit the calculator's available main memory. Protected programs transfer as
opaque records and remain unavailable to the source editor and debugger.

Select **Storage memory** to keep the original files. If the calculator does
not support a record or the import fails verification, the entire main memory
transaction is discarded.
After you confirm the preview, Emu98 checks for conflicts with the destination
and within the batch. It compares program names and native data slots, including the file number of each list. In storage memory, it compares file
names in the selected folder. **Skip** keeps the existing item or the first
incoming copy. **Replace** uses the last incoming copy. **Create copies**
keeps every version with unique names. Choose **Let me decide for each item**
to select particular versions. Checking more than one version gives the extra
copies unique names. Cancel leaves the whole batch unchanged.

Copy and paste use these same choices for programs, storage files and SD files.
The calculator fixes some main memory record names, so those records can only
be restored in place or skipped. To copy a folder, select it, press Ctrl+C,
select the destination and press Ctrl+V. Leave the source folder selected to
make a sibling copy. **Merge the folders** keeps unrelated files and asks
about duplicate names inside the folder. A folder can never replace a file
or vice versa. Selecting a folder includes its complete contents for copying and export,
even if a filter hides some children. Copy includes empty folders. When copying
to SD, each transaction can stage up to 64 MiB of file data. The editor keeps
both changed sectors and rollback data in memory until verification completes.
SD export streams each file, so the staging budget does not apply. Select
several files or a folder to export the corresponding directory tree. G/GII internal storage allows only
one directory level. FAT storage supports nested folders.

In the storage manager, select **Main memory** on GII SH4A or **@MainMem** on
GIII to paste a main memory archive. You can also select **PROGRAM** and use the
context menu to copy, paste or delete programs. Copy saves the selected
programs so you can restore them even after deletion.

- On GII SH4A you can copy, delete and restore native application files such as
  **SYSTEM > REPLAY** and **@RDSTAR > RD.CFG**. Paste into the same category or
  the main memory root. Replacing SETUP or ALPHAMEM updates the corresponding
  fixed RAM area. Emu98 checks its location and reads back the result before
  resuming the calculator.
- On GIII you can copy **SETUP.g2m** or **ALPHAMEM.g1m** and paste the captured
  version back into **@MainMem**. Confirm each replacement. Emu98 checks the
  result on a fresh USB connection after ejection. The OS recreates these
  entries if deleted, so Delete is disabled.
- Unrecognized binary records are available for export. Save a snapshot to
  preserve your RAM between sessions.

The CLI command `main-import "A.g1m" "B.g2m"` rejects duplicate names.
Use `main-import --skip` to retain existing data or `main-import --replace`
to use the last version of each record.
GII SH4A uses USB Protocol 7. GIII transfers native archives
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
library and offer immediate application. Drop `.e98editor` and `.e98hotkey`
files to import editor themes and keyboard shortcuts. Shortcut profiles can
be applied immediately when the current skin uses the same keyboard layout.
Extensions are case-insensitive. Mixed personalization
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
pacing is unchanged; excessive catch-up debt is dropped. A script advances a single
machine explicitly through its host API. The desktop runs Lua on a worker
and queues calculator operations on the session owner. Isolated runs take
their initial state from that owner and execute against a private copy.

The Storage panel lists persisted virtual Flash files and free capacity. Browse and
export use native Protocol 7 on a separate, disposable machine; neither the
original ROM nor the current session's CPU, RAM or Flash is modified. The known
02.02.0201 and 02.05.0201 firmware regions and the bounded uppercase 8.3 path
subset (one optional folder, nonempty files within the available storage) are supported for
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

View > Skin selects the standard fx-9860GII or navy fx-9860GII SD faceplate,
or a local `.e98skin` definition through Manage skins. The skin library previews the current LCD and physical faceplate, imports validated packs into the user `data/skin/` directory. Removing a managed pack deletes that copy only; external originals are left untouched. The two built-in grid skins have been retired;
old saved grid selections fall back to the physical skin. See
[skin format](skins.md). The faceplate preserves the physical GII key positions,
colored secondary legends, circular REPLAY pad and LCD proportions at different
window sizes. Selection changes only appearance and keypad layout, not the
guest or its ROM. Host-held keys are released when changing layouts.

On Windows the desktop executable uses the GUI subsystem, so opening it does
not start a console window. Use `emu98-cli.exe` for console and scripted use.

### Preferences

Open **File > Preferences** or use the gear on the main toolbar.

| Page | Controls |
| --- | --- |
| General | Language, startup, automatic snapshots, GIF recording and personal data |
| Emulation | Speed, pause on inactivity, battery, storage, Lua execution limits and debugging |
| View | Qt theme, layout, calculator, scaling, keyboard shortcuts and status bar |
| Editor | Word wrap, color schemes, inline Python type hints and external editor |

In **View > Calculator**, separate the LCD and keypad to rotate them
independently. The gear beside a skin, layout, shortcut set or color
scheme opens its manager. **View > Main window > Theme** selects a Qt
widget style. **System** restores the style in use at startup.

In **Emulation**, the speed control uses the same multipliers as the
toolbar. Pausing when the window is inactive is optional. Switching to
another calculator pauses this one, while its own dialogs and floating
panels keep it active. Returning resumes only a calculator paused by this
option. Linked sessions and scripts manage their own execution.

**Emulation > Storage** controls refresh, size units and filename display.
Automatic decoding uses UTF-8 and retains escaped bytes if decoding fails.
If you know the encoding of an older file, choose GB18030, Shift-JIS,
Windows-1252, Windows-1251, Big5 or EUC-KR. The choice affects the displayed
name. File operations still use the original bytes.

**Emulation > Debug** lets you follow the program counter, reveal disassembly
on a breakpoint, set the debugger panel refresh interval and filter the
session log by severity.

#### Automatic snapshots

Enable **General > Autosave > Automatically save snapshots**, then set the
interval in minutes and the number of snapshots to keep for each ROM.
The default is five snapshots at five-minute intervals once enabled.
Emu98 saves each state in `autosave/<ROM SHA-256>/` beside the personal
`data/` folder. Two copies of the same ROM share this history. Open a
`.e98state` file with the original ROM to restore it. A state that refers to
an external SD image still needs the matching image.

Linked sessions, examination mode and active script or storage operations
skip that save interval. Each successful save removes the oldest automatic
copies above the limit. A failed save leaves the previous copies intact.

#### External editor

In **Editor > External editor**, choose an executable or enter a command
available on PATH. Put arguments in the separate field. Use `%f` for the
file path, `%l` for the line and `%c` for the column. Emu98 appends the
file path if `%f` is absent. For example, VS Code accepts
`--goto %f:%l:%c`. Clear both fields to restore automatic editor selection.

### LCD colors and scaling

Under **View > Scaling**, compare the LCD and Casio BASIC glyphs at
1x, 1.5x and 2x. Changing the filter updates all three previews. A sample
graph appears when the LCD is blank. If the ROM font is unavailable,
the preview uses a built-in set of digits.
Sharp pixels is the default. Nearest neighbor samples a single source
pixel. Pixel coverage, Sharp pixels and Smoothstep vary how a pixel boundary
blends at fractional scales. Scale2x and Scale3x reconstruct diagonals.
Sharp Bilinear scales each pixel by the largest whole factor that fits,
then interpolates the remaining fractional step. All seven choices fit the
same LCD rectangle. Screenshots and recordings use
the original pixel data.

Choose **View > LCD colors** to select Classic green, Paper white, Skin colors
or a custom scheme. **Manage color schemes** shows the current LCD bitmap
using the selected scaling algorithm. When opened from Preferences, it uses the
algorithm currently selected there, including unapplied changes. Choose **New**
to start from Classic green or **Save as** to duplicate the selected scheme.
Change the foreground, background and backlight colors of your copy, then
click **Apply**. Each scheme is stored in its own `.e98lcd` file.
Creating, renaming and deleting files takes effect immediately.

**SHIFT then OPTN** (host F7 then F9), or **View > Backlight**, toggles the
selected scheme’s backlight color. The original keys still reach the calculator.
Raw LCD data remains unchanged. You can also set the LCD colors and backlight
in **Preferences > View > Calculator**.

### Personal data and portable settings

The executable's `data/` directory supplies distributed resources. The user
configuration directory has a separate `data/` tree. The two locations use the
same categories and formats. They include `lcd/*.e98lcd`, `skin/*.e98skin`,
`layout/*.e98layout`, `script/*.lua`, `editor/*.e98editor` and
`hotkey/*.e98hotkey`. Each resource reference identifies its origin and
filename. Saved layouts and imported skins are individual user resources. The
v5 skin format uses standard SVG faceplates with live Qt input and optional
CSS color variables.

Open **Preferences > General > Personal data directory** to see the active
folder and its disk usage. The folder contains `Emu98.ini`, your `data/`
library and, when enabled, the `autosave/` history.

To keep settings with an unpacked copy of Emu98, select **Use portable
settings**. Choose **Yes** to copy preferences, history and the resource
library to `user/` next to the executable. Choose **No** to use the
destination as it is. Click **OK**, close all Emu98 windows and restart.
The portable copy reads `user/Emu98.ini` and `user/data/`. Clear the same
option to return to the system user directory. Neither operation moves
ROM files or automatic snapshots.

In **Personal data directory**, **Export** writes settings and the files in `data/` to a
versioned `.e98data` archive. The archive includes paths from recent history
and is unencrypted. Keep ROMs and snapshots separately. **Import** validates paths, sizes and SHA-256 hashes, then stages replacement
for the next start. The copy option for portable settings uses the same
process. The destination's previous settings and resources are retained in
`before-restore.e98data` and its previous data folder is preserved.

An import replaces the destination library in full. The archive contains
file contents and typed preferences. It omits empty directories and file
metadata. Symlinks and unsafe paths fail validation. Resource files may
occupy up to 8 MiB each and 64 MiB in total.

### Declarative workspace presets

The nine shipped `data/layout/*.e98layout` files use version 2, with a `name`
and a `variants` array. Each variant declares minimum usable screen width and
height (`min_width`, `min_height`), a preferred `window` size, and an `areas`
array. The first variant must have minimum size 0×0. The last matching variant
is selected. Each area has `side` (left/right/top/bottom), `size`, optional
`reserve`, and ordered `groups`. A group contains `docks` (stable dock object
names) and `size`; multiple groups split the area, and multiple docks in one
group are tabs. The first dock is selected. `reserve` allows a compact preset
to leave room for the calculator. See `04-developer.e98layout` for an example.

Users may copy a version 2 preset to their own `data/layout/` folder and
change its name, grouping and sizing. The same menu, preview and apply path
loads both origins. Version 1 layout files captured by Manage layouts still
restore their original Qt dock state, geometry and extra memory views.

### Interface language

Use **Preferences > General > Language** to choose English, Español, Deutsch, Français,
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
File > ROM information lists the file, family, processor, OS version and
the eight-byte device ID stored at boot offset `0xffd0`. The firmware section
shows it in hexadecimal and its tooltip preserves the original ASCII case.
An absent or erased field appears as unknown. The ID can differ from the
serial number on the case.
Unknown OS versions can be opened; internal compatibility gates for native
storage and Bfile remain separate. The CLI retains detailed ROM identification
for research. The most recently closed valid ROM is reopened on startup by
default. Clear **Reopen last ROM on startup** in **Preferences > General**
to disable it. This is a cold boot, not automatic
save-state recovery. A missing file falls back to the welcome page.

The setup interaction is inspired by CEmu's [ROM selection](https://github.com/CE-Programming/CEmu/blob/master/gui/qt/romselection.cpp)
and [Qt layout](https://github.com/CE-Programming/CEmu/blob/master/gui/qt/romselection.ui).
The native About dialog follows the project/version/credits approach of
[Firebird](https://github.com/nspire-emus/firebird/blob/master/fbaboutdialog.cpp)
and [CEmu](https://github.com/CE-Programming/CEmu/blob/master/gui/qt/mainwindow.cpp).
These are design references, not imported source code.

### Keyboard shortcuts

**View > Keyboard shortcuts** lists the shortcut sets for the active skin's
keyboard layout. Switching to another skin with the same key set preserves
your choice. The horizontal fx-9860G Slim and the fx-FD10 Pro with three
side keys each have their own layout.

The skin manager shows the keyboard layout, key count and canvas size below
each preview. Open **Manage keyboard shortcuts…** from the **View** submenu
or **Preferences > View > Keyboard shortcuts**. The manager groups sets by keyboard layout.
Expand a layout and choose **New…** to copy a set.
Click a cell to assign one host key or a Shift combination. Each calculator
key accepts up to two shortcuts. Ctrl, Alt and Meta are reserved for menus.
**Clear selected** removes one binding. **Restore defaults** resets the
current draft. From the **View** menu, **Apply** validates and activates the
selected set. In **Preferences**, confirm the set in the manager, then click
**OK** in Preferences to save changes or **Cancel** to discard them. A set for another layout becomes
active when you switch to a matching skin. Each host shortcut can appear only once
in a set.

A `.e98hotkey` file is UTF-8 JSON. It contains `format` set to `e98hotkey`,
`version` set to 1, a display `name`, the skin's `keyboard-layout` ID, and
`bindings`. Each key ID maps to an array of zero to two Qt PortableText
shortcuts, for example `"EXE": ["Return", "Enter"]`. Start from the matching
file in `data/hotkey/` to include every required key.

### Display and workspace layouts

View > Separate LCD and keypad moves
both the screen and keypad into independent movable, floatable docks, initially
stacked in one column with the LCD above the keypad. They share the same session
and display palette. Closing either rejoins the calculator.
**Storage and connectivity > Storage** opens the file manager. Use
**View > Subwindows** below **Layouts** to show individual panels,
including **Debug control**, **Lua scripts** and **GIF recording**.
**View > Layouts** groups nine presets and Manage layouts. Choose **Save current layout** to capture window
geometry, dock positions, extra memory views and split state. **Save as**
duplicates the selected layout, including a preset’s variants for different
screen sizes. The tracing preset includes the Lua scripts and GIF recording panels.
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
On an idle GIII, the directory reader checks the flash translation table,
FAT and live RAM object directories together. It replaces the transient
`@MainMem` tree on an in-memory copy, accounting for folder allocation,
program names, SETUP, ALPHAMEM and supported RUN-MAT history. If a record
cannot be accounted for or the projection cannot fit, the guest OS produces
the complete listing over USB. Mounts still open the calculator's USB disk
on a private copy. USB connections can be reused only while the complete source
snapshot is identical.
Edits transfer changed sectors, read them back over USB and check the FAT
catalog before safe removal. After eject, Emu98 compares the persistent
files in NOR against the intended tree. Mounting takes one complete disk
image. On detach, Emu98 reuses the original image and private USB connection
only if the suspended session is unchanged. It checks each changed sector
and verifies the complete persistent tree after eject.
The filter searches case-insensitive guest paths without running the guest.
Refreshing the catalog retains the selected paths and expanded folders that still
exist; failed refreshes clear stale entries. When auto refresh is enabled, a visible storage dock refreshes after successful import and other storage changes. Select multiple files with Ctrl/Shift or select a
folder to include all its descendants, even those hidden by the filter.
Each file is included once. Export
uses one isolated Protocol 7 transaction for up to 4 MiB of data.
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
fork. After LINK closes, Emu98 checks the catalog and file contents against
the resulting flash. An unrecognized allocation format falls back to a
separate boot and native readback. Failure preserves the live state.
These operations work on the verified 2.02 and 2.05 images without direct FAT
access. Rename uses native copy, byte verification and deletion in an isolated
transaction rather than a guessed rename ABI. It needs temporary free space for
each copied file, supports up to 4 MiB in total, and checks the new names
and bytes again after disconnect. Nested folders, unsupported names and zero-length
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
In **Preferences > View > Status bar**, select fields and drag them into
order. The preview updates as you edit. The choices include the processor,
machine profile, ROM filename, firmware, PC, breakpoint count, LCD power,
keyboard layout, SD card, 3Pin connection, target speed, measured speed
and battery. The 3Pin field appears on supported calculators. The machine
profile identifies the emulated family.

**Tools > Record LCD GIF** captures the logical 128 x 64 display at
10 fps by default. In **Preferences > General > GIF recording**, select
the frame rate, output scale and number of frames to skip. For example,
skipping one frame at 10 fps samples five times per second and preserves
the playback duration.

The **GIF recording** panel shows the output path, elapsed time, distinct
frame count and encoded size. Repeated frames extend the duration of the
previous frame. Stop in the panel or choose **Tools > Stop GIF recording**.
Capture stops at five minutes, 3000 distinct frames or 64 MiB, whichever
comes first. A higher scale uses more bytes per frame. If writing fails,
choose **Retry**, **Save as** or **Discard**. Confirm replacement in the
save dialog to update an existing file. If the file changes while recording,
choose **Save as** to keep both copies.

The main window saves the startup layout, speed and skin. Additional
windows and state forks can use independent layouts for the session.

Bundled skins use [skin packages](skins.md). The GIII
[system mount](giii-development.md) uses a temporary fixed VHD.
**Storage and connectivity > 3Pin serial link** can connect two
loaded windows without rebooting or use a physical serial port.
See [serial transport](serial.md) for supported configurations.
Physical USB ROM acquisition uses the separate companion.

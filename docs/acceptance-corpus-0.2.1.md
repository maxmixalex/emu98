# 0.2.1 private-corpus acceptance checkpoint

December 14, 2026. This is an incremental acceptance record, **not a complete compatibility certification or a release decision**. The GIII branch is excluded. The owner's complete reference SH4A flash (CASIOWIN 02.05.0201) and third-party sample archive remain local; neither ROM nor sample binaries are distributed here.

## Desktop fixes

Dock descriptions are now shown on the dock title area instead of inherited by its contents. Individual control tips remain. Layout previews use a separate non-activating offscreen host and bounded geometry; changing the preview is checked against the actual workbench geometry and window state. The storage capacity chart is clipped and sized to available space within a scrollable dock. SD drops still dispatch to the real storage widget. The GUI presents the hardware family instead of the internal profile ID.

A GCC / Qt 6.11.1 Release build passed the complete Qt synthetic frontend self-test, including repeated preview changes and SD drag feedback, after the drag-routing correction. This does not independently verify the Windows taskbar or a live Windows fullscreen repaint; Windows acceptance remains necessary.

## Native firmware and SDK

- Reference Bootcode and OS identity checks: valid.
- Native BASIC regression: passed arithmetic, conditional control flow, loops, calls and recursion, statement stepping, scalar/list/matrix inspection and editing.
- Native storage regression: passed multi-file create/write/readback, no-overwrite, native add-in entry and return, independent cold-boot verification, USB/P7, and Bootcode-only recovery handshake.
- Native Qt BASIC test: passed source display, breakpoints, stepping and scalar/array edits.
- Native Qt general ROM test: passed after correcting the snapshot acceptance comparison. The initial failure was reproduced with the SDK: LCD and every reported state field except `shadow_mmio` were identical. Shadow access counters are intentionally excluded from guest snapshots. The corrected Qt check compares the remaining state and LCD and separately requires cleared telemetry; it also verifies snapshot drag-and-drop.
- Public headless CTest: 25 of 26 passed in the local sandbox. The remaining large SD image test was terminated by the sandbox file-size limit (SIGXFSZ), after the RAW lock/eject, write, PC FAT16 edit, reinsertion and read-only checks passed.

## Supplied corpus

The supplied archive contains 416 files, including 89 G1A files (87 byte-distinct), seven nonempty G1M files and ten empty G1M placeholders. One G1A-extension file uses a different platform's container identifier and is not counted as a monochrome G1A compatibility failure. The seven nonempty G1M groups contain 24 program records.

All seven G1M groups completed the original OS's SD-to-main-memory import workflow using CLI-created FAT images, SDK key input and native MEMORY. The original PRGM screens show imported names, including names the SDK does not recognize. The initial debugger catalog reported only 13 records. A follow-up corrected names containing ASCII spaces and the native subtraction glyph (0x99, represented by U+2212 in CLI/SDK/Qt), preserving exact original frame-name bytes and protected-program restrictions. All seven groups were imported again through native MEMORY and the debugger catalog now reports all 24 programs.

Four recognized groups were exercised at native PRGM entry. The observed output includes a completed program and a game title; another sample displayed the native Go ERROR dialog. Entry smoke tests are not verification of the entire program or its prerequisites.

Three distinct compatible G1A samples completed verified native import/readback (two large files through the CLI, one game through the SDK); the game reached its original gameplay board. The latter run recorded one CPU exception and no illegal instructions; full gameplay is not qualified. The broad batch hit the 240-second execution limit. The other 83 distinct compatible G1A files do not yet have completed native import/run results. Format checks alone are not counted as execution passes.

## Remaining acceptance gates

- Actual Windows taskbar/fullscreen behavior and full CI on the final source.
- BASIC names with spaces/native character tokens and a deeper workload/expected-result matrix.
- Remaining add-ins, including interaction and return paths; distinguish app-level requirements from emulator defects.
- The full large-SD test on a host without the sandbox file-size constraint.

The original fixture and archive are read-only inputs. No user-supplied program, firmware image, or private LCD capture is committed.

## Actual BASIC workspace follow-up

The follow-up used the original supplied G1M files and the default BASIC workspace, not a specially arranged synthetic debugger. Each group was imported via the guest MEMORY application from a separate 16 MiB FAT card. The local Qt 6.11.1 offscreen screen was 1440 by 900, with a 1436 by 850 workbench and simultaneous calculator, BASIC source and variables docks. The fixture ROM and archive were unchanged.

| Native program | Source statements | Observed desktop interaction |
| --- | ---: | --- |
| NUM AI (NUMBER) | 356 | First-line breakpoint; step through lines 2, 3, 4. The next input statement requires user interaction; the full input/continue path is not qualified. |
| TREASURE | 157 | First-line breakpoint and four steps; live scalar K=3 visible. |
| CUBE | 4 | First-line breakpoint, three list assignments, step into 3D, two native call frames. The native 16-element List 1 was selected in the variable grid and its first coordinate changed from -1 to -2 via the Qt edit dialog. |
| −−ALLCLR (DEVKIT) | 3 | Break at first statement, step into −CLRVARS (two frames), step out to the caller, step over −CLRLIST, return to caller line 3. X=26, Y=6 visible in the variable dock. |

The first pass exposed the difference between core stop and GUI state. Refreshing immediately on the runtime's stop transition alone still left long source tables expensive to update (up to 4535 ms for NUM AI and 250 ms for TREASURE in that local run). Static source text is now rebuilt only when the program/digest changes; normal refresh updates the changed breakpoint markers and the old/new current line. Source is horizontally scrollable, non-elided and resizable. The measured post-optimization synchronization samples were NUM AI 0–29 ms, TREASURE 0–31 ms, DEVKIT 0–31 ms and CUBE 0–22 ms. These are individual local observations, not cross-platform latency guarantees.

The ordinary Qt frontend self-test and native Qt BASIC test passed on the final product source. Private test runner and captures were not bundled in the product. Remaining practical limitations include string inspection/input workflows, full application interactions, and smaller/Windows layouts; neither a first-line stop nor a few steps establishes full program compatibility.

## Interactive input and compact workspace follow-up

The original NUMBER/NUM AI program was stepped to its native `?->Str 1` statement (line 4). The armed step remained pending while the original LCD asked for the player name. The SDK submitted the actual quoted input "ABC" using native key events; the interpreter stopped at line 5, then at line 7 after assigning Str 2. The native main-memory string records contained bytes 2241424322 (Str 1, including quotes) and 4149 (Str 2). The new read-only string inspector returned both exactly without changing machine state. A synthetic object-directory regression covers bounded parsing, malformed offsets, duplicate identities, padding, and paired bytes.

The Qt test used the real calculator buttons to enter the name, paused and resumed the pending step, and inspected both strings in the actual variables dock. No CPU exceptions or illegal instructions occurred. At 1440×900 the three-column workspace measured 1436×850 with a 524×405 source pane. At 1024×768 the old stacked preset grew to 1020×788 and left only 70 pixels of source height; the revised compact tabbed preset measured 1020×764 with a 584×322 source pane and passed the same interaction. These are Linux offscreen measurements, not a Windows native taskbar test.

The final product source passed the debugger and agent API CTests, the existing native BASIC suite, native Qt BASIC and the complete Qt frontend self-test; Ruff passed. The private runner and supplied inputs remain outside the public repository. Original ROM and archive digests remained unchanged. Strings are read-only; only recognized record formats are exposed. Full application gameplay and other hardware/OS combinations remain to be qualified.

## Source navigation, edits and native application follow-through

The 356-statement NUM AI program found six case-insensitive matches for Str 1, including its native byte offset 50. Next/previous search returned to the identical statement without changing the source rows or breakpoints. Both 1440×900 and 1024×768 Qt presets passed search, input, pause/resume, a same-length string edit ("ABC" to "XYZ", retaining literal quotes), and highlighting of the edited value. The resulting source pane heights were 390 and 304 pixels, respectively. The adjacent Str 2 remained AI. Actual original calculator keys were used for the input. All four UI executions (prior input-only and new search/edit in each size) had zero CPU faults/illegal instructions.

CUBE was run in two independent deterministic native sessions. At entry to 3D, List 1 held the original 16 coordinates. The comparison changed only List 1[1] from -1 to -2 in one session, then both executed to offset 251, immediately after native DrawStat. The original LCD frame had 200 black pixels, the edited frame had 214; the frames differed at 14 pixels. After a direction-key interaction, both reached the next DrawStat/loop stop, with 211 and 226 black pixels, respectively. No CPU exceptions or illegal instructions were reported. This verifies actual native use of an edited coordinate and a second drawing, not merely successful debugger writeback.

RTLIB was imported through the native MEMORY workflow alongside NUMBER. The combined original PRGM catalog contained NUM AI and both RTLIB programs. Following the original quoted name input, the SDK replaced Str 1 with "XYZ" and continued through the native difficulty menu to NUM AI's first player-turn statement (offset 519, line 72), then to line 73 and onward. Str 1 retained the edited bytes and the original library produced numeric string records. No CPU exceptions or illegal instructions occurred. This is a first-turn interaction, not qualification of every game path.

The core string edit accepts only existing equal-length printable ASCII and revalidates the exact old record; the record allocation, terminator and padding are untouched. The synthetic object tests exercise successful edits, stale-value rejection, length/encoding rejection, and neighbor/padding preservation. The public native Qt BASIC self-test now checks search and changed scalar/list cell highlights in addition to existing matrix arithmetic and editing. Debugger and Agent API CTests, native BASIC, native Qt BASIC and complete Qt frontend self-test passed. Ruff passed. No private fixture, test harness or guest binary was committed, and fixture digests remained unchanged. Windows native desktop/taskbar behavior and exhaustive individual add-in execution remain separate acceptance items; arbitrary string allocation is not implemented.

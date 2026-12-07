# Save states (0.2 development)

A save state records the running modeled machine, not just a flash image. To
restore one, open the **exact original flash backup** first. The file is bound to
the SHA-256 of that backup and the experimental SH7305 machine profile. It does
not contain the original backup; changed 4 KiB flash pages are included. It does
contain private RAM and virtual storage data. Treat `.e98state` files like your
calculator backups and do not publish them with ROMs or user files.

## Desktop

- **File → Save state** (Ctrl+S): save a new `.e98state` file. Existing files
  are never overwritten. If running, emulation pauses for the save and resumes.
- **File → Load state** (Ctrl+L): restore using the currently open baseline.
  A successful restore leaves execution paused; press Run to continue.
- **File → Fork state** (Ctrl+Shift+N): make an
  independent paused copy of the current modeled state. The original window's
  execution mode is restored. Unlike Duplicate flash, this retains RAM, CPU
  state, LCD, timers and debugger breakpoints.
- **Emulation → Release keys**: clear restored guest input if needed.
  Host-held inputs are released when the desktop pauses or loses focus; the
  snapshot records the resulting guest state, not host keyboard ownership.

You can drag one `.bin` or `.e98state` onto the main window, or up to 16 native
`.g1a`, `.g1l` and `.g1n` files together. A state or storage import requires an
open backup. Storage import retains the existing 128 KiB file limit and
validated OS fingerprint, asks for confirmation, and cold boots on success.
Mixed file classes, remote URLs and move-only drops are refused.

Saving a state is separate from exporting a flash copy. It does not mark
virtual storage as exported. On loading, the existing warning about modified
virtual flash is retained. No operation writes a physical calculator or the
source backup.

## CLI / Agent

```text
wait 25000000
snapshot-base
snapshot-save main menu.e98state
tap EXE
wait 12000000
status
snapshot-load main menu.e98state
status
```

The snapshot commands consume the remainder of the line as the host path
(without shell quoting), so embedded spaces are supported. `snapshot-base`
returns a JSON object with `baseline_sha256`. Saving and loading do not add
unsolicited stdout responses; use `status` as a synchronization point. The
same file can be restored into a fresh process opened with the same backup.
CLI `--import` retains the original pre-import baseline identity.

## Format and supported state

`E98STATE` v2 is an explicitly encoded little-endian format. V1 files remain
readable; v2 appends the bounded additional instruction-breakpoint sequence. The 80-byte
header contains the eight-byte magic, a 32-bit version, a 32-bit payload length,
and 64 ASCII hexadecimal SHA-256 characters of the payload. The payload has a
bounded machine profile id and baseline digest, optional timed NOR profile,
sorted distinct changed flash pages, and explicit machine fields. Arrays have
model-defined lengths, and variable collections have size limits. The checksum
is an integrity check, not authentication. No native struct memory, pointers,
host paths, or host resource handles are serialized. Total input is bounded to
16 MiB. Unknown versions, wrong ROM, truncated or trailing bytes, duplicate or
out-of-range pages, invalid booleans, and invalid controller states are rejected.
Restore constructs a separate machine and replaces the live instance only after
validation succeeds. The format remains experimental until the 0.2 release.

The snapshot preserves all currently modeled CPU, banked registers, RAM,
internal RAM arrays, MMU/TLB, LCD and counters, interrupt queue, scheduler
and timer state, keyboard queue and held/release events, ADC, RTC, breakpoints,
MMIO state, compatibility NOR command state, timed NOR profile, ID query mode,
operation deadline and poll toggle. This includes in-progress NOR program/erase.
It does not imply cycle-accurate or complete physical hardware emulation.

**Current boundary:** snapshots with an attached virtual USB or SD controller
are refused, even when disconnected or empty, rather than silently dropping
controller state. Reopen a baseline without attached media before loading.
Snapshots are only accepted at complete instruction boundaries. The GUI remains
cooperatively scheduled; synchronous state and storage operations pause it.

The public synthetic suite exercises deterministic state equality, independent
forks, malformed inputs (including valid rechecksummed malformed payloads),
mid-program and mid-erase restore, and persistent/fresh-process CLI use. An
opt-in private-ROM test verifies the original menu, queued keyboard events,
RUN-MAT result, native Bfile import and exact rewind to pre-import flash.

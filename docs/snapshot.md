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

`E98STATE` is an explicitly encoded little-endian format. V1 and v2 remain
readable; v2 appends the bounded additional instruction-breakpoint sequence. V3
appends virtual USB/SD controller state. V4 appends non-reset SCIF guest state;
V5 embeds a writable 32 MiB SD image, V6 extends embedded SDSC sizes, and V7
adds the cycle-based exam LED pulse deadline to a validated V2–V6 payload. V8 adds sparse SD media (logical capacity, content identity or sorted embedded nonzero pages, and a 64-bit transfer cursor), preserving the exam LED state. V9 references an attached file-backed SD image.
V10 wraps a V2–V9 payload with the RTC calendar and oscillator anchor when the
RTC has been configured. Older snapshots are still readable; they lack a
programmable-calendar anchor, so a custom calendar or halted-clock phase from
an old emulator cannot be reconstructed. V11 wraps V2–V10 when timer/clock
state is configured; it records the applied (rather than merely staged) FRQCR.
V12 supersedes V11 and adds the delay-unit clock anchor, fractional TMU
clock semantics and the remaining ADC conversion time while gated. Earlier
snapshots retain their visible timer count on import, but cannot reconstruct
the old prescaler phase or an unmodeled delay interval. V13 wraps an existing
V2–V12 payload only while a CFI write-buffer transaction is being loaded,
awaiting confirmation or programming. It stores the selected sector, remaining
load count and bounded ordered address/data pairs; the last loaded word and
deadline are in the existing pending-operation record. Restore validates the
sector, page, capacity, phase, protection and pending data. A machine with
reset SCIF, no USB/SD, no active LED history, unconfigured RTC/timers and no
pending NOR buffer still writes v2.

V18 wraps an SD-enabled snapshot when the card uses a four-bit bus, has a
nonzero ACMD22 block count or is sending SD Status or the write count.
The prefix holds the inner version, bus width flag and completed block count.
Earlier snapshots default to one-bit mode and derive the count of an active
write from its FIFO cursor. Idle cards in earlier formats have no write count.

V19 wraps a snapshot only if the T6K11 contains nonzero data outside the
128×64 visible area. It stores the inner version, four additional bytes per
row for pages 16–19, and the 20 flag bytes. Earlier states start with zero
in these cells. The scanout derived from the Z start line and display mode
is never serialized.

The 80-byte header contains the eight-byte magic, a 32-bit version, a 32-bit payload length,
and 64 ASCII hexadecimal SHA-256 characters of the payload. The payload has a
bounded machine profile id and baseline digest, optional timed NOR profile,
sorted distinct changed flash pages, and explicit machine fields. Arrays have
model-defined lengths, and variable collections have size limits. The checksum
is an integrity check, not authentication. No native struct memory, pointers,
host paths, or host resource handles are serialized. Total input is bounded to
144 MiB. Unknown versions, wrong ROM, truncated or trailing bytes, duplicate or
out-of-range pages, invalid booleans, and invalid controller states are rejected.
Restore constructs a separate machine and replaces the live instance only after
validation succeeds. The format remains experimental until the 0.2 release.

The snapshot preserves all currently modeled CPU, banked registers, RAM,
internal RAM arrays, MMU/TLB, LCD and counters, interrupt queue, scheduler
and timer state, keyboard queue and held/release events, ADC, RTC, breakpoints,
MMIO state, compatibility NOR command state, timed NOR profile, ID query mode,
operation deadline and poll toggle. This includes in-progress NOR program/erase.
It does not imply cycle-accurate or complete physical hardware emulation.

## SCIF and virtual serial

V4 preserves SCIF mode, divisor, control/status and read-acknowledgement flags,
FIFO control, overrun state, guest RX/TX FIFO contents, pending transmit and
receive-idle deadlines. The profile determines FIFO capacity (16 for SH4A,
64 for SH3) and the status/control masks. SH3 SCIF2 state from the new model
requires this implementation or newer. It does not serialize external queued wire bytes,
completed host output or cable attachments. Restore of v1–v3 starts SCIF in reset
state. A restored v4 machine is unplugged; attach a new transport explicitly.
Desktop save/fork/restore require disconnecting the virtual cable first, so a
single-machine snapshot is never presented as an atomic two-machine rewind.

## Virtual USB and SD

V3 records USB attachment, registers, controller/endpoint state, FIFO contents,
control stage, and active Protocol 7 flag. A completed native P7 command can be
followed by another after restoring, without enumerating again. The in-process
host is synchronous: save only between host calls, not inside a host call's
local packet/transfer stack. No real USB connection is represented.

The SD extension records the controller registers, command trace, ACMD latch,
selection/readiness, response and transfer cursor (SCR or media offset). Read-only
card media is not embedded. Restore requires the identical image by content
identity (raw SHA-256 for legacy dense media; a canonical hash of logical capacity
and sorted nonzero page hashes for sparse media). Writable sparse cards embed
nonzero pages and can restore an in-flight sector write; the 128 MiB nonzero-page
limit keeps the total snapshot bounded. For CLI restoration start with
`--nor-timed --sd IMAGE` using the original card image. A no-card controller
and a USB-only state can be restored without external media. Restoring an older
state without controllers removes the current attachments; reopen with the
matching SD image to restore a card-bearing state again. The C++ codec also
accepts the media explicitly as its third load argument. The desktop SD menu creates a formatted FAT16 or FAT32 image, attaches a working copy,
and explicitly exports it; the original card image is never overwritten.

Snapshots are only accepted at complete instruction boundaries. The desktop
uses an owner thread; synchronous state operations pause execution. The native
P7 snapshot regression continues a real guest session in two independent
machines and compares the resulting complete state. The SD synthetic test
includes partial SCR and multiblock reads, media identity and invalid cursors.

The public synthetic suite exercises deterministic state equality, independent
forks, malformed inputs (including valid rechecksummed malformed payloads),
mid-program and mid-erase restore, and persistent/fresh-process CLI use. An
opt-in private-ROM test verifies the original menu, queued keyboard events,
RUN-MAT result, native Protocol 7 import without reset and exact rewind to pre-import flash.
Structurally identified or explicitly selected SH3 sessions initialize their
board's USB controller from reset, as do known-firmware SH7305 sessions. The
SH7337 fixed-endpoint controller uses the same serialized USB representation;
its layout is derived from the restored board profile. Older snapshots without
that controller remain loadable and can initialize it explicitly.

### V9 external SD file states

V9 binds an external raw or fixed VHD disk by logical capacity, access mode and
content identity; disk contents and host paths are never embedded. Restores
require the exact attached image and cannot roll back external disk writes.
See [Persistent SD disk images](file-backed-sd.md).

## GIII research snapshots (v14)

The outer v14 extension stores the selected retail board, ML9801A register
selection, row/column cursor, 16 control latches, and all 24-by-65 bytes of
controller RAM, including the hidden rows and columns. The visible LCD bytes
must agree with that window. The normal v2–v13 payload (including pending NOR
write buffers and clock extensions) follows. The board configuration is
reconstructed from the exact original 8 MiB padded baseline and checked
against the extension, never the modified flash delta. Older GII and SH3
states keep their existing version and layout. GIII execution remains opt-in
through the research CLI; snapshots do not enable GII filesystem operations.

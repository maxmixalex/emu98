# Sparse SD and SDHC development checkpoint

Parent: `26ba8c1a70142f750d77fec575e62f47bc653be9`.

- Preserve legacy dense 16–128 MiB media and V1–V7 snapshot readers.
- Support 256/512 MiB and 1/2/4/8/16/32 GiB logical capacities with
  4 KiB immutable, shared, copy-on-write nonzero pages. Limit resident pages
  to 32,768 (128 MiB). Exceeding the limit refuses a write without committing
  a partial sector. This is not yet a full-capacity disk-backed store.
- Format SDSC as FAT16 and SDHC as FAT32 (MBR, two FATs, FSInfo and backup
  boot sector where applicable); model CSD v1/v2, HCS/CCS, byte/block
  addressing, 64-bit transfer offsets and write protection.
- Raw import is bounded-memory streaming, but still scans the complete file.
  Raw export creates a new sparse file, refusing existing paths. On Windows
  the filesystem must support sparse files. POSIX allocation depends on the
  host filesystem. The original image is never overwritten by guest writes.
- V8 encodes sorted nonzero pages for writable media or a canonical content
  identity for read-only media, and a 64-bit transfer cursor. Existing SD,
  USB, SCIF, and exam LED state remains represented. Internal-storage forks
  compare media identities before adopting changes.
- CLI: `--nor-timed --sd-create-mib 4096`, `--sd-rw IMAGE`, `--sd IMAGE`,
  `sd-save PATH`. Qt creation, attach and export use the same backend.

## Local validation

Release GCC build with warnings as errors; headless CTest 23/23 passed.
Synthetic regressions cover all eight new capacities, FAT geometry, CSD/OCR,
last-sector reads/writes, out-of-bounds refusal, COW, zero-page removal,
32 GiB mid-sector snapshot continuation, cold restart and read-only identity.
A 4 GiB formatted raw image occupied 20 KiB on the local filesystem; it
reimported successfully. A V8 writable snapshot restored in a fresh process.

No native calculator firmware, physical SD controller, Qt build or Windows
runtime was qualified in this checkpoint. SDHC behavior is modeled, not a
claim that every CASIO firmware supports SDHC. Skin, SH3 and additional exam
LED qualification remain separate tasks.

## SH4A native 4 GiB FAT32 regression

The original SD 2.09 archive (SHA-256 beginning `5eb6f5dfbc2dff2d`) entered
OSUpdate even with no card inserted. Native boot tracing showed a Bootcode
additive checksum mismatch (stored `0x58a781`, computed `0x58a6a5`), while the
OS checksum passed. A same-date archive with the same stored Bootcode checksum
has only one different byte in the covered Bootcode ranges. An explicitly
reconstructed **local test fixture** with that byte restored boots and exposes
its original SD menu. The emulator does not reconstruct, bypass checks or
modify the original archive. ROM information and `--identify` now report the
independent native additive checks for recognized descriptors. These are
integrity diagnostics, not authenticity or compatibility guarantees.

`EMU98_TEST_SH4A_SDHC_ROMS` enables native MEMORY application round trips on
local checksum-valid SH4A SD ROMs or archive prefixes (prefix fixtures must
support the original initialization and diagnostic EXIT flow). Both an owned
2.05 full ROM and the reconstructed 2.09 test prefix passed 4 GiB file-backed
FAT32 card detection, native copy into internal storage, cold restart, and
native copy onto a separate writable card. The 8193-byte payload and both FAT
copies are checked by an independent sector reader. The source card and
input ROM remain byte-identical; boot and OS regions of the guest flash are
unchanged. These tests exercise the normal compatibility NOR backend. They
do **not** qualify arbitrary SD ROMs, SH7305 DMA or strict MMIO/NOR mode.

With the timed/strict NOR backend, both 2.05 and 2.09 still report an original
SD driver's unexpected 32-bit write to flash offset `0xc`, after SD card
negotiation. The compatibility backend ignores the unrecognized command in
its idle state. The strict backend deliberately rejects it. No NOR command
validation was relaxed. The driver setup discrepancy remains under
investigation. Graph E native ON/OFF LED regressions were also rerun; they
were not evidence of examination-mode exit support at that checkpoint. See
`exam-off-timer-investigation.md` for subsequent native exit qualification.

### Strict NOR SD driver initialization trace

On the owned 2.05 image (full SHA-256 beginning `d1b3380c6b6df595`), the
strict-mode fault can be reproduced on a read-only 4 GiB SDHC card by entering
MEMORY and selecting SD. Fifteen SD commands have completed when the original
instruction at `0x802096f2` attempts a 32-bit store of `0x800000` to `0xc`.
The immediately preceding instructions load a pointer from ILRAM
`0xfd801d80` and add 12. A write watchpoint on that pointer records the
native instruction at `0x80207102` writing zero before any SD command.
The native source table at `0xfd801db4` also reads zero after boot; the
routine around `0x8020c6fe` contains initialization code for that table.
This local trace narrows the failure to the driver's context initialization,
not the sector-addressing protocol or a valid NOR command. Why the table
initialization is missing is not yet established. Do not initialize the
pointer by hand, relax flash command validation, or claim strict-mode SDHC
support on the basis of compatibility-mode success.

Follow-up differential tracing reproduced the same strict-mode write on the
owned 2.02 and 2.05 full images with both a 16 MiB SDSC and a 4 GiB SDHC card.
In each case the driver attempts to store its sector count at flash offset
`0xc` after fifteen SD commands, before the first sector read. The values
are `0x8000` and `0x800000`, respectively. The 2.02 store is at `0x8020825a`;
the 2.05 store is at `0x802096f2`. Thus this discrepancy is not specific to
SDHC addressing. The 2.05 table initialization routine near `0x8020c6fe`
was not reached during the traced boot and SD selection. That observation
alone does not establish why it is absent. Strict NOR still rejects the
unexpected write; neither a guest pointer fix nor a validation exception
has been introduced.

A further read-only breakpoint comparison on the owned 2.05 ROM used both
NOR backends and both card sizes. In all four cases boot reached the same
CPU state at 30 million model cycles. With breakpoints on the suspected
initializer and the store instruction, SD selection reached the store first.
For SDSC, both modes stopped at cycle 46403311; for SDHC, at 46403199.
All 16 CPU registers matched between the two backends for each card size,
and the table entry and driver context pointer remained zero, with 15 SD
commands and no sector reads or writes. No NOR command had been rejected at
that point. The timed backend is therefore not the source of a divergence
in this execution prefix. The missing context initialization (or the native
software's treatment of the write) remains unqualified on physical hardware.
The strict fault remains enabled; do not add a firmware-specific exception.

## SH4A high-LBA qualification and cache diagnostics

The owned 2.05 full ROM completed native SD-to-internal-storage transfers
from sparse 8, 16 and 32 GiB FAT32 cards. The 8193-byte file was placed in the
last usable clusters (starting at LBA 16777190, 33554400 and 67108832,
respectively), above the 32-bit byte-offset limit. The original MEMORY app
read the file; a separate cold boot exported the internal copy byte for byte.
The source media identity, input ROM and guest boot/OS region were unchanged.
The complementary native internal-storage-to-SD transfer now uses a fresh
writable sparse FAT32 card with all lower data clusters marked bad in both
FATs. The last 32 usable clusters are left free, so allocation cannot fall
back below the 32-bit byte-address limit. The original MEMORY application
writes the 8193-byte file at LBAs 16776958, 33553920 and 67107840 respectively.
Each case independently verifies the file bytes, the matching FAT copies,
the allocation chain, selected reserved entries and the observed native
CMD24/CMD25 high-LBA write. Firmware and input ROM stay unchanged. The native
allocator scans the FAT rather than immediately honoring the next-free hint;
the regression waits for a complete directory entry on an idle controller,
with bounded model-cycle batches and the existing 180-second CTest limit.

These are native high-LBA reads and writes in compatibility NOR mode, not
strict NOR or physical-controller qualification. Configure
`EMU98_TEST_SH4A_HIGH_LBA_ROM` with a suitable full owned SD-capable SH4A ROM
for the three opt-in regressions. No proprietary fixtures are distributed.

SD command history now retains the most recent 1024 commands instead of the
first 1024. Long FAT scans no longer hide the actual file reads. The existing
snapshot sequence encoding is unchanged; order and boundedness are tested.

At the strict-mode fault the original SH4A firmware has MMU translation off,
CCR.OCE set, CCR.WT clear and CCR.CB set. P0 therefore uses copy-back policy.
The emulator has no operand-cache data model, so a store that real hardware
can initially retain in a cache line is forwarded directly to the NOR bus.
Correct the ICI/OCI invalidate-command bits to read back as zero and report
copy-back context on a rejected untranslated copy-back store. This is register
semantics and diagnostics only, not operand-cache emulation. The rejection
is still enforced and the guest flash remains unchanged. The missing
context initialization and eventual write-back behavior remain open.

### Native read-after-write and isolated cache experiment

On the owned 2.05 ROM with a 4 GiB SDHC image, the store at `0x802096f2`
writes `0x00800000` to `0x0000000c`. The load at `0x802096fe` reads the
same address into R14. With compatibility NOR, which ignores the store,
R14 receives the original boot word `0xe710d21f` rather than the sector
count. Thus completing file transfers in compatibility mode does not prove
that the underlying driver context or cache behavior is correct.

An isolated research executable retained the stores to this flash-backed
line in a simplified untranslated copy-back cache. It assumed 32 KiB,
four ways and 32-byte lines, tracked ordinary access occupancy, and stopped
before dirty flash-line replacement or invalidation. The read returned
`0x00800000`, followed by more descriptor field stores and reads within
that line. At cycle 54176905, the experimental replacement policy selected
the dirty line at address zero while accessing `0x08028000`. The probe
stopped before any write-back to NOR. This is evidence for a further
cache/bus investigation, not qualification of the assumed cache geometry,
replacement policy, hardware write-back, DMA coherence or driver pointer
initialization. It is not part of the production emulator. The original
ROM was not modified; strict NOR continues to reject the unsupported store.
The disassembler now identifies PREF, OCBI, OCBP, OCBWB, MOVCA.L and ICBI
for tracing; these decoder changes do not implement cache execution.


### 0.2.1 follow-up: driver context and another 2.09 archive

On the owned 2.05 image the SD selection calls `0x802070c0` from
`0x8020837a`. Before the first SD command, the table entry at `0xfd801db4`
and the context pointer at `0xfd801d80` are zero. The initializer at
`0x8020c6fe`, which would populate that table, was not observed on the
traced boot/selection path. This does not establish why initialization is
missing; enabling or suppressing a cache write is not a verified fix.

A separate checksum-valid Graph 95 2.09 archive reached the native MEMORY
menu after first-start initialization and leaving the diagnostic screen.
That configuration exposed no SD menu and issued no SD commands. It is not
a positive SDHC fixture. The previous reconstructed 2.09 test sample and
this stock archive must not be conflated. Strict NOR remains unchanged.

### Controlled driver-initialization experiment (02.02 and 02.05)

The 02.05 selection routine copies the table entry at `0xfd801db4` into
`0xfd801d80`, the driver context pointer. The original initializer at
`0x8020c6fe` populates that entry with `0xfd801da4`. The equivalent 02.02
initializer is at `0x8020b266`. A static scan of five boot/OS images (02.02,
02.05 full and stock, and two 02.09 archives) found corresponding routines
but no direct branch or absolute literal reference to their entry addresses.
This does not rule out indirect calls or alternative initialization paths.

In a disposable research instance, at entry to the native SD power-on
routine (`0x8020a45c` on 02.05, `0x80208fc4` on 02.02), the probe executes
that ROM's unmodified initializer, returns to the interrupted entry, and
restores the caller's register state before resuming. No RAM pointer is
patched and no ROM or NOR command validation is changed. Invoking the
initializer after power-on instead is insufficient: it also invokes a
power-off path, preventing the subsequent transfer. This is an intervention
in an isolated experiment, not an automatic firmware-specific boot hook.

Both full ROMs, using either 16 MiB SDSC or 4 GiB SDHC, populated the table
and context with `0xfd801da4` and wrote the correct capacity (`0x8000` or
`0x800000` sectors) at `0xfd801db0`. The four cases delivered 58 or 2590
complete media sectors during native selection without strict NOR rejection.
For each full ROM, a separate 4 GiB experiment then copied an 8193-byte
file into internal storage, verified the file after a cold boot using the
independent storage export path, and copied it back to a fresh SD card in
a separate strict-NOR instance. Independent SD file streaming verified
all bytes, with 22 complete sectors written and no rejected NOR commands.
The read-only source media and boot/OS regions were unchanged. Each strict
instance used the explicit initializer intervention; the cold export used
compatibility NOR. These observations establish that the missing driver
context is causal for the failing path and that the existing SD/NOR
models can execute this transfer when the context is initialized. They do
not establish why normal startup omits the initializer or prove the
physical board's behavior. In particular, this is not qualification of
normal strict-NOR SD selection, the operand cache, or a firmware-specific
workaround for release. The normal strict-mode rejection remains enabled.

The SD read counter now counts complete 512-byte media sectors delivered
through the FIFO rather than sectors requested by a command. Interrupted
single- and multiple-block reads count only completed sectors; SCR reads
are excluded. Snapshot layout is unchanged, and continuation of a partial
read preserves the counter. Previously recorded totals in older snapshots
retain their historical request-count semantics.

### Native cold boot, ordinary wake and 02.09 differential trace

On the owned 02.05 full ROM, read/write watchpoints on the SDHI window and
its physical aliases recorded the same four relevant boot accesses with a
card present, an empty controller, or no attached controller: two writes at
`0xa4cf0020` and `0xa4cf0022`, followed by a read and write at `0xa405012a`.
The boot path invokes the native SD power-off routine, not the previously
identified context initializer. Write watchpoints on all four modeled
ILRAM mirrors of `0xfd801db4` found no table writes from cold reset through
SD selection. This does not exclude another hardware-dependent path on a
physical board.

Both owned 02.02 and 02.05 ROMs also entered deep standby with the native
SHIFT/OFF sequence and woke normally with AC/ON. The initializer breakpoint
and the four table watchpoints remained unhit through the wake and the
subsequent MEMORY selection. Both still attempted the same invalid flash
store in strict NOR. Ordinary wake is therefore not sufficient to establish
the missing context in this model.

The previously documented checksum-reconstructed local 02.09 SD archive
contains matching initializer and power-on routines at `0x8020e726` and
`0x8020c484`. After the original first-start initialization and EXIT flow,
its normal strict-mode SD selection reaches the store at `0x8020b71a`
with a zero context table and faults at flash offset `0xc`. Executing the
original initializer in an isolated probe at the power-on entry populates
`0xfd801db4` with `0xfd801da4`; the resumed native driver reports the correct
4 GiB sector count and delivers 2590 complete sectors without NOR rejects.
The probe checks the protected firmware region remains unchanged. This
extends the causal read-path experiment to a reconstructed test sample,
not qualification of a stock 02.09 archive or the normal strict-mode
initialization path. No firmware-specific initializer hook, RAM seeding,
cache write suppression or NOR exception is added to production.

For 0.2.1, normal compatibility NOR remains the supported path for these
verified SH4A SD transfers. Resolving the outstanding initialization issue
requires evidence of the native board/firmware startup path, rather than
another guessed write to the guest context. Do not infer physical behavior
from the isolated experiments.

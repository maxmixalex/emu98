# SH3 development checkpoint (not a feature-parity release)

Base: `47b20ff28de9654ac55cba9e546849c8a659bc75`; storage/MMU checkpoint
`85c71f6dc5592f1717a632cea297e81ca9bba2dd`. The three SH3 board
profiles are still experimental. This checkpoint qualifies specified stock
firmware and specific native paths, not all SH3 products or peripherals.

## Native storage and Add-ins

The AMD NOR Unlock Bypass sequence now supports repeated word programming,
command exit, busy state and snapshot restore. This fixes an actual SH3
storage driver incompatibility rather than substituting host-side filesystem
writes. Timed NOR is the default for SH3 images opened by the common factory.
The original firmware initializes its storage and writes its own file data.
The OFF path can legitimately modify the main-memory backup sector at
`0x250000..0x25ffff`; tests preserve Bootcode, OS, supplementary firmware and
file storage during OFF/ON rather than requiring every flash byte to match.

The Session uses original SH3 Bfile calls on a disposable exact-state fork.
It checks the native idle PC and stock boot/OS digests before writes, and
verifies every file and the catalog after an independent cold restart before
adopting that fork. Duplicate import and deletion of nonempty directories
must fail without changing the original snapshot. Read-only operations use
an independent cold copy; the observed allocation-table normalization in
`0x270000..0x27ffff` is allowed only for one-way bit clearing. Bfile calls must
not generate new exceptions, illegal opcodes or unexpected MMIO accesses.
Original Add-in demand TLB fills are legitimate and do not prohibit later
native storage operations. The dispatcher is not invoked on arbitrary
firmware or at an arbitrary running PC.

The SH3 MMU uses 32 sets/four ways, ASID, 1/4 KiB page sizes, tag/data array
registers, LDTLB and demand exceptions. It is separate from SH4A UTLB entries.
Snapshots preserve the guest mapping and verify consistency of the SH3 TLB
array and translation-enable flag. A synthetic G1A installed by the original
filesystem is loaded by the original menu, executes MOV #42,R0 through an
OS-serviced demand TLB miss and returns using the original PR/stack. A fork
of the running translated program must independently return; deletion after
native return must also work. This tests one short Add-in, not arbitrary
third-party G1A compatibility. Snapshots with active SH3 translation or new
NOR command states need this implementation or newer; older executables
cannot be assumed to restore them correctly.

## Native optimization and 3Pin LINK

The original Memory Manager's F5 Optimize path runs on a disposable live-state
transaction fork after releasing the native Bfile scratch allocation. The
stock main menu, Memory Manager, Complete screen and idle contexts are checked
before and after the operation, with a bounded wait and no input injection
while optimization runs. Every retained file and free-space count are verified
on an independent cold copy. This operation may change the active application
to MAIN MENU. It rejects unsupported/localized screen layouts rather than
blindly injecting keys. Eight original samples completed optimization; a
separate deleted-8-KiB-file probe reclaimed 8192 bytes on five of eight, with
three legitimately unchanged free-space counts. Native Bfile entry types for
G1A/G1E/G1L/G1N/G1M are admitted only with observed matching filename extensions.

SH3 SCIF2 now maps its own data/status offsets, nominal divide-by-16 bit-rate
model, 64-byte FIFOs, receive/idle/error status, and IPRE's SCIF2 interrupt
priority. The scheduler services the guest deadlines and native RXI/ERI/TXI
vectors. See the [gint register layout](https://github.com/Insoft-UK/gint/blob/main/include/gint/mpu/scif.h)
and [SH7705 hardware manual](https://manuals.plus/m/de2252ede8d75ecaa68197b0cc6f6bd110c9177e5a80109c95583bf50416ee14).
Nominal sampling, FIFO trigger levels, physical pin signaling and standby
clock gating remain behavioral approximations, not calibrated SH7337/SH7355
hardware measurements. Only the tested asynchronous modes are qualified.

Each `native-sh3-serial-N` test initializes a disposable archive copy, verifies
9600 8N2 receiver handshake, 115200 8E1 negotiation, a checksum-valid 174-byte
native device-info response and session close. Two original LINK applications
then exchange an 8193-byte G1L file, with zero dropped bytes, exact source and
cold receiver readback, immutable boot/OS and zero CPU/MMIO faults. No host
protocol responder participates in the pair transfer. The Qt virtual cable
picker permits both same-clock and mixed-clock peers, and the CLI factories
select verified stock SH3 profiles. A common elapsed-time scheduler advances
each CPU at its own modeled rate with persistent fractional cycle accounting.
The eight SH3 archives each complete an 8193-byte native LINK round trip via
a local SH4A 2.02 archive, with 115200-baud negotiation, zero wire drops,
no CPU exceptions or illegal instructions, immutable boot/OS, and exact
SH3 cold export. The SH4A sample still reports existing unmodeled MMIO.
Physical serial cables, complete SCIF electrical behavior and Qt interaction
remain unqualified.

## Qualified stock matrix and reproduction

The eight public archive prefixes, obtained separately from
`https://bible.planet-casio.com/common/casio/os_boot_setup/`, are padded with
0xff only in memory. No CASIO firmware or user storage data are redistributed.
The original OS additive checksum and immutable boot/OS identity are verified.

| Archive | Profile |
|---|---|
| `fx9860/os/2.00.bin` | SH7337 classic |
| `fx9860/os/2.01.bin` | SH7337 classic |
| `fx9860_au/os/2.01.bin` | SH7337 classic (AU) |
| `fx9860_slim/os/2.00.bin` | SH7337 Slim |
| `fx9860_g2/os/2.00.bin` | SH7355 GII |
| `fx9860_g2/os/2.01.bin` | SH7355 GII |
| `fx9860_g2/os/2.04.bin` | SH7355 GII |
| `fx9860_g2/os/2.08.bin` | SH7355 GII |

Configure `EMU98_TEST_SH3_MATRIX` with the semicolon-separated local archive
paths. `native-sh3-storage-N` tests exercise file/dir CRUD, rollback, exact
cold readback, native optimization, save/restore, GRAPH/TABLE LCD checks and
original Add-in entry/return. `native-sh3-serial-N` covers native LINK and
resource-file class readback. Set `EMU98_TEST_MIXED_SH4A_ARCHIVE` to the
local 2.02 SH4A archive identified in `docs/serial.md` to also register eight
`native-mixed-serial-N` tests. The existing `native-sh3-boot` test accepts the three 2.00
archives via `EMU98_TEST_SH3_CLASSIC`, `EMU98_TEST_SH3_GII` and
`EMU98_TEST_SH3_SLIM` and checks native arithmetic and power cycles.

```sh
cmake -S . -B build -DEMU98_QT=OFF -DEMU98_TEST_SH3_MATRIX='path1;path2;...'
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The common CLI/Qt image factory selects the tested board automatically.
Qt source changes add stock profile detection, corresponding skin hints and
storage access. Baseline 3031ac6 passed Windows and Linux Qt CI builds;
the new mixed-clock changes still require cross-platform build and GUI
regression. The SD commands remain disabled in the SH3 GUI; optimization
and virtual serial are admitted for qualification.

## Remaining feature-parity gates

- Connected SH7337/SH7355 USB controller, real Protocol 7 sessions, LINK and
  ROM Dumper on physical SH3 calculators.
- Native SD transfers for SD-equipped SH3 boards, physical serial validation
  and full SCIF behavior.
- Storage transactions outside qualified original idle/screens, including
  translated resource layouts.
- Broader original app/third-party Add-in regressions, non-stock firmware,
  other hardware variants and verified clock/cache behavior.
- Updated Qt builds, keyboard/skin/ROM loading, storage and virtual cable UI
  tests on all supported platforms; cross-platform CI and static analysis
  must be green.

Do not publish a feature-parity release until these gates are closed.

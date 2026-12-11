# SH3 development checkpoint (not a feature-parity release)

Base: `47b20ff28de9654ac55cba9e546849c8a659bc75`. The three SH3 board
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
cold readback, save/restore, GRAPH/TABLE LCD checks and original Add-in
entry/return. The existing `native-sh3-boot` test accepts the three 2.00
archives via `EMU98_TEST_SH3_CLASSIC`, `EMU98_TEST_SH3_GII` and
`EMU98_TEST_SH3_SLIM` and checks native arithmetic and power cycles.

```sh
cmake -S . -B build -DEMU98_QT=OFF -DEMU98_TEST_SH3_MATRIX='path1;path2;...'
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The common CLI/Qt image factory selects the tested board automatically.
Qt source changes add stock profile detection, corresponding skin hints and
storage access. They still require actual Qt builds and GUI regression.
Unsupported SD, serial and optimization commands are disabled in the GUI.

## Remaining feature-parity gates

- Connected SH7337/SH7355 USB controller, real Protocol 7 sessions, LINK and
  ROM Dumper on physical SH3 calculators.
- Native SD transfers for SD-equipped SH3 boards and serial cable behavior.
- Original storage optimization; live write requires a qualified idle context.
- Broader original app/third-party Add-in regressions, non-stock firmware,
  other hardware variants and verified clock/cache behavior.
- Qt build, keyboard/skin/ROM loading and storage UI tests on all supported
  platforms; Windows/macOS CI and native static analysis must be green.

Do not publish a feature-parity release until these gates are closed.

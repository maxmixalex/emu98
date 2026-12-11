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
It recognizes the actual native idle routine independent of its address or
firmware digest, checks the structural Bfile dispatcher, and verifies every
file and the catalog after an independent cold restart before
adopting that fork. Duplicate import and deletion of nonempty directories
must fail without changing the original snapshot. Read-only operations use
an independent cold copy; the observed allocation-table normalization in
`0x270000..0x27ffff` is allowed only for one-way bit clearing. Bfile calls must
not generate new exceptions, illegal opcodes or unexpected MMIO accesses.
Original Add-in demand TLB fills are legitimate and do not prohibit later
native storage operations. The dispatcher is not invoked at an arbitrary running PC or without a recognized ABI.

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
regression. SD commands are available for SH3 as for SH4A; the guest firmware determines
whether it exposes an SD application. Known ROM digests provide model hints
and regression fixture identities, not a general boot allowlist.

## SH3 SDHI and DMA checkpoint

The native SD controller at `0xa4550000` uses its SDHI FIFO and the SH3 DMAC
register bank at `0xa4000020..0xa4000060`, with request selectors in
DMARS0/1. The observed SH3 driver selects receive request `0xc2`, transmit
request `0xc1`, a fixed FIFO address and 16-bit transfers. The implementation
honors DME, CC_EXT_MODE, channel enables, transfer counts, address increments,
completion flags and DMTE interrupt priority. It performs functional DMA
service when the request and channel are armed; bus contention and exact
transfer timing are not modeled. Other request sources and transfer widths
are not implemented. DMA registers, RAM, and partially consumed SD blocks
are included in existing snapshots. Invalid RAM ranges report DMA address
errors instead of accessing unrelated MMIO.

All three tested SD-menu GII SH3 archive prefixes (2.00, 2.01, 2.04) passed
strict native MEMORY app SD-to-Flash and Flash-to-SD copies of an 8193-byte
file, verified independently through native cold Bfile readback and a host
FAT16 parser. The source card was read-only, the destination a file-backed
32 MiB RAW image. Restoring a card snapshot and importing a separate file into
internal Flash with a mounted card also passed; the source and destination
cards remained unchanged by the unrelated internal-storage transactions.
A local test variant of 2.00 changes a reserved footer byte and repairs its
additive checksum; this unlisted digest passes the same round trip. The
fixture modification is not part of any distributed ROM.

Classic and Slim archive probes execute the SD initialization commands but
do not expose a native SD menu in the tested firmware. The 2.08 sample also
has no SD menu. A 4 GiB SDHC probe on GII 2.04 did not reach a sector read;
no capacity-based firmware allowlist was added. Native SDHC, physical card
clock timing and additional board/OS combinations remain to be tested.

Use `-DEMU98_TEST_SH3_SD_MATRIX='path-to-gii-2.00;path-to-gii-2.01;path-to-gii-2.04'`
for the opt-in native FAT16 regression (including an unlisted digest variant
of the first fixture). `sh3-boot` tests DMA using a synthetic ROM, including
all four channels, partial transfers, snapshot restore, and address errors.
No ROM is distributed or sent to CI.

## SH7355 native USB checkpoint

The SH7355 word-oriented USB bank at `0xa4480000` now uses the common
pipe/FIFO controller; its PHY configuration remains board-specific. USBI
priority comes from SH3 IPRF, and USB interrupts are synchronized by the SH3
scheduler. SET_ADDRESS is handled by the device controller, and the read
status phase lets the firmware acknowledge completion after the status event.
The host validates the CASIO Protocol 7 USB interface and endpoint descriptors
instead of requiring byte-identical USB 1.1 descriptors. The model does not
implement USB host mode, and the transfer is in-process, not physical USB.

The controller is present from reset for the structurally identified SH7355
profile; no OS digest is required. Older states without USB can explicitly
initialize it using `usb-enable`. The native SH3 Bfile path remains available
while the cable is disconnected. Attached controllers and FIFO/Protocol 7
state use the existing snapshot representation.

Native GII SH3 archives 2.00, 2.01, 2.04 and 2.08, plus an unlisted local
2.00 footer variant, pass USB enumeration, directory and free-space queries,
8193-byte upload/download, attached snapshot restore, disconnect and independent
cold Bfile readback, with zero illegal instructions, exceptions or unknown
MMIO. The bootcode/OS bytes and input archives remain unchanged. A separate
SH7305 2.02 archive also passes the USB file round trip. The USB test uses
real guest LINK key presses (MENU, E, F4, F1, F2), not patched firmware.
Use `-DEMU98_TEST_SH3_USB_MATRIX='path-to-gii-2.00;path-to-gii-2.01;path-to-gii-2.04;path-to-gii-2.08'`
for opt-in native regressions. ROMs are not distributed.

## SH7337 native USB checkpoint

Classic, AU and Slim use the fixed-endpoint byte-register USB function module
at `0xa4480000`, distinct from SH7355. The model follows the SH7705 hardware
manual's USB chapter: 8-byte EP0 and EP3, double-buffered 64-byte EP1 OUT and
EP2 IN, FIFO ownership, packet commit/release, W0C event flags, endpoint stall,
and configurable USI0/USI1 routing. SET_ADDRESS and SET_CONFIGURATION use the
controller's automatic request handling; firmware supplies descriptor packets.
The host assembles the EP0 packets and performs the status phase even when the
firmware masks the status IRQ. Protocol 7 uses the same host as SH7355/SH7305.

Classic 2.00, classic 2.01, AU 2.01 and Slim 2.00 join the four GII SH3
archives in `EMU98_TEST_SH3_USB_MATRIX`. Each completes original LINK
enumeration, 8193-byte upload/download, attached snapshot restore, disconnect,
and independent cold Bfile readback under strict MMIO. No firmware digest is
required to instantiate either SH3 USB controller. Older detached snapshots
can reconstitute the controller's configuration latches. Synthetic tests cover
both bank directions, packet order, empty packets, NAK, stall, event clearing,
interrupt routing and multi-packet control IN.

This is a packet-level model. USB DMA requests, arbitrary control OUT data stages,
wire-level timing and physical ROM acquisition are not qualified by virtual
file transfers.

## Native ROM acquisition companion

The 00.06.0000 freestanding G1A uses CASIOWIN Comm_Open/Read/Send/Close,
so it shares the original USB driver rather than implementing two calculator
controllers in the add-in. The same 4 MiB capture and CRC32 framing is used
on SH7337, SH7355 and SH7305. Each logical frame is acknowledged, with the
last ACK gated on successful CRC and structural validation. The desktop
recognizes the new companion response through the standard DataTrans
interface and retains compatibility with legacy FF-Bulk. The installation
check uses the reported fx-9860 family and capacity, not CPU/firmware IDs.
No physical ROM capture, driver compatibility or cancellation is yet qualified.
See the companion README for the opt-in full guest execution test.

## Remaining feature-parity gates

- USB DMA and additional control transfers, and ROM Dumper/LINK on physical SH3
  calculators (virtual SH7337 and SH7355 Protocol 7 are verified).
- Additional native SD board/OS combinations and SDHC, physical serial
  validation and full SCIF behavior.
- Storage transaction support for genuinely different idle/ABI routines and
  translated optimization screen layouts.
- Broader original app/third-party Add-in regressions, non-stock firmware,
  other hardware variants and verified clock/cache behavior.
- Updated Qt builds, keyboard/skin/ROM loading, storage and virtual cable UI
  tests on all supported platforms; cross-platform CI and static analysis
  must be green.

Do not publish a feature-parity release until these gates are closed.

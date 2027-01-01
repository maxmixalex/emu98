# Persistent SD disk images

Direct attachments now use bounded sector I/O against an open host file. The
controller no longer loads the entire image or caps its nonzero contents at
128 MiB. Supported logical capacities are powers of two from 16 MiB to 32 GiB;
native SDHC transfers have now been verified on specific SH4A firmware using
compatibility NOR; other firmware/controller combinations remain experimental.

- **RAW `.img` is the canonical, platform-independent SD format.** Its bytes
  are the exact guest-visible sectors, with an MBR-partitioned FAT16 (SDSC) or
  FAT32 (SDHC) volume. `.bin`, `.raw`, `.dd` and extensionless RAW files are
  accepted for compatibility. Large new RAW images are sparse on supported
  host filesystems; conversion skips known zero ranges and coalesces nonzero
  4 KiB pages. Moving a sparse image with a tool that does not preserve holes
  can allocate its full logical capacity. On Windows, large sparse outputs
  require filesystem support (e.g. NTFS).
- `.vhd`: optional fixed VHD for Windows native disk mounting, with a validated
  512-byte footer, logical bounds excluding the footer, and direct sector
  writes. Creation reserves the full disk capacity. Dynamic/differencing VHD,
  VHDX, QCOW2, VMDK, VDI and DMG are not supported. Foreign extensions and known
  container signatures are rejected rather than treated as writable RAW.
- Direct write access modifies the named image. Drop an SD image onto a
  compatible calculator and select **Read-only** or **Read/write**. The
  storage tree marks read-only images. An empty temporary card must be
  exported to keep its contents. The CLI also supports isolated copies with
  `--sd-rw`.
- Read-only attachments protect the complete disk. Windows uses deny-read/write
  sharing; POSIX uses an exclusive advisory `flock` and checks file timestamps.
  These do not replace correct host unmounting. Never mount the same image in
  an OS and Emu98 simultaneously; an uncooperative POSIX mount can ignore locks.
- Eject is an idle, hot-plug operation. Complete sectors are flushed and
  the backing handle is released. Finish guest file operations before ejecting.
  Interrupted incomplete FIFO sectors are not committed; host I/O failures may
  still leave a partially written sector. This is not a journaled filesystem.
  If the controller detects a backing-media I/O error during FIFO transfer,
  it aborts that transfer, clears the data-ready flags, records an error and
  propagates the diagnostic. Previously completed sectors remain counted;
  a failed sector is not reported as complete. After an externally changed
  image is refused, eject it and check or replace it before reinsertion.
  This does not repair damage to the host image or guarantee rollback of a
  partial host write. POSIX regression tests exercise external truncation
  during a multiblock read and write, followed by successful eject/reinsert.
- V9 snapshots store the external media capacity, access mode, content identity
  (SHA-256 of a domain-separated ordered sequence of 1 MiB chunk hashes), and
  SDHI controller state including any partial write sector. No host path or disk
  bytes are embedded. Restore requires the exact attached external image, does
  not roll back disk bytes, and rejects an externally edited card. Initial hash
  cost scales with actual image contents; sparse holes are skipped on supported
  POSIX filesystems. Changed chunks are rehashed. V1–V8 remain readable.
- User-created session forks are refused with an external SD attached, to avoid
  two writers sharing one disk. Native internal-storage transactions use a
  disposable machine with SD writes blocked; the existing SD identity and
  sector-count gates still apply. SH3 GII 2.00, 2.01 and 2.04 pass native FAT16 round trips and internal Flash
  import while a file-backed SD image is mounted. See the
  [SH3 development checkpoint](sh3-parity-checkpoint.md). SH4A 2.05 and a checksum-valid reconstructed 2.09 test fixture pass native
  4 GiB FAT32 round trips with compatibility NOR. See the
  [SD checkpoint](sd-media-checkpoint.md) for remaining strict-NOR limits.

## Portable image exchange

The default desktop save and create format is RAW IMG on every platform. No
host filesystem driver or virtual disk library is required by Emu98 itself.
The guest never sees VHD metadata. The user must finish guest operations and
**eject the card from Emu98 before mounting it on the host, then unmount the
host filesystem and detach its virtual disk before reinsertion.**

### Windows

Windows Disk Management attaches VHD/VHDX, not generic writable RAW SD images.
For the simplest driver-free workflow on Windows, use an optional fixed VHD
through Tools > SD card > Create formatted SD card, or create from CLI:

    emu98-cli --create-sd-image 32 calculator-sd.vhd

Eject in Emu98, then use Windows Disk Management > Action > Attach VHD.
Copy files to the FAT partition. Use Disk Management > Detach VHD before
reinserting the image in Emu98. Never initialize or reformat the disk if the
existing partition already contains data. Windows VHD mounting itself has not
been qualified by this checkpoint; footer and FAT layout are locally tested.

### Linux

Use the normal loop-device stack for RAW IMG, for example on a desktop with
UDisks (substitute the loop device actually returned by the first command):

    udisksctl loop-setup --file calculator-sd.img
    udisksctl mount --block-device /dev/loopNp1
    # Copy files, then:
    udisksctl unmount --block-device /dev/loopNp1
    udisksctl loop-delete --block-device /dev/loopN

### macOS

Use the system disk-image tools for RAW IMG. For macOS versions with `hdiutil`:

    hdiutil attach -imagekey diskimage-class=CRawDiskImage calculator-sd.img
    # Copy files to the mounted FAT volume, then eject the returned disk:
    diskutil eject /dev/diskN

On versions with the newer `diskutil image` commands, use the equivalent image
attach and eject workflow. Platform mounting instructions are documented usage,
not a claim that the native mount tools have been tested on all three systems.

### Lossless conversion (no ROM required)

Choose **Storage and connectivity → SD card → Convert SD image**. The format
selector determines the output extension, even if a different suffix was
typed. Select an existing destination to confirm replacement. The desktop
writes a temporary image in the destination directory. Use the progress
indicator in the status bar to cancel. Only a verified image replaces the
destination. Creating a formatted card uses the same progress and cancellation
controls. During creation the calculator pauses until the card can be inserted.

The standalone CLI takes the format from the destination path.

    emu98-cli --convert-sd-image calculator-sd.img windows-card.vhd
    emu98-cli --sd-image-info windows-card.vhd
    emu98-cli --convert-sd-image windows-card.vhd updated-card.img

CLI conversion opens the source read-only and exclusively, creates a new output
(no overwrite), then reopens and verifies the logical capacity and complete
content identity. In a Windows exchange workflow, convert *after* detaching
VHD so that PC changes are included, and mount `updated-card.img` in Emu98.
The original RAW and VHD are independent files, not synchronized aliases.
If final verification fails, the output may remain and must not be used.
Large, dense conversions or filesystems without hole-query support can take
considerable time. The desktop conversion currently runs synchronously.

References: [QEMU raw disk format](https://www.qemu.org/docs/master/system/images.html),
[Windows VHD management](https://learn.microsoft.com/en-us/windows-server/storage/disk-management/manage-virtual-hard-disks),
[UDisks CLI](https://man.archlinux.org/man/udisksctl.1),
[macOS hdiutil](https://keith.github.io/xcode-man-pages/hdiutil.1.html).

## CLI / Agent

    emu98-cli --create-sd-image 4096 calculator-sd.img

Use the Python SDK for a persistent session. This example attaches a writable
image, flushes it and detaches it before the session closes.

```python
from emu98_agent import Calculator

with Calculator("ROM.bin", timed_nor=True,
                sd_file="calculator-sd.img", sd_file_writable=True) as calc:
    calc.call("sd.flush", {})
    calc.call("sd.eject", {})
```

The default `sd_file_writable=False` opens the file read-only. The corresponding
CLI options are `--sd-file` and `--sd-file-ro`. See the [Agent API](agent-api.md)
for `sd.insert` and `sd.export`.

## Desktop directory inspection

Storage Manager Refresh now also reads an inserted card's FAT16/FAT32 directory
structure on the session owner thread. It handles primary MBR FAT partitions
and unpartitioned 512-byte-sector FAT volumes, subdirectories, valid long-name
entries and zero-length files. RAW, fixed VHD, dense and sparse media share the
same read-only sector interface. A failed internal Flash catalog does not hide
an otherwise readable SD catalog. The list reflects the last refresh; file
export and writable-media editing are described below. Directory cycles,
out-of-range clusters and excessive
browser work are reported without altering the card. OEM short names outside
ASCII are shown byte-wise unless a valid long-name entry is available.

## Export files in the desktop storage panel

After refreshing storage, select a file beneath the SD card and choose Export.
The worker resolves the current FAT16/FAT32 path and streams its payload in
cluster-sized chunks with byte progress and cancellation. Empty files, long
filenames, nested directories and fragmented chains are supported. Export is
read-only regardless of the attachment mode; the destination is staged beside
the requested path and is not published on cancellation or a malformed chain.
Confirm replacement in the file picker for a single file. Directory and
multi-file exports use a new directory. SD export does not depend on successful
internal Flash enumeration or guest filesystem syscalls.

## Edit files on writable SD cards

Select the SD volume or a folder as the import destination (selecting a file
chooses its parent). Import accepts multiple host files; Manage also provides
New folder, Rename and Delete. Renaming directories preserves their contents;
deleting directories requires them to be empty. Existing filenames are not
silently overwritten. Read-only attachments remain read-only. The editor
supports FAT16/FAT32, VFAT long names, short aliases and directory expansion.

A successful SD edit preserves the running calculator and simulates a physical
card removal and reinsertion. Close guest SD file operations before confirming;
reopen the guest file browser to let its driver detect and initialize the card.
Edits stage changed sectors,
check allocation chains and mirrored FAT entries, and honor cancellation before
commit. A failed batch does not publish partial edits. File-backed RAW/VHD writes
are flushed and read back; recoverable host I/O errors trigger sector rollback.
There is no crash-persistent journal: a process/host power loss during commit or
an unrecoverable disk failure can require filesystem recovery. Large imports
currently require memory proportional to the imported payload and changed sectors,
not the full card capacity. Export remains streamed and read-only.

The same editor is available without a ROM for detached images:

```sh
emu98-cli --sd-edit card.img mkdir DATA
emu98-cli --sd-edit card.img import file.g1m DATA/FILE.G1M
emu98-cli --sd-edit card.img rename DATA/FILE.G1M FILE2.G1M
emu98-cli --sd-edit card.img delete DATA/FILE2.G1M
```

Paths use forward-slash-separated FAT names. The image must not be attached to
another emulator or mounted by the host. This does not change the native OS's
supported card types or capacities.


## Mounting an inserted card

Choose **Storage and connectivity → SD card → Mount SD card to system** or
right-click the inserted card in Storage. Emu98 pauses the calculator and
stages the logical media in a temporary fixed VHD. Allow enough free space for
the capacity of the card. Windows attaches the volume automatically. On other
systems mount the indicated file with the operating system and unmount it
before returning to Emu98.

Close files on the volume and choose **Apply and unmount** or **Discard
changes**. The original disk must still match the staged source. On apply,
Emu98 checks the detached FAT volume and writes the changed sectors to the
inserted card. Read-only cards never accept changes. No separate conversion
or manual ejection is needed.

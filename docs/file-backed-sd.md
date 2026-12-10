# Persistent SD disk images

Direct attachments now use bounded sector I/O against an open host file. The
controller no longer loads the entire image or caps its nonzero contents at
128 MiB. Supported logical capacities are powers of two from 16 MiB to 32 GiB;
actual firmware/controller support for SDHC is still an experimental model.

- `.img` / `.bin`: raw MBR-partitioned FAT16 (SDSC) or FAT32 (SDHC) media.
  Large newly formatted raw images are sparse where supported by the host.
- `.vhd`: fixed VHD, including creation, validated 512-byte footer, logical
  bounds excluding the footer, and direct sector writes. Creating a fixed VHD
  writes the full capacity to disk. Dynamic/differencing VHD and VHDX are refused.
- Explicit direct read-write attachments modify the named file. The old
  `--sd-rw` and desktop **Insert SD image as a copy** remain isolated alternatives.
- Read-only attachments protect the complete disk. Windows uses deny-read/write
  sharing; POSIX uses an exclusive advisory `flock` and checks file timestamps.
  These do not replace correct host unmounting. Never mount the same image in
  an OS and Emu98 simultaneously; an uncooperative POSIX mount can ignore locks.
- Eject is an idle, cold-restart operation. Complete sectors are flushed and
  the backing handle is released. Finish guest file operations before ejecting.
  Interrupted incomplete FIFO sectors are not committed; host I/O failures may
  still leave a partially written sector. This is not a journaled filesystem.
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
  sector-count gates still apply. Their compatibility with owned ROMs needs
  independent native regression.

## Windows file exchange

Create a fixed VHD through Tools > SD card > Create formatted SD card and choose
VHD, or create from CLI:

    emu98-cli --create-sd-image 32 calculator-sd.vhd

Eject in Emu98, then use Windows Disk Management > Action > Attach VHD.
Copy files to the FAT partition. Use Disk Management > Detach VHD before
reinserting the image in Emu98. Never initialize or reformat the disk if the
existing partition already contains data. Windows VHD mounting itself has not
been qualified by this checkpoint; footer and FAT layout are locally tested.
On Linux, use a disk-image mounting tool for RAW or fixed VHD; unmount first.

## CLI / Agent

    emu98-cli --create-sd-image 4096 calculator-sd.img
    emu98-cli ROM.bin --sd-file calculator-sd.img --replay -
    sd-flush
    sd-eject
    sd-insert "calculator-sd.img"
    sd-save "export.img"

`--sd-file-ro` and `sd-insert-ro` request an exclusive read-only attachment.
`--sd` / `--sd-rw` continue to select the previous copy-backed mode. Agent
methods `sd.insert` (path, optional writable boolean; default false),
`sd.eject`, `sd.flush`, and `sd.export` (path) use the same operations.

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

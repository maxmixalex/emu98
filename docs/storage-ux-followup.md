# Storage responsiveness and compatibility follow-up

The Windows warning-as-error build was blocked by a lambda parameter named
`data` hiding the QWidget member. Rename the parameter, not the compiler rule.
GUI visibility events on the disassembly dock previously issued synchronous
worker reads while storage transactions were in flight. Guard the debug,
refresh, key and execution entry points while the storage/import worker owns
its session. Test raising the dock during the async catalog request.

Storage edits report preparation, editing and verification. Check for
cancellation during USB setup and teardown, verification, and SH3 native
syscall execution. A cancelled fork is discarded before the live session is replaced.
Recognizable SH4A flash layout and actual native protocol/transaction checks,
not an exact known firmware digest, determine native storage compatibility.
The separately experimental offline Bfile backend retains its documented ABI
restrictions. An unrecognized screen or unexpected CPU/NOR/media state still
fails the operation; no direct host flash compaction is used.

Local SH4A archive OS 2.02 (initialized on a disposable virtual Flash) passed
two consecutive generic imports, deletion, cancelled optimization before
commit with byte-identical snapshot, and a second optimization preserving an
8193-byte file. Free bytes increased from 1497552 to 1499120. SH3 GII 2.00
passed native storage CRUD, rollback, cold readback, snapshots, G1A, GRAPH and
TABLE. These are local emulator tests, not physical hardware tests.

## Optimization verification cost on populated SH4A media

The populated owned 2.05 flash (including the existing large files and encoded
names) exceeded the unchanged 180-second `native-storage-next-205` CTest
limit. A direct run completed successfully after more than 219 seconds: this
was excessive native transfer work, not a deadlock or corrupt result.

### Verification after writing

Normal file operations no longer start a second calculator just to verify
persistence. The test suite still reboots from the saved flash and compares
file contents. A running transaction is adopted only after its checks pass.

- SH3 reopens the native storage interface after close and compares the
  catalog and file contents.
- SH4 GII checks the allocation table, catalog and payloads in the resulting
  flash after LINK closes. A layout the parser cannot verify goes through
  an independent boot and Protocol 7 readback. Rename checks the destination
  before removing the source.
- USB disk edits read back changed sectors with a fresh cache and re-enumerate
  FAT before safe removal. Raw mounts still compare the complete volume.
  A file transaction can take ownership of an existing private USB connection
  only when the complete original snapshot is unchanged.

Firmware, fault and SD checks still run. Cancellation discards the private
copy, even during verification. No guest timeout or CTest limit was increased.

### Earlier measurements

On the same populated 2.05 image, the revised full regression reached the
cancelled-operation snapshot check at 67.3 seconds and completed the actual
cold-verified optimization at 162.1 seconds, then read back the surviving
8193-byte file successfully. Native free space grew from 708736 to 718496
bytes. The separate SH3 GII 2.04 native CRUD, rollback, optimization, cold
readback, snapshot and application tests also passed. Wall-clock measurements
are local observations and depend on CPU load; they are not hard performance
guarantees. Aggregate phase timings are printed without private catalog names.

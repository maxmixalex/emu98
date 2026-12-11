# Storage responsiveness and compatibility follow-up

The Windows warning-as-error build was blocked by a lambda parameter named
`data` hiding the QWidget member. Rename the parameter, not the compiler rule.
GUI visibility events on the disassembly dock previously issued synchronous
worker reads while storage transactions were in flight. Guard the debug,
refresh, key and execution entry points while the storage/import worker owns
its session. Test raising the dock during the async catalog request.

Storage edits now report preparation, editing and cold-boot verification;
check cancellation during USB setup/teardown, cold boot and SH3 native syscall
execution. A cancelled fork is discarded before the live session is replaced.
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

# Platform validation — 0.2 development

## CPU execution boundary

`Sh4Executor<Port>` implements integer instruction execution, branch delay slots,
register bank changes, trap/exception entry, and address-fault recovery. It
operates on `CpuState` and `CpuPipeline`, and the concrete CPU port provides
fetch, read/write, TLB fill, translation status and fault-register reporting.
The implementation has no dependency on `Machine`, physical memory mapping,
Qt or a particular peripheral. Compile-time specialization avoids virtual
calls on the interpreter hot path. Machine remains responsible for interrupt
arbitration, model-clock scheduling, idle progression and peripheral events.

The CPU checkpoint is copied only on the translated path. Untranslated
execution no longer initializes an unused checkpoint each cycle. Snapshot
serialization preserves the prior field order, including delay-slot state;
no new save-state version was introduced by this refactor. SH4A-specific
exception semantics are intentionally kept in this executor. A future SH3
executor must implement its own verified architecture-specific behavior.

`cpu-semantics` links only `tests/cpu.cpp` and `core/cpu.cpp` with the template
implementation. Its independent flat test port validates arithmetic, flags,
loads/stores, bank switching, branches, exception return and injected MMU
faults. This is a representative instruction-semantic test suite, not an
exhaustive SuperH ISA validation or a cycle-accurate CPU model.

## Local regression evidence

On the reference 2.05 image, all seven compatibility-mode LCD hashes and all six
supported timed-NOR LCD hashes matched the archived baseline. Both 25,000,000
model-cycle boot snapshots matched the preceding build byte-for-byte, including
CPU, RAM, device state and the unchanged format. The original ROM digest was
unchanged. Roadstar remains an explicitly unsupported strict-NOR workload.

A five-run median using GCC 14 Release builds on the same Linux host measured:

| Workload | b01f99c | Static CPU port + hot-path change |
| --- | ---: | ---: |
| Synthetic integer loop (25M model cycles) | 35.46 M cycles/s | 76.20 M cycles/s |
| Owned 2.05 startup (25M model cycles) | 69.47 M cycles/s | 154.35 M cycles/s |

These are host-specific benchmark observations from sequential samples, not
hardware cycle accuracy or a general throughput guarantee. The original
model-cycle and delayed-branch accounting are unchanged.

## Thread ownership

`runtime` tests two independent machines, execution/pause barriers, ordered
commands, fault recovery and immutable observation copies. Four concurrent
host clients each issue 128 commands while another host thread observes state.
A nested command from an owner thread is rejected instead of waiting on an
owner queue. Callbacks must return owned values; views into guest memory are
not a supported return type. ThreadSanitizer runs this test independently of
ASan/UBSan and repeats it five times. These tests do not establish freedom from
all races in every frontend or on real hardware.

## Compatibility boundaries

| Area | Verified scope | Not established |
| --- | --- | --- |
| Machine | One owned SH7305 4 MiB CASIOWIN 2.05 baseline | Other models, PCB revisions, SH3 and GIII |
| CPU / MMU | Standalone selected instruction and TLB tests; native regression | Full ISA, DSP, cache and hardware timing |
| NOR | Deterministic synthetic timed x16 model | Physical chip timing or hardware power-cut outcomes; strict Roadstar workload |
| USB | Virtual native OS P7 read/write and active-session snapshot | Complete updater, real-device USB driver |
| SD | Read-only SDSC sector transfer and mid-transfer snapshot | Native FAT mount, writes, DMA |
| Storage | Bounded native virtual P7 import/browse/export and file management | General OS ABI, arbitrary guest file formats |
| Desktop | Synthetic Qt interaction, skin and session tests | Full interactive native-ROM GUI verification on every host |
| Agent | Local JSON Lines, SDK and deterministic replay | Public network server, stable C ABI or MCP server |

ROM-dependent tests remain local; public CI runs only synthetic fixtures. No
firmware, guest file content or user snapshots are distributed. See
[migration evidence](migration-status.md) for the historical 0.1 baseline and
[save states](snapshot.md) for current format and peripheral limits.

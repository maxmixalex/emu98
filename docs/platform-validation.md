# Platform validation — 0.2.1 candidate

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
exception semantics are intentionally kept in this executor. The later SH3
profiles have architecture-specific behavior validated separately in
[the SH3 checkpoint](sh3-parity-checkpoint.md).

`cpu-semantics` links only `tests/cpu.cpp` and `core/cpu.cpp` with the template
implementation. Its independent flat test port validates arithmetic, flags,
loads/stores, bank switching, branches, exception return and injected MMU
faults. This is a representative instruction-semantic test suite, not an
exhaustive SuperH ISA validation or a cycle-accurate CPU model.

## Local regression evidence

The reference 2.05 SDK regression checks seven LCD frames over 544 million cycles in
both compatibility and timed NOR modes. The first sample captures the menu
at 40 million cycles with a full battery. The owned-ROM snapshot test
retains the one-bar frame as a separate assertion at ADC code 470. The other
six frame hashes are unchanged, including Roadstar. The timed run completed
two NOR program operations with zero rejected commands. The input ROM
digest was unchanged in both runs.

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

A 0.2.1 CI timeout exposed a runtime test that performed a full native USB
cold-read probe on a synthetic ROM with no native driver. Keep that refusal
and its unchanged-session assertion in the Session test. The runtime test
now uses a rejected empty export request to exercise the same owner exception
and publication path, checks the exact exception, and executes a subsequent
owner command. Phase markers aid failure diagnosis. With GCC 14 TSan locally,
the old test took 29.86 s; the revised five-repeat run completed in 12.39 s
(3.15/2.35/2.34/2.23/2.30 s), without changing the 30-second CTest timeout
or the sanitizer configuration. These are local measurements; candidate CI
must still pass.

## Compatibility boundaries

| Area | Verified scope | Not established |
| --- | --- | --- |
| Machine | SH7305 2.02/2.05; eight tested SH3 boot/OS pairs | Full SH3 parity, other PCB/OS combinations, GIII/OS 03.xx |
| CPU / MMU | Standalone selected instruction and TLB tests; native regression | Full ISA, DSP, cache and hardware timing |
| NOR | Deterministic synthetic timed x16 model | Physical chip timing or hardware power-cut outcomes |
| USB | Virtual native P7 read/write and snapshots on SH7305, SH7337, SH7355 | Complete updater, physical ROM acquisition and USB driver interoperability |
| SD | SH3 GII FAT16/DMA; SH4A 2.05 compatibility-NOR FAT32 read/write up to 32 GiB | Strict-NOR SH4A initialization, physical timing, other board/OS combinations |
| Storage | Bounded native virtual P7 import/browse/export and file management | General OS ABI, arbitrary guest file formats |
| Desktop | 35 built-in skins, synthetic Qt and selected native BASIC/ROM tests | Full interactive native-ROM GUI verification on every host; e98skin v5 deferred |
| Agent | Local JSON Lines, SDK and Lua 5.4 scripts | Public network server, stable C ABI or MCP server |

ROM-dependent tests remain local; public CI runs only synthetic fixtures. No
firmware, guest file content or user snapshots are distributed. See
[migration evidence](migration-status.md) for the historical 0.1 baseline and
[save states](snapshot.md) for current format and peripheral limits.

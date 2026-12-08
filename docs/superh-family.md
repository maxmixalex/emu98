# SuperH Family (0.3 development)

The stable 0.2 machine remains the SH7305 profile. This development stage adds
hardware components before advertising new runnable profiles. A skin does not
select a processor, RAM geometry, or SD controller. A ROM size and CASIOWIN
signature do not establish compatibility with an individual hardware revision.

## SH3 reference MMU

`Sh3Mmu` models the documented SH7709S-class MMU independently of `Machine`,
`Sh4Mmu`, and frontend code. It implements the five MMU registers at the SH3
addresses, four ways by 32 sets, VPN index/ASID XOR index, 1 and 4 KiB pages,
LDTLB replacement, permissions, shared pages, initial writes, TLB flush and
fault register updates. Misses and invalid-tag hits have different exception
vectors. The physical bus interface uses the same canonical P2 alias as SH4A.

The model intentionally rejects multiple simultaneous valid hits (undefined by
the hardware specification). Uninitialized tags are modeled deterministically
as non-matching; loaded invalid tags remain observable after a flush. Indexed
entries can be inspected/set by the component API. The P4 memory-mapped array
interface, CPU fault entry, cache, silicon-specific errata and MMU pipeline
hazards are not implemented by this milestone. The 128-entry geometry is a
reference implementation, not an assertion about every SH7337/SH7355 revision.

The `sh3-reference-mmu` test links only the independent component. No ROM is
required. It verifies all privilege/read/write combinations, two page sizes,
ASIDs, shared pages, supervisor mode, collision replacement, flush and fault
metadata. The SH4A permission matrix is tested separately; the previous
privileged-write check incorrectly allowed writes to a PR=10 read-only page.
The fix preserves existing state formats and is covered by the ROM tests.

## Integration gates

- Identify full, owned SH7337/SH7355 flash dumps and document board-specific
  memory maps, register signatures and geometry. Do not infer a CPU from a
  product name or offer an unimplemented profile in `--profiles`.
- Adapt the shared integer interpreter to architecture-specific instruction
  legality, exception registers, alignment and reset behavior; test those
  paths independently before connecting devices.
- Implement the verified SH3 GPIO keyboard, INTC, timers, LCD and boot path;
  qualify each hardware/OS combination separately before registering it.
- Preserve existing SH4A save-state identity and all public interfaces.

## References

- Renesas, *SH7709S Group Hardware Manual*, REJ09B0081-0500, rev. 5.00,
  September 2003, sections 3.2–3.7 and 4.2:
  https://www.renesas.com/en/document/mah/sh7709s-group-hardware-manual
- gint hardware identifiers (calculator-family and processor distinctions):
  https://classpaddev.github.io/wiki/gint/reference/kernel/hardware/

No third-party implementation is imported. The hardware behavior is derived
from the manual; actual Casio SoC differences still require validation.

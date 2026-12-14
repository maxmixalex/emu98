# GIII development (dev/giii)

This branch separates third-generation products from the 02.xx release line.
It adds a research intake profile and physical appearance catalog, **not** a
runnable GIII machine. Existing SH3/SH4A execution and storage paths stay intact.

## Product matrix

| Product | Bundled appearance | USB | User program memory | Storage memory |
| --- | --- | --- | ---: | ---: |
| fx-9860GIII | `9860-giii` (silver) | yes | 62,000 B | 3 MB |
| fx-9750GIII | `9750-giii`, `9750-giii-white`, `9750-giii-pink` | yes | 62,000 B | 3 MB |
| Graph 35+E II | `graph35e-ii` | yes | 62,000 B | 3 MB |
| fx-7400GIII | `7400-giii` | no | 20,000 B | none |
| Graph 25+E II | `graph25e-ii` | no | 20,000 B | none |

CASIO lists the first three together in the OS update and emulator family.
The entry-level fx-7400GIII and Graph 25+E II are separate research targets.
A community Graph 25+E II teardown reports a 2 MiB EN29LV160C NOR and an
unpopulated USB connector; neither board is admitted by the 8 MiB intake.
All five are monochrome 128×64 calculators with a 3-pin connection. Case
finishes do not create new CPU or firmware profiles. The seven original v5
faceplates use a common 320 × 672 canvas (the 83.5 × 175.5 mm body proportions),
photo-referenced housing, recessed F-key strip, low contoured caps, faceted
rocker, per-model key legends, and named-key hit contours. French legends and
exam hardware are distinguished from international models; lower models do
not inherit unavailable template or undo legends. The vector paths for the
finite printed strings are derived from Liberation Sans/DejaVu Sans (with
Noto Sans fallback if needed), retained in `tools/giii_lettering.json` so no
font file or host font is required. Colors, subtle bevels, and exam-light
placement are visual estimates rather than measurements of physical units.
The cosmetic selection does not assert electrical keyboard compatibility.

## Read-only intake

`emu98-cli --profiles` reports `giii-sh4a-research` with
`execution_supported: false`, an 8 MiB image capacity and unqualified runtime
parameters set to zero. `--identify full.bin` accepts an 8 MiB image with a
sector-aligned `CASIOWIN` marker at 0x10000, 0x20000 or 0x30000, reports the full
SHA-256 and the observed offset. These offsets are provisional intake probes,
not verified GIII boot or OS boundaries. An expanded old image may also match
this candidate shape. No model, OS revision, checksum, boot hash or physical
board is inferred from the marker or a filename. Unknown 8 MiB layouts remain
unrecognized. The normal Machine constructor and CLI execution entry reject
research-only profiles; existing ROM capture framing stays 4 MiB-only. No
GIII image is staged through GII Protocol 7 or Bfile import.

## NOR device geometry

The Graph 35+E II teardown identifies S29GL064S70TFI04. The Spansion
S29GL064S data sheet (revision 02, pp. 3 and 17) identifies option 04 as
bottom boot: 8 MiB total, eight 8 KiB sectors at the bottom followed by
127 64 KiB sectors. The 256-byte write buffer and actual board protection
levels and timings still need qualification.

The shared timed NOR model now accepts explicit CFI geometry for 4 or 8 MiB
and checks the backing array capacity. Both capacities are tested with uniform,
top-boot, and bottom-boot synthetic layouts. The machine selects its own
capacity; the legacy 4 MiB default is unchanged and no default 8 MiB
identification is fabricated. This is a device-level capability, not a
runnable GIII machine or a captured chip-ID/CFI record.

## Display and clock evidence

The 2019 Graph 35+E II board report and independent gint/monochromelib
compatibility reports distinguish the newer monochrome LCD from the previous
T6K11-derived controller. The 128x64 framebuffer and select/data MMIO
apertures are shared, but row setup and data register semantics differ.
The current Machine accepts both command subsets in one handler; this is
not evidence that the two controllers are interchangeable. The next device
qualification must separate the controller dialects and validate command,
readback, address increment, display-enable and DMA behavior without using
an OS-specific shortcut.

The same early hardware report suggests SH7305 at roughly 58-59 MHz by
default, with a revised RAM allocation and different filesystem. These are
board observations, not a verified reset clock or physical memory map.
Do not set the GIII model's execution parameters from those reports alone.

## Hardware qualification sequence

- Collect lawfully obtained full dumps, read-only metadata, and hardware
  observations for the supported retail models; determine actual reset,
  bootcode/OS boundaries, mapping, and flash erase geometry before enabling
  execution. Graph 35+E II teardown reports a SH7305-family board with
  S29GL064S70TFI04 (8 MiB, bottom boot sectors). This is not proof of all variants.
- Implement and test the GIII NOR geometry and LCD command differences in
  board/device modules, then qualify input, timer, power and exam behavior.
- Investigate USB mass-storage/Fugue independently of the existing 02.xx
  Protocol 7 filesystem. Do not assume a shared on-flash filesystem or patch
  an OS to work around hardware gaps. Validate against native files and
  snapshots before enabling write operations.
- Qualify each verified board using real stock firmware and cross-model
  regression. 7400 and Graph 25+E II require separate intake and hardware evidence.

## Sources

- CASIO [international download catalog](https://edu.casio.com/intl/support/downloads/)
  and [official emulator family](https://edu.casio.com/intl/software/emulators/product/fxmgr_plus/).
- CASIO [fx-9860GIII](https://www.casio.com/intl/scientific-calculators/product.FX-9860GIII/),
  [fx-9750GIII black](https://www.casio.com/us/scientific-calculators/product.FX-9750GIII/),
  [white](https://www.casio.com/us/scientific-calculators/product.FX-9750GIII-WE/),
  [Sakura Pink](https://www.casio.com/us/scientific-calculators/product.FX-9750GIII-PK/),
  [Graph 35+E II](https://www.casio.com/fr/scientific-calculators/product.GRAPH35PLUSEII/),
  [fx-7400GIII](https://www.casio.com/intl/scientific-calculators/product.FX-7400GIII/),
  [Graph 25+E II](https://www.casio.com/fr/scientific-calculators/product.GRAPH25PLUSEII/).
- CASIO [hardware manual](https://www.casio.com/content/dam/casio/global/support/manuals/calculators/pdf/004-en/f/fx-9860GIII_9750GIII_7400GIII_Hard_EN.pdf)
  (key layout, port and dimensions); [MyCalcs variants](https://my.calcs.quest/variants)
  (secondary cosmetic reference).
- Community [Graph 35+E II teardown](https://www.planet-casio.com/Fr/forums/topic15677-1-tournee-pedagogique-2019-ou-la-graph-35e-ii-prend-lair.html)
  and [gint filesystem notes](https://classpaddev.github.io/wiki/gint/reference/kernel/bfile/).

- Spansion [S29GL064S data sheet, rev. 02](https://www.mouser.com/datasheet/2/100/Spansion_S29GL064S_00-1161305.pdf) (sector geometry and ordering code, pp. 3, 17).
- Planete Casio [GIII LCD driver compatibility discussion](https://www.planet-casio.com/Fr/forums/topic16862-1-outil-pour-rendre-compatible-un-add-in-graph-35-e-ii.html) and cnCalc [ML9801A/T6K73 compatibility discussion](https://www.cncalc.org/forum.php?mod=viewthread&tid=25560) (community LCD observations).

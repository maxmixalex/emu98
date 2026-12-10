# Graph E LED and SD coexistence checkpoint

Base: `79ac842`. The new board descriptors `801A` / `801B` (Graph 35+E)
select Q0 low; `802A` (Graph 75+E) selects its visual skin, while the
historical generic GII Q0-high behavior remains. Skin selection cannot
change board straps. The descriptors must carry the expected `CASIOABS`
marker and regional/type fields; mutable storage and filename are ignored.

## Native exam indicator

Read-only public archive sources (not bundled):
`https://bible.planet-casio.com/common/casio/os_boot_setup/g35e/os/2.05.bin`,
`g35e/os/2.10.bin` and `g75e/os/2.05.bin` relative to the same root.
The 0x270000-byte prefixes are padded with an erased tail only for disposable
emulation. The firmware and Bootcode are not modified or bypassed.

The original diagnostic LED TEST changes brightness using the Cmod external
clock setting (16-bit `0xA44C0000`) and gate (8-bit `0xA44C0020`). Native exam
mode repeatedly performs gate 0, setting 0xc003, gate 1. Native Graph 35+E
2.05 and 2.10 replays observed four pulses each, approximately 60.3 million
modeled cycles apart. The visible one-shot envelope is provisionally 100 ms;
its electrical duration and brightness transfer function are not measured.
The frontend reads the core level; it does not generate its own periodic
animation or infer exam state from LCD pixels. Save states preserve the
pulse deadline in guest cycles; pause therefore freezes that phase.
Graph75+E register mapping and full powered-off retention are not qualified.
The archived Graph75 prefix reaches native storage initialization/diagnostics,
not a verified complete exam session. Graph25+E is not qualified either.

Opt-in local GUI regression (with an existing output directory and a
compatible disposable archive composition):

    QT_QPA_PLATFORM=offscreen emu98-qt --self-test-exam-led /path/to/full-graph35e.bin /path/to/frames

The test invokes native input and checks the core-driven LED transitions,
actual frontend screenshots, and absence of CPU exceptions or illegal
instructions. Separate core replay checks also verify unchanged Bootcode/OS
and preservation of an active pulse across a snapshot. No live physical
calculator is modified. The Graph35 skin is independently adjusted against
frontal product images, including the pale bezel and white face/teal rail.

## SD media

Supported SDSC sizes: 16, 32, 64, 128 MiB. Dynamic CSD and partition/FAT16
geometry are validated. CLI and GUI accept all four sizes. Writable snapshots
retain embedded media; read-only media remain hash-bound to an external image.
Internal native storage edits can run on a fork with an idle attached card.
The transaction must preserve SD bytes, write count and dirty/read-only flags;
if not, reject it without adopting the fork. The existing known-firmware
native USB and independent cold-verification gates remain in effect.

The opt-in `emu98-native-sd-storage-tests` test runs import, exact export and
deletion with writable and read-only 16 MiB cards on the owned regression ROM.
No private filenames or files are distributed. General SDHC/SDXC, SD DMA,
large capacity backing stores and additional native firmware admission remain
out of scope for this checkpoint.

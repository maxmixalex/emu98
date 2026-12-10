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

## Native Graph E follow-up (2026-12-10)

The LCD controller R0 DP bit now gates the visible display, without clearing
its retained RAM or changing the examination LED. The original Graph35 ROM
writes R0=0x0e on power-off and R0=0x0f on wake. The R0 latch uses the existing
snapshot register map, so V9 and older layouts remain readable; snapshots
without a captured R0 keep the historical enabled default until a guest write.
The Qt runtime, CLI and Agent capture visible output rather than raw LCD RAM.
No assertion is made about the unmodeled R0 bits or electrical reset timing.

Reproduce the bounded native regression with the two local 0x270000-byte 2.05
archive prefixes referenced above, without distributing the firmware:

    cmake -S . -B build -DEMU98_QT=OFF -DEMU98_TEST_GRAPH35E=/path/to/g35e-205.bin -DEMU98_TEST_GRAPH75E=/path/to/g75e-205.bin
    cmake --build build --target emu98-native-graph-e-tests
    ctest --test-dir build -R '^native-graph-e$' -V

The fixture verifies the exact archive SHA-256 and the stock additive OS
checksum, pads only a disposable in-memory image, and checks LCD frame hashes,
CPU fault counts and preservation of all flash through offset 0x250000 (exclusive).
Graph35 boots directly, evaluates 2+3=5, and enters its original examination
mode. Four native LED rises occur at model cycles 218843000, 279443000,
339743000 and 400043000. An exact snapshot fork during the first pulse
retains its level and independently advances to the expired state.
Graph75 starts with an optimization-interrupted prompt. The regression accepts
initialization only for the exact archive and verified prompt, then follows
its factory diagnostics and EXIT to the main menu. RUN-MAT evaluates 2+3=5.
The input archive is opened read-only and never overwritten.

**OFF follow-up (2026-12-10):** the earlier unsolicited display wake was
traced to the synthetic ADC event 0x560. The scheduler distinguishes the
native GII OFF standby register setting (0x20) from ordinary idle (0x80),
blocks ADC wake in deep standby, and retains modeled RTC and AC/ON wake.
Native Graph35 normal OFF and examination OFF now remain asleep with no
executed guest instructions over two modeled seconds; ordinary keys do not
wake normal OFF, and an exact snapshot fork wakes independently on AC/ON.
Graph35 examination mode produces four on-state pulses in the revised
sequence (286843000, 347143000, 407743000, 468043000 model cycles).

**Unqualified behavior:** no off-state examination LED pulse was observed.
Graph75's exam wake sequence still enters CY802A factory diagnostics, not
examination mode. Do not replace native power or examination behavior with
front-end animation, guessed board straps, or firmware patches. Graph25,
whole-machine SH3, electrical LED timing, SDHC in the original OS, and
physical calculator tests remain unqualified by this checkpoint.

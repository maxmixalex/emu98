# OFF examination indicator investigation

The Graph 35+E OS 2.05 experiment used the existing native firmware and
allowed an enabled ETMU3 (interrupt event 0x900) to wake deep standby.
Native red LED pulses appeared at cycles 573986000, 634886000 and
695286000. The LCD also became enabled by cycle 574486000 and the machine
failed to return to standby. The experimental scheduler change was not
admitted to production. The existing OFF behavior is retained; examination
LED activity while ON is supported, but full OFF-mode fidelity is not
qualified. Further work must model the standby wake source and return to
sleep, not force a host-generated LED waveform or suppress the LCD in UI.

Follow-up: permitting event 0x900 to enter the native interrupt handler during
SH4A standby with SR.BL set produced a real LED transition but also exposed an
ADC interrupt (0x560) and a subsequent LCD wake. Suspending pre-existing ADC
conversion deadlines during deep standby removed an immediate ADC event but
not the later LCD wake. Neither experimental scheduler change is included.
The observed native LED path is therefore useful evidence, not completed OFF
mode support.

## Native ON/OFF regression

The subsequent data-watchpoint investigation identified the original firmware's
ETMU3 wake and LED gate writes followed by a second SLEEP with STBCR 0x80.
An overly early idle-triggered ADC completion interrupted that sequence and
led to a normal LCD wake. The admitted model permits an active, interrupt-
enabled ETMU3 with its underflow flag set to wake deep standby. The background
ADC interval is now half a modeled second; software-triggered ADC timing is
unchanged. This is a functional timing approximation, not a measured hardware
conversion duration. It allows the original quarter-second timer sequence to
finish without modifying firmware, synthesizing the LED pattern in the host,
or overriding the LCD state.

The opt-in native test checks original Graph 35+E OS 2.05 and optionally 2.10
(`EMU98_TEST_GRAPH35E_210`), including six OFF red indicator rises over twelve
modeled seconds, dark LCD throughout, return to deep standby between pulses,
independent snapshot/fork completion, ordinary-key rejection and AC/ON wake.
Boot and OS bytes are checked unchanged. The fixture digest and screen hashes
identify the test inputs only; runtime behavior has no firmware hash gate.
## Graph 75+E factory identity fixture

The Graph 75+E OS 2.05 archive enters factory diagnostics on both normal wake
and examination-key wake. Varying the Port Q input changed its reported board
identifier but did not remove the diagnostics. Native instruction tracing
identified a bootcode identity-record check: the four eight-byte slots at
flash offsets 0xffd0–0xffef are erased in this archive. The original firmware
refuses to continue directly when no factory identity is present.

The regression retains the erased-identity diagnostic test, then initializes
only a disposable copy with an explicitly synthetic eight-byte test record.
No original file or executable instruction changes. The native examination
confirmation, main menu, red indicator while running, six OFF rises over 12
modeled seconds, dark LCD, deep-standby return, snapshot/fork, ordinary-key
rejection and AC/ON wake all pass with this fixture. The original erased
archive is not silently personalized in production. This establishes the
Graph 75+E peripheral path, not compatibility of every incomplete ROM dump.
Physical ADC/LED timing and other models remain unqualified.

## Native examination exit regression

The same three firmware fixtures now complete examination exit through both
existing virtual transports: a native USB Protocol 7 session and a two-machine
three-pin connection executing the original LINK applications. No firmware flag,
LED override, new host-side examination command or physical device is involved.
The native test checks the original exit confirmation and normal menu, restores
an original RUN-MAT variable from its pre-exam value of 73 (changed to 42 during
examination), and samples the LED for five modeled seconds after exit. The
three-pin regression also checks bidirectional traffic without dropped bytes,
the normal peer's variable, and unchanged boot and OS regions on both endpoints.
All six exit cases passed locally. The Graph 75+E test still uses the synthetic
identity fixture described above. Physical-device behavior and additional
firmware releases are not qualified by these tests.

## SH7305 idle trigger and awake code

[The GII SD probe](https://github.com/maxmixalex/emu98/blob/main/tools/giii-probe/README.md#sh7305-adc-readback)
distinguishes two conversion paths. The firmware programs CSR before
setting TR bit 15 and writing CR. Data and CSR read as zero during that
acquisition. The model retains the channel internally, retires CR when
the trigger is cancelled or completed, and samples the input on completion.
These internal transitions are inferred from externally visible reads.

Only ordinary SLEEP with the ADC module clock enabled consumes the nominal
half-second budget. Executing guest code, waiting on the bus and deep
standby do not consume it. A software start via CSR bit 13 still completes
while the CPU runs. V16 snapshots encode the remaining idle budget as a
projected CPU deadline when clocked and a duration when gated. Legacy
idle-clock deadlines are converted on load.

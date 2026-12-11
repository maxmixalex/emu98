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

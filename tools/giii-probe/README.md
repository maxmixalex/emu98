# Native GIII storage lifecycle probe

This freestanding original Add-in exercises the resident OS's BFile API rather than host-side storage injection. Build with `./build.sh`; `CROSS` can select a SuperH toolchain prefix (see the script). The resulting `E98PROBE.G1A` is not committed. Install it into a disposable emulator flash using ordinary MSC import. Enter the Add-in, press EXE to run the file test, and EXIT to return to the OS. The probe creates a new eight-byte `E98NAT.bin` containing `E98-GIII`, verifies its contents through BFile, and closes it. It refuses to overwrite an existing test file. The read-only exit path performs no file creation.

On Graph 35+E II OS 3.50 or 3.71, acknowledge any original diagnostic/confirmation screens after return, then reconnect USB. Verify that the file is exported byte-for-byte, import a second file, and cold restart to check both files persist. The original firmware and generated binaries are not included in this repository.

## Read-only Q inputs

The same build produces **E98Q.G1A**. Copy that file alone to the GIII
storage root by USB and eject normally. Open E98Q in the main menu. It
samples PQCR before and after PQDR and shows the raw hexadecimal values
and **Q2 Q1 Q0** from left to right. A question mark means that the pin
was outside input mode or its mode changed during the sample. EXE reads
again and EXIT returns. The executable has no file API calls and does
not write to GPIO. Record the exact model, OS version and screen values.
A reading from an emulator only verifies its configured inputs.

To run the optional OS 3.50 or 3.71 regression from the repository root, use

    python tests/native_giii_gpio.py build/emu98-cli stock.bin tools/giii-probe/build/E98Q.G1A

It starts with an erased unit record, imports E98Q through MSC, confirms
the OS registration, opens the first installed Add-in, refreshes the
reading, checks the LCD and debugger, and verifies USB export byte for byte.

## SH7305 hardware sample

Use `E98_HW_ONLY=1 ./build.sh` for **E98BUS.G1A** and **E98ADC.G1A**. Run it on
SH7305 hardware only. EXE resamples and EXIT returns. It reads CCR,
FRQCR, CS0WCR, CS3WCR, MSTPCR2, ADC channel 1 and 2 results, ADCSR,
PQCR and PQDR. It skips the ADC when the module is stopped.

The last row tests the visibility of two stores to one aligned word on
the add-in's own P1 stack. The comparison uses a volatile P2 alias and
32 NOPs after the second store. No cache maintenance or MMIO writes
are issued by the probe. "visible" describes this particular access
sequence. It does not establish write-buffer latency or DMA coherence.

## SH7305 ADC readback

E98ADC samples CH2, CSR, CR and TR before its first display (row 0).
Press EXE to capture immediately after GetKey returns (row 1) and then
after a further 32,768, 1,048,576 and 4,194,304 loop iterations (rows 2–4).
There are no OS calls between these four samples. The loops are not a
calibrated clock. EXE repeats the group and EXIT returns. A stopped ADC
is reported as GATED with the MSTPCR2 value. The probe performs no MMIO
writes. Use only on SH7305.

Observed on fx-9860GII SD OS 02.05.0201, with the same values on emu98
using channel 2 input code 567:

| Row | CH2 | CSR | CR | TR |
| --- | --- | --- | --- | --- |
| 0 | 8DC0 | 0042 | 0000 | 0000 |
| 1–4 | 0000 | 0000 | 01CF | 8000 |

CH2 depends on the battery. Zero during idle acquisition does not measure
the battery voltage. The [independent CG50 probe](https://hexbinoct.github.io/casio-cg50/peripherals/battery-adc/)
also found zero data and CSR, a readable CR/TR pair and a mirrored read
window. The measurements constrain what running software can observe.
They do not determine the time required in SLEEP.

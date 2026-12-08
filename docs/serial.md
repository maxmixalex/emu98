# Experimental SH7305 three-pin serial transport

This is the first SB-62 research milestone, not a physical cable bridge or a
fully supported machine feature. It is opt-in in the CLI replay interface and
is disabled in ordinary desktop and Agent sessions. The guest controls the
SCIF0 peripheral and implements Protocol 7; the host does not synthesize ACKs.

## Hardware evidence and model

- [SH7305 register map](https://www.casiopeia.net/forum/viewtopic.php?p=20684)
  identifies SCIF0 at `0xA4410000` and the register offsets used here.
- [SH7305 INTC](https://prizm.cemetech.net/Technical_Documentation/Peripherals/Interrupt_Controller/)
  identifies SCIF0's mask in IMR5. The owned 2.05 LINK app's MMIO trace confirms
  IPRG bits 15:12 and IMR5 bit 0; the combined event is `0xC00`.
- [Protocol 7 serial settings and flow](https://cahute.org/topics/protocols/seven/)
  describe initial 9600 8N2 operation and command 02 for changing parameters.
- The owned ROM configures SCSMR=9, SCBRR=11 initially, and later SCSMR=32
  with the negotiated 115200 baud rate. The virtual peripheral frequency of
  14.7456 MHz is a calibration consistent with the observed divisor and
  expected line rate, not a measurement of the physical oscillator or PLL.

SCIF0 implements a reference 16-byte RX and TX FIFO, baud-dependent frame
scheduling in machine cycles, a short-packet receive timeout, FIFO threshold
flags, reset, loopback, receive overrun and combined level-triggered IRQ.
Input and completed output queues are limited to 65536 bytes. It does not
model electrical levels, cable noise, parity/framing errors, exact shift
register timing, GPIO transceiver power, hardware flow control, DMA, or a
physical port. It is not cycle-accurate. Synchronous modes are rejected.

## CLI research interface

Use a full owned compatible flash backup and `--replay` (file or standard input).
`serial-enable` must precede any execution. Navigate LINK > CABL > 3PIN > RECV
using the ordinary guest key commands; `serial-status` reports the guest's
configured baud, mode, control and pending byte counts. `serial-rx HEX` queues
1..4096 bytes at the guest's configured frame rate. `serial-tx` drains completed
outgoing bytes as JSON hex. Incoming data are discarded when the receiver is
reset or disabled. Cold restart keeps the experimental device enabled but
clears all communication state. Snapshots and staged imports explicitly refuse
SCIF-enabled sessions until serial state serialization is implemented. The
ordinary GUI, Agent protocol and existing snapshot schemas are unchanged.

Local owned-ROM test `native-serial` validates the actual LINK app's initial
check ACK, a 115200 8E1 settings negotiation, a checksummed 174-byte extended
device-information ACK, termination ACK and return to idle, with no illegal
instructions or exceptions and unchanged input image digest. It never prints
the private device information. The public SCIF test uses synthetic media and
checks FIFO order, timing, overrun, loopback, mask/unmask, guest MMIO, IRQ
and snapshot boundaries. No ROM is included.

Full file transfer, calculator-to-calculator routing, physical COM/TTY
transport, and serial snapshots remain unverified or unimplemented. Do not
connect a raw RS-232 level adapter directly to a calculator's three-pin jack.

# Experimental SH7305 three-pin serial transport

This is an experimental SB-62 byte transport, not a physical cable bridge or a
fully supported machine feature. It is opt-in in the CLI replay interfaces and
serial-enabled desktop windows; ordinary desktop and Agent sessions remain unchanged. The guest controls the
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
SCIF-enabled sessions until serial state serialization is implemented. The ordinary
GUI workflow, Agent protocol and existing snapshot schemas are unchanged.

Local owned-ROM test `native-serial` validates the actual LINK app's initial
check ACK, a 115200 8E1 settings negotiation, a checksummed 174-byte extended
device-information ACK, termination ACK and return to idle, with no illegal
instructions or exceptions and unchanged input image digest. It never prints
the private device information. The public SCIF test uses synthetic media and
checks FIFO order, timing, overrun, loopback, mask/unmask, guest MMIO, IRQ
and snapshot boundaries. No ROM is included.

## Virtual cable between two native machines

```sh
emu98-cli --serial-pair sender.bin receiver.bin --replay link.txt
```

Both inputs must be owned full compatible flash images. Both machines use timed
NOR and have SCIF enabled before boot. Each is independent, even when the same
input path is supplied. The inputs are never written. `wait N` advances both
machines by up to 50 million model cycles per command. Prefix keys, `status`,
`serial-status`, `frame`, `shot`, `flash-save`, `storage-list` and `storage-export`
with `left` or `right`. A single-side `wait`, raw injection, snapshots, debugger,
and other unsupported commands are refused. Output paths must not already exist.
Save virtual flash only when guest writes have completed. The four counters
returned by each wait distinguish bytes queued at the peer and bytes dropped
because its receiver is disabled or in loopback. Receiver queue overflow is an
explicit fault. The counters do not certify physical framing or absence of RX
FIFO overruns. The 1024-cycle scheduling quantum and separate transmit/receive
frame delays are an approximation, not an electrical or bit-level simulation.

In the native regression, both original LINK apps enter 3Pin mode; the sender
selects the test file in Storage Memory and confirms transmission while the
receiver waits. The guest endpoints negotiate 115200 baud and exchange native
Protocol 7 packets. An independent native USB storage readback checks both
files byte-for-byte and verifies the receiver Bootcode and OS region did not
change. Only disposable copies are written. The public synthetic test checks
bidirectional FIFO ordering, bounded scheduling, disabled receiver drops and
invalid endpoint refusal. No private directory listings, device IDs, or ROM
are included in logs or source archives.

## Desktop virtual cable

Tools > 3Pin serial link > Open serial ROM opens an independent timed-NOR
serial-enabled window. New serial copy makes a cold-booted copy of the current
virtual flash, leaving the original window and its RAM untouched. Neither action
modifies the backup on disk. Serial mode must be enabled before the guest boots.

Open two serial windows in the same process, select Connect virtual cable and
choose the other window. Both pause on connection. Run/Pause on either controls
both endpoints using a common bounded scheduler (100% target; actual rate depends
on host speed). The status indicator reports connected/unplugged and a tooltip
shows directional queued and dropped byte counters. Use each native LINK app to
select 3Pin and send/receive normally. Disconnect leaves both windows paused,
clears undelivered external wire queues and preserves their guest state. Closing
or replacing a connected window disconnects the peer as well. After unplugging,
refresh the read-only Storage panel or export the virtual flash to a new file.
Do not unplug during a file write. Snapshots and staged imports remain disabled
in serial windows; reset and debugger stepping are disabled while linked. Open
a normal non-serial copy for those features. Independent speed selection is
unavailable while linked. Cross-process links are not supported.

`SerialRuntimeLink` runs the same lockstep pair engine as the CLI, which now uses
the linked runtime's manual advance path for deterministic native replay. Each
runtime command is serialized against the shared execution worker; neither
endpoint's autonomous scheduler can start until the cable is removed.

Physical COM/TTY transport, serial snapshots, Main Memory transfer, and arbitrary
firmware combinations remain unverified or unimplemented. Do not connect a raw RS-232 level adapter directly to a
calculator's three-pin jack. The virtual cable does not model mismatched serial
framing or line voltage. Direct FAT mounting is outside project scope.

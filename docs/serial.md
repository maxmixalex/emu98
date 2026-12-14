# Experimental SH7305 three-pin serial transport

This is an experimental SB-62 byte transport. The physical COM/TTY backend is
available through a separate real-time CLI; physical hardware is not yet validated. SCIF0 is always present in the SH4A machine.
External transports can be plugged and unplugged without rebooting. The guest controls the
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
- The SH4A SCIF clock follows the **applied** FRQCR P-clock. The owned ROM
  uses P1FC=3 (14.7456 MHz nominal) in LINK; at reset P1FC=2 gives twice
  that frequency. The same clock calculation applies to all SH4A images. Staged writes have no effect until
  KICK. MSTPCR0 bit 7 stops byte events while preserving queued guest work
  (the [SH7305 power register map](https://classpaddev.github.io/wiki/gint/reference/kernel/mpu/power/)
  identifies the SCIF gate). Resume and clock changes preserve the remaining
  frame time proportionally; electrical behavior during a clock transition is
  not modeled. SH3 SCIF2 retains its separate reference clock.

SCIF0 implements a reference 16-byte RX and TX FIFO, baud-dependent frame
scheduling in machine cycles, a short-packet receive timeout, FIFO threshold
flags, reset, loopback, receive overrun and combined level-triggered IRQ.
Input and completed output queues are limited to 65536 bytes. Virtual cable
frames retain the transmitting format; the receiver samples the ideal isolated
frame at its configured bit centers and sets parity/framing error flags where
appropriate. Raw host injection is already decoded by the host port. This is
not an electrical or overlapping asynchronous bit-stream simulation: cable
noise, exact shift-register timing, per-byte error counters, GPIO transceiver
power, hardware flow control and DMA are not modeled. Synchronous modes are
rejected.

## CLI research interface

Use a full owned compatible flash backup and `--replay` (file or standard input).
`serial-enable` attaches a host byte endpoint at any instruction boundary;
`serial-disconnect` removes it. Navigate LINK > CABL > 3PIN > RECV
using the ordinary guest key commands; `serial-status` reports the guest's
configured baud, mode, control and pending byte counts. `serial-rx HEX` queues
1..4096 bytes at the guest's configured frame rate. `serial-tx` drains completed
outgoing bytes as JSON hex. Incoming data are discarded when the receiver is
reset, unplugged or disabled. Cold restart clears serial state and detaches the wire.
Unplugged transmission completes internally but is not buffered for future cables.
Snapshots v4 preserve non-reset guest registers, FIFO contents and deadlines, not
host queues or connections. Old snapshots restore a reset SCIF. Restore and staged
imports require the external transport to be disconnected. The Agent API is unchanged.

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
NOR by default (use `--nor-compat` after the replay filename for the desktop
compatibility NOR model) and start with a virtual cable connected. Each is independent, even when the same
input path is supplied. The inputs are never written. `connect` and `disconnect`
change the wire at any instruction boundary. `wait N` advances both machines by the same modeled elapsed time, whether
connected or not. Its unit is the faster endpoint's model cycles (up to 50
million per command); equal-clock pairs preserve their original cycle unit.
Mixed SH3/SH4A pairs use 30 MHz reference cycles and retain fractional cycle
remainders across advances within a connection or disconnection epoch. Prefix keys, `status`,
`serial-status`, `frame`, `shot`, `flash-save`, `storage-list` and `storage-export`
with `left` or `right`. A single-side `wait`, raw injection, snapshots, debugger,
and other unsupported commands are refused. Output paths must not already exist.
Save virtual flash only when guest writes have completed. The four counters
returned by each wait distinguish bytes queued at the peer and bytes dropped
because its receiver is disabled or in loopback. Receiver queue overflow is an
explicit fault. The counters do not certify physical framing or absence of RX
FIFO overruns. The 1024-reference-cycle scheduling quantum and separate transmit/receive
frame delays are an approximation, not an electrical or bit-level simulation.

In the native regression, both original LINK apps enter 3Pin mode while unplugged.
After the receiver initializes SCIF, the replay connects the cable; the sender
selects the test file in Storage Memory and confirms transmission while the
receiver waits. The guest endpoints negotiate 115200 baud and exchange native
Protocol 7 packets. An independent native USB storage readback checks both
files byte-for-byte and verifies the receiver Bootcode and OS region did not
change. Both timed and desktop compatibility NOR modes are tested. Only disposable copies are written. The public synthetic test checks
bidirectional FIFO ordering, bounded scheduling, disabled receiver drops and
invalid endpoint refusal. No private directory listings, device IDs, or ROM
are included in logs or source archives.

## Desktop virtual cable

Open two ordinary calculator windows in the same process. Tools > 3Pin serial
link > Connect virtual cable lets you choose the other loaded window. No special
ROM mode, copy, reset or restart is necessary. The scheduler pauses both briefly
at instruction boundaries and resumes the pair automatically if both were running.
Run/Pause on either controls
both endpoints using a common bounded scheduler (100% target; actual rate depends
on host speed). The status indicator reports connected/unplugged and a tooltip
shows directional queued and dropped byte counters. Use each native LINK app to
select 3Pin and send/receive normally. Disconnect preserves the prior shared Run/Pause state, clears undelivered
external wire queues and preserves guest state. Closing
or replacing a connected window disconnects the peer as well. After unplugging,
refresh the read-only Storage panel or export the virtual flash to a new file.
Do not unplug during a file write. Snapshots, staged imports, reset and debugger
stepping are disabled while linked; they are available again after disconnecting
(subject to the existing NOR/storage restrictions). Independent speed selection is
unavailable while linked. Cross-process links are not supported.

`SerialRuntimeLink` runs the same lockstep pair engine as the CLI, which now uses
the linked runtime's manual advance path for deterministic native replay. Each
runtime command is serialized against the shared execution worker; neither
endpoint's autonomous scheduler can start until the cable is removed.
Queued owner commands take precedence over paced pair slices, including on hosts
where an execution slice overruns its wall-clock budget. The paired worker
waits without holding execution locks, preserving command and pause responsiveness.
The peer picker accepts mixed SH3 and SH4A windows. The scheduler keeps independent
absolute cycle targets for 14.7456 MHz and 30 MHz boards; neither architecture is
overclocked to match the other. Synthetic tests cover both directions and 4,001
single-cycle advances. An opt-in native mixed regression sends an 8,193-byte file
from SH3 to a stock SH4A 2.02 archive and back through original LINK applications,
then performs independent cold SH3 Bfile export and checks protected flash.
Configure `EMU98_TEST_MIXED_SH4A_ARCHIVE` with the local archive and
`EMU98_TEST_SH3_MATRIX` with local SH3 prefixes. No ROM is distributed. The SH4A
archive is not strict-MMIO-qualified; physical framing is not modeled.

## Physical COM/TTY transport

```sh
emu98-cli --serial-host owned.bin --replay - --nor-compat
```

Boot and navigate the guest using the usual `wait N` and `tap KEY` commands.
`connect-port "COM4"` on Windows or `connect-port "/dev/ttyUSB0"` on Linux
attaches a host serial port at the current instruction boundary without rebooting.
On macOS select the appropriate `/dev/cu.*` device. While connected, use
`wait-ms N` (1–60000) to advance guest time and service the physical port. It
paces execution at the reference model rate, but can run slower on a busy host.
`host-status` reports the applied baud, data bits, parity, stop bits and byte
counts. `disconnect-port` discards external queues, closes the port, restores
its previous settings, and leaves the guest SCIF state intact. Ordinary cycle
waits and storage listing/export are available again after disconnecting. The deterministic Agent API
and virtual cable replay are unchanged.

The native port is exclusive; it uses bounded I/O and changes settings only
when old-format output has been submitted and the host output queue is empty.
Host reads are bounded by the remaining SCIF software input capacity when
its receiver accepts the current format. A full queue leaves bytes in the
OS driver rather than consuming an oversized chunk and failing injection;
zero-capacity polling still checks peer loss. This is not electrical flow
control: a real driver or guest hardware FIFO can still overrun.
Each transmitted byte carries its SCIF format at completion. No P7 packets or
responses are synthesized. Windows COM errors and POSIX unplug/error events
are reported; parity/framing error reporting depends on the host driver. A
physical timing mismatch can still cause a transfer to fail. Do not use a raw
RS-232 voltage-level adapter on the calculator's three-pin jack: use a
compatible SB-62/three-pin serial interface. The bridge does not drive modem
control lines or model cable power, flow control, or electrical signaling.

The public test covers byte framing, live attachment and data transfer via a
POSIX pseudoterminal. The opt-in native host serial test uses the real POSIX
TTY backend and the original LINK receiver. It checks 9600 8N2 -> 115200 8E1
negotiation, checksummed device information, a native Protocol 7 upload and
readback of an 8193-byte storage file (including escaped binary values and a
one-byte final packet), and normal termination. Independent wire-byte counts
must match the transport statistics with zero host drops. A separate process
cold boots the saved flash and exports the file through the native storage path;
the original ROM and protected boot/OS region must remain byte-identical.

On the local Linux host the test passed with the full owned SH4A 2.05 ROM,
the stock SH7337 2.00 archive and the SH7355 GII 2.04 archive, with the initial
SH3 storage setup performed by the original OS. Use `EMU98_TEST_ROM` for the
owned SH4A reference and `EMU98_TEST_SH3_MATRIX` for local SH3 archive prefixes.
The test runs in compatibility NOR mode and no firmware or device identifiers
are printed or distributed. A PTY does not establish physical parity, voltage,
USB-to-serial adapter latency or real-cable timing. The Windows COM backend
and physical hardware require separate validation. Main Memory transfer and
arbitrary firmware combinations remain unverified.

The desktop 3Pin menu also offers Connect physical port. Select a host COM or
TTY path. Run/Pause controls the attached session; pausing also pauses serial
pumping, so avoid pausing during a transfer. The paused owner polls only port
status: pending input stays in the OS driver and the guest clock stays stopped.
A reported unplug or I/O fault detaches the port even while paused, so a new
port can be connected without resuming the old session. Reset, snapshots, storage writes
and independent manual execution require detachment. The port is closed on
window replacement, shutdown or I/O failure. Status shows the actual port and
transmitted/received/dropped byte counts.

The existing link acceleration preference now covers physical transports.
CLI replay accepts `auto-accelerate on` and `auto-accelerate off`. The physical
scheduler stays at nominal model rate while waiting for a real peer or draining
guest transmission. It may run up to four times nominal (subject to the normal
slice cap) only when bytes already received from the OS serial port await guest
SCIF consumption; extra emulated time is bounded by buffered frame duration.
Physical baud and framing are unchanged. PTY regressions exercise both direct
transport and autonomous owner-thread scheduling, including exact byte order,
acceleration disable, queue drain and disconnection. A burst that fits one
nominal slice correctly requires no extra cycles. The autonomous test uses a
1200-baud burst spanning several slices and waits for the actual SCIF input
queue to drain, not just receipt by the host driver. Real-cable timing remains
to be measured.

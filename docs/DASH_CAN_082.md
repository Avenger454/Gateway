# Dedicated Firebird dashboard CAN — V0.8.2 bench contract

Owner approved the recommended assignments and isolated CAN1 bench
transmit/receive implementation on 2026-12-23. This is NOT a vehicle
release. Gateway and CAN-Simulator `feature/v0.8.2`; SPEEDO
`feature/speedo-can`. The previous main and development branches remain
unchanged. All three copies of `main/dash_can.h` must match.

## Networks and hardware

| Gateway port | Network | Hardware | Role |
|---|---|---|---|
| CAN1 | Dedicated dashboard | Native TWAI, TXD GPIO4 / RXD GPIO5 | Listen-only at boot; explicitly armed temporary BENCH TX |
| CAN2 | MS3 | MCP2515 CS10 / INT14 | Listen-only; source of bench normalized MS3 observations |
| CAN3 | TurboLamik | MCP2515 CS15 / INT16 | Listen-only; raw TCU observations, no interpretation or command |

Shared SPI pins, saved rates/timing, existing storage formats and peripheral
GPIO assignments are unchanged. Dashboard rate is fixed 500 kbps for this
contract. CAN1 must already be running at 500 kbps before starting BENCH TX;
if a different bitrate is saved, use the existing configuration and reboot
procedure intentionally. No automatic reconfiguration of stored settings.
ECU/TCU direct communication/interlocks and vehicle network design remain
unverified: this assignment alone does not provide a bridge or torque reduction.

SPEEDO uses TXD GPIO5 and RXD GPIO4, consistent with old SPEEDO code and the
official [Waveshare XC-family schematic and PCB layout](https://files.waveshare.com/wiki/ESP32-P4-WIFI6-Touch-LCD-XC/ESP32-P4-WIFI6-Touch-LCD-XC-Schematic.pdf)
(page 2, Rev1.1; 4C is an XC-family round display). Verify the actual board
revision and silkscreen labels 4 and 5 before connecting. Those are GPIO labels,
not the fourth/fifth physical header pin. The receiver firmware is listen-only.
Use a verified 3.3 V SN65HVD230 logic interface: P4 GPIO5 to module D/TXD,
module R/RXD to P4 GPIO4, 3V3 to VCC, GND to GND, RS low if applicable.
Connect only CANH to CANH, CANL to CANL and common reference ground on the
isolated bench. Terminate the two physical bus ends with 120 ohms each; about
60 ohms across H/L when unpowered. Do not add termination at every gauge.
No physical pin or signal test has been performed.

## Contract ID dash-20261223-v1

Standard 11-bit data, DLC8, 500 kbps, multi-byte big-endian. IDs selected for
this dedicated network only; do not forward to ECU/TCU networks.

| ID hex / dec | Payload | Requested Gateway cadence |
|---|---|---|
| 0x500 / 1280 | Speed and gauge pressure | 20 Hz |
| 0x501 / 1281 | Trip A | 4 Hz |
| 0x502 / 1282 | Odometer | 4 Hz |

All bytes indexed from zero. Byte 0 = version 1; byte 1 = flags: bit7 mandatory
BENCH origin, bit0 first value valid, bit1 pressure valid on dynamics only;
other bits reserved zero. Dynamics bytes 2–3 U16 tenths MPH (0..9990),
4–5 S16 two's complement hundredths gauge PSI (-2000..10000). Distance
bytes 2–5 U32 tenths miles (trip 0..99999, odo 0..9999990). Byte 6 is per-ID
rolling sequence modulo 256, reset per sender run. Byte 7 reserved zero.
An invalid field carries zero with its validity flag clear, never a valid zero.
Reject wrong type/DLC/version/reserved bits, missing BENCH marker, invalid
encoding/range, mismatched ID. Duplicate sequence within freshness window
does not refresh values; other sequence jumps are diagnostic (restarts and
wrap allowed). No sender identity/authentication; exactly one isolated sender
on the downstream CAN bus. No production-mode message is accepted yet.

SPEEDO uses local arrival timestamps, 500 ms speed and pressure expiry,
2 s distance expiry, independent validity. Hide missing digits/needle and
show BENCH/missing-field label; valid stationary speed is zero. The legacy
TWAI queue has no per-frame timestamps: if the RX task stalls >250 ms,
backlog >32 frames, overflow/missed counter changes or controller errors,
discard queued input and invalidate until fresh data. Nonblocking cap 32
frames / 10 ms LVGL callback; logs rate-limited. Bench-only page rotation
30 seconds; starts MAIN. Local preview and normal demo unchanged.

Gateway converts only fresh CAN2 group42 VSS1 m/s to MPH and group2
MAP minus baro to gauge PSI. On current ECU tune group42 is OFF; verify
the real firmware and calibration separately. No GPS or CAN3 fallback.
Trip A and odometer are snapshots of existing SIM totals only and invalid
if their loads are unavailable; no new accounting or write paths. The
old simulated accumulation continues unchanged independently. Do not treat
these as actual distance traveled during the bench test. Dynamics from
the simulator may be fresh with invalid fields; publish explicit invalid
flags instead of retaining stale readings.

## Isolated bench enablement

Gateway starts in existing listen-only mode with TX queue zero.
`dash bench start confirm` requires native CAN ready, 500 kbps and legacy
native bench validator OFF; temporarily reinitializes native TWAI NO_ACK,
single shot, one pending frame, no queue. Independent deadlines, no catch-up
bursts. The session expires in 120 s; `dash bench stop` or TX failure,
rejection, timeout (100 ms), or bus-off stops new submissions and attempts
to restore listen-only. If restoration fails, reboot before reconnecting;
do not assume a failed transition is safe to connect to a vehicle network.
No automatic re-arm, no saved configuration changes. NO_ACK TX success
does not prove reception. CAN2/CAN3 stay listen-only and never transmit.

## Bench procedures

**A. Direct simulator to SPEEDO** (before Gateway test; no Gateway sender):
1. SPEEDO checkout `feature/speedo-can`. In the existing P4 ESP-IDF environment,
   build `idf.py -D SPEEDO_TELEMETRY_PREVIEW=OFF -D SPEEDO_CAN_BENCH=ON build`
   then flash only the intended board. Default demo is both flags OFF.
2. Wire isolated simulator (S3 TXD4/RXD5) to SPEEDO through two transceivers.
   Check termination and common ground. On Simulator:
   ```
   profile dash
   scenario cruise
   bitrate 500
   rate 30
   reset
   start
   ```
   Rate is total slots/s: four dynamics plus trip/odo per six slots =
   target 20/5/5 Hz. Expect 65.1 MPH, -4.54 PSI (~9.2 inHg vacuum), Trip A
   123.4 mi, odometer 004532 mi, BENCH label. Stop sender, wait 0.5 s speed
   and pressure missing; >2 s distances missing. Start again for recovery.
   `scenario dropout`: within repeating 12 s, 3–6 s speed explicit invalid,
   6–9 s dynamics omitted, 9–12 s recovery; distances keep updating.
3. Compare SPEEDO monitor counts and simulator TX stats; check both pages
   and demo FPS/CPU. Restore `profile bench` for old benchmark.

**B. Simulator -> Gateway -> SPEEDO** (two physically separate isolated buses):
1. Stop simulator and Gateway TX. Connect simulator to **CAN2** only (MS3
   bench), and SPEEDO to **CAN1** only (dashboard). CAN3 remains separate.
   Each bus needs its own termination. Do not connect the two H/L pairs.
2. Simulator: `profile drive`, `scenario cruise`, `bitrate 500`, `rate 180`,
   `reset`, `start`. Gateway `vehicle status` should show CAN2 fresh g2/g42.
3. Gateway: `diag off`, `can log off`, `can2 log off`, `can bench off`,
   `config`, then only on an isolated bus `dash bench start confirm`.
   Use `dash status` and check SPEEDO. Expect ~65.1 MPH and -4.54 PSI;
   distances are Gateway SIM values, not simulator example distances.
4. Stop source; dynamics should become invalid within Gateway 500 ms
   freshness plus up to one publication period. Verify no stale speed/boost.
   Trip/odo continue as labeled SIM snapshots until dashboard TX ends.
   Stop Gateway via `dash bench stop`; SPEEDO expires all signals.
   Reboot or verify CAN1 listen-only before reconfiguring hardware.
5. Do not connect this bench firmware to the vehicle. Never activate
   Gateway CAN1 transmitter and simulator DASH profile on the same bus.

## Coordination and verification

Reviewed active consumer baselines: SPEEDO telemetry c4c2a14, TACH cleanup
4bf06e8, INFO1 cleanup 04f5af7, INFO2 cleanup b6ec1f4 and DashControl cleanup
cffae0f. The other gauges/control have no active CAN sender or receiver,
so these isolated dashboard-only IDs are newly allocated without changing
a preexisting dashboard message. Drive registry's old RS485 entry is
superseded by the owner-approved assignment; no existing vendor IDs changed.
No TACH/INFO/control firmware modified; reserve 0x500..0x502 on the dedicated
dashboard network; coordinate future IDs/pages separately. No control,
gear, torque or real mileage messages are defined here.

Host tests: all three existing suites, exact wire bytes, Gateway fake TWAI
mode/start/stop/fault/expiry, adapter explicit invalidity/sequence/expiry,
SPEEDO fake TWAI queue handling, simulator command/profile regression, and
end-to-end real pure encoder/decoder with both data paths. Run SPEEDO
`python tests/run_host_tests.py --gateway ../Gateway --simulator ../CAN-Simulator`
with matching checkouts; Gateway supports its previous `--simulator` test.
Host tests do not validate ESP-IDF build, bus timing, hardware delivery,
real sensor scaling, FPS, pixels or PCB electrical behavior.

# V0.8.1 observation and drive fixture contract

Contract `tunes-20261223-b`; matching development branches `feature/v0.8.1`
in Gateway and CAN-Simulator. This extends the existing vendor receive
observations and isolated bench fixtures, not a new Gateway-to-display
wire protocol. [Initial contract](INITIAL_CAN_CONTRACT.md) remains valid.

## Provenance and enablement

MS3 configuration snapshot reviewed 2026-12-23: SHA-256
`c71878ed582b5d4e6157d1af652301ed71917e86a5c1da64c49e51581a48ddcb`.
Advanced realtime base 1536; groups 0/2/3 at 50 Hz; **all additional
groups below are OFF in the reviewed tune**. No tune file changed.
Documented layout source: [MSExtra CAN Broadcasting PDF](https://www.msextra.com/doc/pdf/Megasquirt_CAN_Broadcast.pdf).
The published table predates the reviewed 1.6.2 tune; verify with the exact
firmware/INI and a capture before enabling optional groups or treating
engineering values as calibrated. One wideband (EGO2/ADC12), fuel pressure
input Sensor 1 (EGO source, gauge, vacuum-referenced regulator), and VSS1
digital input are configured; actual calibration/pressure reference is not
established by this source review.

All frames below are standard 11-bit data, DLC 8, big-endian for 16-bit
fields. Signed fields use two's complement. Offset is zero-based.

| Group | Decimal ID | Observed fields (offset, encoding) | Reviewed tune |
|---|---:|---|---|
| 0 | 1536 | seconds (0 U16); PW1/2 (2/4 U16 /1000 ms); RPM (6 U16) | On |
| 1 | 1537 | advance (0 S16 /10 degrees); squirt/engine (2/3 raw U8); AFR targets (4/5 U8 /10) | Off |
| 2 | 1538 | baro/MAP (0/2 S16 /10 kPa); MAT/CLT (4/6 S16 /10 F) | On |
| 3 | 1539 | TPS/battery (0/2 S16 /10 %/V); legacy AFR1/2 (4/6 S16 /10, deprecated) | On |
| 13 | 1549 | generic sensor 1 (0 S16 /10, units unverified) | Off |
| 31 | 1567 | AFR1 (0 U8 /10); ignore unused wideband channels | Off |
| 42 | 1578 | VSS1 (0 U16 /10 m/s); report mph conversion separately | Off |
| 53 | 1589 | fuel pressure 1 (0 S16 /10 kPa; pressure reference unverified) | Off |
| 59 | 1595 | injector deadtime 1 (6 S16 /1000 ms) | Off |
| Raw | 1600 | previously defined raw CANADC11/12/13 only | Uncalibrated; unchanged |

Each received group is separately tracked per physical bus. 500 ms frame
freshness is inclusive; malformed, out-of-order, extended and RTR frames
do not refresh observations. Frame freshness is not sensor plausibility
or calibration. An AFR1 value of zero is not a measured ratio. No legacy
AFR fallback, bus fusion, wheel-speed fallback, real MPG/odometer writes,
display values or TCU control are enabled.

## Simulator drive profile

The boot profile remains stopped `bench`. Existing `bench`, `ms3`,
`tunes-raw` transmit exactly the previous payloads. `profile drive` adds
nine standard data frame slots per cycle, in group order 0,1,2,3,13,31,42,53,59.
It emits no TCU frame. Select `scenario NAME` only while stopped with no
pending TX. Each start/count restarts elapsed time and slot index, using a
coherent snapshot per cycle. Rate is total slot opportunities/s; 180 gives
a target 20 cycles/s (not guaranteed). Dropout skips group 31 after three
seconds, counting suppressed slots separately; finite count remains
actual attempted transmissions, not slots. All values are synthetic
and other fields in optional groups are zero-filled, not modeled sensors.

| Scenario | Expected behavior |
|---|---|
| ignition | RPM/PW zero, MAP equals baro, AFR unavailable |
| cold-start | 40 to 185 F coolant and 1400 to 850 RPM over accelerated 60 s |
| idle | 850 RPM, 0 mph |
| cruise | 2200 RPM, 29.1 m/s (~65.1 mph), AFR 14.7 |
| accel | 12 s ramp from 2000 to 5800 RPM and 70 to 190 kPa MAP, then hold |
| shift | Repeated RPM and load dips, no real gear or TCU messages |
| fault | 245 F coolant, 120 kPa fuel pressure, 11 V battery; synthetic values only |
| dropout | Cruise with group 31 suppressed after three seconds |

## Isolated bench procedure

Use the existing known-good physical bus, common ground and termination.
Do not connect simulator to the car. Check version on both devices.
Disable Gateway periodic diagnostics, frame logging, and sequence
benchmark on all participating receivers (this is not benchmark traffic).
With simulator stopped, issue `vehicle stats clear` on Gateway; this
clears RAM observations only. On Simulator:

```
profile drive
scenario cruise
bitrate 500
rate 180
reset
start
```

On Gateway issue `vehicle status` during the run. All nine groups should be
fresh on each connected receiving channel, with values matching the
cruise fixture; raw1600 absent. Stop simulator, wait at least 500 ms,
then query again; groups should be stale, not replaced with zero.
Repeat with `scenario dropout` (clear observations before starting);
after 4–5 s, g31 should be stale while all other groups stay fresh.
Compare actual sender stats and each receiver's accepted deltas; correct
fixture values do not prove loss-free physical transport. Repeat with
other scenarios. Restore `profile bench` before original sequence tests.

## Validation and rollout

Run both repos' `python tests/run_host_tests.py`. With matching sibling
checkouts, Gateway also supports `python tests/run_host_tests.py --simulator ../CAN-Simulator`
for a real-decoder/fixture test on all logical buses. Build and flash
ESP-IDF 5.5.6 locally; physical validation pending. Keep the previous
benchmark acceptance and raw TCU interpretation untouched. Coordinate
SPEEDO/TACH/INFO1/INFO2/DashControl_S3 before any actual dashboard
protocol changes; no consumer firmware or on-wire dashboard messages
changed here. Retain listen-only operation and simulation-only FRAM.

# Initial tune CAN contract

2026-12-18, contract `tunes-20261218-a`, Gateway and CAN-Simulator `feature/v0.8`.
The identical `main/tune_can.h` in both repositories defines the bench fixture.
This is observation and isolated bench generation only. No Gateway TX,
display transport, control commands or vehicle accounting changes.

## Evidence

- Drive `Megasquirt/Turbo350_8hp70.msq`: MS3 1.6.2, 500 kbps,
  realtime base 1536, groups 0/2/3 at 50 Hz, master group On.
  CAN receiving On; dash broadcast Off. SHA256 `68c9acff782325b942ccf55ad5d3f5036fb45bbb05f4d7e7f62540bd9dd0b30a`.
- Drive `Turbolamik/Turbo350_8hp70.bin` (new file ID
  `1kc2r9gR-WsDPSqCse3zOiaMxFvgxLmEh`): CAN2A=2, CAN2=500 kbps.
  SHA256 `026991eac82715034c24d6604c769a1a8ce4fd034b9083cefcdd3f78bcbcb06f`.
- Supplied `XDF_ADX 10.78.zip`: TCU v1 base 1600, v2 base 1824,
  v2 enable flag clear. Do not assume v2 is active from its configured base.
- MS3 receive mapping at ID1600: offset0 B2U -> CANADC11;
  offset2 B2U -> CANADC12; offset4 1U -> CANADC13. Multipliers/divisors 1,
  adds 0. Generic slots 11/12/13 are labeled temperature/gear/reduction,
  but labels alone do not establish wire units. No engineering-unit TCU decoder
  or control action is enabled. ID1600 fixture is a raw receiver test only.
- MS3 protocol: https://www.msextra.com/doc/pdf/Megasquirt_CAN_Broadcast.pdf
  section 2.1, advanced realtime. The reference predates firmware 1.6.2;
  confirm these stable groups against captures. Group3 AFR is explicitly
  deprecated on MS3: diagnostic only, not validated wideband AFR.

## Initial frames

Standard 11-bit, data frames, DLC exactly 8, big-endian fields.
All numeric values below are fixture values, not tune calibration or road data.

| ID decimal / hex | Byte layout | Fixture |
|---|---|---|
| 1536 / 0x600 | seconds u16; PW1 u16 /1000 ms; PW2 u16 /1000 ms; RPM u16 | 10 s, 3.5 ms, 3.5 ms, 2200 rpm |
| 1538 / 0x602 | baro, MAP, MAT, CLT: signed16 /10 | 101.3 kPa, 150 kPa, 86 F, 185 F |
| 1539 / 0x603 | TPS, battery, legacy AFR1/2: signed16 /10 | 25%, 14.2 V, 14.7, 14.7 |
| 1600 / 0x640 | raw ADC11 u16 at0; raw ADC12 u16 at2; raw ADC13 u8 at4; rest zero | 850, 40, 25; units UNKNOWN |

## Runtime and compatibility

Gateway `vehicle status` reports separate CAN1/2/3 observations, accepted counts,
malformed counts and per-group freshness (500 ms inclusive). Old values are not
printed when stale. Fresh means recently received, not physically plausible or
validated. Main task owns all decoder state; MCP worker only queues frames.
No decoded values feed FRAM, trips, fuel, lifetime totals or outgoing messages.

Simulator starts stopped in the original `profile bench`; std/ext/mixed/rtr,
sequence contract and counters remain unchanged. While stopped and pending=0:

```
profile ms3
rate 150
count 30
```

This produces ten of each MS3 frame at approximately 50 Hz per ID. `rate` is
TOTAL attempts/s, not per ID; existing scheduler timing is unchanged/unmeasured.
`profile tunes-raw`, `rate 200`, `count 40` adds ten raw ID1600 fixtures.
Profiles use standard data frames regardless of bench `mode`. Profile selection
resets sequence but not counters; use idle `reset` for counter comparison.
Use `profile bench` to restore the original test contract. No automatic start.
These raw fixtures must never be presented as a faithful TCU stream or used to
exercise an attached real ECU/TCU. Isolated simulator/Gateway bench only.

## VS Code handoff and validation

1. Fetch/pull `feature/v0.8` in both repos after saving local edits.
2. Run `python tests/run_host_tests.py` in each repo, then `idf.py build` in
   ESP-IDF 5.5.6 with esp32s3 target. Preserve local sdkconfig and port choices.
3. Build/flash/run hardware only under the existing authorization workflow.
   No board was flashed or physical traffic started for this change.
4. With authorized isolated bench traffic, compare per-ID receiver deltas to
   simulator attempts/submitted/completed. Wait for running=0 and pending=0.
5. Query `vehicle status` during traffic, then after >500 ms without traffic.
   Verify independent freshness on all buses. Original benchmark validator is
   for `profile bench`, not vehicle payloads. Disable it for vehicle fixtures.
6. Confirm real MS3 realtime enable and frames on wire. Resolve TCU v1 units,
   encoding and actual send flags before adding semantic decoding or v2.
7. Add authoritative AFR, speed, gear, trans temperature and shift scenarios
   after protocol verification; these are NOT completed by this initial slice.

Coordination: Gateway and simulator agree on this receive/fixture contract.
Reviewed SPEEDO main tree and its existing protocol-loader architecture, plus
DashControl_S3 README. No new display/control payload is defined or emitted;
full downstream integration remains deferred pending sender/receiver review.
Do not propagate these IDs as a new gateway-to-display/control protocol.

Downstream finding: SPEEDO `main/canbus/protocols/megasquirt.json`
(blob dcb2132291a02c35559d207f98e08b3b7ae80ff6) uses realtime base 1520
and labels group3 AFR as lambda. It is not compatible with this tune snapshot
without a separate reviewed update. DashControl_S3 main tree has no CAN protocol
paths. No downstream runtime compatibility is claimed by this initial slice.

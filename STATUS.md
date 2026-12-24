# Firebird Gateway status

## 2026-12-24 — v0.9.0 initial logging and motion branch

Development-only implementation atop main b3b67b1. Added VPB1 binary raw RX,
ADC, GPS/UTC and IMU records, 512-record nonblocking queue, separately
scheduled writer, bounded RAM/test sinks and an opt-in experimental USB
MSC file sink (separate build, UART0-only console). Default USB Serial/JTAG
and existing CAN roles, configuration/FRAM and bench-only accounting remain
unchanged. No new CAN messages, Simulator change, or production persistence.
ICM-42688-P SPI3 driver is disabled by default, requires explicit verified
GPIO configuration and runtime start; nominal 1 kHz FIFO, ±4g, ±500 dps,
raw sensor axes and estimated host time, no calibrated vehicle motion yet.
See docs/LOGGING_MOTION_090.md for wiring, format, commands and bench tests.

Host verification: GCC existing benchmark, telemetry, dashboard, cross-repo
drive fixture (local 0.8.2 Simulator snapshot), binary protocol/queue/IMU
packet/GPS UTC tests, actual logger writer state machine with fake storage,
and Python decoder/recovery/monitor extraction all pass. No ESP-IDF SDK in
this environment; both firmware profiles still require IDF 5.5.6 build,
physical SPI/USB validation, CAN loss/latency measurements and removable
media recovery tests. USB VBUS/CC and spare IMU GPIOs provisional; do not
enable hardware until verified. Shared CAN2 powertrain topology migration,
RTC, precise timestamps, calibration, 2 kHz/high-res mode, triggered buffer,
rotation, wireless retrieval and transmission analytics remain pending.

## 2026-12-24 - Main baseline and next development phase

All four local main branches advanced to bench-integration-2026-12-24
(Gateway 5b133f6, CAN-Simulator 87f8a2c, SPEEDO d5f2b08, DashControl
5b6cdb3). Only documentation changed after the tag. The tested firmware,
local configurations and CAN contracts remain unchanged. No new hardware
test or flash. The next development phase is 0.9.0. Carry forward the
CAN2 zero-header investigation and repeat the endurance test on soldered
hardware. Keep the tagged bench baseline available for comparison.

## 2026-12-24 - Four-device integration baseline

Local tag bench-integration-2026-12-24. Pre-baseline source revisions:
Gateway feature/v0.8.2 3916384, CAN-Simulator feature/v0.8.2 78d2395,
SPEEDO feature/speedo-dash-control 683cabf, DashControl feature/dash-control-can
d49900f plus the tested panel, touch and CAN changes. See Gateway
docs/BENCH_INTEGRATION_2026-12-24.md for flags, wiring and image hashes.
All four host suites passed with Zig. The combined test passed using
temporary peer source copies and a single byte-identical dash_can.h.
Shared telemetry and page headers and their dashboard contracts match.
Local IDF 5.5.6 images passed checksum and validation hash checks.
No rebuild, flash or new traffic in this review. Archive includes effective
build configs separately from Git. Retest the 13 excess raw CAN2 counts
on soldered hardware. Breadboard contact issues remain unconfirmed.

## 2026-12-24 - Segmented simulated endurance and page control

Gateway 0.8.2 COM12 and simulator 0.8.2 COM13 on isolated CAN2.
SPEEDO 683cabf COM8 and DashControl on isolated CAN1. Both 500 kbps.
15 individually started 120 s Gateway bench sessions with gaps, 30 min
cumulative. All deadline stops restored listen-only ESP_OK. No auto re-arm.
Simulator drive target 180 slots/s, about 167/s before suppression.
Estimated CAN2 utilization 3.7-4.5% before suppression and CAN1 0.6-0.8%
at 111-135 bits/frame. Each dropout suppressed group 31 after 3 s
and included a separate ~7 s simulator stop and restart. SPEEDO showed
F -> C -> F in all three, then 0 after every session. Sampled status
does not establish exact expiry latency, physical rendering or FPS.

Simulator attempts = submissions = TX successes = 298305. No failures
or rejections. CAN2 nine expected group counters total 308310 including
10005 prior cruise frames. Raw RX increased 298318, 13 extra. Final
zero_checks=zero_pending=13, zero_rejected=0. Counts correlate, cause
unconfirmed. No new suspect reads, SPI errors, overflow or queue drops.
Investigate ID 0/DLC 0 reads with independent capture before changing
MCP validation. No claim of exact raw CAN2 agreement.

Gateway CAN1 TX successes and SPEEDO accepted totals both 49865
(35571 dynamics, 7149 trip, 7145 odometer). No new malformed, duplicate,
jump or flush counts. Seven alternating page changes seq 6-12 during
session 15. Gateway CAN1 RX rose 14 to 21. COM9 left closed.
Simulator stopped, pending=0, drive/cruise restored. Gateway TX inactive.
No firmware or persistent settings changed. Isolated simulation only.

| Run | Scenario | Simulator TX | CAN2 raw | Gateway TX | SPEEDO accepted |
|---:|---|---:|---:|---:|---:|
| 1 | idle | 20540 | 20540 | 3323 | 3323 |
| 2 | accel | 20538 | 20540 | 3324 | 3324 |
| 3 | cruise | 20538 | 20539 | 3324 | 3324 |
| 4 | shift | 20538 | 20538 | 3321 | 3321 |
| 5 | dropout | 17284 | 17284 | 3329 | 3329 |
| 6 | idle | 20540 | 20540 | 3324 | 3324 |
| 7 | accel | 20538 | 20539 | 3322 | 3322 |
| 8 | cruise | 20539 | 20539 | 3324 | 3324 |
| 9 | shift | 20536 | 20537 | 3325 | 3325 |
| 10 | dropout | 17282 | 17282 | 3329 | 3329 |
| 11 | idle | 20537 | 20538 | 3321 | 3321 |
| 12 | accel | 20539 | 20542 | 3323 | 3323 |
| 13 | cruise | 20537 | 20538 | 3321 | 3321 |
| 14 | shift | 20537 | 20539 | 3324 | 3324 |
| 15 | dropout | 17282 | 17283 | 3331 | 3331 |

## 2026-12-24 - Isolated simulated cruise and page switching

COM13 simulator 0.8.2 drive/cruise on CAN2, COM12 Gateway 0.8.2,
COM8 SPEEDO 683cabf and DashControl on separate CAN1, both 500 kbps.
Source stopped at 60.03 s. Target 180 slots/s, achieved ~167 frames/s.
10005 attempts, submissions and TX successes, 0 failed/rejected. CAN2
received 10005 with no new suspect reads, overflow or SPI errors.
Approximate utilization at 111-135 bits/frame: CAN2 3.7-4.5%, CAN1
0.6-0.8% at ~28 frames/s. CAN1 Gateway submitted and completed 1797,
0 failed/rejected. SPEEDO accepted 1282 dynamics + 258 trip + 257 odo,
0 malformed, duplicates or jumps. Six page changes seq 0..5, four during
cruise and two after dynamics expired. Validity F -> C -> 0. Status
sampling does not prove exact expiry latency or displayed values.
Simulator stopped, pending=0. Gateway stop/listen-only ESP_OK, TX inactive.
No COM9 reopen, firmware changes or vehicle validation. Simulator left
in stopped drive/cruise profile.
Owner confirmed speed, vacuum and needle movement looked correct during
simulated cruise. Visual check only. No independent calibration or FPS measurement.

## 2026-12-24 - DashControl page switching verified after wiring correction

Owner found reversed DashControl TX/RX, corrected wiring and confirmed
control works. No firmware change. On the isolated bench COM9 logged
local TX success for sequences 6 through 10. COM8 applied all five in
order: VAC/BOOST, ROAD, VAC/BOOST, ROAD, VAC/BOOST. Gateway COM12 CAN1
frame count rose from 0 to 5 with zero bus errors. DashControl cumulative
bus_errors=7 and tx_failed=6 stayed unchanged across those successes.
TEC fell to 171, still error passive. Verify recovery on a fresh boot
with DashControl CAN disconnected through startup before longer testing.
This test covered page control without live telemetry.

## 2026-12-24 - Isolated page TX failure confirmed

Synchronized COM9/12/8 capture. DashControl started running with zero
errors. Five alternating page submissions seq 0..4 all failed locally.
First alert 0x1700 included error-passive, then 0x600 bus error + TX
failure. TEC 136 to 168, REC 0, bus_errors 6, tx_failed 5. No success
or bus-off alert in this sample. Gateway CAN1 TX off, zero frames and
zero bus errors. No SPEEDO page change logged. Owner confirmed ROAD.
Check DashControl TXD/CTX and RXD/CRX routing, transceiver supply,
ground and enable, then CAN pair and termination before further tests.
No specific wiring fault established. Prior offline cause unconfirmed.

## 2026-12-24 - Isolated CAN1 three-board page test

Owner confirmed shared bus. During 103 s of simultaneous monitoring,
DashControl COM9 submitted ROAD seq 13, BOOST 14 and ROAD 15.
Further touches had no logged submission. Gateway COM12 TX inactive,
CAN1 listen-only 500 kbps, frames and bus errors zero at all 11 checks
through 100 s. SPEEDO COM8 logged no page change. Owner confirmed no visible change.
Submission does not prove transmission. Check DashControl TWAI state,
TX failures, TXD/RXD routing and transceiver before changing protocol.

## 2026-12-23 - SPEEDO visual and segmented endurance checks passed

Patched Gateway 0.8.2 (9F8350AAFB8C, base 324ffeb) and simulator
78d2395 on feature/v0.8.2, SPEEDO bench a8dc76d on feature/speedo-can.
Two isolated 500 kbps buses. Synthetic cruise, idle, accel, shift,
group 31 dropout, source interruption and cruise recovery. CAN2 received
18180/18180, SPEEDO 3159/3159. Owner visually confirmed both pages and
needles including signal loss and recovery. No FPS/CPU measurement.

Separate endurance run with cruise at 180 target source slots/s. Fifteen
individually started 120 s dashboard sessions, 30 minutes cumulative with
gaps, no continuous 30-minute TX claim. Gateway uptime restarted between
early serial connections. Ports held open for sessions 4 through 15.
Each session included 12 live can all requests. Simulator sent 22500
per session including lead-in and tail. CAN2 received 337500/337500,
peak reported service gap 3311 us. No reported MCP overflow, queue drop
or SPI error. One suspect read on unused CAN3 in session 2, cause unknown.
SPEEDO accepted 49183/49183 dashboard frames (35089 dynamics, 7048 trip,
7046 odometer). No new malformed frames, duplicates, sequence jumps or
backlog flushes. All 15 deadline stops restored listen-only ESP_OK and
SPEEDO expired. Simulator stopped bench rate 10, pending zero.
No code, build or flash changes. Monitor CAN3 before loaded testing.
Wire latency, precise expiry timing and real vehicle behavior unverified.

## 2026-12-23 - Patched Gateway dashboard test with live reports passed

Gateway local 0.8.2 patch (image 9F8350AAFB8C) atop 324ffeb and simulator
78d2395 on feature/v0.8.2, SPEEDO a8dc76d on feature/speedo-can.
Two isolated 500 kbps buses. Synthetic cruise at 180 target slots/s,
3240 frames then 1440 after idle. CAN2 received all 4680 including
during 12 periodic reports and repeated can all commands. No overflow,
queue warnings, SPI errors or queue drops. CAN2 max gap 2404 us.
CAN3 suspect reads remained at one from baseline. Gateway completed
813 CAN1 TX. SPEEDO accepted 579 dynamics, 117 trip and 117 odometer,
no new sequence jumps, duplicates or malformed frames. Validity F/C/F/0
confirmed expiry, recovery and final invalidation. Restored listen-only
ESP_OK, diagnostics off and simulator stopped bench rate 10, pending zero.
No build or flash. Visual behavior, precise expiry and endurance remain
untested in this run.

## 2026-12-23 - Gateway MCP report fix verified on isolated CAN2

Local 0.8.2 patch atop 324ffeb, simulator 78d2395 on feature/v0.8.2,
SPEEDO a8dc76d on feature/speedo-can. The receive worker snapshots
registers and counters, preserving SPI ownership and scheduling. A core 0
task prints from a three-item queue and reports skipped snapshots.
Benchmark bitmaps and evidence buffers stay with their owner.

All peer host suites and Gateway snapshot test passed. SPEEDO integration
used one identical header in temporary copies for Zig. Initial console
test failed during report checks. Corrected escaped header and warning
newlines and added a header check. ESP-IDF 5.5.6 build and COM12 app
write verified. Final SHA-256
9F8350AAFB8CAE6E2C51473005EB6814398899E314241A9C5EFA0CC0E802CB1D.

Final tests/mcp_reports.py run at 500 kbps, simulated cruise 180 target
slots/s. Quiet, vehicle status, can2 status, can3 status, mcp report
and can all each received 1080/1080. Five queries per active case.
CAN2 peak service gaps for mcp report and can all were 2544 and 2256 us
respectively. Separate diag on run received 3240/3240 with 19 reports,
2407 us maximum and no queue warnings. No MCP overflows, SPI errors,
suspect reads or frame queue drops. Dashboard TX off throughout. Restored
diag off and stopped simulator bench rate 10, pending zero.

Still untested on this patch: saturated console, simultaneous loaded MCP
channels, dashboard TX and endurance. Next repeat dashboard integration
with live reports. No GPIO, storage, protocol or version change.

## 2026-12-23 - Two-bus retest after reported CAN1 termination correction

Gateway 324ffeb and simulator 78d2395 on feature/v0.8.2, SPEEDO a8dc76d
on feature/speedo-can. Owner reported correcting a 120 ohm reading on
CAN1. Final resistance not independently measured. Synthetic cruise at
500 kbps, 180 target source slots/s, periodic diagnostics off and full
MCP reports only during source idle. CAN2 received 3240 + 1440 of 4680
with no overflow or drops. CAN3 suspect reads stayed at seven from baseline.
SPEEDO accepted 573 dynamics, 116 trip and 116 odometer frames matching
805 completed CAN1 TX. No new malformed frames, duplicates or jumps.
Validity F/C/F/C/0 confirmed expiry and recovery. Gateway restored
listen-only, simulator stopped at bench rate 10 with pending zero.
No firmware changes, build or flash. No visual or exact timing check.
Live reporting issue still open. This run does not isolate termination
effects from the change in diagnostic timing.

## 2026-12-23 - CAN2 loss reproduced by dual MCP console reports

Gateway 324ffeb and simulator 78d2395 on feature/v0.8.2, SPEEDO
a8dc76d on feature/speedo-can. Isolated synthetic CAN2 cruise at 500 kbps,
180 target slots/s, adaptive scheduling, diag off, dashboard TX disabled.
Initial host poll was early, so subsequent tests waited for pending zero.
Four 3240-frame trials received 3239 with vehicle status plus can all,
3240 quiet, 3240 with vehicle status, 3239 with can all alone.

Separate 1080-frame trials with diagnostic counters cleared before each
run. Five live queries per run except quiet. Read final counts after stop.

| Query | CAN2 RX | RXB0 overflow events | Max CAN2 service gap (us) |
|---|---:|---:|---:|
| vehicle status | 1080 | 0 | 1424 |
| can2 status | 1080 | 0 | 11698 |
| mcp report | 1075 | 5 | 22044 |
| can all | 1076 | 5 | 22067 |
| quiet | 1080 | 0 | 2107 |

No SPI errors, suspect reads or software queue drops. Count deficits and
overflow events are separate metrics. Both dual reports run synchronously
in can_worker before can_mcp_poll (main/main.c). can_mcp_report_all
prints both channels and reads registers in main/can_mcp.c. The measured
gaps span nearly four nominal frame periods. Individual print and SPI
durations were not measured. Periodic diagnostics share this path.

Use vehicle status during traffic and request full reports after stop.
Next test bounded worker snapshots with console formatting outside the
worker, keeping SPI ownership and checking both buses under load. No
firmware edits, build or flash. Simulator stopped, bench rate 10, pending
zero. Dashboard TX stayed disabled. Repeat dashboard test after correction.

## 2026-12-23 - Two-bus retest, repeatable CAN2 overflow

Gateway 324ffeb and simulator 78d2395 on feature/v0.8.2, SPEEDO a8dc76d
on feature/speedo-can. Initial idle counters showed CAN2 27 frames,
5 overflow events and 14 suspect reads before test traffic. Origin
unknown. With a clean baseline, isolation passed 0/360/0 on CAN1/2/3
and SPEEDO saw no simulator frames.

Three synthetic cruise trials at 180 target slots/s, 500 kbps. Each
CAN2 run received 3239/3240 then 1440/1440 after recovery. One overflow
per trial, RXB0 confirmed in trials 2 and 3. No queue drops or SPI errors.
Starting dashboard TX first in trial 3 did not prevent loss. Maximum
reported CAN2 service interval 22470 us. Cause not established.

Gateway CAN1 completed 941 + 941 + 1049 TX. SPEEDO accepted 2091 dynamics,
420 trip and 420 odometer frames, zero bad, duplicates or jumps. Validity
F to C to F to 0 confirmed source expiry, recovery and final expiry.
No exact expiry timing or visual verification. Restored CAN1 listen-only
ESP_OK, simulator stopped bench rate 10, pending zero. No build or flash.
Next compare equal CAN2 loads with dashboard disabled and trace service
gaps against overflow events before changing scheduling.

## 2026-12-23 - Isolation retest reached CAN3 instead of CAN2

Gateway 324ffeb and CAN-Simulator 78d2395 on feature/v0.8.2, SPEEDO
a8dc76d on feature/speedo-can. Simulator completed 360 cruise TX at
500 kbps with no rejects or TX failures. Only CAN3 accepted the nine
MS3 groups (40 each). CAN1 and CAN2 accepted none. SPEEDO reported
zero received or ignored frames. Gateway dashboard TX remained disabled.
Restored stopped bench profile at 10 fps, pending zero. No rebuild or
flash. Check simulator connection to the CAN2 MCP (CS10, INT14) and
repeat isolation before dashboard transmission and expiry tests.

## 2026-12-23 - SPEEDO bench enabled, isolation check failed

Gateway 324ffeb and simulator 78d2395 on feature/v0.8.2, SPEEDO a8dc76d
on feature/speedo-can. All standalone host suites passed. ESP-IDF 5.5.6
P4 build with SPEEDO_CAN_BENCH ON and SPEEDO_TELEMETRY_PREVIEW OFF
passed. COM8 application SHA-256
253B259773011F415CCF70B951B012CB974FA1231E68808B82BA82836124C01D.
Flash verified. SPEEDO a8dc76d-dirty (local status notes) reported
listen-only ESP_OK at 500 kbps. Local build cache retains bench mode.

Simulator drive cruise at 180 target slots/s. First run stopped after
330 TX when multiple channels showed fresh g42. SPEEDO ignored 330.
Confirmation run completed 360 TX, each CAN1/2/3 counted 360 with 40
per group, all expired after idle. Expected CAN2 only. Cause unknown.
Gateway TX never armed. Simulator restored stopped bench at 10 fps.
Check for bridged networks and repeat isolation test before CAN1 TX.
Dashboard reception, expiry, recovery and visual checks still pending.

## 2026-12-23 - Dashboard branch application flash verified

Gateway 324ffeb and CAN-Simulator 78d2395 on feature/v0.8.2, SPEEDO
a8dc76d on feature/speedo-can. Shared dashboard header and contract
matched. All ESP-IDF 5.5.6 builds and standalone host suites passed.
Gateway drive integration passed. SPEEDO cross-project integration hit
duplicate declarations with Zig and separate pragma-once headers. Both
paths passed using temporary copies resolving one identical header.
No firmware edits. Follow up on portable include guards across peers.

Esptool verified all application writes at 0x10000. SHA-256 below.

- COM12 Gateway 887183D02D795DE11E11B6BCB1C1B057A437DA5C57458E8639008F23462F5B69
- COM13 Simulator 9F359D2B70483CB5D9391A4D65199DF4D87BCE30E8E6C8F01C888A5563FD8736
- COM8 SPEEDO 2BE89893D2B818F50C9D5FC8F2F8CBF2BB29B66A193F7FACC7188F9ABB5AF340

Boot verified 0.8.2 on both S3 boards, dashboard TX inactive and
simulator stopped with zero attempts. P4 v3.2 reported SPEEDO a8dc76d,
32 MB flash and app_main returned. No physical traffic or visual test.
Verify display, board pins and isolated two-bus wiring before bench testing.

## 2026-12-23 · Dedicated dashboard CAN BENCH

Branch `feature/v0.8.2` from `1ccb7dfc3f8d96e9f84b7457aca10ea23215d894`. Owner approved CAN1 dashboard,
CAN2 MS3, CAN3 TurboLamik and isolated bench-only transmitter/receiver
development. [Shared contract](docs/DASH_CAN_082.md) defines dedicated
standard IDs 0x500/501/502, 500 kbps, mandatory BENCH marker, independent
validity, per-ID sequence, explicit expiry and two separate bench buses.
Gateway and Simulator V0.8.2; SPEEDO matching CAN branch.
Waveshare XC-family official schematic/page 2 PCB layout verifies GPIO4/5
are on expansion header; preserve historical SPEEDO TX5/RX4, physical
board/silkscreen still needs local inspection. Previous branches unchanged.

Gateway default listen-only; confirmed temporary CAN1 no-ack single-shot
bench session stops on command, 120 s deadline, TX failure/timeout/bus
off, restoring listener if driver permits. CAN2/3 listen-only unchanged.
Gateway publishes CAN2 fresh MS3 VSS/MAP-minus-baro, and only existing
SIM trip/odo snapshots. Simulator adds DASH profile and dropout; old
profiles unchanged. SPEEDO opt-in receive-only build accepts marked bench
frames, ages independently, discards overflow/backlog, retains approved demo.

Host C regression suites passed, including exact bytes, driver-stub mode
switching/fault handling, receiver validation/backlog, old demo/profile
behavior, and pure cross-repo end-to-end integration. Tested file content
does not establish ESP-IDF compilation or physical timing/throughput.
No flash, physical traffic, sensor calibration, rendered pixels/FPS,
saved config, storage format, vehicle tune, control or real mileage change.
Owner should test the direct simulator-to-SPEEDO path then the isolated
two-bus Gateway path. Other gauge/control repos reviewed; no active wire
transport there; no modifications to those repos. The older Drive registry
still records RS485; contract supersedes it. Future production origin,
source selection and control/page IDs are explicitly deferred.


## 2026-12-23 · V0.8.1 development branch

Branch `feature/v0.8.1` from main `d76c12c4e560f3f14025f4c7d9bd04685e18ba08`; peer
`Avenger454/CAN-Simulator` same branch. Main remains V0.8.0.
Contract `tunes-20261223-b`: [telemetry contract](docs/TELEMETRY_081_CONTRACT.md).
MS3 group 1/13/31/42/53/59 optional observations at documented vendor
IDs, independent group freshness and RAM clear on Gateway; eight synthetic
MS3-only scenarios and dropout slot accounting on Simulator. Current tune
enables only 0/2/3; no real ECU settings changed. Raw ID1600 and legacy
benchmark payloads unchanged. Shared header and contract remain identical.

Validation: host C tests on both repositories passed, including independent
literal optional frames, malformed/stale handling, all scenario encodings,
fake driver scheduling/finite counts/idle guards, original profile regression,
and cross-repository real decoder with simulator fixtures across three logical
buses. ESP-IDF 5.5.6 unavailable in the host environment; firmware build,
flash, on-wire timing/delivery, actual sensor calibration and physical
validation remain pending. No hardware activity, saved timing, GPIO, FRAM
layout, tune files, or downstream wire protocol changed.

Next: checkout matching branches and build/flash locally; follow the
contract's cruise/dropout bench checks and replay original benchmark.
Confirm optional group definitions using current firmware capture before
enabling in a copied ECU tune. Follow-up gauge integration requires an agreed
downstream contract; TCU interpretation/control and real accounting deferred.


## 2026-12-23 · V0.8.0 merged to main

The owner reported validation and confirmed V0.8.0 running on both the Gateway and CAN-Simulator, then authorized merging. [PR #6](https://github.com/Avenger454/Gateway/pull/6) merged the existing feature/v0.8 firmware revision `13453f88c1d1f0db1291d99aa09e274aa602dee4` into main at `1c665224db999d34ff8dead89b04a6144d8917fc`. The peer's [PR #1](https://github.com/Avenger454/CAN-Simulator/pull/1) merged at `24647e841bbef061d6e0e98a1aa7b9a385eea910`. Both main branches now declare PROJECT_VER 0.8.0. The shared contract `tunes-20261218-a` and byte-identical `main/tune_can.h` were verified on both main branches after merging.

The initial MS3 group 0/2/3 decoder and per-bus freshness diagnostics are now on main. All three CAN interfaces remain listen-only; FRAM totals remain bench simulation only.

Verification: prior host-test evidence is retained below. No fresh build, flash, physical traffic, serial capture, or new FRAM test was performed during the merge. No new test logs or running-image hashes accompanied the owner's confirmation; this is a user-confirmed bench baseline, not independent vehicle qualification. No GPIO, firmware settings, CAN definitions, tune files or persistent-storage layouts were changed during the merge or this documentation update.

Next: synchronize local main branches in VS Code after preserving any local work. Continue verified MS3 and TCU message decoding; ID1600 is still raw and uncalibrated, legacy AFR is diagnostic only, and display/control integration and real vehicle accounting remain pending. Preserve simulator isolation and regression checks. Historical status entries below describe their recorded revisions, not the current main version.

## 2026-12-18 · Initial 0.8 tune CAN implementation

Branch `feature/v0.8`, starting revision `60d5fa4`. Peer repositories are
`Avenger454/Gateway` and `Avenger454/CAN-Simulator`, both `feature/v0.8`.
Contract: `tunes-20261218-a`; see [CAN contract](docs/INITIAL_CAN_CONTRACT.md)
for tune hashes, provenance, frame table, console examples and handoff sequence.

Added main/telemetry.c and telemetry.h, native and queued MCP receive hooks, and vehicle status. Per-bus decoding is main-task owned; 500 ms freshness and malformed-frame accounting are independent per group. Existing simulated accounting remains the only source for stored totals.

MS3 advanced realtime base is **1536**, not default 1520 or dash 1512.
Groups 0/2/3 are supported. ID1600 remains **raw and uncalibrated**: matching
MS3 CANADC11/12/13 receive fields does not prove TCU units or encoding.
TCU v2 is disabled in the reviewed tune; no v2 frames or torque-control actions
were added. AFR in MS3 group3 is deprecated and diagnostic only. Authoritative
AFR, speed, semantic gear/temp/torque, dynamic shift scenarios, display transport
and control integration are follow-up work. No tune files were modified.

Validation performed in Linux host environment:

- Gateway C11 tests passed with -Wall -Wextra -Werror -pedantic: literal vendor
  frames, byte order, signed temperatures, scaling, malformed DLC, timestamp
  ordering, unrelated IDs, extended/RTR rejection, three-bus isolation and expiry.
- Simulator fixture tests passed: 200-frame allocation, exact expected bytes,
  MS3-only profile and sequence wrap. Real command/scheduler source also passed
  with a fake TWAI driver: stopped default, idle/pending guards, finite runs,
  raw profile, original mixed benchmark, stop and invalid commands.
- Shared contract headers are byte-identical. Cross-repo fixture/decoder tests
  passed; git diff --check passed.
- ESP-IDF is absent in this environment. **Firmware build NOT run.** Host
  stubs do not validate SDK integration, electrical timing or on-wire delivery.
- No flash, serial session, physical traffic, FRAM writes or hardware tests.

Next in VS Code: save local edits, fetch/pull feature/v0.8 in BOTH repositories,
review the contract and run idf.py build under ESP-IDF 5.5.6/esp32s3 before
flashing. Then use the authorized isolated bench to compare per-ID counts and
freshness on all three Gateway buses. Disable the sequence benchmark validator
for vehicle payloads. Retain benchmark regression as a separate profile.

Coordination scope: both sender/receiver implementations in this change share
the exact contract. SPEEDO main protocol-loader tree and DashControl_S3 README
were reviewed for downstream scope; no display/control message is introduced.
SPEEDO main MegaSquirt JSON uses base 1520 and labels legacy AFR as lambda;
it is not compatible with this tune without a separate reviewed change.
DashControl_S3 main has no CAN protocol paths. Full downstream rollout is deferred.
All earlier hardware measurements below apply to their recorded revisions only.

**2026-12-18 · Main firmware `0.7.3-stage6b` · Development firmware `0.8.0`**

The main firmware integrates the tested adaptive scheduling
baseline from `a267f79` and retains the project instructions from `f3153f2`.
It uses a dedicated MCP worker, receive queues, persistent native timing
and a 1 kHz tick. The merge adds no firmware changes to the tested build.

**Bench simulation only.** The firmware listens on three CAN interfaces and
reports sensor data. Fixed example inputs still drive all accumulated totals.
No production odometer or vehicle integration has been verified.

## 2026-12-18 · Gateway 0.8.0 development

Local branch `feature/v0.8` starts at main merge `14623de`. Only the version and
documentation changed. Adaptive CAN scheduling remains unchanged.

ESP-IDF 5.5.6 built the 329,392-byte ESP32-S3 application. Esptool
confirmed version `0.8.0`, a valid checksum and a valid image hash.
File SHA-256 is `BD281B93A56DC992C1A3AA91FE5959F6028D750AA2143044A3FCE26AE679EAA1`.

Flashed only the Gateway application on COM12 at `0x10000` and verified
the flash hash. The console changed from `0.7.3-stage6b` to `0.8.0` after
reboot. All three interfaces reported 500 kbps. CAN2 and CAN3 were ready
with adaptive scheduling. The idle check saw zero frames and no reported
CAN or SPI errors. No traffic test was run. CPU headroom under vehicle traffic and
live decoding remain unverified. Next, verify MegaSquirt and TurboLamik
message definitions before implementing decoders.

## 2026-12-18 · Application development baseline

Adaptive scheduling is now the local startup default for CAN2 and CAN3.
Retain RX STATUS, 250 kHz hardware SPI, 1 ms worker delay, listen-only
operation and 500 kbps defaults on all three CAN interfaces. Existing
saved bitrates still take precedence. Fixed scheduling and diagnostics
remain available for troubleshooting.

ESP-IDF 5.5.6 build and QEMU capture, initialization and receive checks
passed, including the adaptive startup setting and temporary fixed mode.
Local application SHA-256
`C3882749825010B9072AF42B22B09CA5B0AD6EEE11367E1DE66B51DCFF0C86CE`.
The new and previously installed builds share version 0.7.3-stage6b and
size 329392 bytes. Flashed only the Gateway application on COM12 at
0x10000 and verified the flash hash. After reboot, the console reported
adaptive scheduling, RX STATUS, 1 ms polling and 500 kbps active and
saved on all three interfaces. Both MCPs initialized on their first
attempt at 250 kHz hardware SPI and reported listen-only mode 0x60.
Bench validation was off and the simulator remained stopped. This was
a boot check. The endurance results below used the earlier image with
adaptive mode selected at runtime.

Prioritize MegaSquirt and TurboLamik decoding from verified broadcast
definitions, signal validation and expiry, then display and control
integration. Coordinate CAN ID or payload changes with both repositories.
CPU headroom, intermittent overflow indications and simultaneous real
vehicle traffic remain open for vehicle qualification. Keep simulation
isolated from production records.

## 2026-12-17 · Adaptive endurance with peripheral sampling

Gateway 0.7.3-stage6b and simulator 0.1.0 unchanged. Adaptive scheduling,
RX STATUS, hardware SPI 250 kHz, 1 ms polling. Isolated mixed 8-byte
standard/extended frames at 500 kbps. Three separate ten-minute blocks
with sequence and counter resets. TX order attempts/submissions/completions,
RX order CAN1/CAN2/CAN3. Host timing includes serial latency through
submission notice. Immediate first submission skews the short check.
Estimated utilization uses 121 bits/frame before stuffing.

| Run | Seconds | Target / measured fps | Load | TX | RX unique | Overflow CAN2/CAN3 |
|---|---:|---:|---:|---|---|---|
| Check | 0.904 | 10 / 11.06 | 0.27% | 10/10/10 | 10/10/10 | 0/0 |
| S1 | 599.981 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/60000 | 3/5 |
| S2 | 599.986 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/60000 | 8/7 |
| S3 | 599.986 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/60000 | 6/6 |
| Burst | 2.035 | 500 / 491.40 | 11.89% | 1000/1000/1000 | 1000/1000/1000 | 0/0 |

All 15 dumps complete. No missing, invalid, duplicate or reordered
sequences, queue drops or SPI driver errors. All 35 EFLG readings were
40 hex twice then 00 after clear. Each record's expected sequence was
4 or 5 above the nearest CAN1 status count in the same block. The MCP
worker prints reports, so console output may affect servicing. Different
RTOS and timer timebases preclude direct timestamp alignment. Compare
matched runs with and without periodic status reports before attributing
cause. Productive follow-ups were 12554/179949 sustained and 341/499 burst.

Thirty in-run probes plus baseline and final checks showed GPS fix,
increasing valid GPS counts, no bad GPS sentences, varying four-channel
ADC readings, zero ADC or FRAM write errors, and trips ready. Host version
response latency 9–48 ms, median 29 ms under load. No watchdog or reset
message observed, uptime advanced. CPU utilization unavailable with runtime
stats disabled. Peripheral accuracy and timing deadlines unverified.
Retained fixed default and restored fixed mode. Simulator stopped at 10 fps
standard mode, validation disabled. Logs in Gateway build/spi-diag/
adaptive-endurance.txt and adaptive-health.txt.

## 2026-12-17 · Physical fixed and adaptive burst comparison

Gateway 0.7.3-stage6b COM12 application only, 329392 bytes, verified
SHA-256 57EA1B4F55E17DB0C42DAA5ECF835EF1E48B8F24079CD63F5E01E68EFDFEA7C8.
Simulator 0.1.0 COM13 isolated 500 kbps mixed standard/extended 8-byte
traffic. RX STATUS, 250 kHz SPI and 1 ms delay throughout. Six pairs
alternated which mode ran first. Each separate burst targeted 500 fps
with 1000 attempts, submissions and completions. Host elapsed through
submission notice includes serial latency. Estimated load uses 121 bits
per frame before stuffing. Unique RX order CAN1/CAN2/CAN3. Overflow,
maximum read gap and gap counts are CAN2/CAN3. Last column counts
shared follow-up passes that received frames over all follow-up passes.

| Schedule | Seconds | fps | Load | RX unique | Overflow | Max gap us | Gaps ≥4 ms | Productive/extra |
|---|---:|---:|---:|---|---|---|---|
| fixed 1 | 2.020 | 495.05 | 11.98% | 1000/1000/1000 | 0/0 | 4926/4930 | 249/249 | 0/0 |
| adaptive 1 | 2.007 | 498.26 | 12.06% | 1000/1000/1000 | 0/0 | 4924/4896 | 47/51 | 460/484 |
| adaptive 2 | 2.011 | 497.27 | 12.03% | 1000/1000/1000 | 0/0 | 3692/3177 | 0/0 | 499/501 |
| fixed 2 | 2.013 | 496.77 | 12.02% | 1000/1000/1000 | 166/166 | 5519/5352 | 250/249 | 0/0 |
| fixed 3 | 2.004 | 499.00 | 12.08% | 1000/1000/1000 | 127/115 | 5390/5373 | 250/249 | 0/0 |
| adaptive 3 | 2.001 | 499.75 | 12.09% | 1000/1000/1000 | 0/0 | 3750/3477 | 0/0 | 499/501 |
| adaptive 4 | 2.012 | 497.02 | 12.03% | 1000/1000/1000 | 0/0 | 4810/4805 | 95/105 | 354/545 |
| fixed 4 | 2.004 | 499.00 | 12.08% | 1000/1000/1000 | 0/0 | 4942/5175 | 247/249 | 0/0 |
| fixed 5 | 2.011 | 497.27 | 12.03% | 1000/1000/1000 | 0/0 | 4919/4918 | 248/249 | 0/0 |
| adaptive 5 | 2.006 | 498.50 | 12.06% | 1000/1000/1000 | 0/0 | 3909/4742 | 0/1 | 335/500 |
| adaptive 6 | 2.019 | 495.29 | 11.99% | 1000/1000/1000 | 0/0 | 4944/4903 | 39/44 | 452/492 |
| fixed 6 | 2.001 | 499.75 | 12.09% | 1000/1000/1000 | 163/163 | 5315/5660 | 246/247 | 0/0 |

All 36 receiver dumps complete. No missing, invalid, duplicate or reordered
frames, queue drops or SPI driver errors. Fixed recorded 2982 read gaps
of at least 4 ms and 900 overflow indications. Adaptive recorded 382
such gaps (87.2% fewer) and zero overflow indications. All 48 sampled
fixed overflow events read 40 hex twice and 00 after clearing.
Adaptive follow-ups received frames on 2599 of 3023 passes (86.0%).
Delivery was complete in both modes. CPU cost, effects on other tasks
and sustained performance remain unverified. Compare extended runs and
other task responsiveness before changing defaults. Restored fixed,
RX STATUS, 1 ms delay. Simulator stopped at 10 fps standard mode and
bench validation disabled. Gateway log in
`build/spi-diag/schedule-bursts.txt`.

## 2026-12-17 · Selectable worker scheduling

Local Gateway 0.7.3-stage6b image, 329392 bytes, SHA-256
57EA1B4F55E17DB0C42DAA5ECF835EF1E48B8F24079CD63F5E01E68EFDFEA7C8.
This image was flashed in the physical comparison above. Added a
temporary adaptive option with two reads per channel per visit and
one immediate follow-up pass after traffic. Fixed remains the default.
Both modes retain the configured delay after each cycle. New shared
pass counters appear in `can all`. See README for commands.

ESP-IDF 5.5.6 build and QEMU capture, initialization and receive tests
passed. Simulated scheduling checks covered idle, busy and one-sided
traffic, visit limits, channel order, GPIO testing and the bench guard.
CPU impact, timing and physical delivery remain unverified. After
authorized flash compare fixed and adaptive bursts with RX STATUS,
250 kHz SPI and 1 ms polling held constant. Check sequence gaps,
overflow counts, productive passes and responsiveness of other tasks.

## 2026-12-17 · Physical buffer timing and overflow comparison

Gateway 0.7.3-stage6b COM12 application only, 328656 bytes, verified
SHA-256 4BC3023EF18EAC33F4F613009BBD846B77A9A4190DFCBFAE113501368FD6AD9B.
Simulator 0.1.0 COM13 isolated 500 kbps mixed 8-byte standard/extended
traffic. Hardware SPI 250 kHz and 1 ms polling. Each separate burst
targeted 500 fps with 1000 attempts, submissions and completions.
Host elapsed through submission notice includes serial latency. Load
assumes 121 bits per frame before stuffing. Unique RX order CAN1/CAN2/CAN3.
Other pairs are CAN2/CAN3. Max gaps are between buffer completions.

| Source | Seconds | fps | Load | RX unique | Overflow | Max gap us | Samples |
|---|---:|---:|---:|---|---|---|---|
| CANINTF 1 | 2.016 | 496.03 | 12.00% | 1000/1000/1000 | 0/0 | 4988/5290 | 0/0 |
| RX STATUS 1 | 2.020 | 495.05 | 11.98% | 1000/1000/1000 | 0/0 | 4949/4923 | 0/0 |
| CANINTF 2 | 2.004 | 499.00 | 12.08% | 1000/1000/1000 | 0/0 | 5012/5015 | 0/0 |
| RX STATUS 2 | 2.015 | 496.28 | 12.01% | 1000/997/1000 | 117/117 | 6371/6682 | 8/8 |
| CANINTF 3 | 2.020 | 495.05 | 11.98% | 1000/998/999 | 166/165 | 6829/6435 | 8/8 |
| RX STATUS 3 | 2.011 | 497.27 | 12.03% | 1000/1000/1000 | 166/167 | 5322/5371 | 8/8 |
| CANINTF 4 | 2.014 | 496.52 | 12.02% | 1000/1000/1000 | 161/162 | 6454/6441 | 8/8 |
| RX STATUS 4 | 2.000 | 500.00 | 12.10% | 1000/1000/1000 | 0/0 | 5024/4921 | 0/0 |
| CANINTF 5 | 2.023 | 494.32 | 11.96% | 1000/1000/1000 | 25/19 | 5405/5376 | 8/8 |
| RX STATUS 5 | 2.013 | 496.77 | 12.02% | 1000/1000/1000 | 0/0 | 4940/4961 | 0/0 |
| CANINTF 6 | 2.003 | 499.25 | 12.08% | 1000/1000/1000 | 0/0 | 5006/5764 | 0/0 |
| RX STATUS 6 | 2.006 | 498.50 | 12.06% | 1000/1000/1000 | 0/0 | 4725/4745 | 0/0 |

Both methods missed three sequences across six bursts each. RX STATUS
pair 2 missed CAN2 309, 334 and 346. CANINTF pair 3 missed CAN2 11
and 908 and CAN3 726. Each jump occurred in a visit starting with a
6314–6829 us read gap, then two consecutive frames before one missing
sequence. Gaps up to 6454 us also occurred without loss. The short
612–658 us read gap on the jump itself followed the longer delay.
This is consistent with receive-buffer pressure, not proof of cause.

All 80 sampled EFLG indications read 40 hex twice and 00 after clearing.
1265 overflow events were counted across both MCPs, including bursts
with complete delivery. Only the first eight indications per controller
per burst were sampled. Extra readbacks can affect timing. No duplicates,
reordering, invalid frames, rejected selections, SPI driver errors or
queue drops. Next compare the same workload with reduced worker delays
during active traffic and measure the impact on other tasks. Restored
RX STATUS, 1 ms polling, simulator stopped at 10 fps standard mode,
bench validation disabled. All 36 receiver dumps in Gateway
`build/spi-diag/overflow-bursts.txt`.

## 2026-12-17 · Receive-buffer intervals and overflow readback

Local Gateway 0.7.3-stage6b image, 328656 bytes, SHA-256
4BC3023EF18EAC33F4F613009BBD846B77A9A4190DFCBFAE113501368FD6AD9B.
This image was flashed in the physical comparison above.
Bench dumps now summarize per-channel buffer completion intervals and
include read gaps on slow visits and jumps. The first eight overflow
indications per controller capture EFLG confirmation and clear results.
Only successful sampled clear commands trigger an extra readback.

ESP-IDF 5.5.6 build and QEMU capture, initialization and receive tests
passed. Tests cover timing, reset, flag masks, failed clears and readbacks,
sample limits and disabled capture. Physical timing impact remains unknown.
After authorized flash repeat paired bursts and compare read gaps and
overflow readbacks against missing sequences before changing scheduling.

## 2026-12-17 · Six additional service timing pairs

Unchanged Gateway 0.7.3-stage6b and simulator 0.1.0 on the isolated
500 kbps bench. SPI 250 kHz, 1 ms polling, mixed standard/extended
8-byte frames at 500 fps configured. Each separate burst had 1000
attempts, 1000 submissions, 1000 completed transmissions and 1000
unique frames on each of CAN1, CAN2 and CAN3. Host duration includes
serial latency through submission notice. Load estimated at 121 bits
per frame before stuffing. Pairs are CAN2/CAN3.

| Source | Seconds | Measured fps | Load | Max service interval ms | Overflow events |
|---|---:|---:|---:|---|---|
| CANINTF 1 | 2.014 | 496.52 | 12.02% | 5.255/5.268 | 81/83 |
| RX STATUS 1 | 2.014 | 496.52 | 12.02% | 5.469/5.331 | 0/0 |
| CANINTF 2 | 2.014 | 496.52 | 12.02% | 4.97/5.785 | 0/0 |
| RX STATUS 2 | 2.013 | 496.77 | 12.02% | 4.89/4.933 | 0/0 |
| CANINTF 3 | 2.000 | 500.0 | 12.1% | 4.957/4.985 | 0/0 |
| RX STATUS 3 | 2.023 | 494.32 | 11.96% | 5.193/5.195 | 11/10 |
| CANINTF 4 | 2.020 | 495.05 | 11.98% | 5.613/5.314 | 165/166 |
| RX STATUS 4 | 2.028 | 493.1 | 11.93% | 5.224/5.261 | 166/166 |
| CANINTF 5 | 2.014 | 496.52 | 12.02% | 6.44/6.455 | 166/165 |
| RX STATUS 5 | 2.005 | 498.75 | 12.07% | 4.913/5.188 | 5/7 |
| CANINTF 6 | 2.000 | 500.0 | 12.1% | 5.317/5.785 | 60/49 |
| RX STATUS 6 | 2.011 | 497.27 | 12.03% | 5.501/5.498 | 0/0 |

All 36 receiver dumps complete. No missing sequences, jumps, invalid
frames, duplicates, reordering, SPI driver errors or queue drops.
CANINTF pair 5 logged 6.440 ms across sequences 43–44 on CAN2 and
6.455 ms across 31–32 on CAN3 without gaps. Both exceed the earlier
failed burst's 6.301 ms maximum. Service interval alone cannot establish
loss. Earlier losses remain unresolved. Keep RX STATUS and measure
time between actual buffer reads before changing scheduling. Simulator
stopped in standard mode at 10 fps, bench validation off, RX STATUS
restored. Gateway log in `build/spi-diag/timing-repeat.txt`.

## 2026-12-17 · Physical service timing burst regression

Gateway COM12 application only, 0.7.3-stage6b, 326896 bytes, verified
SHA-256 769E6ECFBB1861605984BCCA79A1DF2D71BA6F45D1461B63351E44ACF537A589.
Isolated simulator 0.1.0 on COM13, 500 kbps mixed standard/extended
8-byte frames, 250 kHz SPI, 1 ms polling. Each separate burst targeted
500 fps with 1000 attempts, submissions and completed transmissions.
Host duration through submission notice includes serial latency. Load
assumes 121 bits per frame before stuffing. RX unique order CAN1/CAN2/CAN3.
Other pairs are CAN2/CAN3. Long visits include a valid frame and start
at least 4 ms after the previous visit. Max is the overall visit interval.

| Source | Seconds | fps | Load | RX unique | Long visits | Max ms | Overflow events |
|---|---:|---:|---:|---|---|---|---|
| CANINTF 1 | 2.008 | 498.01 | 12.05% | 1000/1000/1000 | 230/182 | 5.603/5.610 | 164/164 |
| RX STATUS 1 | 2.000 | 500.00 | 12.10% | 1000/1000/1000 | 248/248 | 5.214/5.195 | 165/165 |
| CANINTF 2 | 2.014 | 496.52 | 12.02% | 1000/1000/1000 | 249/249 | 5.314/5.263 | 166/166 |
| RX STATUS 2 | 2.014 | 496.52 | 12.02% | 1000/1000/1000 | 249/249 | 4.955/5.202 | 83/83 |
| CANINTF 3 | 2.023 | 494.32 | 11.96% | 1000/1000/1000 | 249/250 | 5.791/5.262 | 79/75 |
| RX STATUS 3 | 2.013 | 496.77 | 12.02% | 1000/1000/1000 | 249/249 | 5.555/5.736 | 0/0 |

All 18 dumps complete. No missing, invalid, duplicate or reordered
frames, MCP queue drops, SPI driver errors or sequence jumps. Overflow
indications occurred despite complete delivery. No recurrence of the
previous 6.301 ms maximum or burst loss. Timing causality unresolved.
Retain RX STATUS and repeat paired bursts to capture intermittent losses
before changing scheduling. Restored RX STATUS at 1 ms, bench validation
off, simulator stopped in standard mode at 10 fps. Gateway log in
`build/spi-diag/timing-bursts.txt`.

## 2026-12-17 · Service interval and sequence diagnostics

Local Gateway 0.7.3-stage6b build only, 326896 bytes, SHA-256
769E6ECFBB1861605984BCCA79A1DF2D71BA6F45D1461B63351E44ACF537A589.
This image was flashed in the physical regression above.
MCP bench dumps retain the 16 longest visit intervals of at least 4 ms
with a valid frame and the first 16 forward jumps regardless of interval.
Each record includes visit and frame timestamps, adjacent sequences and
the expected sequence's presence at dump time. No extra SPI reads,
changes to polling policy or persistent writes.

ESP-IDF 5.5.6 build, QEMU capture, initialization and receive tests passed.
Timing cases included the threshold boundary, multiple frames per visit,
late arrivals, visits without valid frames, capacity and reset. Physical
timing overhead and the cause of burst loss remain unverified. After
authorized flash repeat the paired bursts and compare jump records with
the final missing list and service intervals under each polling source.

## 2026-12-17 · CANINTF-first burst comparison

Gateway 0.7.3-stage6b unchanged, SPI 250 kHz, 1 ms polling. Simulator
0.1.0, isolated 500 kbps, mixed standard/extended 8-byte frames. Each
separate burst targeted 500 fps with 1000 attempts, submissions and
completed transmissions. B2 initially showed 999 completed and one
pending. Final status confirmed 1000 before reset. The script stopped
between B2 and A2, then resumed the remaining three runs.
B = CANINTF, A = RX STATUS. Elapsed from count command to submission
notice includes host latency. Rate is N/elapsed, load assumes 121 bits
per frame before stuffing. RX counts are unique CAN1/CAN2/CAN3.
Other pairs are CAN2/CAN3. Service intervals in ms measure time between
worker visits including brief idle margins, not SPI transaction duration.

| Run | Seconds | fps | Load | RX | Overflow | Mean interval | Max interval | RXB1 reads |
|---|---:|---:|---:|---|---|---|---|---|
| B1 | 2.006 | 498.50 | 12.06% | 1000/1000/1000 | 0/0 | 3.091/3.090 | 4.957/4.955 | 249/250 |
| A1 | 2.013 | 496.77 | 12.02% | 1000/1000/1000 | 0/0 | 2.482/2.483 | 4.718/3.786 | 333/332 |
| B2 | 1.999 | 500.25 | 12.11% | 1000/1000/962 | 80/80 | 2.873/2.873 | 5.793/6.301 | 279/282 |
| A2 | 2.015 | 496.28 | 12.01% | 1000/1000/1000 | 82/83 | 3.040/3.040 | 5.198/4.929 | 250/249 |
| B3 | 2.000 | 500.00 | 12.10% | 1000/1000/1000 | 74/68 | 3.095/3.096 | 5.302/4.965 | 250/249 |
| A3 | 2.011 | 497.27 | 12.03% | 1000/1000/1000 | 0/0 | 2.985/2.986 | 5.502/5.467 | 253/254 |

B2 CAN3 received all 500 extended and 462 standard frames. First 16
missing sequences were 548 through 728 in steps of 12. The longest
service gap was on this receiver, but its timing relative to losses is
unknown. No invalid, duplicate or reordered frames, queue drops, SPI
driver errors or rejected selections. RXB1 counts measure use, not
occupancy. Keep RX STATUS. Next capture service gaps alongside sequence
numbers to test the timing hypothesis. Simulator stopped, standard 10 fps,
validation off, RX STATUS restored. Gateway logs in build/spi-diag/
reverse-bursts.txt and reverse-finish.txt contain all 18 receiver dumps.

## 2026-12-17 · Physical RX STATUS and CANINTF comparison

Gateway 0.7.3-stage6b COM12 application only, 325312 bytes, verified
SHA-256 72E4BAAFCF36FA5F62637271CA19C895C3D3F5D50E2429812BB1E2BB817C91B0.
Isolated simulator 0.1.0 COM13, 500 kbps mixed standard/extended 8-byte
frames, hardware SPI 250 kHz, 1 ms polling. RX STATUS ran first (A),
then CANINTF (B). TX counts are attempts/submissions/completions. RX
order is CAN1/CAN2/CAN3. Host timing includes serial latency from count
command to submission notice. N/elapsed overstates short runs due to
immediate first submission. Load assumes 121 bits before stuffing.

| Run | Seconds | Target / measured fps | Est. load | TX | RX counted and unique |
|---|---:|---:|---:|---|---|
| A check | 0.906 | 10 / 11.04 | 0.27% | 10/10/10 | 10/10/10 |
| A sustained | 599.985 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/59999 |
| A burst | 2.004 | 500 / 499.00 | 12.08% | 1000/1000/1000 | 1000/1000/1000 |
| B check | 0.918 | 10 / 10.89 | 0.26% | 10/10/10 | 10/10/10 |
| B sustained | 600.000 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/59999 |
| B burst | 2.000 | 500 / 500.00 | 12.10% | 1000/1000/1000 | 1000/955/1000 |

Both sustained runs failed. A missed CAN3 sequence 45016 at a 64 hex
rejection with INT transitioning low to high. B missed CAN3 sequence
5605 with no corresponding rejection. All three B rejections had INT
high throughout and no gap. B used direct polling for all 366911/367116
CAN2/CAN3 sustained polls. A used zero direct polls. The RX STATUS
instruction alone cannot explain all observed losses. Bench zero-header
recoveries were 14/14 for A and 5/5 for B. No duplicates, reordering,
MCP queue drops or SPI driver errors. Burst overflow events were 83/82
for A and 94/93 for B. B lost 45 CAN2 sequences (44 standard, 1 extended)
with no rejected selections. First missing 457 then 482 through 650 at
12-frame intervals in the first 16 listed. One run per source cannot
establish causation. Repeat bursts in reverse order and compare service
times and buffer occupancy before changing defaults.

RX STATUS restored, polling active at 1 ms. Simulator stopped, standard
mode at 10 fps, bench validation disabled. All 18 dumps saved in Gateway
`build/spi-diag/source-comparison.txt`.

## 2026-12-17 · Selectable MCP polling source

Local 0.7.3-stage6b image, 325312 bytes, SHA-256
72E4BAAFCF36FA5F62637271CA19C895C3D3F5D50E2429812BB1E2BB817C91B0.
This image was flashed in the comparison above.
Added temporary `can poll source canintf` and `can poll source rxstatus`
for both MCP controllers. Startup retains RX STATUS. Direct polling
reads CANINTF at 0x2C and masks RX0IF/RX1IF, including on retries.
Reports identify the source and separate direct polling counters.

ESP-IDF 5.5.6 build and QEMU capture, initialization and receive checks
passed. Simulated direct polling issued no RX STATUS commands. Hardware
timing, command switching and delivery remain unverified. Next flash with
authorization and compare both sources with identical mixed traffic at
250 kHz SPI and 1 ms polling. Check CAN3 gaps, rejected selections, zero
recoveries and burst overflows. The SPI command error remains a hypothesis.

## 2026-12-17 · Extended rejection regression

Installed Gateway 0.7.3-stage6b and simulator 0.1.0 unchanged. Isolated
500 kbps mixed standard/extended 8-byte frames, hardware SPI 250 kHz,
1 ms poll. Three separate zero-based endurance blocks with dumps and
counter resets between them. TX counts are attempts/submissions/completions.
RX unique order is CAN1/CAN2/CAN3. Host elapsed includes serial latency
from count command to submission notice. N/elapsed overstates short runs
due to immediate first submission. Load assumes 121 bits before stuffing.

| Run | Seconds | Target / measured fps | Est. load | TX | RX counted and unique |
|---|---:|---:|---:|---|---|
| Check | 0.914 | 10 / 10.94 | 0.26% | 10/10/10 | 10/10/10 |
| S1 | 599.994 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/59999 |
| S2 | 599.987 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/59999 |
| S3 | 599.984 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/60000 |
| Burst | 2.008 | 500 / 498.01 | 12.05% | 1000/1000/1000 | 1000/1000/1000 |

Endurance failed on CAN3. All five rejected selections were RXB0 with
CANINTF 00. INT was low before RX STATUS and high before flag verification
for both gaps. S1 missed 2290 (status 64 hex), S2 missed 27513 (C7 hex).
INT stayed high for the other three rejections with no gap (expected
24420, 16928 and 18861). In both gaps the returned status matches the
missing frame's first ID byte. In the other three it matches the previous
frame's first ID byte. The RX STATUS and READ RXB0 commands (B0 and 90
hex) differ by one bit. Possible command misinterpretation is unverified.
Next compare CANINTF polling in place of RX STATUS on the same bench.

All 15 dumps complete, no duplicates or reordering. Bench-only zero
rejection/recovery totals were 16/16 on CAN2 and 17/17 on CAN3.
No sustained overflow events, SPI driver errors or queue drops. One
overflow indication per MCP during the burst with full delivery.
Simulator stopped at 10 fps standard mode, bench validation off.
Gateway log in `build/spi-diag/extended-rejection.txt`.

## 2026-12-17 · Physical rejected selection regression

Gateway 0.7.3-stage6b application only on COM12, 324640 bytes, verified
SHA-256 30DC477090A9291CED03100BD114EC72B9957FCFD2D9F518BABC4C55D0AF6DBF.
Isolated simulator 0.1.0 COM13, 500 kbps mixed standard/extended 8-byte
frames, 250 kHz hardware SPI and 1 ms polling. TX counts are attempts,
submissions and completions. RX order is CAN1/CAN2/CAN3. Host timing
includes serial latency from count command through submission notice.
N/elapsed overstates short runs due to the immediate first frame.
Estimated load assumes 121 bits per frame before stuffing.

| Run | Seconds | Target / measured fps | Est. load | TX | RX counted | RX unique |
|---|---:|---:|---:|---|---|---|
| Check | 0.913 | 10 / 10.95 | 0.27% | 10/10/10 | 10/10/10 | 10/10/10 |
| Sustained | 599.983 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/60000 | 60000/60000/60000 |
| Separate burst | 2.018 | 500 / 495.54 | 11.99% | 1000/1000/1000 | 1000/1000/1000 | 1000/1000/1000 |

All nine dumps complete. No missing, duplicate or reordered sequences.
During endurance CAN3 rejected one RXB0 selection (RX STATUS 64 hex,
CANINTF 00, INT high throughout). Sequence 44400 preceded rejection by
1655 us and 44401 followed 9103 us later. No gap here. Prior CAN3 losses
remain unexplained. Bench-only validation rejected 10 CAN2 and 5 CAN3
all-zero headers. Each expected sequence followed within 625–635 us.
CAN3 logged one unconfirmed overflow indication. No confirmed overflow,
SPI driver errors or MCP queue drops. Simulator stopped in standard mode
at 10 fps, validation disabled. Repeat to assess consistency before
relying on the result. Gateway log in `build/spi-diag/rejection-traffic.txt`.

## 2026-12-17 · Rejected selection diagnostics

Gateway 0.7.3-stage6b local build only, 324640 bytes, SHA-256
30DC477090A9291CED03100BD114EC72B9957FCFD2D9F518BABC4C55D0AF6DBF.
This build was flashed in the physical regression above. MCP bench
dumps now preserve 16 rejected selections per channel independently
of frame samples, including timestamps, CANINTF, INT levels, RX STATUS,
buffer selection, adjacent valid sequences and expected sequence presence
at dump time. No extra SPI transactions or receive policy changes.

ESP-IDF 5.5.6 build and QEMU capture, initialization and receive checks
passed. Tested paired selections, consecutive rejections, late arrivals,
missing neighbors, capacity and reset. No physical verification yet.
After authorized flash repeat the isolated regression and compare
rejections against final missing sequences. The cause of the prior
CAN3 gaps at 18220 and 34619 remains unresolved.

## 2026-12-17 · Physical defensive receive regression

Gateway 0.7.3-stage6b application only on COM12, 323024 bytes, verified
SHA-256 28C40C5DD07CFB5CE53E87A4C7B6161C5C303DB4C2F5F90031C5DA73D618F57D.
Simulator 0.1.0 COM13, isolated 500 kbps mixed standard/extended 8-byte
frames, hardware SPI 250 kHz, 1 ms polling. TX counts are attempts,
submissions and completions. RX order is CAN1/CAN2/CAN3. Host duration
includes serial latency from count command to final submission notice.
N/elapsed overstates short runs due to the immediate first frame.
Estimated load assumes 121 bits per frame before stuffing.

| Run | Seconds | Target / measured fps | Est. load | TX | RX counted | RX unique |
|---|---:|---:|---:|---|---|---|
| Check | 0.909 | 10 / 11.00 | 0.27% | 10/10/10 | 10/10/10 | 10/10/10 |
| Sustained | 599.985 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/59998 | 60000/60000/59998 |
| Separate burst | 2.012 | 500 / 497.02 | 12.03% | 1000/1000/1000 | 1000/1000/1000 | 1000/1000/1000 |

Endurance failed. CAN3 missed sequences 18220 and 34619. No duplicates
or reordering. All nine dumps complete. All eight sustained CAN3 and one
burst CAN2 rejected zero headers were followed by the expected sequence
in RXB0 within 620–634 microseconds. These bench-only rejections appear
as invalid observations in dumps and are excluded from RX counted.
CAN3 rejected three sustained buffer selections after INT/flag
disagreement. No timestamps link these to the gaps. No sustained overflow
events. Burst overflow indications were 83/84 on CAN2/CAN3. No flag read
errors, SPI driver errors or MCP queue drops. Simulator stopped in standard
mode at 10 fps, bench validation off. Next record rejected selections with
timestamps, status, CANINTF and adjacent sequences, then repeat the run.
Gateway log in `build/spi-diag/defensive-traffic.txt`.

## 2026-12-17 · Defensive MCP receive validation

Local 0.7.3-stage6b image, 323024 bytes, SHA-256
28C40C5DD07CFB5CE53E87A4C7B6161C5C303DB4C2F5F90031C5DA73D618F57D.
This image was flashed in the physical regression above.
Added CANINTF verification for high INT with a selected buffer and for
all-zero headers. Rejection of pending all-zero reads is simulator-only.
Normal reception preserves possible legitimate ID-zero frames, so an
ambiguous false zero may still reach the queue. See README for counters.

ESP-IDF 5.5.6 build and QEMU receive, capture and initialization checks
passed. Scripted cases include stale paired status, flag errors, repeated
zero headers, same-buffer recovery and valid zero-length traffic.
Physical behavior, overhead and overflow rates remain unverified. Next
flash with authorization and repeat the isolated regression. Compare
rejections, recovered sequences, raw bench anomalies and queued counts.

## 2026-12-17 · Physical post-read regression

Gateway 0.7.3-stage6b COM12 application only, 322656 bytes, verified
SHA-256 E346CFB9DDE00168DF56B98B6EA680ACF10DA8789089594DBB9641CE61FDD334.
Isolated simulator 0.1.0 COM13, 500 kbps mixed standard/extended 8-byte
frames, 250 kHz hardware SPI and 1 ms polling. TX counts are attempts,
submissions and completions. RX order is CAN1/CAN2/CAN3. Host timing
includes serial latency from count command to final submission notice.
N/elapsed overstates short runs due to the immediate first frame.
Estimated load assumes 121 bits per frame before stuffing.

| Run | Seconds | Target / measured fps | Est. load | TX | RX total | RX unique |
|---|---:|---:|---:|---|---|---|
| Check | 0.933 | 10 / 10.72 | 0.26% | 10/10/10 | 10/10/10 | 10/10/10 |
| Sustained | 599.994 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60002/60009 | 60000/60000/60000 |
| Separate burst | 2.017 | 500 / 495.79 | 12.00% | 1000/1000/1000 | 1000/1001/1000 | 1000/1000/1000 |

All nine dumps complete. No missing or reordered sequences. Strict
validation failed. CAN2/CAN3 logged 2/7 sustained all-zero RXB0 headers
and 1/0 in the burst. In all ten cases INT was low immediately before
and after the read, RX STATUS repeated (40 or 50 hex), and RXB0 returned
the expected valid sequence 631 to 639 microseconds later. This supports
a frame remaining pending. The underlying cause remains unverified.

Two sustained CAN3 duplicates (42375 and 998) shared RX STATUS C7 hex,
with INT high throughout both reads. Next status was 10 hex. Suspect
stale buffer reads. Test a second status check when INT disagrees with
buffer readiness before adopting filtering. Burst overflow indications
were 164/165 despite complete delivery. No SPI driver errors or MCP queue
drops. Simulator stopped at 10 fps standard mode, bench validation off.
Gateway log in `build/spi-diag/postread-traffic.txt`.

## 2026-12-17 · Post-read MCP diagnostics

Local 0.7.3-stage6b build only, 322656 bytes, SHA-256
E346CFB9DDE00168DF56B98B6EA680ACF10DA8789089594DBB9641CE61FDD334.
This build was flashed in the physical regression above. MCP bench
samples now include INT after the read, the next successful RX STATUS
response and the next validated simulator frame on that channel, with
sequence, payload, buffer, timing, duplicate flag and relative order.
No added SPI transactions or changes to receive filtering or storage.

ESP-IDF 5.5.6 build, QEMU capture and initialization tests, and a
temporary mocked receive-loop test passed. Cases included both paired
buffer orders, missing follow-ups, 00 and FF responses and consecutive
anomalies. Physical timing and the cause of all-zero headers remain
unverified. Next flash with authorization and repeat isolated traffic,
comparing post-read INT, next status and next sequence for each anomaly.

## 2026-12-17 · Physical RX status and interrupt regression

Gateway 0.7.3-stage6b COM12 application only, 321376 bytes, verified
SHA-256 181D0650F77F20622AED0F029EE11CDFBE7F7BB7FDEF49B570032C37E31A0382.
Isolated 500 kbps mixed standard/extended 8-byte frames from simulator
0.1.0 COM13, hardware SPI 250 kHz and polling 1 ms. TX counts are
attempts/submissions/completions. RX order is CAN1/CAN2/CAN3.
Host duration from count command to final submission notice includes
serial latency. N/elapsed overstates short runs due to the immediate
first frame. Load assumes 121 bits per frame before stuffing.

| Run | Seconds | Target / measured fps | Est. load | TX | RX total | RX unique |
|---|---:|---:|---:|---|---|---|
| Check | 0.928 | 10 / 10.78 | 0.26% | 10/10/10 | 10/10/10 | 10/10/10 |
| Sustained | 599.981 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60003/60004 | 60000/60000/60000 |
| Separate burst | 2.002 | 500 / 499.50 | 12.09% | 1000/1000/1000 | 1000/1002/1000 | 1000/1000/1000 |

All nine dumps complete. No missing, duplicate or reordered sequences.
Strict validation failed on seven extra sustained observations and two
extra burst observations. All nine were RXB0, standard ID 0, DLC 0,
header 0000000000, pending 0x1. RX STATUS was 0x40 five times and 0x50
four times. INT was low before eight status transactions and before all
nine buffer reads. No MCP overflow events, SPI driver errors, queue drops
or suspect reads were counted. The cause remains unresolved. Next capture
INT immediately after RXB0 reads and correlate anomalies with the next
status and frame to check for a pending frame after an all-zero read.
Simulator stopped at 10 fps standard mode. Bench validation disabled.
Gateway log in `build/spi-diag/interrupt-traffic.txt`.

## 2026-12-17 · MCP receive status and interrupt capture

Local 0.7.3-stage6b build, 321376 bytes, SHA-256
181D0650F77F20622AED0F029EE11CDFBE7F7BB7FDEF49B570032C37E31A0382.
This build was subsequently flashed in the physical regression above.
CAN2/CAN3 bench dumps now include raw RX STATUS, the remaining buffer
mask and INT levels before status and buffer reads. Paired reads retain
the original status and sample INT separately before each buffer read.
No extra SPI transactions, new filtering or persistent storage changes.

ESP-IDF 5.5.6 build, QEMU capture and initialization tests passed. A
temporary mocked receive-loop test verified both paired buffer orders,
discarded DLC handling and disabled capture. Physical timing and the
cause of the nine all-zero headers remain unverified. Next flash with
authorization and repeat the isolated regression, saving all dumps.

## 2026-12-17 · Physical anomaly capture regression

Gateway COM12 application only, 320944 bytes, verified SHA-256
6FB35D076AB7D4A82FAFE610F91AC42DE2A51802243A3F3C4FE3DF6C5A95C24E.
Gateway 0.7.3-stage6b, 250 kHz hardware SPI, 1 ms polling, simulator
0.1.0 on COM13. Isolated 500 kbps mixed standard/extended 8-byte frames.
TX order is attempts/submitted/completed. RX order is CAN1/CAN2/CAN3.
Host timing runs from count command through final submission notice.
N/elapsed includes serial latency and an immediate first frame. Load
assumes 121 bits per frame before stuffing.

| Run | Seconds | Target / measured fps | Est. load | TX | RX total | RX unique |
|---|---:|---:|---:|---|---|---|
| Check | 0.907 | 10 / 11.03 | 0.27% | 10/10/10 | 10/10/10 | 10/10/10 |
| Sustained | 599.984 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60003/60006 | 60000/60000/60000 |
| Separate burst | 2.014 | 500 / 496.52 | 12.02% | 1000/1000/1000 | 1000/1000/1000 | 1000/1000/1000 |

All nine dumps complete. No missing, duplicate or reordered sequences.
Strict sustained validation failed. Three extra CAN2 and six extra CAN3
observations all had RXB0 header 0000000000, standard ID 0 and DLC 0.
Neither test ID matches. RXB0 handled all sustained MCP reads. The cause
is unconfirmed. The burst recorded 166/167 RXB0 overflow events on
CAN2/CAN3 with every sequence present. No SPI driver errors or MCP queue
drops. Simulator stopped in standard mode at 10 fps, bench validation off.
Next capture the RX status byte and interrupt level preceding anomalous
reads and compare with buffer flags. Avoid treating all ID 0 frames as
invalid outside the simulator test. Gateway log in
`build/spi-diag/capture-traffic.txt`.

## 2026-12-17 · Bench anomaly capture

Local Gateway 0.7.3-stage6b build only, 320944 bytes, SHA-256
6FB35D076AB7D4A82FAFE610F91AC42DE2A51802243A3F3C4FE3DF6C5A95C24E.
This build was subsequently flashed in the physical regression above.
Added `can bench dump <channel> <expected>` for channels 1 through 3.
The RAM-only validator saves up to 16 invalid, discarded DLC, duplicate,
late or out-of-range observations per receiver. Missing totals and the
first 16 absent sequences are computed separately against the supplied
run length. No changes to CAN definitions or production storage.

ESP-IDF 5.5.6 build and QEMU tests for capture and MCP initialization
passed. The capture test includes all 65536 valid sequences, gaps,
reordering, malformed input, duplicates, saturation and reset.
Physical console output, timing impact and recurrence of receive faults
remain unverified. Next flash with authorization, run isolated check,
endurance and burst tests, and dump each channel before disabling bench
validation or starting another run. Compare samples across receivers.

## 2026-12-17 · Gateway initialization retry regression

Gateway 0.7.3-stage6b application flashed and hash verified on COM12
(318848 bytes, SHA-256 0B14E45A322DBD19F7B75EA7C3230FF363412EC9FAEA1BC3A736729CA4B7732E).
Both MCPs passed boot and 20 paired SPI reinitializations at 250 kHz.
CAN2 recovered twice on attempt two. CAN3 needed no retries. All 40
post-init checks matched RXB0CTRL 66, RXB1CTRL 60 and CANINTE 03 hex.
Persistent physical failure and rejection of a bad buffer setting were
not observed during this run.

Isolated 500 kbps, simulator 0.1.0, mixed standard/extended 8-byte frames.
TX counts are attempts/submitted/completed. RX order is CAN1/CAN2/CAN3.
Host timing spans count command to final submission notice, including
serial latency. Rates use N divided by elapsed time, so the immediate
first frame skews short runs. Load assumes 121 bits/frame before stuffing.

| Run | Seconds | Target / measured fps | Est. load | TX | RX total | RX unique |
|---|---:|---:|---:|---|---|---|
| Check | 0.911 | 10 / 10.98 | 0.27% | 10/10/10 | 10/10/10 | 10/10/10 |
| Sustained | 600.000 | 100 / 100.00 | 2.42% | 60000/60000/60000 | 60000/60000/60002 | 60000/59999/60000 |
| Separate burst | 2.000 | 500 / 500.00 | 12.10% | 1000/1000/1000 | 1000/1000/1000 | 1000/1000/1000 |

Strict sustained validation failed. CAN2 counted one invalid frame and
one missing sequence. CAN3 counted two duplicates. The cause and affected
IDs remain unknown. CAN2/CAN3 reported 1088/245 suspect reads, 3/6 invalid
lengths and 1/0 overflow events sustained, then 83/83 overflow events in
the burst despite complete unique delivery. No MCP queue drops or SPI
driver errors. Simulator stopped, standard mode at 10 fps, bench validation
off. Next capture anomalous frames and missing sequences before retesting.
Gateway local logs are build/spi-diag/harden-init.txt and harden-traffic.txt.

## 2026-12-17 · MCP2515 initialization hardening

Local 0.7.3-stage6b build only. The Gateway still runs the earlier pause
diagnostic with the same version string. The new driver checks RXB0CTRL
(mask 64 hex), RXB1CTRL (60 hex) and CANINTE (03 hex required) after
entering listen-only mode. All-high readback fails even if masked bits
match. Each controller gets up to three full attempts independently.
The repeat diagnostic retains ten single attempts. Existing hardware
and software counters count individual attempts.

ESP-IDF 5.5.6 build passed (318848 bytes). The QEMU register model in
tests/mcp_init.py passed 13 checks including transient failures, retry
exhaustion, independent readiness and failed transport setup. Removing
the RXB0CTRL check in a temporary test copy caused the expected failure.
Physical behavior remains unverified. Startup checks cannot prevent
later SPI faults. Next flash the application with authorization, inspect
both channels after repeated starts and rerun isolated traffic tests.

## 2026-12-17 · Paused hardware SPI clock comparison

Initial run kept separate. At 250 kHz CAN2 reported initialization
success but RXB0CTRL returned 00 in all 500 snapshots (usual 66).
At 100 kHz CAN2 then read 55 after writing AA to CNF1 and failed init.
Restored 250 kHz before retrying. A failed write versus bad readback
remains unresolved.

Repeated with all 12 registers checked before sampling each block.
Order 250, 100, 100, 250 kHz, reversing channel order halfway.
Unusual snapshots per 1,000 per channel at each configured speed

| Hardware SPI | CAN2 | CAN3 |
|---|---:|---:|
| 250 kHz | 52 | 11 |
| 100 kHz | 65 | 14 |

Two serial retries. No background status reads, frames or SPI driver
errors during sampling. Simulator stopped. Final snapshots matched
the reference. Restored 250 kHz and active 1 ms polling. No flash.
Slowing SPI did not resolve anomalies. Next verify RXB0CTRL, RXB1CTRL
and CANINTE readback during initialization before declaring readiness.
Local logs in build/spi-diag use clockpause-20261217 and clockretry-20261217.

## 2026-12-17 · Hardware SPI pause diagnostic

Local 0.7.3-stage6b build passed with ESP-IDF 5.5.6 (318576 bytes).
The sandbox blocked Git revision discovery for the SDK during configuration.
The CAN worker accepts `can poll pause` for 120 seconds, keeps register
commands available and resumes on a valid interval command or timeout.
Use only on an idle bench. CAN2 and CAN3 can lose frames while paused.
Flashed only the COM12 Gateway application at 0x10000. Image hash
verified. The simulator stayed stopped. Both MCPs used hardware SPI at
250 kHz, zero added delay and listen-only mode. Each block captured 500
twelve-register snapshots per channel. Channel order reversed halfway.

| Block | Unusual CAN2 snapshots | Unusual CAN3 snapshots | CAN2 / CAN3 background reads |
|---|---:|---:|---|
| Active 1 ms | 13 | 7 | 47707 / 47743 |
| Paused | 17 | 3 | 0 / 0 |
| Paused | 11 | 4 | 0 / 0 |
| Active 1 ms | 12 | 1 | 47815 / 47805 |

Automatic and manual resume checked. Finished at 1 ms with polling active.
Three serial retries, no received frames or SPI driver errors. Unexpected
register values persisted without background polling. Cause unresolved.
Next compare 100 and 250 kHz with polling paused under identical conditions.
Local logs are in `build/spi-diag/pause-20261217.csv` and
`build/spi-diag/pause-20261217.txt`.

## 2026-12-17 · Idle polling interval comparison

Tested hardware SPI at 250 kHz with zero added chip-select delay and
the simulator stopped. Ran 1, 2, 5 and 10 ms, then reversed the order.
Each pair below lists CAN2 / CAN3 across both passes. Each controller
provided 1,000 twelve-register snapshots per interval.

| Poll ms | Status reads | RX status FF | FF per 100,000 reads | Unconfirmed overflows | Unusual snapshots |
|---|---|---|---|---|---|
| 1 | 94461 / 94618 | 250 / 56 | 265 / 59 | 112 / 32 | 51 / 10 |
| 2 | 85567 / 85567 | 253 / 55 | 296 / 64 | 108 / 17 | 47 / 6 |
| 5 | 33915 / 33915 | 117 / 17 | 345 / 50 | 103 / 21 | 57 / 12 |
| 10 | 17140 / 17140 | 46 / 17 | 268 / 99 | 101 / 26 | 48 / 13 |

No received frames or SPI driver errors. One serial retry in block 2.
Slower polling showed no consistent benefit per read. Restored and
verified 1 ms. Delivery under load remains untested in this comparison.
Next diagnostic candidate is hardware SPI with background polling paused
to isolate its effect. Local logs are in `build/spi-diag/poll-20261217.csv`
and `build/spi-diag/poll-20261217.txt`.

## 2026-12-17 · Hardware and software SPI idle comparison

The simulator stayed stopped. Four blocks of 500 snapshots per controller
read 12 registers each. Counts below are unusual snapshots / unexpected bytes.

| Block | CAN2 | CAN3 |
|---|---:|---:|
| Hardware 250 kHz before | 34 / 36 | 3 / 3 |
| Software first | 0 / 0 | 0 / 0 |
| Software second | 0 / 0 | 0 / 0 |
| Hardware 250 kHz after | 28 / 28 | 7 / 7 |

Software matched all 24000 expected bytes. Hardware returned 73 unexpected
FF bytes and one E0 in 24000 reads. CAN2 timed out once on hardware restore.
Retry succeeded before the final block. Both channels ended ready in hardware
listen-only mode at 250 kHz, zero added delay. No firmware changes.

Software uses about 100 microseconds of programmed delays per bit and pauses
normal RX polling. Hardware continues polling. Mode changes reinitialize both
MCPs. The result does not isolate a peripheral defect. Next compare direct
register samples at fixed hardware speed with the worker delay at 1 and 10 ms
while idle to vary background load. Logs in build/spi-diag use the prefixes
spi-modes-20261217 and spi-modes-final-20261217.

## 2026-12-17 · Idle chip-select delay comparison

Diagnostic Gateway at 250 kHz SPI, simulator stopped. No CAN frames.
Tested added CS-high delays of 0, 10, 50, 100 microseconds then reversed
the order without reinitializing either controller. Each setting included
1000 complete 12-register snapshots per channel across two passes. One
incomplete serial response was retried. Pairs are CAN2/CAN3.

| Delay µs | Unusual snapshots | Background RX status polls | FF per 100k polls | Unconfirmed overflow reads | Total suspect reads |
|---:|---:|---:|---:|---:|---:|
| 0 | 55/11 | 94577/94594 | 291/57 | 111/19 | 386/73 |
| 10 | 48/10 | 94731/94728 | 282/62 | 131/18 | 398/77 |
| 50 | 65/12 | 95519/95465 | 304/41 | 112/23 | 402/62 |
| 100 | 45/15 | 94191/94146 | 305/59 | 103/23 | 390/79 |

Snapshot deviations and background polling are separate measurements.
At 10 microseconds CAN2 had 16 then 32 unusual snapshots versus 29 then
26 at zero. No delay consistently improved both channels. No SPI driver
errors or interrupt mismatches. Restored and verified zero added delay,
250 kHz and listen-only mode. Local evidence in build/spi-diag under
gap-20261217.csv and gap-20261217.txt. A software SPI register comparison
could test sensitivity to the transfer implementation and timing together.

## 2026-12-17 · 100 kHz idle SPI trial

Both MCPs initialized in listen-only mode. Simulator stopped, no new CAN
frames. In 1000 complete snapshots per controller over 288.1 s, CAN2 had
45 deviations and CAN3 had 9, versus 25 and 10 at 250 kHz after reseating.
One incomplete reply was retried. During this phase background polling
added 581 and 94 suspect reads respectively. In 7200 separate raw reads,
16 CAN2 and one CAN3 values deviated, versus 6 and 2 previously. All raw
bytes matched their printed values. Logs are in build/spi-diag under
slow100-registers-20261217.csv and slow100-raw-20261217.csv.

Restored 250 kHz. In the following minute CAN2 added 100 suspect reads
and CAN3 added 20. Slowing SPI did not resolve the anomaly. The effect of
reinitialization is untested. Next compare zero and 50 microseconds of
CS-high delay at fixed 250 kHz without reinitializing between samples.

## 2026-12-17 · Idle retest after reseating wiring and grounds

At 250 kHz SPI, 25 of 1000 CAN2 snapshots and 10 of 1000 CAN3 snapshots
differed from the usual values over 286.3 s (previously 19 and 3).
CANINTF remained 00 after restart. CNF2 sometimes returned FF, E0, 98 or
00 instead of AC. Background polling added one unconfirmed overflow reading
on CAN3. Neither receiver counted a frame.

In 300 further raw snapshots per channel, six CAN2 and two CAN3 register
values deviated. All 7200 displayed bytes matched their SPI receive bytes.
One incomplete reply was retried. The simulator stayed stopped. No writes
or traffic were requested. Local logs are in build/spi-diag under
reseat-registers-20261217.csv and reseat-raw-20261217.csv.
Reseating did not eliminate the anomaly. Capture CS, SCK, MOSI and MISO
at the modules and check the supply rails before assigning a cause.

## 2026-12-17 · Idle SPI register investigation

Simulator stopped, no new receiver frames, both MCPs at 250 kHz SPI.
In 1000 complete 12-register snapshots per controller over 286.6 s,
19 CAN2 and 3 CAN3 snapshots differed from their most common values.
Each contained one deviation and the next snapshot on that channel
returned to baseline. CANINTF read FF instead of A0 four times on CAN2
and once on CAN3. Configuration registers varied too. Background RX status
polling recorded four additional FF responses on CAN2 and none on CAN3.
Two incomplete collection attempts were excluded.

With reversed sampling order, 300 raw snapshots per controller yielded
7200 comparisons after one retry. Every displayed byte matched the SPI
receive buffer. CAN2 showed seven deviations (one FF and six zeros),
CAN3 none. The SPI API reported success for these transfers. No controller
reset, configuration write or traffic generation was requested.

Local logs in build/spi-diag are idle-registers-20261217.csv and
idle-raw-20261217.csv. These are software observations. Capture both CS
lines, MISO, MOSI and SCK with a logic analyzer and correlate with supply
measurements at the modules before attributing a hardware cause.

## 2026-12-17 · Full run after simulator reset completed with errors

COM13 recovered and stayed responsive. Gateway 0.7.3-stage6b diagnostic
build, simulator 0.1.0, 500 kbps mixed CAN, 250 kHz SPI throughout. S is
sustained, B1–B3 are separate bursts. Rates use host elapsed time. Estimated
load assumes 121 bits per frame before stuffing. Receiver triples are
CAN1/2/3, overflow pairs are CAN2/3.

| Run | Seconds | Target / observed fps | Load | Attempts / submitted / TX OK | Raw | Unique | Overflows |
|---|---:|---:|---:|---|---|---|---|
| S | 600.003 | 100 / 100.00 | 2.42% | 60000 / 60000 / 59999 | 59999/60005/60011 | 59999/59999/59999 | 0/0 |
| B1 | 2.013 | 500 / 496.73 | 12.02% | 1000 / 1000 / 1000 | 1000/999/1000 | 1000/999/1000 | 82/82 |
| B2 | 2.014 | 500 / 496.56 | 12.02% | 1000 / 1000 / 1000 | 1000/1000/1000 | 1000/1000/1000 | 1/1 |
| B3 | 2.016 | 500 / 495.93 | 12.00% | 1000 / 1000 / 1000 | 1000/1000/1000 | 1000/1000/1000 | 0/0 |

One TX failure first appeared between the 420 s and 480 s samples.
Simulator and CAN1 each logged one bus error. Each receiver had one gap.
The missing sequence IDs were not captured. CAN2 and CAN3 recorded 5 and
11 invalid endurance frames respectively and one duplicate each.

In B1 CAN2 discarded one DLC above eight and missed one sequence. No other
suspect reads in the receive loop, no interrupt mismatches, SPI driver
errors, queue drops or reordering. Separate CANINTF snapshots showed 0x80
on both before and after S, transient 0xFF on CAN2 before B1 and CAN3 after
B2, and 0xA0 on both at finish. Verify anomalous register reads with repeated
samples and synchronized SPI/CAN capture before sign-off.

Simulator stopped, pending=0, standard 10 fps restored, bench validators
off. No firmware or persistent settings changed.

## 2026-12-17 · Endurance interrupted by COM13 silence

Gateway 0.7.3-stage6b diagnostic build, simulator 0.1.0, 500 kbps CAN,
250 kHz SPI. Mixed frames targeted 100 fps. At 300.059 seconds, the last
confirmed simulator report showed 30006 attempts, accepted and completed
(100.00 fps, estimated 2.42% load before stuffing), no failures or rejections.
At 360.071 seconds no status returned. The host sent stop, but COM13 gave
no acknowledgment or final counters. Raw counts stabilized at CAN1 36027,
CAN2 36030 and CAN3 36030. Cleanup disabled validation before capturing
unique counts, so delivery and the three-frame difference remain unverified.
CANINTF stayed 0x80 on CAN2 and 0x00 on CAN3. No new native bus errors.

COM13 opened but repeated queries and an esptool connection attempt received
no data. No firmware writes. Gateway showed zero traffic and validation off.
No bursts started. Restart the simulator, verify idle state and repeat the
full profile with serial retries and counter capture before cleanup.

## 2026-12-17 · CAN3 reception restored in short check

After CANH/CANL reconnection and CAN3 reinitialization, all three receivers
validated 1000 unique frames (500 standard, 500 extended). Diagnostic Gateway
0.7.3-stage6b, simulator 0.1.0, 500 kbps CAN, 250 kHz SPI. Target 100 fps,
99.88 fps over 10.012 host seconds, estimated load 2.42% before stuffing.
All 1000 attempts were accepted and completed. No missing, invalid, duplicate
or reordered frames, suspect reads, INT mismatches, overflows or queue drops.
Simulator bus errors remained at 10. CAN1 recorded no new bus errors.
Post-run CANINTF was 0x80 on CAN2 and 0x00 on CAN3. CAN2 flag timing is
unknown because only CAN3 was reset. Both EFLG readings were zero.

Simulator stopped, pending=0, 10 fps standard restored, validators off.
Repeat sustained and burst tests before endurance sign-off.

## 2026-12-17 · Post-reconnection regression failed

Gateway 0.7.3-stage6b with split counters, simulator 0.1.0. Isolated 500 kbps
mixed CAN, shared SPI held at 250 kHz without reinitialization. S is sustained,
B1–B3 separate bursts. Attempts, accepted submissions and TX completions were
equal in each row. Receiver order is CAN1/CAN2/CAN3. Rates use host timing.
Load assumes 121 bits per frame before stuffing, without a wire capture.

| Run | Seconds | Target / observed fps | Load | Attempts | Raw | Unique |
|---|---:|---:|---:|---:|---|---|
| S | 599.992 | 100 / 100.00 | 2.42% | 60000 | 60000/60012/0 | 60000/60000/0 |
| B1 | 2.014 | 500 / 496.62 | 12.02% | 1000 | 1000/1000/0 | 1000/1000/0 |
| B2 | 2.014 | 500 / 496.59 | 12.02% | 1000 | 1000/1000/0 | 1000/1000/0 |
| B3 | 2.006 | 500 / 498.41 | 12.06% | 1000 | 1000/1000/0 | 1000/1000/0 |

CAN3 had four unconfirmed overflow readings before the run, after the earlier
clean idle window. During endurance it made 312225 RX status reads but read
neither receive buffer. It also received nothing during the bursts. CAN2
counted 12 additional invalid frames in endurance. No in-test suspect reads,
confirmed overflows, interrupt mismatches, SPI driver errors, queue drops,
simulator or CAN1 bus errors. Zero CAN3 mismatches cannot validate INT here.

Two post-test register reads per MCP matched at 0x60 CANSTAT and zero
CANINTF/EFLG. Check whether CAN3 CANH/CANL share the test bus, then its
transceiver supply, enable state and RXD activity. Confirm with a short run
before repeating endurance. Simulator stopped, pending=0, 10 fps standard,
all validators off. No firmware or persistent configuration changes.

## 2026-12-17 · Idle MCP2515 comparison

Gateway 0.7.3-stage6b, simulator 0.1.0 stopped with no pending TX. Two
reads per controller in CAN2, CAN3, CAN3, CAN2 order matched across all
12 registers. Both INT inputs were high at idle. Poll delay was 1 ms.

| Registers | Both controllers, hexadecimal |
|---|---|
| CANSTAT / CANCTRL | 60 / 67 |
| CNF1 / CNF2 / CNF3 | 00 / AC / 03 |
| CANINTE / CANINTF / EFLG | 03 / A0 / 00 |
| TEC / REC | 00 / 00 |
| RXB0CTRL / RXB1CTRL | 66 / 60 |

CANINTF had MERRF and ERRIF set on both controllers, with neither receive
flag pending. These flags cannot date an error or isolate CAN3. In listen-only
mode the controller accepts invalid messages and disables error counters
([Microchip DS20001801J, p. 59](https://ww1.microchip.com/downloads/en/DeviceDoc/MCP2515-Stand-Alone-CAN-Controller-with-SPI-20001801J.pdf#page=59)).
The bench bad counter checks frame content, not wire CRC.

The driver samples GPIO14 and GPIO16 with the same logic. Fallback polling
can retrieve data even when INT reads high. The mismatch count is per first
positive status check in a service pass, not per frame. Compare both INT
signals at the module and MCU alongside CS and SPI during a short isolated
run. No traffic generated or counters cleared during this inspection.

## 2026-12-17 · Both modules reconnected and restarted

Gateway 0.7.3-stage6b with split diagnostics and simulator 0.1.0 responded.
Both MCPs initialized at 250 kHz SPI, 500 kbps CAN, listen-only. Their 12
registers matched, including CANSTAT 0x60 and CANINTF/EFLG 0x00. Over 60.52 s
CAN2 made 31606 status reads and CAN3 made 31573 with zero suspect reads,
SPI errors or new frames. The simulator remained stopped. Earlier intermittent
errors did not recur in this window. Verify reception under load before sign-off.

## 2026-12-17 · CAN3-only initialization failed

CAN3 matched the CAN2 failure at 250 kHz. Both reset attempts returned
CANSTAT 0x00 instead of 0x80. Both register dumps were all zero. With CS
high, MISO read low under both pull settings and INT read high. The shared
bus prevents attribution to either module. Check both supplies, ground and
the shared GPIO13 MISO path. Simulator stopped, no traffic generated.

## 2026-12-17 · CAN2-only initialization failed

The SPI wires are shared and cannot be physically separated on this setup.
With the simulator stopped, both CAN2 reset attempts at 250 kHz returned
CANSTAT 0x00 instead of the expected 0x80. All 12 register reads were zero
before and after the first attempt. With both chip selects high, GPIO13
read low with either internal pull setting. This does not identify which
device or connection is responsible. Verify CAN2 power, CS GPIO10 and
the shared SO/MISO path to GPIO13 before retrying. No traffic generated.

## 2026-12-17 · Idle isolation check at 250 kHz

The simulator stayed stopped. In the dual-module baseline each MCP made
30731 status reads in roughly 60 seconds. CAN2 added 17 RX status FF and
10 unconfirmed overflow readings. CAN3 added 2 RX status FF readings.
Neither received new frames.

After reported CAN3 removal, CAN2 added 40 suspect reads and CAN3 added 1.
Both chip selects still returned valid register data and passed reset and
CNF1 readback (55 and AA hex) at 250 kHz. Both reported listen-only mode.
The Gateway uptime continued. This sample cannot establish CAN2-only
behavior. Verify physical SPI isolation and independent CS paths before
attributing the errors to a module. No traffic generated.

## 2026-12-17 · Reverse SPI comparisons and diagnostic Gateway flash

Stage 6B sign-off remains open. No SPI speed passed both reverse comparisons.
Keep the original 250 kHz setting pending investigation. The earlier 500 kHz
delivery result did not repeat. CAN2 interrupt mismatches also recurred.

Original Gateway 0.7.3-stage6b followed by a local build of the same version
with per-channel suspect counters in main/can_mcp.c. ESP-IDF 5.5.6 build
passed with a byte-identical sdkconfig copy. Only the Gateway application
at 0x10000 was flashed and hash verified. The diagnostic image remains on
COM12, SHA-256 662D0BEBB38A6D5A11782112F0CF621C3FB49BC61067EE40AF68FF0AC4FC4008.
Simulator 0.1.0 on COM13 was unchanged. No CAN definitions changed.

Each pass used 1 MHz, 500 kHz then 250 kHz, reinitializing both MCPs at
each step. Isolated 500 kbps CAN, mixed standard/extended frames, RX0
priority. S = 60000 attempts at 100 fps. B1–B3 = separate 1000-attempt
bursts at 500 fps each. For every row accepted submissions, TX completions
and CAN1 unique counts equaled attempts. No rejections, new simulator or
native bus errors, SPI driver errors or queue drops. Pairs are CAN2/CAN3.
Host timing includes polling. Estimated load uses 121 bits per frame before
stuffing. No independent wire capture. Both passes used the same order and
a reboot separated them, so differences cannot be attributed to code alone.

### Original firmware

| SPI kHz | Run | Seconds | fps | Load | Unique | Bad | Duplicates | INT mismatch | Overflow | Suspect |
|---|---|---:|---:|---:|---|---|---|---|---|---|
| 1000 | S | 599.991 | 100.00 | 2.42% | 59858/59998 | 142/2 | 0/23 | 60000/11 | 0/0 | 1227/174 |
| 1000 | B1 | 2.018 | 495.52 | 11.99% | 1000/1000 | 0/0 | 0/0 | 1000/0 | 0/0 | 3/3 |
| 1000 | B2 | 2.026 | 493.58 | 11.94% | 999/1000 | 1/0 | 0/0 | 997/0 | 0/0 | 9/3 |
| 1000 | B3 | 2.016 | 496.09 | 12.01% | 1000/1000 | 0/0 | 0/0 | 501/0 | 0/0 | 3/0 |
| 500 | S | 599.993 | 100.00 | 2.42% | 59844/60000 | 156/0 | 0/3 | 60000/0 | 0/0 | 1135/197 |
| 500 | B1 | 2.007 | 498.34 | 12.06% | 999/1000 | 1/0 | 0/0 | 817/0 | 0/0 | 2/2 |
| 500 | B2 | 2.006 | 498.58 | 12.07% | 1000/1000 | 0/0 | 0/0 | 501/0 | 0/0 | 4/1 |
| 500 | B3 | 2.011 | 497.17 | 12.03% | 999/1000 | 1/0 | 0/0 | 501/0 | 0/0 | 2/1 |
| 250 | S | 599.994 | 100.00 | 2.42% | 59872/59999 | 128/1 | 0/9 | 60001/4 | 0/0 | 1109/155 |
| 250 | B1 | 2.012 | 497.08 | 12.03% | 999/1000 | 0/0 | 0/0 | 664/0 | 3/2 | 4/1 |
| 250 | B2 | 2.009 | 497.86 | 12.05% | 998/1000 | 2/0 | 0/0 | 665/0 | 0/0 | 4/1 |
| 250 | B3 | 2.021 | 494.82 | 11.97% | 999/1000 | 1/0 | 0/0 | 511/0 | 151/152 | 0/1 |

### Diagnostic application

| SPI kHz | Run | Seconds | fps | Load | Unique | Bad | Duplicates | INT mismatch | Overflow | Suspect | RX status FF | DLC >8 | Unconfirmed overflow |
|---|---|---:|---:|---:|---|---|---|---|---|---|---|---|
| 1000 | S | 600.008 | 100.00 | 2.42% | 59822/60000 | 178/0 | 0/16 | 60002/10 | 0/0 | 1124/146 | 762/96 | 124/13 | 238/37 |
| 1000 | B1 | 2.018 | 495.45 | 11.99% | 1000/1000 | 0/0 | 0/0 | 1000/0 | 0/0 | 4/1 | 1/0 | 2/0 | 1/1 |
| 1000 | B2 | 2.005 | 498.80 | 12.07% | 998/1000 | 2/0 | 0/0 | 1000/0 | 0/0 | 6/2 | 1/1 | 0/0 | 5/1 |
| 1000 | B3 | 2.031 | 492.26 | 11.91% | 998/1000 | 2/0 | 0/0 | 998/0 | 0/0 | 7/2 | 5/2 | 0/0 | 2/0 |
| 500 | S | 600.000 | 100.00 | 2.42% | 59942/60000 | 58/0 | 0/5 | 27276/2 | 0/0 | 695/93 | 492/66 | 63/7 | 140/20 |
| 500 | B1 | 2.005 | 498.68 | 12.07% | 1000/1000 | 0/0 | 0/0 | 0/0 | 0/0 | 1/1 | 1/0 | 0/1 | 0/0 |
| 500 | B2 | 2.001 | 499.80 | 12.10% | 1000/999 | 0/0 | 0/0 | 0/0 | 0/0 | 0/1 | 0/0 | 0/1 | 0/0 |
| 500 | B3 | 2.014 | 496.56 | 12.02% | 1000/1000 | 0/0 | 0/0 | 0/0 | 0/0 | 1/2 | 0/1 | 0/1 | 1/0 |
| 250 | S | 600.003 | 100.00 | 2.42% | 60000/60000 | 0/0 | 0/0 | 0/0 | 0/0 | 359/19 | 260/17 | 10/2 | 89/0 |
| 250 | B1 | 2.006 | 498.45 | 12.06% | 1000/1000 | 0/0 | 0/0 | 0/0 | 0/0 | 1/0 | 1/0 | 0/0 | 0/0 |
| 250 | B2 | 2.029 | 492.96 | 11.93% | 1000/1000 | 0/0 | 0/0 | 0/0 | 55/54 | 4/0 | 1/0 | 2/0 | 1/0 |
| 250 | B3 | 2.006 | 498.61 | 12.07% | 1000/999 | 0/0 | 0/0 | 0/0 | 156/157 | 1/1 | 1/0 | 0/1 | 0/0 |

CAN3 recorded 99 reordered sequences in the diagnostic 500 kHz sustained
run. All other reorder counts were zero. For each diagnostic channel and run,
suspect_reads equaled rx_status_ff + dlc_gt8 + overflow_unconfirmed.
The last field counts failed or inconsistent confirmation of an initial
overflow indication. Buffer reads minus counted frames equaled dlc_gt8.
Both one-frame CAN3 burst deficits coincided with one discarded DLC each.

At 250 kHz after the test, a 60 s idle check with the simulator stopped
showed no new frames. CAN2 added 24 all-ones RX status responses and 10
unconfirmed overflow readings. CAN3 added one unconfirmed overflow reading.
Separately, CAN3 counted one frame before the first diagnostic run while the
simulator was stopped. Check both chip selects, MISO, SCK and INT with a
logic analyzer at idle first. Correlate with power and ground measurements.
Neither clock speed nor a specific electrical fault is established as causal.

Simulator restored to stopped, pending=0, standard 10 fps. Both MCPs
verified at 250 kHz listen-only and all bench validators off.

## 2026-12-17 · Shared SPI clock comparison

Gateway 0.7.3-stage6b and simulator 0.1.0, isolated 500 kbps bench.
Each clock was selected once in ascending order, reinitializing both MCPs
in listen-only mode. Each sustained run targeted 100 fps with 60000 attempts,
accepted submissions and TX completions each. Each separate burst targeted
500 fps with 1000 attempts, accepted submissions and completions each.
All runs alternated standard and extended data. No TX failures or rejections.
Simulator bus errors stayed at 12. No CAN1 errors, MCP overflow flags, SPI
driver errors or software queue drops were reported during these runs.

Triples are CAN1/2/3 and pairs are CAN2/3. Rates use attempts divided by
host elapsed seconds. Load estimates use 121 bits on average including
intermission before stuffing. No independent wire capture was taken.

| SPI kHz | Run | Seconds | fps | Load | Unique | Suspect reads | INT mismatches | Bad | Duplicates | Reordered | Peak queue | Max service gap µs |
|---|---|---:|---:|---:|---|---|---|---|---|---|---|---|
| 250 | Sustained | 600.001 | 100.00 | 2.42% | 60000/60000/60000 | 358/21 | 0/0 | 0/0 | 0/0 | 0/0 | 3/2 | 16147/15742 |
| 250 | Burst 1 | 2.027 | 493.39 | 11.94% | 1000/1000/1000 | 3/0 | 0/0 | 0/0 | 0/0 | 0/0 | 10/12 | 15973/16370 |
| 250 | Burst 2 | 2.005 | 498.68 | 12.07% | 1000/1000/1000 | 2/2 | 0/0 | 0/0 | 0/0 | 1/0 | 12/10 | 16373/16083 |
| 250 | Burst 3 | 2.000 | 500.06 | 12.10% | 1000/1000/1000 | 0/0 | 0/0 | 0/0 | 0/0 | 0/0 | 7/7 | 16090/15801 |
| 500 | Sustained | 600.017 | 100.00 | 2.42% | 60000/60000/60000 | 403/21 | 0/0 | 0/0 | 0/0 | 0/0 | 3/3 | 15761/16043 |
| 500 | Burst 1 | 2.010 | 497.45 | 12.04% | 1000/1000/1000 | 4/0 | 0/0 | 0/0 | 0/0 | 0/0 | 10/11 | 15696/15970 |
| 500 | Burst 2 | 2.006 | 498.58 | 12.07% | 1000/1000/1000 | 2/0 | 0/0 | 0/0 | 0/0 | 0/0 | 10/10 | 15686/15961 |
| 500 | Burst 3 | 2.025 | 493.84 | 11.95% | 1000/1000/1000 | 1/0 | 0/0 | 0/0 | 0/0 | 0/0 | 11/10 | 15268/15551 |
| 1000 | Sustained | 599.995 | 100.00 | 2.42% | 60000/59985/60000 | 492/45 | 4360/1 | 15/0 | 0/2 | 0/0 | 3/3 | 15689/15536 |
| 1000 | Burst 1 | 2.018 | 495.59 | 11.99% | 1000/999/1000 | 1/1 | 1000/0 | 1/0 | 0/0 | 0/0 | 5/5 | 15430/15598 |
| 1000 | Burst 2 | 2.000 | 499.92 | 12.10% | 1000/999/1000 | 5/1 | 1000/0 | 1/0 | 0/0 | 0/0 | 6/6 | 15151/15353 |
| 1000 | Burst 3 | 2.018 | 495.42 | 11.99% | 1000/995/1000 | 9/1 | 999/0 | 5/0 | 0/0 | 0/0 | 10/10 | 15058/15326 |

- 250 and 500 kHz delivered every expected sequence. CAN2 reordered one
  frame at 250 kHz. Neither speed reproduced earlier burst overflow flags.
- At 1 MHz CAN2 missed 22 sequences and counted 22 invalid frames. CAN3
  reported 60002 raw frames during endurance including two duplicates.
  All other raw counts matched the number of attempts, including invalid
  frames. No missing sequences on CAN1 or CAN3.
- Suspect reads combine status 0xFF, DLC above eight and unconfirmed
  overflow reads. During endurance the excess of buffer reads over counted
  frames was 7/2, 9/5 and 17/5 in ascending speed order, consistent with
  DLC rejection in main/can_mcp.c. This does not establish a physical cause.
- Keep 250 kHz for now. 500 kHz warrants a reverse-order repeat with separate
  suspect-read counters and a synchronized INT/SPI capture. One pass per
  speed cannot separate clock effects from time or controller reinitialization.
  Verify CAN2 INT after returning to 250 kHz under traffic before sign-off.

Simulator confirmed idle at 10 fps standard, both MCPs restored to 250 kHz
listen-only, all validators off. No firmware or persistent settings changed.

## 2026-12-17 · Post-wiring endurance and burst regression

Gateway 0.7.3-stage6b, simulator 0.1.0, isolated 500 kbps bench, native
75% sample point and SJW 4, hardware SPI 250 kHz. Delivery and INT checks
passed. Diagnostic sign-off remains open.

| Test | Target / observed fps | Seconds | Est. load | Attempts / accepted / TX OK | CAN1 / CAN2 / CAN3 raw |
|---|---:|---:|---:|---:|---:|
| Standard check | 10 / 10.91 | 0.917 | 0.24% | 10 / 10 / 10 | 10 / 10 / 10 |
| Mixed sustained | 100 / 100.00 | 599.995 | 2.42% | 60000 / 60000 / 60000 | 60000 / 60003 / 60005 |
| Mixed burst | 500 / 498.09 | 2.008 | 12.05% | 1000 / 1000 / 1000 | 1000 / 1000 / 1000 |

Host rates include command and polling latency with immediate first TX.
Estimates use 111 standard or 131 extended bits including intermission,
excluding stuffing. No independent wire capture.

All three receivers validated 10, 60000 and 1000 unique sequences without
gaps, duplicates or reordering. Both MCP channels had zero INT mismatches,
SPI errors and queue drops. No new simulator bus errors (12 before and
after), TX failures, rejections or CAN1 bus errors.

During endurance CAN2 counted 3 extra invalid frames and CAN3 counted 5.
Each recorded one suspect read. During the burst CAN2 recorded 82 RXB0
overflow events and CAN3 recorded 81 without missing sequences. Capture
invalid reads with timestamps and compare SPI and CAN traces to isolate
their origin and check RXB0 rollover before sign-off.

Simulator stopped, pending=0, standard 10 fps restored, bench validators
off. No firmware or persistent settings changed.

## 2026-12-17 · Wiring fault follow-up passed

After the user reported a wiring fault, CAN3 INT mismatches dropped from
1000 to zero on the same short test. CAN2 stayed at zero. Gateway 0.7.3-stage6b,
simulator 0.1.0, 500 kbps, 500 standard and 500 extended frames. Target
100 fps, host average 99.87 fps over 10.013 s, estimated 2.42% load before
stuffing. All 1000 attempts were accepted and completed. CAN1, CAN2 and CAN3
each validated 1000 unique frames without gaps, invalid frames, reordering
or duplicates. No queue drops, SPI errors, overflows or new bus errors.
Simulator stopped with no pending TX, 10 fps standard restored, bench
validation off. Repeat endurance and burst profiles before sign-off.

## 2026-12-17 · Reception restored after reported power issue

Gateway 0.7.3-stage6b and simulator 0.1.0, isolated 500 kbps bus. Mixed
standard/extended test at 100 fps requested, 100.04 fps over 9.996 host
seconds, estimated 2.42% utilization before stuffing. All 1000 attempts
were accepted and completed. Each receiver validated all 1000 sequences
(500 extended), with no invalid frames, duplicates, gaps or reordering.
No new simulator bus errors (12 before and after), CAN1 bus errors,
MCP overflows, SPI errors or queue drops during the run.

CAN2 had zero INT mismatches and CAN3 had 1000. Both register dumps matched.
Confirm module placement before attributing the mismatch to GPIO16 or a
module. Compare INT signals during reception. Simulator stopped with no
pending TX, 10 fps standard restored and all bench validators disabled.

## 2026-12-17 · Post-change isolation test failed

User reported physical changes. Exact connections and module placement are
unconfirmed. Gateway 0.7.3-stage6b, simulator 0.1.0, 500 kbps mixed traffic,
100 fps requested, 99.94 fps over 10.006 host seconds, estimated 2.42% load
before stuffing. 1000 attempts, 1000 accepted, 1000 TX successes. CAN1
validated all 1000 (500 extended). CAN2 and CAN3 each received zero frames.
Both returned matching register dumps in listen-only mode with no SPI errors.
Zero INT mismatches without reception cannot establish a fix. Simulator REC
73 and bus errors 11 were unchanged during this run. CAN1 had no new errors.

Simulator stopped, pending=0, standard 10 fps restored, bench validators off.
Confirm the post-change topology and whether both MCP transceivers share
the test bus before repeating the isolation test.

## 2026-12-17 · Second uninterrupted endurance retest

Same isolated 500 kbps bench, Gateway 0.7.3-stage6b, simulator 0.1.0,
75% native sample point, SJW 4, 250 kHz SPI. Delivery passed. Diagnostic
sign-off remains open.

| Test | Target / observed fps | Seconds | Est. load | Attempts / accepted / TX OK | CAN1 / CAN2 / CAN3 raw |
|---|---:|---:|---:|---:|---:|
| Standard check | 10 / 10.89 | 0.918 | 0.24% | 10 / 10 / 10 | 10 / 10 / 10 |
| Mixed sustained | 100 / 100.00 | 599.991 | 2.42% | 60000 / 60000 / 60000 | 60000 / 60000 / 60001 |
| Mixed burst | 500 / 495.28 | 2.019 | 11.99% | 1000 / 1000 / 1000 | 1000 / 1000 / 1000 |

Host timing includes serial polling and an immediate first frame. Load uses
111 standard or 131 extended bits including intermission, excluding stuffing.
No independent wire capture. All three receivers validated every sequence in
each phase without gaps, duplicates or reordering. No new simulator bus
errors (2 before and after), failed attempts, rejections or CAN1 bus errors.

CAN3 again recorded one extra invalid frame during endurance. Its INT mismatch
counts were 10, 60000 and 598. CAN2 had zero. Both MCPs reported 52 RXB0
overflow events each during the burst with zero queue drops or sequence loss.
Capture GPIO16, SPI and CAN traffic together to identify the extra read and
correlate overflow flags with buffer rollover before sign-off.

Simulator stopped, pending=0, standard mode at 10 fps restored. All Gateway
bench validators disabled. No firmware or persistent configuration changes.

## 2026-12-17 · Uninterrupted endurance retest

All expected sequences arrived. CAN3 still has an unresolved diagnostic
failure. Same isolated bench, Gateway 0.7.3-stage6b, simulator 0.1.0,
500 kbps, 75% native sample point, SJW 4 and 250 kHz SPI.

| Test | Target / observed fps | Seconds | Est. load | Attempts / accepted / TX OK | CAN1 / CAN2 / CAN3 raw |
|---|---:|---:|---:|---:|---:|
| Standard check | 10 / 10.86 | 0.921 | 0.24% | 10 / 10 / 10 | 10 / 10 / 10 |
| Mixed sustained | 100 / 100.00 | 599.990 | 2.42% | 60000 / 60000 / 60000 | 60000 / 60000 / 60001 |
| Mixed burst | 500 / 498.72 | 2.005 | 12.07% | 1000 / 1000 / 1000 | 1000 / 1000 / 1000 |

Host rates use attempts divided by command-to-completion time. The first
frame is immediate, skewing short runs. Load estimates use 111 standard or
131 extended bits with intermission, excluding stuffing. No wire capture.

- All three receivers independently validated 10, 60000 and 1000 unique
  sequences respectively. No gaps, duplicates, reordering or queue drops.
  CAN3 counted one additional invalid frame during endurance. Its origin
  is unknown. CAN3 INT mismatches were 10, 60000 and 503. CAN2 had none.
- No new simulator bus errors (counter remained at 2), TX failures or
  rejections. Prior CAN1 bus errors and MCP burst overflows did not recur.
- Simulator confirmed stopped and idle at 10 fps standard. Gateway bench
  validation off on all three channels. No firmware or persistent changes.
- Before sign-off, compare CAN3 INT/GPIO16 against CAN2 INT/GPIO14 during
  reception and capture the next invalid frame alongside SPI and CAN traffic.

## 2026-12-17 · Endurance regression failed

Live versions were Gateway 0.7.3-stage6b (COM12) and CAN-Simulator 0.1.0
(COM13). Isolated bench, 500 kbps, native sample point 75%, SJW 4, shared SPI
250 kHz. This update supersedes earlier statements about unverified reception.
The first error check that detected a TX failure stopped the sustained run.
The remaining attempts ran separately with fresh sequence and application
counters. This was not an uninterrupted endurance pass.

| Run | Target / observed fps | Seconds | Est. load | Attempts / accepted / TX OK | CAN1 / CAN2 / CAN3 unique |
|---|---:|---:|---:|---:|---:|
| Standard check | 10 / 10.2 | 0.981 | 0.23% | 10 / 10 / 10 | 10 / 10 / 10 |
| Mixed sustained A | 100 / ~100 | ~360.7 | 2.42% | 36067 / 36067 / 36066 | 36008 / 36067 / 36067 |
| Mixed sustained B | 100 / 99.97 | 239.410 | 2.42% | 23933 / 23933 / 23932 | 23929 / 23933 / 23933 |
| Mixed burst | 500 / 475.1 | 2.105 | 11.50% | 1000 / 1000 / 1000 | 1000 / 1000 / 1000 |

Rates use attempts per host-observed second, including serial polling latency
(up to roughly 0.1 s for finite completion). A uses the last timed sample of
36047 attempts at 360.457 s plus approximately 20 more attempts. Estimated
load uses 111 standard or 131 extended bits including intermission, excluding
stuffing and error traffic. No independent wire capture was taken.

- No submission rejections. One TX failure and one simulator bus error per
  sustained segment. Both MCP receivers still saw every expected sequence.
  No-ack TX results cannot establish delivery.
- CAN1 missed 59 then 4 sequences, with 648 then 21 bus errors and zero
  driver misses or overruns. CAN3 counted three extra invalid frames in A
  (36070 raw). Other raw counts matched unique counts. No duplicates,
  reordering or MCP queue drops were reported.
- CAN3 INT mismatches were 10, 36067, 23933 and 501 respectively. CAN2
  reported zero. Burst RXB0 overflow events were 167 on CAN2 and 166 on
  CAN3 despite complete sequences. No sustained overflow events occurred.
- Simulator stopped, pending=0, standard mode at 10 fps restored. Gateway
  bench validation disabled again. Firmware and persistent settings unchanged.

The user verified bench wiring and termination after the regression. The
failure remains open. No repeat run or signal capture accompanied this update.

Next, compare CAN3 INT at GPIO16 with CAN2 INT at GPIO14 during reception.
Correlate CAN1 timing and error events with an independent analyzer.
Check MCP rollover and service
latency during bursts. Repeat the full uninterrupted test after diagnosis.

## Development workflow update · 2026-12-17

[AGENTS.md](AGENTS.md) now requires coordination with both the display and
control repositories before any CAN ID or payload change. It also requires a
STATUS.md update after every significant task. Both rules appear in the
completion checklist. Agents must also keep simulated inputs and derived data
out of production records, including during initialization, migration and
recovery. The checklist calls for isolation tests on affected paths.
This documentation change leaves the CAN protocol and
firmware unchanged. The bench verification steps below remain open.

## Evidence and build baseline

This snapshot is based on source inspection and existing local artifacts.
No build, flash, serial session or hardware test was performed for this review.

| Evidence | Finding |
|---|---|
| Stage 6B `CMakeLists.txt` | Project `firebird_gateway`, version `0.7.3-stage6b` |
| Local `build/project_description.json` | Same version, ESP-IDF v5.5.6, target `esp32s3` |
| Local `sdkconfig` | 160 MHz CPU, 8 MB DIO flash at 80 MHz, PSRAM disabled, single-app partition table, 1 kHz FreeRTOS tick |
| [Main defaults](sdkconfig.defaults) | 8 MB flash and INFO logging. Stage 6B also tracks the 1 kHz tick. |
| Local `.vscode/settings.json` | ESP-IDF at `C:\esp\v5.5.6\esp-idf`, COM12 for flashing and monitoring |

The local build directory, IDE settings and active configuration are untracked.
The existing binary has no verified association with this exact revision or the
board's running image. COM12 is a local preference. Confirm the connected port.
See [AGENTS.md](AGENTS.md) for the GPIO map, FRAM layout and build procedure.

## Implemented functionality

### CAN reception and diagnostics

- [CAN1](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/can_native.c) uses native TWAI in listen-only mode, accepts all
  frames and has a 128-frame RX queue with the TX queue disabled.
- [CAN2 and CAN3](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/can_mcp.c) use separate MCP2515 controllers on shared
  SPI2. Initialization requests and checks listen-only mode. Hardware SPI
  defaults to 250 kHz, mode 0. Each software RX queue holds 256 frames.
  The core 1 worker polls INT levels, alternates service order and requests
  a 1 ms delay by default. This delay does not guarantee a 1 ms service period.
- All three default to 500 kbps and support 125, 250, 500 and 1000 kbps.
  [Settings](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/settings.c) persist rates independently. Saved bitrate
  changes take effect on reboot. Native timing can be adjusted live and saved.
- At 500 kbps with default profile and no override, TWAI requests SJW 4,
  capped at TSEG2. The temporary `can timing factory` command requests SJW 2
  at that rate. Compare `can timing` with `config` to check active and saved
  values. Incompatible saved timing triggers a fallback attempt at boot.
- Frame logging, benchmarks, overflow and queue diagnostics are available.
  [The main loop](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/main.c) drains MCP frames without vehicle decoding.

### Simulation and storage

- [Vehicle calculations](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/vehicle.c) use eight injectors, dead-time
  subtraction and differential pressure correction. The example inputs include
  65 mph and 2200 rpm. Distance, fuel and engine time share validity checks.
  Intervals longer than two seconds are skipped.
- [FRAM totals](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/storage.c) use I2C address `0x50`, two-byte addressing,
  alternating records, sequence numbers, CRC32 and readback. The main loop
  attempts a save about once per second when storage and simulation are valid.
  Simulation can continue in RAM without FRAM.
- If both total records read successfully but fail validation, simulation
  restarts at zero. [Trips A and B](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/trips.c) use separate baselines
  stored together. Blank records initialize from current totals. Two invalid
  records with nonblank data require explicit recovery. Recovery rechecks
  both slots and refuses to overwrite a valid copy.

### Sensors and console

| Interface | Behavior in source |
|---|---|
| [ADS1115](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/adc.c) | Shares 100 kHz I2C0 with FRAM at its own address `0x48`. A0–A3 single-ended, ±4.096 V PGA, single-shot at 128 SPS, 125 µV/count. One channel scheduled every 25 ms gives about 10 readings/s per channel under ideal scheduling. |
| [GPS](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/gps.c) | UART1 at 9600 8N1. Checks NMEA checksums, derives mph from RMC and position, satellites and HDOP from GGA. Speed and position expire independently after three seconds. |
| [Console](https://github.com/Avenger454/Gateway/blob/ac3dbdcaebb859e18e68d83eb12631713c71d955/main/serial_cmd.c) | Native USB Serial/JTAG, 115200 monitor setting, 1024-byte RX and TX buffers, case-insensitive commands up to 95 characters, CR or LF termination. |

## Hardware verification status

The commit subject for `ac3dbdc` describes the 500 kbps SJW default as
validated. The reviewed tracked files contain no corresponding test capture,
load profile or error counts. Treat this as a historical claim with unknown
test conditions. No other hardware pass or failure is inferred here.

| Item | Assumption or evidence gap | Evidence to collect |
|---|---|---|
| Board and USB | README names ESP32-S3-N8R2. Actual module, flash, pin routing and USB port are unconfirmed. | Board markings, schematic, boot log and `version` output |
| CAN1 | Physical transceiver and active timing unknown | `can timing`, reference frames and error counters at known rates |
| CAN2 and CAN3 | Timing assumes two 16 MHz crystals. Termination verified by user. Transceiver models and signal levels remain unverified. | Crystal markings, register readbacks and concurrent receive counts |
| FRAM | Model, capacity, address straps and write protection unknown. Allocated slots extend through `0x14FF`. | Part number, address range and persistence after reboot on bench data |
| ADS1115 | Wiring, signal conditioning and sender calibration unknown | Readings against known channel voltages and measured sample intervals |
| GPS | Receiver model, output settings and fix quality unknown | RMC/GGA capture, valid fix and expiry after disconnect |

## Outstanding issues and next development steps

1. **Reproduce the build.** The [README](README.md) still describes V0.1,
   omits CAN3 and lists implemented drivers as pending. Compare a clean build
   against the local configuration, especially USB console selection. Document
   necessary defaults and update wiring and build instructions in a follow-up.
2. **Establish a bench baseline.** Verify the hardware assumptions above.
   Capture `version`, `config`, `status`, `can all` and `trip status` with the
   revision, board, active settings and test conditions.
3. **Measure receive capacity.** Shared SPI speed and polling may limit MCP
   throughput. Software SPI bypasses normal reception. Synchronous ADC and
   FRAM work can delay native polling. Compare all three buses against a known
   traffic source with diagnostics on and off. Record duration, offered load,
   missed frames, controller overflows, queue peaks and drops before tuning.
4. **Test recovery and validity.** Add regression cases for blank, damaged
   and interrupted FRAM writes using disposable records, GPS checksum and
   timeout handling, ADC failures and skipped accumulation intervals.
5. **Prepare vehicle integration.** Validate message definitions and sender
   calibration against captures. Define independent validity, freshness and
   lifetime-counter recovery rules before real accounting. Keep all bench
   totals isolated and CAN transmission disabled.


# Firebird Gateway
Bench-only ESP-IDF 5.5.x starter for ESP32-S3-N8R2. Not vehicle-ready. Listen-only at startup. Only an explicitly authorized isolated CAN1 bench session may transmit. No real odometer updates. See the [four-device baseline](docs/BENCH_INTEGRATION_2026-12-24.md). Simulation uses separate FRAM slots at 0x1000 and 0x1080. Never migrate simulated totals into vehicle records.

## Main baseline

The next development phase is 0.9.0.

Firmware `0.8.2` starts CAN2 and CAN3 with adaptive scheduling,
RX STATUS polling, a 1 ms worker delay and 250 kHz hardware SPI.
All three CAN interfaces start listen-only. Each defaults to 500 kbps
unless a valid saved bitrate overrides it. Check `config`, `can poll status`
and `can all` to verify the running board.

## MCP2515 worker scheduling

For `can all`, `mcp report`, individual MCP status and periodic reports,
the worker samples counters and registers. A separate task prints these
snapshots asynchronously. A dual report occupies one of three queue slots.
If the queue fills, the console reports skipped requests when it catches
up. This count is separate from CAN frame drops. Wait for the complete
report before clearing statistics.

With an isolated simulator connected only to CAN2 and both senders stopped,
run `python tests/mcp_reports.py --gateway COM12 --simulator COM13 --isolated`
using the board ports on your machine and Python with pyserial. This test
sends finite synthetic traffic, clears RAM counters and leaves diagnostics
off. It never arms Gateway TX.

With traffic stopped, save dumps and disable bench validation before
selecting `can poll schedule adaptive` or `can poll schedule fixed`.
Both channels share this temporary setting. Reboot selects adaptive.
Verify with `can poll status`. Clear statistics before each comparison.

Fixed visits both controllers once per worker cycle with up to eight
buffer reads per controller. Adaptive limits each visit to two reads.
If either controller counts a frame, adaptive makes one more pass in
the same order before the normal worker delay. Both modes alternate
the starting controller each cycle. The configured delay, worker
priority, polling source and idle behavior are unchanged.

`can all` reports shared counts since `can stats clear`. `active_passes`
counts initial passes with frames, `extra_passes` counts immediate
follow-ups and `productive_passes` counts follow-ups with frames.
Compare these with delivery, maximum buffer gaps and overflow events.

## MCP2515 polling comparison

With traffic stopped, save any dumps and issue `can bench off`.
Select `can poll source canintf` for direct register reads or
`can poll source rxstatus` for the startup default. Both MCPs change
together. This setting lasts until changed or rebooted. Check
`can poll status`, clear statistics and enable bench validation before
each run. Source changes are blocked while validation is enabled.

In `can all`, `status_reads` counts successful polling transactions
across both sources. `canintf_reads` counts the direct polling subset,
excluding independent flag checks. `canintf_ff` and `rx_status_ff`
count all-high responses separately. In dumps, interpret `rx_status`
and `next_status` using `poll_source`. RX STATUS uses bits 6 and 7
for RXB0 and RXB1. CANINTF uses bits 0 and 1. The rejection field
`CANINTF` always reports the separate verification read.

## Bench anomaly capture

Use only on an isolated simulator bench. With traffic stopped, reset the
simulator sequence to zero, issue `can stats clear` and `can bench on`
on the Gateway, then check `can all` for three enabled validators.
Send a finite run of 1 through 65536 frames. After traffic stops and
queues drain, dump one channel at a time. For example, after 60000 frames

```text
can all
can bench dump 1 60000
can bench dump 2 60000
can bench dump 3 60000
can bench off
```

Each dump counts missing sequences from zero through expected minus one,
lists the first 16 missing numbers, and counts unique sequences beyond
that interval within the 65536-bit map. Late frames fill earlier gaps.
The first 16 anomalies per channel share a RAM buffer. Further events
increase omitted. Samples include Gateway uptime in microseconds, the
previous sequence high-water mark plus one, ID, format, DLC and data.
For MCP samples, RXB identifies the buffer and header contains SIDH
through DLC. Data from a rejected DLC is limited to eight raw bytes.
For CAN2 and CAN3, `rx_status` is the raw polling response.
`pending` is the worker's remaining buffer mask before this read
(bit 0 RXB0, bit 1 RXB1). A paired read shares one status response.
`int_before_status` samples the active-low INT pin before that status
transaction and `int_before_rx` samples it again before each buffer read.
These are software samples, not simultaneous measurements. Capture adds
no SPI transactions. A high INT alone cannot prove an empty buffer.

`int_after_rx` samples INT when the buffer read returns. `next_status`
records the next successful polling transaction on that channel,
including 00 or FF. `next_seq` and the following fields describe the
first subsequent simulator frame passing ID, format, marker, length
and sequence-range checks. Duplicates are flagged. `dt_us` measures
the interval between software timestamps. `frame_before_status=1`
means this frame preceded the next status response, as can happen
with paired reads. Either follow-up can show `none` at dump time.
Dump before changing controller settings or resetting the simulator.

Remote frames have no data. A missing sequence has no observed payload.
Use dumps only after a run because serial output can delay reception.
Both bench on and off reset the capture. Save output before either command.

### Buffer timing and overflow checks

Each MCP dump summarizes time between consecutive successful buffer
read completions on that channel, including retries and discarded reads.
The first read starts the clock. The mean, maximum, count at or above
4 ms, maximum end timestamp and buffer transition include idle time
between frames. A long interval alone cannot establish loss. Slow and
jump records include the current read's `read_gap_us` (zero on first read).

The first eight overflow indications per controller include the initial
EFLG byte, confirmation, clear mask and result, latest read gap and
expected sequence. After a successful clear command, bench mode adds one
EFLG readback for sampled indications only. A set bit can reflect a new
event or an unsuccessful clear. Compare with the sequence bitmap.
`overflow_omitted` counts further indications. Normal overflow monitoring
continues after the sample limit. Use `can bench on` for a fresh capture.

### Service timing

For CAN2 and CAN3, `can bench dump` lists two independent sets of timing
records. Each channel retains the 16 longest qualifying visits and the
first 16 forward sequence jumps. Totals include entries beyond these limits.

- A `slow` record captures the first valid frame during a worker visit
  starting at least 4000 microseconds after the preceding visit. This is
  two frame periods at 500 fps. Visits without a valid frame are excluded.
- A `jump` record captures any valid sequence above the next expected
  sequence, even on a short visit or later in the same visit. A missing
  tail has no following frame, so also check the full missing count.

`visit_us` and `frame_us` are Gateway uptime timestamps. `interval_us`
measures start-to-start worker visits, including visits without reads.
Zero means no previous visit since reset. `prev` and `seq` are adjacent
valid frames in arrival order. `expected_seq` is the previous high-water
mark plus one, or zero initially. `missing_at_dump` checks only that
sequence against the final bitmap. A late arrival can clear this flag.
Save dumps after traffic stops and queues drain.

### Rejected buffer selections

MCP dumps include a separate list of up to 16 rejected selections per
channel. Compare `rejects_saved` and `rejects_omitted` with `irq_rejected`
over the same interval. Each `reject_us` line records Gateway uptime after
the CANINTF check, selected buffer, polling response, pending mask, interrupt
flags and INT levels. Only high INT triggers this check. A rejected
selection consumes no frame and does not increment the bad frame count.

`prev_seq` and `next_seq` bracket the rejection in valid arrival order,
including duplicates and late arrivals. Missing neighbors show as
`none`. `expected_seq` is one above the highest sequence seen then,
or zero before the first frame. `missing_at_dump` is 1 if that sequence
is still absent, 0 if subsequently seen, or na outside the requested
range. Compare against the full run's missing list. A matching gap
alone cannot establish that rejection caused loss.

## MCP2515 receive validation

When polling selects a buffer but INT is high, the worker checks
CANINTF before consuming it. A missing flag defers service until the
next poll. The same check applies to the second buffer of a pair.
`irq_checks` counts these checks and `irq_rejected` counts unconfirmed
selections. `flag_errors` counts failed or all-high CANINTF reads.

An all-zero five-byte header triggers another CANINTF check
(`zero_checks`). `zero_pending` counts matching buffer flags.
Only with simulator validation enabled, if INT also stayed low after
the read, the worker excludes this header from frame totals and the
receive queue (`zero_rejected`). It still records an invalid observation
in the bench dump. The worker polls the selected source again before retrying.
`zero_recovered` counts a new validated sequence on the next read of
that buffer in the same poll. A second rejected zero on retry ends
the visit. Retries share the visit's read limit. A recovery on a later
visit is outside the same-visit recovery counter.

Outside bench validation an ID-zero, zero-length frame remains eligible
for delivery because a new arrival could have refilled the buffer.
These counters are separate from suspect_reads and reset with CAN stats.
Run `python tests/mcp_receive.py` with cc or add `--qemu` as below.

## MCP2515 readiness
Startup, transport changes, test/reset and pattern restoration allow up to
three full initialization attempts per controller. After listen-only mode
is confirmed, the driver checks both receive-buffer mode fields, rollover
and the receive interrupt enables. A failed controller stays unavailable
until successfully reinitialized. Check individual readiness with `can all`.
The `repeat` diagnostic still runs ten single attempts to expose failures.

Run `python tests/mcp_init.py` with a host C compiler named cc, or add
`--qemu` with riscv32-esp-elf-gcc and qemu-system-riscv32 on PATH.

## Idle bench diagnostics
`can poll pause` suspends CAN2 and CAN3 receive polling for 120 seconds.
Use only with traffic stopped. Frames can be lost during the pause.
Register commands remain available. Check `can poll status` and resume
early with `can poll 1` (or 2, 5, 10 ms). Native CAN continues running.

## Build
Open an ESP-IDF terminal in this folder:
```
idf.py set-target esp32s3
idf.py build
idf.py -p COM7 flash monitor
```
Replace COM7 with your gateway port. No external component downloads required. ESP-IDF build has not been run in the generation environment.

## Wiring (provisional, verify board labels)
3.3 V logic, common ground, external I2C pullups to 3.3 V. FRAM A0/A1/A2/WP grounded, address 0x50; ADS1115 ADDR grounded, 0x48. SDA GPIO8, SCL GPIO9. GPS TX -> GPIO18; GPS RX -> GPIO17 (verify breakout levels). SPI MOSI11 MISO13 SCK12; reserved MCP CS10 INT14. Reserved TWAI TX4 RX5. Do not attach 5 V logic or raw automotive power. Do not connect sender wires directly to ADC.

## Implemented
- Example fuel-flow calculation with differential pressure correction and dead-time subtraction; assumes eight injectors, one injection per cycle, linear flow. Example injector calibration only.
- Simulated distance, fuel and engine time counters; FRAM alternating records with CRC, sequence and readback. Missing FRAM permits RAM-only bench operation. Blank or invalid bench slots start at zero.
- I2C initialization and ADC probe, SPI bus initialization, UART byte reception.

## Not implemented yet
ADS1115 conversions and sender conditioning; MCP2515 driver; TWAI initialization; verified MS3/TurboLamik decoding; GPS NMEA parser; actual odometer initialization and independent validity tracking; trip counters; NVS backups; display network; real vehicle fault handling. No production odometer reset/recovery policy yet. The current bench accumulator deliberately couples distance and fuel validity; production must track these independently.

## Bench checks
Boot without peripherals; expect FRAM unavailable and simulation logs. Connect FRAM with power off, reboot, verify load and save. Power cycle and confirm simulated miles resume. Connect ADS1115 and verify probe succeeds. GPS byte count should appear when receiver transmits. Example expected MPG about 18.32 at 65 mph (3.55 gal/hr). Do not connect to vehicle CAN yet.

## Initial 0.8 CAN support

See [initial CAN contract and bench commands](docs/INITIAL_CAN_CONTRACT.md).
Use `feature/v0.8` in Gateway and CAN-Simulator together. Host tests:
`python tests/run_host_tests.py`. ESP-IDF build and hardware checks remain
required; host tests do not establish on-wire reception.

## V0.8.1 expanded observation / drive fixture

See the [matching contract and isolated bench procedure](docs/TELEMETRY_081_CONTRACT.md).
No actual tune modification, TCU semantic decoding, gauge protocol or
real accounting was added. The optional groups are OFF in the currently
reviewed MS3 tune. Host tests are not ESP-IDF or physical validation.

`vehicle status` reports separate optional group freshness and scaled observations.
`vehicle stats clear` clears telemetry RAM only, not CAN counters or stored totals.

## Dedicated dashboard CAN BENCH (V0.8.2 contract)

Owner-approved assignment: CAN1 Dashboard, CAN2 MS3, CAN3 TurboLamik.
The [shared contract and two-bus bench procedure](docs/DASH_CAN_082.md)
records wiring, IDs, source validity, explicit start/stop and safety limits.
No real vehicle data publishing or control. Existing firmware defaults
and older branches remain intact. ESP-IDF and physical tests pending.

On isolated CAN1 at 500 kbps only, stop the native sequence bench then use
`dash bench start confirm`, `dash status`, and `dash bench stop`. Auto-stop
after 120 seconds. Normal startup stays listen-only.


## v0.9.0 bench acquisition

See [Logging and motion bring-up](docs/LOGGING_MOTION_090.md) for the new
VPB1 record format, RAM/test and optional USB storage, ICM-42688-P SPI3
setup, bench commands, and offline decoder. Both logging and IMU require
explicit start; USB MSC and IMU hardware are disabled in the default build.

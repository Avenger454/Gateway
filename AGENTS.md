# Firebird Gateway agent instructions

These instructions apply throughout this repository. Read [STATUS.md](STATUS.md)
for the current development stage, open issues and verification limits.

The main firmware baseline is 0.8.0, incorporating adaptive MCP scheduling
from 0.7.3-stage6b (`a267f79`) and the initial receive-only tune decoder.
Check the target revision and STATUS.md for version-specific guidance. The
workflow and data protection rules apply to all branches.

## 1. Project overview

The gateway is bench firmware for the Firebird Gauge Project. It observes three
CAN buses, samples peripherals and exercises simulated vehicle accounting.
Keep simulation visibly labeled in logs, commands and stored records. Never
present simulated totals as vehicle history or bench results as road validation.

## 2. Development environment

- Use Windows PowerShell and ESP-IDF v5.5.6 for the ESP32-S3 baseline.
- The local workspace is `C:\Firebird\GaugeProject\Gateway`. Run commands from
  the repository root. Treat absolute paths and COM ports as machine-specific.
- Check `idf.py --version` and the target before building. Compare the tracked
  `sdkconfig.defaults` with the local `sdkconfig` when available.
- Preserve USB Serial/JTAG, the 1 kHz FreeRTOS tick and existing board settings.
  See STATUS.md for the local configuration. Do not edit generated build files.

## 3. Hardware configuration

Treat these assignments as fixed unless a change is explicitly authorized.
Directions are relative to the ESP32-S3. Check `main/can_config.h` and
`main/main.c` before changing a driver.

| Function | GPIO |
|---|---|
| CAN1 TWAI TX / RX | 4 / 5 |
| I2C0 SDA / SCL | 8 / 9 |
| CAN2 MCP2515 CS / INT | 10 / 14 |
| Shared SPI2 MOSI / SCK / MISO | 11 / 12 / 13 |
| CAN3 MCP2515 CS / INT | 15 / 16 |
| GPS UART1 TX / RX | 17 / 18 |
| Native USB D− / D+ | 19 / 20 reserved for USB |

Keep shared bus definitions centralized. Preserve independent chip selects.
The README describes provisional 3.3 V logic, common ground and external I2C
pull-ups to 3.3 V. Verify the actual module, interface levels, transceivers,
termination and analog conditioning before wiring. Do not connect raw sender
signals, 5 V logic or automotive supply voltage directly to ESP32 inputs.

## 4. CAN architecture

### Cross-repository CAN compatibility

Before adding, changing or retiring any CAN ID or payload definition,
coordinate with both the display and control repositories. Confirm agreement
on IDs, field layout, encoding, units, compatibility and rollout order before
implementation. Check each affected sender and receiver against the proposed
definition. Record the agreement and related changes in STATUS.md.
If coordination is pending, flag the dependency and defer the protocol change.

### Stage 6B operating constraints

- Keep CAN1, CAN2 and CAN3 listen-only. Preserve the disabled TWAI TX queue.
- Preserve independent rates of 125, 250, 500 or 1000 kbps. The compiled
  fallback is 500 kbps. Distinguish saved settings from active settings.
- Preserve native default, 75%, 85% and 87.5% timing profiles and SJW controls.
  Check segment limits and fallback behavior when changing timing.
- MCP2515 timing assumes 16 MHz oscillators. Verify both modules independently.
  Hardware SPI defaults to mode 0 at 250 kHz. Software SPI is diagnostic only.
- Preserve the 128-frame native RX queue and 256-frame queues per MCP channel
  unless resizing is intentional and measured. Keep service fair across buses.
- Retain frame counts, overflow, missed-frame, queue-drop and timing diagnostics.
  Evaluate simultaneous traffic with an independent reference frame count.

## 5. Peripherals

- FRAM and ADS1115 share I2C0 at 100 kHz. Keep device errors visible and
  distinguish unavailable storage from empty records.
- FRAM uses address `0x50` and two-byte memory addresses. Keep RAM-only bench
  operation available when storage is absent.
- ADS1115 uses `0x48`. Preserve channel identity, voltage units and invalid
  readings. Do not infer sender calibration from raw voltages.
- GPS uses UART1 at 9600 baud, 8N1, without flow control. Preserve checksum
  checks and independent RMC speed and GGA position freshness.
- Verify optional-device startup failures leave unaffected functions usable.

## 6. Persistent storage and data integrity

**Simulation data must never contaminate production records.** Keep simulated
inputs, derived values, totals and trip baselines in separate bench storage.
Never use them to initialize, update, migrate, restore or repair production
records. If the data source or destination is uncertain, leave production
records untouched and report the ambiguity.

Each pair below contains two 128-byte slots. Addresses are hexadecimal.

| Record | Slot A | Slot B | Owner in main/ |
|---|---|---|---|
| Simulated totals | 0x1000 | 0x1080 | storage.c |
| Trip A and B baselines together | 0x1100 | 0x1180 | trips.c |
| Native bitrate | 0x1200 | 0x1280 | settings.c |
| Both MCP bitrates | 0x1300 | 0x1380 | settings.c |
| Native timing | 0x1400 | 0x1480 | settings.c |

- Preserve layout, field widths, padding, magic, version, sequence selection,
  CRC coverage and write readback. Check record sizes against slot capacity.
- For format changes, document migration, interruption recovery and rollback
  before writing new records. Test both valid and damaged older records.
- Preserve the last valid copy through interrupted writes. Distinguish I/O
  failure from failed validation. Keep trip recovery explicitly confirmed.
- Never silently zero a production lifetime counter. Require independent validity for distance,
  fuel and engine time before introducing real vehicle accounting.

## 7. Firmware architecture

- `main/main.c` coordinates initialization, command dispatch and scheduling.
  The local configuration runs the main task on core 0. It services native
  CAN, drains MCP queues, reads GPS and ADC, and updates simulation.
- `main/can_native.c` owns TWAI. `main/can_mcp.c` owns shared SPI and channel
  state. The `can_rx` worker runs on core 1 at priority 10.
- Route MCP hardware commands through the worker's eight-entry command queue.
  Preserve single-owner access to channel selection and SPI transactions.
  Synchronize new shared state and handle full queues explicitly.
- Keep receive paths bounded. Measure delays from I2C, logging and storage.
  Avoid adding blocking operations to receive paths.
- Keep parsing in `gps.c`, acquisition in `adc.c`, calculations in `vehicle.c`
  and console input in `serial_cmd.c`, all under `main/`.

## 8. Coding standards

Follow local C and ESP-IDF conventions. Use descriptive names, explicit units,
fixed-width persistent fields and checked error returns. Preserve millimeters,
microliters and milliseconds in totals. Check range, validity and rounding
before conversion. Bound buffers, check allocations and release resources
on failed initialization. Rate-limit logs. Justify any new dependency.

## 9. Development workflow

1. Inspect Git status, relevant source, configuration and documentation.
2. Resolve discrepancies using source for implemented behavior and measured
   evidence for hardware behavior. Record assumptions explicitly.
3. Make focused, incremental changes. Preserve user edits and compatibility.
4. Review the diff and untracked files. Avoid unrelated formatting or cleanup.

## 10. Build and verification

For an authorized firmware build in a configured ESP-IDF shell, run
`idf.py build`. In a fresh workspace, use `idf.py set-target esp32s3` during
initial setup and check console and timing settings before building.
Retargeting can regenerate configuration. Skip builds for read-only reviews.

After explicit flash authorization, use `idf.py -p <PORT> flash monitor`
with the verified board port. For monitoring alone use `idf.py -p <PORT> monitor`.
The local monitor setting is 115200. Exit with Ctrl+].

For all significant work, check applicable items and report omissions.

- [ ] Build succeeds without new warnings.
- [ ] Pin mapping, console commands and three listen-only modes are preserved.
- [ ] Bench startup works with required peripherals present and optional ones absent.
- [ ] Reference traffic matches receive counts under concurrent load.
- [ ] Settings and trips survive reboot. Test damaged slots on disposable data.
- [ ] For affected write, migration and recovery paths, verify with test
      fixtures that simulated data leaves production records unchanged.
- [ ] Check GPS expiry and ADC errors if affected.
- [ ] Relevant documentation and regression tests reflect the change.
- [ ] For CAN ID or payload changes, coordination with both display and control
      repositories is documented in STATUS.md.
- [ ] STATUS.md was updated for all significant work before handoff.

## 11. Serial command interface

Preserve case-insensitive commands, CR/LF handling and the 95-character input
limit. Keep `help` aligned with dispatch. Use existing command families and
explicit error messages. Explain whether changes are temporary, saved or
require reboot. Require confirmation for new destructive operations.
Start diagnostics with `version`, `status`, `config`, `can all` and `trip status`.

## 12. Versioning and documentation

Use root `CMakeLists.txt` and its `PROJECT_VER` as the firmware version source.
Retain stage naming for authorized releases.

**Updating STATUS.md is mandatory after any significant work and before
declaring the task complete.** This includes firmware,
hardware, configuration, protocol, validation and development workflow changes.
Record the date, what changed, verification results, unresolved risks and next
steps. Distinguish unverified assumptions from measured results. Update README instructions
when behavior changes within scope. Do not infer version from archive names.

## 13. Protected operations

Obtain explicit authorization before changing GPIO assignments, enabling CAN
transmission, altering persistent layouts or odometer data, erasing or flashing
hardware, upgrading ESP-IDF, or committing or pushing changes. Preserve existing
work and local configuration. Do not reset or discard unrelated changes.

## 14. Completion report

List changed files, behavior changes, checks run and results. Separate source
review, compilation, simulation and physical tests. State any assumptions,
untested hardware, remaining limitations and recommended follow-up.

## Initial 0.8 CAN work and VS Code handoff

Read `docs/INITIAL_CAN_CONTRACT.md` before changing decoder or simulator data.
Both repositories now have V0.8.0 on `main` (merged 2026-12-23) and
use contract `tunes-20261218-a`. Preserve local work; create or select a
separate development branch for subsequent firmware changes.
Keep `main/tune_can.h` byte-identical between them. Run the host tests in both
repositories for contract changes. Preserve original benchmark mode, isolation,
listen-only Gateway behavior and simulation-only storage. ID1600 is raw and
uncalibrated; never label its fields as engineering units or use it for control.
Group3 AFR is deprecated; do not treat it as authoritative wideband feedback.
Display/control integration and TCU semantic decoding remain pending. Update
STATUS.md with changes, tests, exact remaining build/bench work, and peer branch
before each handoff. Avoid overwriting concurrent VS Code edits or force pushes.

## V0.8.1 branch handoff

On `feature/v0.8.1`, read [telemetry contract](docs/TELEMETRY_081_CONTRACT.md)
with the initial contract. Match peer branch and keep shared header and
contract byte-identical. Latest tune enables groups 0/2/3 only; added
optional frames are bench observations, not authorization to change the
ECU tune or publish a display protocol. Do not derive real accounting or
TCU control from these observations. Run peer tests, preserve main and
record ESP-IDF/physical verification separately.

## Authorized dedicated dashboard BENCH branch (2026-12-23)

Owner approved CAN1 dashboard, CAN2 MS3, CAN3 TurboLamik, and isolated
bench TX/RX support only. Read [DASH CAN contract](docs/DASH_CAN_082.md).
Maintain byte-identical dash_can.h and contract in all three branches.
No production origin frames, raw vendor forwarding, TCU controls or
change to persistent accounting. Gateway startup remains listen-only;
CAN1 bench TX requires explicit confirmation and timeout, CAN2/3 always
listen-only. SPEEDO CAN bench is opt-in, listen-only; preserve demo, preview,
artwork and exact display configuration. No physical flash or traffic by
this agent. Coordinate any new IDs/commands with affected repos; update
status and run all peer host tests after changes.


## v0.9.0 logging / motion branch handoff (2026-12-24)

Read docs/LOGGING_MOTION_090.md and the head of STATUS.md before work. Keep
raw logging bench-only. No producer may block on storage or allocate per
record. Preserve the 512-record bounded queue/drop accounting and VPB1
byte contract; test old logs with the offline decoder if changing format.
Log timestamps are host acquisition estimates, not wire/PPS timestamps.
Keep SPI3 IMU independently opt-in and use confirmed spare pins only; do
not enable questionable breakout wiring or change existing assignments.
Default native USB Serial/JTAG is unchanged. Experimental USB host profile
requires UART0-only console and verified VBUS/CC wiring, never formats media
or overwrites existing files. Verify both builds in IDF and run concurrent
CAN, IMU and storage benchmarks on isolated hardware before merging.
No tune changes, powertrain TX or production odometer writes.

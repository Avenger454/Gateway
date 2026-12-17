# Firebird Gateway status

**2026-12-17 · Main firmware `0.7.1` · Development firmware `0.7.3-stage6b`**

The [main version](CMakeLists.txt) at publication comes from `952a902`.
The development baseline below describes [Stage 6B at ac3dbdc](https://github.com/Avenger454/Gateway/tree/ac3dbdcaebb859e18e68d83eb12631713c71d955).
On main, the main loop polls the MCP controllers at a shared SPI clock of
100 kHz. The dedicated worker, MCP receive queues, persistent native timing
and tracked 1 kHz tick setting belong to the development revision. This
documentation commit does not bring those changes into main.

**Bench simulation only.** The firmware listens on three CAN interfaces and
reports sensor data. Fixed example inputs still drive all accumulated totals.
No production odometer or vehicle integration has been verified.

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
| CAN2 and CAN3 | Timing assumes two 16 MHz crystals. Transceivers, levels and termination are unverified. | Crystal markings, register readbacks and concurrent receive counts |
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

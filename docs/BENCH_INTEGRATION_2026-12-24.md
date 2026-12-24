# Four-device bench baseline, 2026-12-24

Use only on two isolated 500 kbps test buses. These results cover simulated
inputs and bench accounting. They do not qualify the system for a vehicle.
The table identifies source revisions before recording the baseline.

| Device | Branch and source | Board and local port | Application |
|---|---|---|---|
| Gateway | feature/v0.8.2, 3916384 | ESP32-S3, COM12 native USB | 0.8.2, 8 MB flash |
| CAN-Simulator | feature/v0.8.2, 78d2395 | ESP32-S3, COM13 native USB | 0.8.2, 2 MB flash setting |
| SPEEDO | feature/speedo-dash-control, 683cabf | ESP32-P4, COM8 CH343 | 683cabf-dirty, 32 MB flash |
| DashControl | feature/dash-control-can, d49900f plus local changes | Waveshare ESP32-S3-Touch-LCD-2.1, COM9 native USB | d49900f-dirty, 16 MB flash |

## Reproduce the configuration

Use ESP-IDF 5.5.6. Check the actual board and port every time. Use each
project's effective sdkconfig from the local baseline archive in a separate
build workspace. The archive includes the working DashControl dependency
lock and USB config. Its ordinary local build directory uses a different
configuration. Keep the default UART configuration out of the CAN build.
The S3 controllers use USB Serial/JTAG. Gateway, simulator and SPEEDO use
a 1 kHz tick. DashControl uses 100 Hz. Retain the tested PSRAM settings.

| Project | Build from its own root with the correct config |
|---|---|
| Gateway | `idf.py build` |
| CAN-Simulator | `idf.py build` |
| SPEEDO | `idf.py -D SPEEDO_TELEMETRY_PREVIEW=OFF -D SPEEDO_CAN_BENCH=ON -D SPEEDO_CAN_CONTROL_BENCH=ON build` |
| DashControl | `idf.py -D DASH_CONTROL_CAN_BENCH=ON -D DASH_CONTROL_CST820=ON -D DASH_CONTROL_LCD_21=ON build` |

DashControl uses the ST7701 2.1-inch sequence, CST820 ID B7 at 0x15,
continuous touch polling and TWAI status diagnostics. The profile defaults
remain off. The SPEEDO control flag disables automatic page rotation.
COM10 is the simulator's USB-UART interface. Its commands use native USB.

## Wiring and startup

| Bus | Nodes and tested pin assignments |
|---|---|
| CAN1 dashboard | Gateway TX/RX GPIO4/5, SPEEDO TX/RX GPIO5/4, DashControl GPIO43 TXD to CTX and GPIO44 RXD to CRX |
| CAN2 simulated MS3 | Simulator TX/RX GPIO4/5 to its transceiver, Gateway MCP2515 CS10 INT14 |
| CAN3 | Separate and unused, Gateway MCP2515 CS15 INT16 |

Keep CANH and CANL paired by name, use a common ground and terminate only
the two physical ends of each bus with 120 ohms each. Expect about 60 ohms
across each unpowered bus. Supply each SN65HVD230 from its own 3.3 V supply,
with RS grounded when exposed. Keep separately powered 3.3 V rails separate.
Use native USB on DashControl and leave its USB-UART unplugged. Disconnect
its CANH/L through power-up, reset, flashing and any monitor change that
could reset the board. Connect only after UI startup. Reversed TX/RX at
DashControl caused local TX failures. Correcting them restored page control.

Follow [dashboard contract](DASH_CAN_082.md) and the display repositories'
`docs/DASH_PAGE_CAN.md`. The simulator starts stopped. For this topology
use drive at 180 target slots/s on CAN2. Gateway starts listen-only and
requires explicit authorization for each bounded test plan. Manually
start each session, never auto-rearm. Keep CAN2, CAN3 and SPEEDO
listen-only. Verify Gateway TX inactive, listener restored and simulator
stopped with no pending frame before changing wiring.

## Validation and limits

The 60-second cruise run delivered 10,005 source and 1,797 dashboard
frames. The owner confirmed the display and needle movement. The endurance
run comprised 15 separate 120-second sessions with gaps. All 49,865
dashboard frames were accepted. Seven page changes, three source-loss
recoveries and 15 listener restorations were recorded. See [session
counts](../STATUS.md) for the complete results.

CAN2 raw RX exceeded 298,305 source transmissions by 13. The nine decoded
group totals matched. The 13 zero-header checks with the buffer still
pending correlate with the excess. Breadboard contacts are a hypothesis.
Repeat on soldered hardware with the same scenarios, rate and counter
baselines. Capture SPI, INT and independent CAN traffic if it recurs.
Preserve legitimate ID 0 / DLC 0 reception. No protocol change or filter
was introduced. Visual checks do not establish calibration, latency or FPS.

## Archived application SHA-256

These identify local application files at offset 0x10000. They are not
full flash backups. A rebuild can change embedded revision metadata.

| Application | SHA-256 |
|---|---|
| Gateway | `9F8350AAFB8CAE6E2C51473005EB6814398899E314241A9C5EFA0CC0E802CB1D` |
| CAN-Simulator | `9F359D2B70483CB5D9391A4D65199DF4D87BCE30E8E6C8F01C888A5563FD8736` |
| SPEEDO | `C8BE8DDEF26DFDD114EC53CB285DC985B01498E11E59D15937D46514BCDBB9A4` |
| DashControl | `1835FE3F9E037A3F7B8044467C8BFA05F88F4040DD5A8B2FE381DA4A8FA68E87` |

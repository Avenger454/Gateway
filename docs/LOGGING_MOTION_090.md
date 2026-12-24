# v0.9.0 — bench acquisition, binary logging and motion sensor bring-up

Development branch based on Gateway main b3b67b1. Bench-only: every log
record is labeled BENCH, even if a physical sensor supplies the sample.
No new CAN transmissions, ID changes, FRAM layout changes, odometer source
changes or ECU/TCU control. Existing dashboard bench transmit behavior
is unchanged. No logging or IMU task auto-start at boot. The low-priority
logger worker starts idle; optional USB-host firmware initializes the host
stack but does not mount or write anything until the explicit log command.

## 1. Bring up the regular firmware first

In the ESP-IDF 5.5.6 PowerShell terminal from Gateway:

    git fetch origin
    git switch feature/v0.9.0
    idf.py build

Do not overwrite local uncommitted work. Preserve your existing sdkconfig
and 1 kHz tick. Flash only after confirming the build and correct port, on an
isolated powered bench. The usual USB Serial/JTAG monitor remains available.

    version
    diag off
    can log off
    can2 log off
    can3 log off
    log status
    log start test confirm
    log status
    log stop
    log status

The test sink encodes and checksums blocks but discards them; its written
and bytes counters mean passed through the sink, not durable storage.
Use unchanged Simulator cruise/shift scenarios, and compare CAN counters
before/after with logger attempts and the simulator's TX successes. The
existing CAN2 zero-header ambiguity is unchanged and raw observations
are deliberately not filtered. Start with no new sensor connected.

For a short actual RAM capture:

    log start ram confirm
    log stop
    log status
    log dump

RAM mode uses 256 KiB PSRAM if enabled/available, otherwise attempts 64 KiB
internal RAM while leaving a 48 KiB free-heap reserve. It refuses if memory
is insufficient. It is a finite capture (at 1 kHz IMU + 167 CAN frames/s,
roughly 1.7 or 7 seconds, less other records/overhead), not a rolling buffer.
Once full it stops, preserves the valid prefix, and reports unwritten
records. A new confirmed start replaces only the previous volatile RAM
capture. Save the monitor text from one VPLOG BEGIN through VPLOG END.
The dump runs only after capture stops; keep diagnostics off while dumping.

    python tools/decode_log.py monitor.txt --monitor --binary bench.vpb --csv bench.csv

This parser validates block CRCs, checks record sequence gaps, counts
CAN frames by bus and IMU records, decodes physical units, preserves raw
payloads, exports UTC anchors, and warns on an incomplete/ambiguous log.
Use --recover to salvage CRC-valid blocks after a torn/corrupt block;
exit 2 means warnings, exit 1 invalid input. The output paths must not
already exist. Loss before the logging hook (controller FIFO overflow,
bus errors) is **not** measured by logger queue counters; compare CAN stats
and independent sender/reference counts. CAN1 TX is not logged in this phase.

## 2. ICM-42688-P motion sensor

The provided purple breakout image shows VCC, GND, SCL, SDA, SA0, CS,
INT1, INT2, plus an unidentified second header. The board schematic,
actual sensor marking, regulator/level shifter and supply range have
not been independently verified. Only the left header is intended for
SPI; the chip must identify as ICM-42688-P (register 0x75 = 0x47).
If the module has a different chip or a bridge MCU, stop on ID mismatch.

Provisional spare GPIO assignments (ESP32-S3-N8R2). Verify AITRIP board
silkscreen, actual signal voltage and no other use of these pins, before
connecting or enabling. These do not change the existing CAN/I2C/GPS/USB
pins and do not use GPIO 35–37 or other flash/PSRAM pins.

| Breakout | Function | Gateway |
|---|---|---|
| VCC | supply | confirmed compatible 3.3 V supply only |
| GND | reference | GND |
| SCL | SPI SCK | GPIO6 |
| SDA | SPI MOSI / SDI | GPIO7 |
| SA0 | SPI MISO / SDO | GPIO21 |
| CS | active-low CS | GPIO39 |
| INT1 / INT2 | optional later | not connected for this stage |
| right header | unknown | leave disconnected |

Use short wires, 3.3 V logic, suitable decoupling and ensure CS is held
high during startup (verify breakout pull-up or add external 10 kΩ to
the verified logic rail). Do not connect 5 V or automotive voltage to
unverified board pins. GPIO39 is a JTAG alternate; no external JTAG on
this pin while using IMU CS. Use a rigid mount for measurements.

In menuconfig -> Firebird bench acquisition, explicitly enable dedicated
ICM-42688-P SPI3 bench driver (disabled by default), check four GPIOs.
Rebuild. Driver only accesses those pins after explicit runtime start:

    imu status
    imu start confirm
    imu status
    log start test confirm
    log status
    log stop
    imu stop

Initial configuration: SPI3, mode 0, 2 MHz, 1 kHz accel/gyro LPF defaults,
low-noise mode, ±4g (8192 counts/g), ±500 dps (65.536 counts/dps), 16-bit
packet 3, sensor delta configured at 1 us resolution. Poll FIFO every
~5 ms, cap service at 24 packets each pass, short non-DMA bursts, no
reliance on either interrupt. Verify WHO_AM_I and read back key settings.
Start/stop controlled in its own worker core 0 priority 6, below existing
MCP worker priority 10 on core 1. No I2C or CAN SPI multiplexing. Report
actual sample count/rate, SPI errors, invalid packets, detected lost
packets, FIFO full, flushes, max service interval and raw axes.

Compare sample count over 10 s, stationary total acceleration ~1g, gyro
near 0 dps, rotate board through six orientations and look for axis/sign
consistency. Repeat simulator concurrent load, ensure no new loss and
measure CPU/service latency. Raw axes include gravity; **not** vehicle
longitudinal/lateral acceleration or calibrated pitch. The FIFO sample
time is an estimate from host read time, number of complete packets and
nominal 1 ms cadence; retain sensor delta for offline time refinement.
Cross-bus records can be out of timestamp order; sort offline using the
clock and preserve sequence for loss analysis. No precision or 2 kHz
performance claim. Calibration, orientation, filtering, interrupt and
higher-resolution acquisition are next phases.

## 3. Experimental USB flash storage (separate build)

This is a different build profile, not enabled by default. Source uses
Espressif USB host and MSC component pinned to 1.1.4; no managed dependency
in the regular build. **No actual IDF build, flash or USB device test has
been run for either new profile.** Verify a UART-only local console and
an existing USB-UART bridge before switching. The ESP32-S3 internal USB
PHY is shared by native Serial/JTAG and OTG, so debug UART0 through the
separate bridge when the native connector is a host. Do not use host
mode until the actual board can supply a protected, current-limited 5 V
VBUS and make the proper USB host/CC connection without backfeeding a
PC or the board. Simply plugging a flash drive into a device-only
USB-C port is not sufficient. Use one directly connected FAT32 drive;
no external hub, automatic formatting or storage in production FRAM.

After board VBUS/host circuitry and UART bridge verification, use
separate build/config to leave normal firmware intact:

    idf.py -B build-usb -D SDKCONFIG=sdkconfig.usb -D FIREBIRD_USB_MSC=ON menuconfig

Configure primary UART0 console (115200) and disable the secondary
USB Serial/JTAG console, USB CDC and other native USB console features.
Match the validated board's other settings, especially target ESP32-S3,
8 MB flash and 1 kHz FreeRTOS tick. Optional IMU enable as above.

    idf.py -B build-usb -D SDKCONFIG=sdkconfig.usb -D FIREBIRD_USB_MSC=ON build

A separate USB-UART bridge port is required to flash and monitor this
build. Do not connect a PC to the native port configured as host.
After the firmware builds and the hardware is safely wired, connect
a disposable FAT32 USB stick. Monitor log status for ready/address.

    log start usb confirm
    log status
    log stop
    log status

A new exclusive Bxxxxxxx.VPB file is opened at the root of the USB
drive. Never overwrite an existing file; filename collision fails
closed. Short names avoid needing FAT long filenames. Blocks are
written by the low-priority writer only, fsync targeted at 1 s intervals,
close/sync/unmount on stop, and the session stops at 256 MiB (no rotation
yet). Never remove a drive while logging. For failure testing only use
a disposable filesystem; verify recovery after controlled unplug/power
loss and report truncated/corrupt tails. Media drivers may stall; the
bounded logger drops new records, tracks them, and stops on a write
failure. A successful write does not guarantee power-fail durability.
Status reports sink latency max (excludes final close), bytes and drops;
validate sustained rates and CAN latency before any vehicle use. Rotate
and retrieve logs wirelessly in a later revision.

## 4. VPB1 binary protocol

This is a new log format, independent of FRAM and dashboard CAN protocols.
All integer fields little endian, packed by bytes. Fixed 32-byte records
and 32-byte headers. A block of 127 records is 4096 bytes; partial blocks
flush after 100 ms or stop. Each block contains magic VPB1, version u16=1,
record width u16=32, count u32, block index u32, session ID u64, payload
CRC32 u32 and header CRC32 u32 (first 28 bytes). All CRCs standard IEEE
CRC32. No claim of encryption or authenticity.

Record: u64 monotonic microseconds since boot, u32 session sequence,
u8 type, u8 source (CAN bus 1–3; ADC channel 0–3; IMU/GPS UTC source 1),
u8 flags (bit7 BENCH, bit0 valid, bit1 estimated timestamp), u8 payload
length, 16 payload bytes zero-filled. Sequence allocated on queue
attempt, including dropped records. 512-slot queue never overwrites;
writer's accepted count includes initial metadata but excludes final
end marker. Final marker sequence equals next attempt count, records
accepted and dropped totals. Full/error/interruption may have no end
marker. No log file recovery writes.

| Type | Payload layout |
|---|---|
| 1 metadata | firmware 0/9/0; nominal IMU ODR u16@4, accel range byte@6, gyro range u16@8; not proof of sensor presence |
| 2 raw CAN RX | u32 CAN ID; DLC byte; flags bit0 extended bit1 RTR; zero padding 2; bytes 8–15 data, zero padded |
| 3 IMU raw | 3 i16 accel counts + 3 i16 gyro counts + u16 delta us + i8 temp count + header |
| 4 ADC | signed microvolts i32, validity in flags |
| 5 GPS speed | signed mm/s i32, validity in flags |
| 6 GPS fix | i32 latitude degrees ×1e7, i32 longitude ×1e7, i32 HDOP ×100 (-1 unknown), u8 satellites, padding |
| 7 GPS UTC anchor | u64 Unix UTC microseconds at RMC sentence, receipt monotonic time in record (estimated, not PPS) |
| 8 IMU event | code byte (1 SPI error, 2 FIFO lost delta, 3 flush, 4 bad header, 5 started, 6 stopped, 7 setup/runtime fault); u32 value@4 |
| 9 clean stop marker | u32 accepted, u32 queue drops, u32 next sequence, padding |

No RTC dependency yet; UTC is recorded when checksum-valid RMC has A
status and valid date/time (2000–2099; leap-second input rejected).
Before GPS time is available records remain monotonic only; no invented
UTC. Receipt timestamps are not wire-level arrival timestamps (native
TWAI read time, MCP buffer read time, ADC completion, NMEA parse).
RTC/SNTP anchors, calibrated vehicle-frame motion, pre/post shift buffer,
log retrieval, decoder analytics and shared CAN2 MS3/TurboLamik topology
migration remain planned separately.

## References

- TDK InvenSense DS-000347 ICM-42688-P revision 1.7, sections 6 and 14:
  https://invensense.tdk.com/wp-content/uploads/2022/12/DS-000347-ICM-42688-P-v1.7.pdf
- ESP32-S3 USB host / shared PHY:
  https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/usb_host.html
- MSC 1.1.4 component:
  https://components.espressif.com/components/espressif/usb_host_msc/versions/1.1.4

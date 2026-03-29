# BalanceBot Test — Teensy 4.1 + ICM-20948 Minimal Bring-Up

## Overview

Minimal PX4 board target to verify:
- Teensy 4.1 boots NuttX/PX4
- ICM-20948 reads accel/gyro/mag over SPI
- SD card logging works
- USB console works via MAVLink

**No** commander, estimators, controllers, or arming logic. Just the bare essentials.

---

## Hardware

| Component | Detail |
|-----------|--------|
| MCU | Teensy 4.1 (NXP i.MX RT1062, Cortex-M7 @ 600 MHz) |
| IMU | Adafruit ICM-20948 breakout (9-DoF) |
| Interface | SPI (LPSPI4) |
| SD Card | Teensy 4.1 built-in SD slot |
| USB | CDC-ACM via Teensy USB port |

### Pin Mapping

| Teensy Pin | i.MX RT Pad | Function |
|-----------|-------------|----------|
| 13 | GPIO_B0_03 | LPSPI4_SCK (SPI clock to ICM-20948) |
| 12 | GPIO_B0_01 | LPSPI4_SDI (MISO — data FROM sensor) |
| 11 | GPIO_B0_02 | LPSPI4_SDO (MOSI — data TO sensor) |
| 10 | GPIO_B0_00 | GPIO CS (chip select, active low) |
| 17 | GPIO_AD_B1_06 | DRDY interrupt (optional) |
| 4 | GPIO_EMC_06 | External status LED (connect LED + 220R to GND) |

### Adafruit ICM-20948 Breakout Wiring

The breakout uses **I2C labels** on the silkscreen. For SPI mode:

| Teensy Pin | Adafruit Label | SPI Function |
|-----------|----------------|-------------|
| 13 | SCL | SPI Clock |
| 11 | SDA | MOSI (data to sensor) |
| 12 | SDO | MISO (data from sensor) |
| 10 | CS | Chip Select |
| 3.3V | VIN | Power |
| GND | GND | Ground |

**Important:** The Adafruit breakout defaults to I2C mode. For SPI, check the back of the board for solder jumpers — you may need to cut the I2C address pull-up jumper.

### LED Behavior

- **Pin 13 (onboard LED):** Lights during early NuttX boot, then goes dark when LPSPI4 takes over as SPI clock. Brief flash = board is alive.
- **Pin 4 (external LED):** PX4 status LED. Connect LED + resistor between pin 4 and GND.

---

## Build

```sh
# From PX4-Autopilot root
make custom_balancebot_test
```

Output: `build/custom_balancebot_test_default/custom_balancebot_test_default.hex`

Flash size: ~600 KB (7.6% of available flash)

### What's Included

| Category | Modules |
|----------|---------|
| Drivers | ICM-20948 (SPI), board ADC, USB CDC-ACM |
| Modules | sensors, logger, load_mon, events, dataman, mavlink |
| Syscmds | led_control, param, top, dmesg, listener, uorb, perf, ver, reboot, nshterm, work_queue |

### What's NOT Included

Commander, EKF2, navigator, flight_mode_manager, control_allocator, land_detector,
attitude/position controllers, GPS, barometer, RC input, PWM output, safety button,
tone alarm, UAVCAN, ethernet.

---

## Flash

### Option 1: teensy_loader_cli (recommended)

```sh
# Press the Teensy button to enter bootloader mode, then:
sudo teensy_loader_cli --mcu=TEENSY41 -v -w build/custom_balancebot_test_default/custom_balancebot_test_default.hex
```

### Option 2: make target

```sh
# Requires pyusb: pip3 install pyusb
make custom_balancebot_test upload_teensy
```

### Prerequisites

```sh
# Install teensy_loader_cli
sudo apt install teensy-loader-cli

# Install pyusb (for upload_teensy make target)
pip3 install pyusb
```

---

## Connect via USB Console

The board uses MAVLink over USB. Two ways to get a shell:

### Option 1: QGroundControl (recommended)

1. Open QGroundControl
2. Connect Teensy via USB
3. Go to **Analyze Tools > MAVLink Console**
4. You get an `nsh>` prompt

### Option 2: mavlink_shell.py

```sh
python3 Tools/mavlink_shell.py /dev/ttyACM0
```

### Note on screen/minicom

`screen /dev/ttyACM0 57600` will show the device but won't give a shell.
The USB console requires MAVLink heartbeats to trigger `cdcacm_autostart`.
Use QGroundControl or `mavlink_shell.py` instead.

---

## NSH Commands — Basic Verification

### 1. Check boot log

```sh
dmesg
```

### 2. System info

```sh
ver all
top
```

### 3. Start ICM-20948 manually

```sh
# Working command for Adafruit breakout on breadboard wiring
icm20948 -s -b 4 -c 0 -f 500 -R 0 start

# With magnetometer enabled
icm20948 -s -b 4 -c 0 -f 500 -R 0 -M start

# For soldered connections (higher SPI clock)
icm20948 -s -b 4 -c 0 -f 1000 -R 0 -M start
```

Flags:
- `-s` — SPI mode
- `-b 4` — LPSPI4 (Teensy SPI0)
- `-c 0` — Chip-select index 0
- `-f 500` — SPI clock in kHz (500 for breadboard, 1000+ for soldered)
- `-R 0` — Rotation enum (adjust for IMU orientation)
- `-M` — Enable AK09916 magnetometer

### 4. Verify IMU data

```sh
# Accelerometer (expect ~9.8 m/s² on z-axis when flat)
listener sensor_accel

# Gyroscope (expect ~0 when stationary)
listener sensor_gyro

# Magnetometer (if started with -M)
listener sensor_mag
```

### 5. Check driver status

```sh
icm20948 status
```

### 6. Stop driver

```sh
icm20948 stop
```

### 7. Logger

```sh
logger status
```

### 8. LED control

```sh
led_control on -c blue
led_control blink -c blue
led_control off -c blue
```

### 9. Parameter system

```sh
param show SYS_USB_AUTO
param show SDLOG_MODE
param save
```

### 10. List files

```sh
ls /fs/microsd/
ls /dev/
```

---

## Key Configuration Files

```
boards/custom/balancebot_test/
├── default.px4board            # Module selection (what gets compiled)
├── firmware.prototype          # Board ID and metadata
├── cmake/
│   └── upload.cmake            # Flash script (teensy_loader_cli)
├── init/
│   ├── rc.board_sensors        # ICM-20948 startup command
│   ├── rc.board_defaults       # USB console, params, LED
│   ├── rc.board_extras         # End-of-boot debug logging
│   └── rc.board_mavlink        # (empty)
├── nuttx-config/
│   ├── include/board.h         # Pin mux (LPSPI4 on GPIO_B0_01/02/03)
│   ├── nsh/defconfig           # NuttX kernel config
│   └── scripts/                # Linker scripts
└── src/
    ├── board_config.h          # GPIO defines, LED, SPI CS, ADC
    ├── spi.cpp                 # SPI bus 4 device table (ICM-20948)
    ├── i2c.cpp                 # I2C buses (empty for this test)
    ├── led.c                   # GPIO LED backend (Pin 4)
    ├── init.c                  # Board early init
    ├── timer_config.cpp        # Timer/PWM (minimal, no outputs)
    ├── sdhc.c                  # SD card init
    ├── usb.c                   # USB init
    ├── CMakeLists.txt          # Build file list
    └── imxrt_flexspi_*.c/h     # Flash storage drivers
```

---

## Known Issues / Gotchas

### 1. Pin 13 = SPI SCK = Onboard LED (conflict)

Pin 13 on Teensy 4.1 is both the onboard LED and LPSPI4_SCK.
Once SPI starts, the LED is no longer controllable.
Use Pin 4 with an external LED for PX4 status indication.

### 2. Param file on first boot

On first boot, `/fs/microsd/params` doesn't exist.
`param import` fails with `open failed (2)` — this is normal.
The param system uses compiled-in defaults and creates the file on `param save`.

### 3. USB console requires MAVLink

`sercon` registers the CDC-ACM device (makes `/dev/ttyACM0` appear on host),
but a shell requires either `mavlink start -d /dev/ttyACM0` or `nshterm`.
`nshterm` fails if no USB host is connected at boot time.
The working approach is `sercon` + `mavlink start` in `rc.board_defaults`.

### 4. SPI signal integrity on breadboard

Breadboard + jumper wires cause `bad transfer` and `FIFO overflow` errors.
The PX4 ICM-20948 driver does continuous FIFO burst reads which are
more demanding than single register reads (as in Arduino).

| Wiring | Max reliable SPI clock |
|--------|----------------------|
| Breadboard + long jumpers | ~500 kHz |
| Short jumpers, no breadboard | ~1 MHz |
| Soldered connections | 7 MHz (driver default) |

### 5. SPI bus is LPSPI4, not LPSPI1

The integration plan states Teensy SPI0 = LPSPI1. This is incorrect.
Teensy 4.1 SPI0 (pins 10-13) maps to **LPSPI4** on the i.MX RT1062.

### 6. No commander = no arming

Without commander, there's no arming state machine. The logger
starts immediately via `SDLOG_MODE 0` (log on boot).

---

## Verified Results

| Test | Result |
|------|--------|
| NuttX boot | Pass — i.MX RT1062 r1.1 detected |
| SD card mount | Pass — `/fs/microsd/` accessible |
| USB CDC-ACM | Pass — `/dev/ttyACM0` appears, MAVLink console works |
| ICM-20948 WHO_AM_I | Pass — device detected on SPI bus 4 |
| Accelerometer data | Pass — ~9.8 m/s² on gravity axis |
| Gyroscope data | Pass — near-zero when stationary |
| Tilt response | Pass — gravity vector shifts correctly |
| SD card logging | Pass — `param_import_fail.txt` and `boot_log.txt` written |
| Parameter system | Pass — defaults work, `param save` creates file |

---

## Next Steps (Phase 2)

1. Solder SPI connections to eliminate transfer errors
2. Add `CONFIG_MODULES_EKF2=y` for attitude estimation
3. Verify `vehicle_attitude` topic publishes valid pitch/roll/yaw
4. Tilt board by hand, confirm pitch angle tracks in QGroundControl

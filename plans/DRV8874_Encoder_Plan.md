# Plan: DRV8874 Motor Driver + Quadrature Encoder Driver

## Context

We have a working PX4 bring-up on Teensy 4.1 (`custom/balancebot_test`) with ICM-20948 IMU reading accel/gyro over SPI. The next step toward a self-balancing robot is motor control and wheel feedback. This plan covers two new PX4 drivers:

1. **DRV8874** — open-loop PWM motor driver (2 channels, 20 kHz, PH/EN mode)
2. **Quadrature Encoder** — hardware encoder reader using i.MX RT1062 ENC peripherals

Both integrate with PX4's existing actuator and sensor frameworks.

---

## Phase 1: DRV8874 Motor Driver (Open-Loop PWM)

### New Files

```
src/drivers/drv8874/
├── DRV8874.cpp       # OutputModuleInterface driver (~250 lines)
├── DRV8874.hpp       # Class definition
├── CMakeLists.txt    # Build config
├── Kconfig           # Enable flag
└── module.yaml       # Actuator output config + parameters
```

### Architecture

- Inherits `ModuleBase` + `OutputModuleInterface` (same pattern as Roboclaw/voxl_esc)
- Uses `MixingOutput` with 2 channels, `SchedulingPolicy::Auto`
- Subscribes to `actuator_motors` via MixingOutput (automatic)
- `updateOutputs()` callback converts scaled values → PWM duty + direction GPIO
- Runs on `hp_default` work queue

### `updateOutputs()` Logic

```
actuator_motors.control[i] ∈ [-1, 1]  (reversible_flags set)
    → MixingOutput scales to [0, 1000] with 500 = stopped
    → outputs[i] > 500: forward, duty = (outputs[i] - 500) / 500
    → outputs[i] < 500: reverse, duty = (500 - outputs[i]) / 500
    → Set DIR GPIO (HIGH/LOW)
    → Set PWM via up_pwm_servo_set(channel, duty_ticks)
```

### `Run()` Loop

- First run: configure GPIOs, init PWM at 20 kHz, wake motors (SLEEP HIGH)
- Call `_mixing_output.update()` (triggers `updateOutputs()`)
- Check FAULT GPIO inputs (active-low), log warnings
- On disarm: set PWM to 0
- Call `_mixing_output.updateSubscriptions()`

### Hardware Pin Mapping

| Function | Teensy Pin | i.MX RT Pad | Type |
|----------|-----------|-------------|------|
| Motor A PWM (EN) | 2 | GPIO_EMC_04 | FlexPWM4_PWMA02 |
| Motor A DIR (PH) | 3 | GPIO_EMC_05 | GPIO output |
| Motor A SLEEP | 29 | GPIO_EMC_31 | GPIO output (init HIGH) |
| Motor A FAULT | 33 | GPIO_EMC_07 | GPIO input (active-low) |
| Motor A CS (ADC) | 20/A6 | GPIO_AD_B1_10 | ADC (deferred to Phase 3) |
| Motor B PWM (EN) | 5 | GPIO_EMC_08 | FlexPWM2_PWMA01 |
| Motor B DIR (PH) | 6 | GPIO_B0_10 | GPIO output |
| Motor B SLEEP | 30 | GPIO_EMC_32 | GPIO output (init HIGH) |
| Motor B FAULT | 34 | GPIO_B1_13 | GPIO input (active-low) |
| Motor B CS (ADC) | 21/A7 | GPIO_AD_B1_11 | ADC (deferred to Phase 3) |

### Board-Level Changes

**`boards/custom/balancebot_test/src/board_config.h`:**
- Add GPIO defines for DIR, SLEEP, FAULT pins
- Change `DIRECT_PWM_OUTPUT_CHANNELS` from 0 to 2
- Change `BOARD_NUM_IO_TIMERS` from 0 to 2
- Remove `BOARD_HAS_NO_CAPTURE`
- Add motor GPIOs to `PX4_GPIO_INIT_LIST`

**`boards/custom/balancebot_test/src/timer_config.cpp`:**
- Add 2 FlexPWM timer entries:
  - FlexPWM4 Submodule2 → GPIO_EMC_04 (Motor A)
  - FlexPWM2 Submodule1 → GPIO_EMC_08 (Motor B)
- Existing QTimer3→XBAR 16 MHz clock already feeds FlexPWM2/4

**`boards/custom/balancebot_test/nuttx-config/nsh/defconfig`:**
- Add `CONFIG_IMXRT_FLEXPWM2=y`, `CONFIG_IMXRT_FLEXPWM4=y`

**`boards/custom/balancebot_test/default.px4board`:**
- Add `CONFIG_DRIVERS_DRV8874=y`

**`boards/custom/balancebot_test/init/rc.board_extras`:**
- Add `drv8874 start`

### Key Reference Files
- `src/drivers/roboclaw/Roboclaw.cpp` — OutputModuleInterface + MixingOutput pattern
- `src/lib/mixer_module/mixer_module.hpp` — MixingOutput class
- `platforms/nuttx/src/px4/nxp/imxrt/io_pins/io_timer.c` — FlexPWM timer control
- `src/drivers/pwm_out/PWMOut.cpp` — `up_pwm_servo_set()` usage

---

## Phase 2: Quadrature Encoder Driver

### New Files

```
src/drivers/quad_encoder/
├── QuadEncoder.cpp    # ScheduledWorkItem driver (~150 lines)
├── QuadEncoder.hpp    # Class definition
├── CMakeLists.txt     # Build config
└── Kconfig            # Enable flag

boards/custom/balancebot_test/src/
└── imxrt_enc.c        # Board-level ENC init + XBAR routing (~80 lines)
```

### Architecture

- Inherits `ModuleBase` + `ScheduledWorkItem` (simple sensor pattern)
- Opens NuttX character devices `/dev/qe0` and `/dev/qe1`
- Reads position via `ioctl(fd, QEIOC_POSITION, &pos)` at 100 Hz
- Computes speed from position delta / dt
- Publishes `wheel_encoders` uORB topic
- Runs on `lp_default` work queue

### Encoder Math

```
COUNTS_PER_REV = 13 PPR × 20:1 gear × 4 quadrature = 1040

angle_rad = position_counts × (2π / 1040)
speed_rad_s = (Δposition / Δt) × (2π / 1040)
```

### Hardware: NuttX ENC Peripheral + XBAR

The i.MX RT1062 has 4 hardware encoder peripherals (ENC1-4) that count quadrature
signals in hardware. GPIO pins are routed to ENC inputs via the XBAR crossbar switch.

**XBAR routing (in `imxrt_enc.c`):**

| Encoder | Phase | Teensy Pin | XBAR Input | XBAR Output |
|---------|-------|-----------|------------|-------------|
| ENC1 (Motor A) | A | 0 (GPIO_AD_B0_03) | XBAR_INOUT17 | ENC1_PHASE_A |
| ENC1 (Motor A) | B | 1 (GPIO_AD_B0_02) | XBAR_INOUT16 | ENC1_PHASE_B |
| ENC2 (Motor B) | A | 31 (GPIO_EMC_36) | XBAR_IN22 | ENC2_PHASE_A |
| ENC2 (Motor B) | B | 32 (GPIO_B0_12) | XBAR_INOUT10 | ENC2_PHASE_B |

### Board-Level Changes

**`boards/custom/balancebot_test/src/board_config.h`:**
- Add `GPIO_ENC1_PHASE_A/B` and `GPIO_ENC2_PHASE_A/B` defines with XBAR mux
- Add `extern int imxrt_enc_initialize(void)` prototype

**`boards/custom/balancebot_test/src/imxrt_enc.c` (new):**
- Configure GPIO pads for XBAR alt function
- Call `imxrt_xbar_connect()` for ENC1 and ENC2 phase A/B routing
- Call `imxrt_qeinitialize("/dev/qe0", 1)` and `imxrt_qeinitialize("/dev/qe1", 2)`

**`boards/custom/balancebot_test/src/init.c`:**
- Add `imxrt_enc_initialize()` call in `board_app_initialize()`

**`boards/custom/balancebot_test/src/CMakeLists.txt`:**
- Add `imxrt_enc.c` to source list

**`boards/custom/balancebot_test/nuttx-config/nsh/defconfig`:**
- Add `CONFIG_IMXRT_ENC=y`, `CONFIG_IMXRT_ENC1=y`, `CONFIG_IMXRT_ENC2=y`
- Add `CONFIG_SENSORS_QENCODER=y`

**`boards/custom/balancebot_test/default.px4board`:**
- Add `CONFIG_DRIVERS_QUAD_ENCODER=y`

**`boards/custom/balancebot_test/init/rc.board_sensors`:**
- Add `quad_encoder start`

### Key Reference Files
- `platforms/nuttx/NuttX/nuttx/arch/arm/src/imxrt/imxrt_enc.c` — NuttX ENC lower-half
- `platforms/nuttx/NuttX/nuttx/boards/arm/imxrt/teensy-4.x/src/imxrt_enc.c` — Teensy BSP ENC init
- `platforms/nuttx/NuttX/nuttx/include/nuttx/sensors/qencoder.h` — IOCTL interface
- `src/drivers/roboclaw/Roboclaw.cpp` — wheel_encoders publishing pattern
- `msg/WheelEncoders.msg` — uORB message definition

---

## Risks

1. **XBAR routing for ENC2** — Teensy pins 31/32 XBAR connections need verification against i.MX RT1062 reference manual. The ENC1 routing (pins 0/1) is well-documented in the Teensy BSP.
2. **20 kHz PWM** — Need to verify `io_timer` rate-setting logic works above 400 Hz on imxrt FlexPWM. Math is sound (16 MHz / 20 kHz = 800 ticks) but code path needs testing.
3. **Teensy Pin 6 pad mapping** — Using GPIO_B0_10 for Motor B DIR; must confirm against hardware wiring.
4. **Pin 33 dual use** — Pin 33 (GPIO_EMC_07) was used as ENC1_PHASE_A in NuttX Teensy reference, but we use pins 0/1 instead. No conflict, but must not mix up.

---

## Verification

### DRV8874
```sh
# From NSH after flashing:
drv8874 start
drv8874 status

# Test motor spin (requires actuator_motors publisher or actuator_test):
actuator_test set -m 1 -v 0.3    # Motor 1, 30% forward
actuator_test set -m 1 -v -0.3   # Motor 1, 30% reverse
actuator_test set -m 1 -v 0      # Stop
```

### Quadrature Encoder
```sh
# From NSH:
quad_encoder start
quad_encoder status

# Manually rotate wheel and check:
listener wheel_encoders
```

### End-to-End
Both motors spin, encoders count, data visible in QGroundControl or Rerun via the mavlink_to_rerun.py script. ULog on SD card captures motor commands + encoder data.

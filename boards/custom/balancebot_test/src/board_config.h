/****************************************************************************
 *
 *   Copyright (c) 2024 PX4 Development Team. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in
 *    the documentation and/or other materials provided with the
 *    distribution.
 * 3. Neither the name PX4 nor the names of its contributors may be
 *    used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS
 * OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
 * AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 *
 ****************************************************************************/

/**
 * @file board_config.h
 *
 * BalanceBot Test board (Teensy 4.1 + ICM-20948) -- minimal bring-up config
 */

#pragma once

/****************************************************************************************************
 * Included Files
 ****************************************************************************************************/

#include <px4_platform_common/px4_config.h>
#include <px4_arch/io_timer.h>
#include <nuttx/compiler.h>
#include <stdint.h>

#include "imxrt_gpio.h"
#include "imxrt_iomuxc.h"
#include "hardware/imxrt_pinmux.h"
#include "hardware/imxrt_usb_analog.h"

#include <arch/board/board.h>
#include <arm_internal.h>

/****************************************************************************************************
 * Definitions
 ****************************************************************************************************/

/*
 * Status LED
 *
 * The Teensy 4.1 onboard LED (pin 13 / GPIO_B0_03) shares its pad with
 * LPSPI4_SCK which drives the ICM-20948 SPI clock. Therefore pin 13 is
 * NOT available as a GPIO LED while SPI is active.
 *
 * For a persistent PX4 status LED, connect an external LED (with resistor)
 * to Teensy Pin 4 (GPIO_EMC_06 = GPIO4_IO06). This pin is unused by
 * SPI, SD-card, or USB.
 *
 * During early NuttX boot, pin 13 will still flash via CONFIG_ARCH_LEDS
 * (handled by the NuttX Teensy BSP), confirming the board is alive.
 * Once PX4 initializes LPSPI4 for the ICM-20948, pin 13 becomes the
 * SPI clock and the onboard LED goes dark.
 */
#define LED_IOMUX  (IOMUX_CMOS_OUTPUT | IOMUX_PULL_NONE | IOMUX_DRIVE_33OHM | IOMUX_SPEED_MEDIUM | IOMUX_SLEW_SLOW)

/* Single status LED on Teensy Pin 4 = GPIO_EMC_06 = GPIO4_IO06 (active-high) */
#define GPIO_nLED_BLUE  /* GPIO_EMC_06 GPIO4_IO06 Teensy Pin 4 */ \
	(GPIO_PORT4 | GPIO_PIN6 | GPIO_OUTPUT | GPIO_OUTPUT_ZERO | LED_IOMUX)

#define BOARD_HAS_CONTROL_STATUS_LEDS   1
#define BOARD_OVERLOAD_LED              LED_BLUE
#define BOARD_ARMED_STATE_LED           LED_BLUE

/*
 * SPI pin off-state (tri-state when sensor powered down)
 */
#define _PIN_OFF(def) (((def) & (GPIO_PORT_MASK | GPIO_PIN_MASK)) | (GPIO_INPUT | IOMUX_PULL_DOWN_100K | IOMUX_CMOS_INPUT))

#define CS_IOMUX  (IOMUX_CMOS_OUTPUT | IOMUX_PULL_UP_100K | IOMUX_DRIVE_33OHM | IOMUX_SPEED_LOW | IOMUX_SLEW_FAST)
#define OUT_IOMUX (IOMUX_CMOS_OUTPUT | IOMUX_PULL_UP_100K | IOMUX_DRIVE_50OHM | IOMUX_SPEED_MEDIUM | IOMUX_SLEW_FAST)

/* LPSPI4 off-state (Teensy SPI0 pins 11/12/13) */
#define _GPIO_LPSPI4_SCK   /* GPIO_B0_03 GPIO2_IO03 Teensy 13 */ (GPIO_PORT2 | GPIO_PIN3  | CS_IOMUX)
#define _GPIO_LPSPI4_MISO  /* GPIO_B0_01 GPIO2_IO01 Teensy 12 */ (GPIO_PORT2 | GPIO_PIN1  | CS_IOMUX)
#define _GPIO_LPSPI4_MOSI  /* GPIO_B0_02 GPIO2_IO02 Teensy 11 */ (GPIO_PORT2 | GPIO_PIN2  | CS_IOMUX)

#define GPIO_SPI4_SCK_OFF   _PIN_OFF(_GPIO_LPSPI4_SCK)
#define GPIO_SPI4_MISO_OFF  _PIN_OFF(_GPIO_LPSPI4_MISO)
#define GPIO_SPI4_MOSI_OFF  _PIN_OFF(_GPIO_LPSPI4_MOSI)

/* ICM-20948 data-ready interrupt: Teensy Pin 17 = GPIO_AD_B1_06 = GPIO1_IO22 */
/* DRDY_IOMUX is already defined by the platform spi_hw_description.h header */
#define GPIO_SPI4_DRDY_ICM20948  /* GPIO_AD_B1_06 GPIO1_IO22 */ \
	(GPIO_PORT1 | GPIO_PIN22 | GPIO_INPUT | DRDY_IOMUX)
#define GPIO_DRDY_OFF_SPI4_DRDY_ICM20948 _PIN_OFF(GPIO_SPI4_DRDY_ICM20948)

/****************************************************************************************************
 * ADC -- battery voltage/current sense (PM02 analog)
 ****************************************************************************************************/

#define ADC_IOMUX (IOMUX_CMOS_INPUT | IOMUX_PULL_NONE | IOMUX_DRIVE_HIZ)

#define ADC1_CH(n)                  (n)
#define ADC1_GPIO(n, p)             (GPIO_PORT1 | GPIO_PIN##p | ADC_IOMUX)

#define PX4_ADC_GPIO  \
	/* BATTERY1_VOLTAGE  GPIO_AD_B1_08 GPIO1 Pin 27 */  ADC1_GPIO(0, 27),  \
	/* BATTERY1_CURRENT  GPIO_AD_B1_11 GPIO1 Pin 24 */  ADC1_GPIO(0, 24)

#define ADC_BATTERY_VOLTAGE_CHANNEL   ADC1_CH(13)
#define ADC_BATTERY_CURRENT_CHANNEL   ADC1_CH(0)

#define ADC_CHANNELS \
	((1 << ADC_BATTERY_VOLTAGE_CHANNEL) | \
	 (1 << ADC_BATTERY_CURRENT_CHANNEL))

/****************************************************************************************************
 * Misc
 ****************************************************************************************************/

#define GENERAL_INPUT_IOMUX  (IOMUX_CMOS_INPUT  | IOMUX_PULL_UP_47K | IOMUX_DRIVE_HIZ)
#define GENERAL_OUTPUT_IOMUX (IOMUX_CMOS_OUTPUT | IOMUX_PULL_KEEP   | IOMUX_DRIVE_33OHM | IOMUX_SPEED_MEDIUM | IOMUX_SLEW_FAST)

/* No PWM outputs for this test build */
#define DIRECT_PWM_OUTPUT_CHANNELS  0
#define BOARD_NUM_IO_TIMERS         0
#define BOARD_HAS_NO_CAPTURE

/* High-resolution timer */
#define HRT_TIMER               1  /* use GPT1 for the HRT */
#define HRT_TIMER_CHANNEL       1  /* use capture/compare channel 1 */

/* SD card */
#define SDIO_SLOTNO             0
#define SDIO_MINOR              0

/* USB */
#define BOARD_NUMBER_BRICKS     1

static inline int board_read_usb2_vbus_state(void)
{
	return (getreg32(IMXRT_USB_ANALOG_USB2_VBUS_DETECT_STAT) & USB_ANALOG_USB_VBUS_DETECT_STAT_VBUS_VALID) ? 0 : 1;
}

#define BOARD_ADC_BRICK_VALID   (board_read_usb2_vbus_state() == 0)
#define BOARD_ADC_USB_CONNECTED (board_read_VBUS_state() == 0)
#define BOARD_ADC_SERVO_VALID   (1)

/* DMA pool */
#define BOARD_DMA_ALLOC_POOL_SIZE 5120

/* Teensy bootloader support */
#define BOARD_HAS_TEENSY_BOOTLOADER

/* GPIO init list */
#define PX4_GPIO_INIT_LIST { \
		PX4_ADC_GPIO,        \
		GPIO_nLED_BLUE       \
	}

#define BOARD_ENABLE_CONSOLE_BUFFER

/* Flash instance for storage */
#define NOR_INSTANCE      0

__BEGIN_DECLS

/****************************************************************************************************
 * Public Functions
 ****************************************************************************************************/

#ifndef __ASSEMBLY__

int fmurt1062_usdhc_initialize(void);
extern void imxrt_spidev_initialize(void);
extern int imxrt1062_spi_bus_initialize(void);
extern void imxrt_spiinitialize(void);
extern int imxrt_usb_initialize(void);
extern void imxrt_usbinitialize(void);
extern void board_peripheral_reset(int ms);
extern void fmurt1062_timer_initialize(void);

#include <px4_platform_common/board_common.h>

void imxrt_flash_romapi_initialize(void);
int imxrt_flexspi_storage_initialize(void);

#endif /* __ASSEMBLY__ */

__END_DECLS

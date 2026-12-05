// SPDX-License-Identifier: MIT
// LILYGO T-FPGA lights and button reachable from the ESP32-S3. Pins and parts are
// from the T-FPGA-V1.0 CORE schematic and example/ESP32-S3/*/pins_config.h in
// Xinyuan-LilyGO/T-FPGA (see NOTICE.md).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define BOARD_NAME "T-FPGA"

#define PIN_BOOT 0      // BOOT button (KEY4), active low, 10 kOhm pull-up
#define PIN_BLUE_LED 46 // Blue LED D3 through 2 kOhm to GND, active high (MCU_LED)
#define PIN_PMU_SDA 38  // AXP2101 I2C (IIC_SDA)
#define PIN_PMU_SCL 39  // AXP2101 I2C (IIC_SCL)

#define AXP2101_ADDR 0x34
#define AXP2101_REG_CHIP_ID 0x03
#define AXP2101_CHIP_ID 0x4a
// REG 69H, CHGLED setting and control: bit 0 enables the pin, bits 2:1 = 10 hand it
// to bits 5:4, where 00 is Hi-Z (green LED D1 off) and 11 drives it low (on).
#define AXP2101_REG_CHGLED 0x69
#define AXP2101_CHGLED_KEEP 0xc8   // Read-only and reserved bits
#define AXP2101_CHGLED_MANUAL 0x05 // Enabled, controlled by bits 5:4
#define AXP2101_CHGLED_LOW 0x30    // Drive low: LED on

#define LED_PWM_BITS 13
#define LED_PWM_MAX ((1u << LED_PWM_BITS) - 1)
#define LED_PWM_HZ 5000

// CHGLED register value for the green LED on or off, keeping the reserved bits of current.
static inline uint8_t axp2101_chgled_value(uint8_t current, bool on)
{
    return (uint8_t)((current & AXP2101_CHGLED_KEEP) | AXP2101_CHGLED_MANUAL | (on ? AXP2101_CHGLED_LOW : 0));
}

// Blue LED off on PWM, BOOT as input, and the green LED off if the AXP2101 answers.
// Leaves every PMU power rail, the power key and shutdown settings alone.
void led_board_init(void);
bool led_board_boot_pressed(void);
bool led_board_pmu_ok(void);
// Writes only when the value changes.
void led_board_blue_write(uint32_t duty);
void led_board_green_write(bool on);

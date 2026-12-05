// SPDX-License-Identifier: MIT
#include "led_board.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_log.h"

#define PMU_I2C_HZ 100000
#define PMU_TIMEOUT_MS 50

static const char *TAG = "led_board";

static i2c_master_dev_handle_t s_pmu;
static bool s_pmu_ok;
static uint8_t s_chgled;  // Last value written to REG 69H
static bool s_green_on;
static uint32_t s_blue_duty;

static esp_err_t pmu_read(uint8_t reg, uint8_t *value)
{
    return i2c_master_transmit_receive(s_pmu, &reg, 1, value, 1, PMU_TIMEOUT_MS);
}

static esp_err_t pmu_write(uint8_t reg, uint8_t value)
{
    const uint8_t frame[2] = {reg, value};
    return i2c_master_transmit(s_pmu, frame, sizeof(frame), PMU_TIMEOUT_MS);
}

static void pmu_init(void)
{
    i2c_master_bus_config_t bus_config = {
        .i2c_port = -1,
        .sda_io_num = PIN_PMU_SDA,
        .scl_io_num = PIN_PMU_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    esp_err_t err = i2c_new_master_bus(&bus_config, &bus);
    if (err == ESP_OK) {
        i2c_device_config_t dev_config = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = AXP2101_ADDR,
            .scl_speed_hz = PMU_I2C_HZ,
        };
        err = i2c_master_bus_add_device(bus, &dev_config, &s_pmu);
    }
    uint8_t id = 0;
    if (err == ESP_OK) err = pmu_read(AXP2101_REG_CHIP_ID, &id);
    if (err == ESP_OK && id != AXP2101_CHIP_ID) err = ESP_ERR_NOT_FOUND;
    uint8_t chgled = 0;
    if (err == ESP_OK) err = pmu_read(AXP2101_REG_CHGLED, &chgled);
    if (err == ESP_OK) {
        s_chgled = axp2101_chgled_value(chgled, false);
        err = pmu_write(AXP2101_REG_CHGLED, s_chgled);
    }
    s_pmu_ok = err == ESP_OK;
    if (s_pmu_ok) {
        ESP_LOGI(TAG, "AXP2101 found, CHGLED 0x%02x -> 0x%02x (green LED under app control)", chgled, s_chgled);
    } else {
        ESP_LOGE(TAG, "AXP2101 not reachable (id 0x%02x): %s; green LED disabled", id, esp_err_to_name(err));
    }
}

void led_board_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LED_PWM_BITS,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = LED_PWM_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ledc_channel_config_t channel = {
        .gpio_num = PIN_BLUE_LED,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel));

    gpio_config_t boot = {
        .pin_bit_mask = 1ULL << PIN_BOOT,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&boot));

    pmu_init();
}

bool led_board_boot_pressed(void)
{
    return gpio_get_level(PIN_BOOT) == 0;
}

bool led_board_pmu_ok(void)
{
    return s_pmu_ok;
}

void led_board_blue_write(uint32_t duty)
{
    if (duty > LED_PWM_MAX) duty = LED_PWM_MAX;
    if (duty == s_blue_duty) return;
    s_blue_duty = duty;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void led_board_green_write(bool on)
{
    if (!s_pmu_ok || on == s_green_on) return;
    uint8_t value = axp2101_chgled_value(s_chgled, on);
    esp_err_t err = pmu_write(AXP2101_REG_CHGLED, value);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "CHGLED write failed: %s", esp_err_to_name(err));
        return;
    }
    s_chgled = value;
    s_green_on = on;
}

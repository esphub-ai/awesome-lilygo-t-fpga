// SPDX-License-Identifier: MIT
// Hardware-independent part of the T-FPGA LED Web app: LED effects, the BOOT
// button state machine, the JSON state API, the led command and EspHub
// messages. The host simulation compiles this file unchanged.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LED_EFFECT_BREATHE,
    LED_EFFECT_SOLID,
    LED_EFFECT_BLINK,
    LED_EFFECT_HEARTBEAT,
    LED_EFFECT_CANDLE,
    LED_EFFECT_OFF,
    LED_EFFECT_COUNT,
} led_effect_t;

// The T-FPGA's two lights that the ESP32-S3 can reach: the blue LED D3 on GPIO46
// (PWM, so it has brightness) and the green LED D1 on the AXP2101 CHGLED pin
// (on or off only). They are single-color LEDs, so choosing an LED takes the
// place of choosing a color.
typedef enum {
    LED_OUTPUT_BLUE,
    LED_OUTPUT_GREEN,
    LED_OUTPUT_BOTH,
    LED_OUTPUT_COUNT,
} led_output_t;

typedef struct {
    led_effect_t effect;
    led_output_t output;
    uint8_t brightness; // Percent; the blue LED dims, the green LED is off at 0
} led_settings_t;

// The blue LED has a 2 kOhm series resistor, so it is not bright: start at full.
#define LED_DEFAULT_BRIGHTNESS 100
#define LED_SETTINGS_DEFAULT() \
    ((led_settings_t){.effect = LED_EFFECT_BREATHE, .output = LED_OUTPUT_BLUE, .brightness = LED_DEFAULT_BRIGHTNESS})

// "breathe", "solid", ...: the names used by the web API and the led command.
const char *led_effect_id(led_effect_t effect);
// "Breathe", "Solid", ...: the names shown in the web page.
const char *led_effect_label(led_effect_t effect);
bool led_effect_parse(const char *id, led_effect_t *out);

// "blue", "green", "both" and "Blue", "Green", "Both".
const char *led_output_id(led_output_t output);
const char *led_output_label(led_output_t output);
bool led_output_parse(const char *id, led_output_t *out);
bool led_output_has_blue(led_output_t output);
bool led_output_has_green(led_output_t output);

// Perceived level of the effect at now_ms in permille (0..1000), before brightness.
uint16_t led_effect_level(led_effect_t effect, uint64_t now_ms);

// LEDC duty for the blue LED at max_duty (8191 for 13 bits): level times brightness,
// gamma-corrected so equal steps look equal. 0 when the blue LED is not selected.
uint32_t led_blue_duty(const led_settings_t *settings, uint16_t level, uint32_t max_duty);
// The green LED is on or off: on while the level is at least half and it is selected.
bool led_green_on(const led_settings_t *settings, uint16_t level);

// BOOT button: debounced, a short press is a click, holding it is a long press.
typedef enum {
    LED_BTN_NONE,
    LED_BTN_CLICK,
    LED_BTN_LONG_PRESS,
} led_btn_event_t;

#define LED_BTN_DEBOUNCE_MS 30
#define LED_BTN_LONG_PRESS_MS 700

typedef struct {
    bool raw;            // Last sampled level, true while pressed
    bool pressed;        // Debounced level
    bool long_reported;  // The current press already fired LED_BTN_LONG_PRESS
    uint64_t raw_since;  // When raw last changed
    uint64_t press_at;   // When the debounced press started
} led_button_t;

void led_button_init(led_button_t *button, bool pressed, uint64_t now_ms);
led_btn_event_t led_button_update(led_button_t *button, bool pressed, uint64_t now_ms);

// What a click and a long press do.
void led_settings_next_effect(led_settings_t *settings);
void led_settings_next_output(led_settings_t *settings);

// Applies a JSON object such as {"effect":"blink","led":"both","brightness":50}
// or {"next":"effect"} / {"next":"led"} ("color" is accepted for "led"). Fields that
// are absent keep their value. On error the settings are unchanged and err holds a message.
bool led_settings_apply_json(led_settings_t *settings, const char *json, char *err, size_t err_len);

// The payload of an EspHub message (devices_send), as JSON text: "status" changes
// nothing, "next" is the next effect, an object goes to led_settings_apply_json().
bool led_message_apply(led_settings_t *settings, const char *payload_json, char *err, size_t err_len);

// The led console command. Writes the JSON update for led_settings_apply_json() into
// json, or "" for led / led status. Returns false for a usage error.
#define LED_USAGE "usage: led [status|next|switch|blue|green|both|effect <name>|brightness <0..100>]"
bool led_command_to_json(int argc, char **argv, char *json, size_t len);

#define LED_STATUS_JSON_MAX 768

typedef struct {
    const char *board;   // "T-FPGA"
    const char *ip;      // "" while offline
    bool hub_connected;
    bool pmu_ok;         // The AXP2101 answered, so the green LED works
} led_status_info_t;

// {"board":...,"effect":...,"effects":[...],"led":"blue","leds":[...],"brightness":100,"pmu":true,"ip":...,"hub":true}
// Returns the length like snprintf.
int led_status_json(const led_settings_t *settings, const led_status_info_t *info, char *buf, size_t len);

#ifdef __cplusplus
}
#endif

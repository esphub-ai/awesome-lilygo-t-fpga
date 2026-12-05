// SPDX-License-Identifier: MIT
#include "led_logic.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"

#define PI 3.14159265358979323846
#define BREATHE_PERIOD_MS 3000
#define BLINK_PERIOD_MS 1000
#define HEARTBEAT_PERIOD_MS 1200
#define CANDLE_STEP_MS 90
#define BLUE_GAMMA 2.2

static const struct {
    const char *id;
    const char *label;
} k_effects[LED_EFFECT_COUNT] = {
    [LED_EFFECT_BREATHE] = {"breathe", "Breathe"},
    [LED_EFFECT_SOLID] = {"solid", "Solid"},
    [LED_EFFECT_BLINK] = {"blink", "Blink"},
    [LED_EFFECT_HEARTBEAT] = {"heartbeat", "Heartbeat"},
    [LED_EFFECT_CANDLE] = {"candle", "Candle"},
    [LED_EFFECT_OFF] = {"off", "Off"},
};

static const struct {
    const char *id;
    const char *label;
    const char *part; // Where the web page says the LED is
} k_outputs[LED_OUTPUT_COUNT] = {
    [LED_OUTPUT_BLUE] = {"blue", "Blue", "D3 on GPIO46"},
    [LED_OUTPUT_GREEN] = {"green", "Green", "D1 on the AXP2101 CHGLED pin"},
    [LED_OUTPUT_BOTH] = {"both", "Both", "D3 and D1"},
};

const char *led_effect_id(led_effect_t effect)
{
    return effect < LED_EFFECT_COUNT ? k_effects[effect].id : "off";
}

const char *led_effect_label(led_effect_t effect)
{
    return effect < LED_EFFECT_COUNT ? k_effects[effect].label : "Off";
}

bool led_effect_parse(const char *id, led_effect_t *out)
{
    for (int i = 0; id && i < LED_EFFECT_COUNT; ++i) {
        if (strcmp(id, k_effects[i].id) == 0) {
            *out = (led_effect_t)i;
            return true;
        }
    }
    return false;
}

const char *led_output_id(led_output_t output)
{
    return output < LED_OUTPUT_COUNT ? k_outputs[output].id : "blue";
}

const char *led_output_label(led_output_t output)
{
    return output < LED_OUTPUT_COUNT ? k_outputs[output].label : "Blue";
}

bool led_output_parse(const char *id, led_output_t *out)
{
    for (int i = 0; id && i < LED_OUTPUT_COUNT; ++i) {
        if (strcmp(id, k_outputs[i].id) == 0) {
            *out = (led_output_t)i;
            return true;
        }
    }
    return false;
}

bool led_output_has_blue(led_output_t output)
{
    return output == LED_OUTPUT_BLUE || output == LED_OUTPUT_BOTH;
}

bool led_output_has_green(led_output_t output)
{
    return output == LED_OUTPUT_GREEN || output == LED_OUTPUT_BOTH;
}

static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// Half a sine wave of height amp that starts at start_ms and lasts len_ms.
static double pulse(uint32_t t, uint32_t start_ms, uint32_t len_ms, double amp)
{
    if (t < start_ms || t >= start_ms + len_ms) return 0;
    return amp * sin(PI * (t - start_ms) / len_ms);
}

static uint16_t permille(double level)
{
    if (level <= 0) return 0;
    if (level >= 1) return 1000;
    return (uint16_t)(level * 1000 + 0.5);
}

uint16_t led_effect_level(led_effect_t effect, uint64_t now_ms)
{
    switch (effect) {
    case LED_EFFECT_BREATHE: {
        double phase = (double)(now_ms % BREATHE_PERIOD_MS) / BREATHE_PERIOD_MS;
        return permille((1 - cos(2 * PI * phase)) / 2); // Dark at the start of a breath
    }
    case LED_EFFECT_SOLID:
        return 1000;
    case LED_EFFECT_BLINK:
        return (now_ms % BLINK_PERIOD_MS) < BLINK_PERIOD_MS / 2 ? 1000 : 0;
    case LED_EFFECT_HEARTBEAT: {
        // Two beats, the second one softer, then a pause.
        uint32_t t = (uint32_t)(now_ms % HEARTBEAT_PERIOD_MS);
        double a = pulse(t, 0, 160, 1.0);
        double b = pulse(t, 280, 180, 0.75);
        return permille(a > b ? a : b);
    }
    case LED_EFFECT_CANDLE: {
        // Smoothly interpolated random flicker.
        uint32_t step = (uint32_t)(now_ms / CANDLE_STEP_MS);
        double f = (double)(now_ms % CANDLE_STEP_MS) / CANDLE_STEP_MS;
        double a = (hash32(step) & 0xff) / 255.0;
        double b = (hash32(step + 1) & 0xff) / 255.0;
        return permille(0.35 + 0.65 * (a + (b - a) * f));
    }
    default:
        return 0;
    }
}

uint32_t led_blue_duty(const led_settings_t *settings, uint16_t level, uint32_t max_duty)
{
    if (!led_output_has_blue(settings->output) || settings->effect == LED_EFFECT_OFF) return 0;
    unsigned brightness = settings->brightness > 100 ? 100 : settings->brightness;
    double v = (level > 1000 ? 1000 : level) / 1000.0 * brightness / 100.0;
    return (uint32_t)(pow(v, BLUE_GAMMA) * max_duty + 0.5);
}

bool led_green_on(const led_settings_t *settings, uint16_t level)
{
    return led_output_has_green(settings->output) && settings->effect != LED_EFFECT_OFF &&
           settings->brightness > 0 && level >= 500;
}

void led_button_init(led_button_t *button, bool pressed, uint64_t now_ms)
{
    *button = (led_button_t){
        .raw = pressed,
        .pressed = pressed,
        // A button held at start-up does nothing until it is released.
        .long_reported = pressed,
        .raw_since = now_ms,
        .press_at = now_ms,
    };
}

led_btn_event_t led_button_update(led_button_t *button, bool pressed, uint64_t now_ms)
{
    if (pressed != button->raw) {
        button->raw = pressed;
        button->raw_since = now_ms;
    }
    if (button->raw != button->pressed && now_ms - button->raw_since >= LED_BTN_DEBOUNCE_MS) {
        button->pressed = button->raw;
        if (button->pressed) {
            button->press_at = now_ms;
            button->long_reported = false;
        } else if (!button->long_reported) {
            return LED_BTN_CLICK;
        }
    }
    if (button->pressed && !button->long_reported && now_ms - button->press_at >= LED_BTN_LONG_PRESS_MS) {
        button->long_reported = true;
        return LED_BTN_LONG_PRESS;
    }
    return LED_BTN_NONE;
}

void led_settings_next_effect(led_settings_t *settings)
{
    settings->effect = (led_effect_t)((settings->effect + 1) % LED_EFFECT_COUNT);
}

void led_settings_next_output(led_settings_t *settings)
{
    settings->output = (led_output_t)((settings->output + 1) % LED_OUTPUT_COUNT);
    // Show the newly chosen LED even if the effect was Off.
    if (settings->effect == LED_EFFECT_OFF) settings->effect = LED_EFFECT_SOLID;
}

static bool fail(char *err, size_t err_len, const char *message)
{
    if (err && err_len) snprintf(err, err_len, "%s", message);
    return false;
}

static bool apply_object(led_settings_t *settings, const cJSON *root, char *err, size_t err_len)
{
    led_settings_t next = *settings;
    const cJSON *item;

    if ((item = cJSON_GetObjectItemCaseSensitive(root, "next"))) {
        const char *what = cJSON_GetStringValue(item);
        if (what && strcmp(what, "effect") == 0) {
            led_settings_next_effect(&next);
        } else if (what && (strcmp(what, "led") == 0 || strcmp(what, "color") == 0)) {
            led_settings_next_output(&next);
        } else {
            return fail(err, err_len, "next must be effect or led");
        }
    }
    if ((item = cJSON_GetObjectItemCaseSensitive(root, "effect"))) {
        if (!led_effect_parse(cJSON_GetStringValue(item), &next.effect)) {
            return fail(err, err_len, "unknown effect");
        }
    }
    if ((item = cJSON_GetObjectItemCaseSensitive(root, "led"))) {
        if (!led_output_parse(cJSON_GetStringValue(item), &next.output)) {
            return fail(err, err_len, "led must be blue, green or both");
        }
    }
    if ((item = cJSON_GetObjectItemCaseSensitive(root, "brightness"))) {
        double v = cJSON_GetNumberValue(item);
        if (!cJSON_IsNumber(item) || v < 0 || v > 100) {
            return fail(err, err_len, "brightness must be 0..100");
        }
        next.brightness = (uint8_t)(v + 0.5);
    }
    *settings = next;
    return true;
}

bool led_settings_apply_json(led_settings_t *settings, const char *json, char *err, size_t err_len)
{
    cJSON *root = cJSON_Parse(json);
    bool ok = cJSON_IsObject(root) ? apply_object(settings, root, err, err_len)
                                   : fail(err, err_len, "expected a JSON object");
    cJSON_Delete(root);
    return ok;
}

bool led_message_apply(led_settings_t *settings, const char *payload_json, char *err, size_t err_len)
{
    cJSON *payload = payload_json ? cJSON_Parse(payload_json) : NULL;
    bool ok;
    if (cJSON_IsString(payload) && strcmp(payload->valuestring, "status") == 0) {
        ok = true;
    } else if (cJSON_IsString(payload) && strcmp(payload->valuestring, "next") == 0) {
        led_settings_next_effect(settings);
        ok = true;
    } else if (cJSON_IsObject(payload)) {
        ok = apply_object(settings, payload, err, err_len);
    } else {
        ok = fail(err, err_len, "payload must be status, next or an object");
    }
    cJSON_Delete(payload);
    return ok;
}

bool led_command_to_json(int argc, char **argv, char *json, size_t len)
{
    json[0] = '\0';
    if (argc <= 1 || (argc == 2 && strcmp(argv[1], "status") == 0)) return true;
    if (argc == 2 && strcmp(argv[1], "next") == 0) {
        snprintf(json, len, "{\"next\":\"effect\"}");
        return true;
    }
    if (argc == 2 && strcmp(argv[1], "switch") == 0) {
        snprintf(json, len, "{\"next\":\"led\"}");
        return true;
    }
    led_output_t output;
    if (argc == 2 && led_output_parse(argv[1], &output)) {
        snprintf(json, len, "{\"led\":\"%s\"}", led_output_id(output));
        return true;
    }
    if (argc == 3 && strcmp(argv[1], "effect") == 0) {
        led_effect_t effect;
        if (!led_effect_parse(argv[2], &effect)) return false;
        snprintf(json, len, "{\"effect\":\"%s\"}", led_effect_id(effect));
        return true;
    }
    if (argc == 3 && strcmp(argv[1], "brightness") == 0) {
        char *end;
        long value = strtol(argv[2], &end, 10);
        if (end == argv[2] || *end || value < 0 || value > 100) return false;
        snprintf(json, len, "{\"brightness\":%ld}", value);
        return true;
    }
    return false;
}

int led_status_json(const led_settings_t *settings, const led_status_info_t *info, char *buf, size_t len)
{
    int n = snprintf(buf, len, "{\"board\":\"%s\",\"effect\":\"%s\",\"effects\":[", info->board,
                     led_effect_id(settings->effect));
    for (int i = 0; i < LED_EFFECT_COUNT && n >= 0 && (size_t)n < len; ++i) {
        n += snprintf(buf + n, len - n, "%s{\"id\":\"%s\",\"label\":\"%s\"}", i ? "," : "", k_effects[i].id,
                      k_effects[i].label);
    }
    if (n >= 0 && (size_t)n < len) {
        n += snprintf(buf + n, len - n, "],\"led\":\"%s\",\"leds\":[", led_output_id(settings->output));
    }
    for (int i = 0; i < LED_OUTPUT_COUNT && n >= 0 && (size_t)n < len; ++i) {
        n += snprintf(buf + n, len - n, "%s{\"id\":\"%s\",\"label\":\"%s\",\"part\":\"%s\"}", i ? "," : "",
                      k_outputs[i].id, k_outputs[i].label, k_outputs[i].part);
    }
    if (n >= 0 && (size_t)n < len) {
        n += snprintf(buf + n, len - n, "],\"brightness\":%u,\"pmu\":%s,\"ip\":\"%s\",\"hub\":%s}",
                      (unsigned)settings->brightness, info->pmu_ok ? "true" : "false", info->ip,
                      info->hub_connected ? "true" : "false");
    }
    return n;
}

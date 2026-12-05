# T-FPGA LED Web

Control the LEDs of a LILYGO T-FPGA (`lilygo/t-fpga`, ESP32-S3R8, 16 MB flash, 8 MB octal PSRAM) from the BOOT button, a web page or EspHub.

## LEDs

The T-FPGA has three LEDs. The ESP32-S3 can drive two of them; both are single-color, so choosing an LED takes the place of choosing a color.

| LED | Wiring | Used as |
|---|---|---|
| Blue D3 | GPIO46 through 2 kOhm, active high | PWM (LEDC, 13 bit, 5 kHz) with brightness and gamma correction |
| Green D1 | AXP2101 CHGLED pin (I2C 0x34 on GPIO38/GPIO39) | On or off: on while the effect is at least half bright |
| Red D2 | FPGA pin IOB5A | Not used: it needs an FPGA bitstream |

At start-up the app sets the AXP2101 CHGLED register (REG 69H) to manual control so it can switch the green LED. That is the only PMU register it writes: the power rails, the power key and shutdown are left alone, and the FPGA keeps whatever image it has. Until the PMU is power-cycled, the green LED no longer shows the charger state. If the AXP2101 does not answer, the blue LED keeps working and the web page says the green LED is unavailable.

Sources: `schematic/T-FPGA-V1.0 CORE.pdf` and `example/ESP32-S3/*/pins_config.h` in [Xinyuan-LilyGO/T-FPGA](https://github.com/Xinyuan-LilyGO/T-FPGA) (see [NOTICE.md](NOTICE.md)).

## BOOT button

| Action | Result |
|---|---|
| Click | Next effect: Breathe, Solid, Blink, Heartbeat, Candle, Off |
| Hold for 0.7 s | Next LED: Blue, Green, Both. Off switches to Solid so the LED shows. |

Settings are saved 2 s after the last change and restored at boot.

## Web page

- LAN: `http://<device-ip>/`. The address is logged and sent as a `web_ready` event when Wi-Fi is up.
- Anywhere: `https://<device-slug>.esphub.sh` through the EspHub tunnel, signed in with the EspHub account that owns the board. The tunnel keeps its buffers in PSRAM.

The page polls the board every 2 s, so button presses show up in the browser.

### API

| Method | Path | Body | Response |
|---|---|---|---|
| `GET` | `/api/state` | | Status JSON |
| `POST` | `/api/state` | `{"effect":"blink","led":"both","brightness":50}`, `{"next":"effect"}` or `{"next":"led"}`. Absent fields are kept. | Status JSON, or `400` with `{"ok":false,"error":...}` |

Status JSON: `{"board":"T-FPGA","effect":"blink","effects":[...],"led":"both","leds":[...],"brightness":50,"pmu":true,"ip":"192.168.1.42","hub":true}`.

## EspHub

- `devices_send` payloads: `"status"`, `"next"`, or the same object as `POST /api/state`. A message with an ID gets the status JSON as its reply (read it with `logs_read`).
- Console command: `led [status|next|switch|blue|green|both|effect <name>|brightness <0..100>]`.
- Every change is logged with `ESP_LOGI` and sent as an `led_state` event with its source (`button`, `web`, `esphub` or `command`).

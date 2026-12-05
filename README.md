# awesome-lilygo-t-fpga

EspHub projects and firmware examples for LILYGO T-FPGA.

## Supported Boards

| Board ID | Model | SoC | Flash | PSRAM |
|---|---|---|---|---|
| `lilygo/t-fpga` | LILYGO T-FPGA | `esp32s3` | 16 MB (Quad) | 8 MB (Octal) |

## Projects (1)

| Slug | Name | Boards | EspHub Project ID |
|---|---|---|---|
| [t-fpga-led-web](projects/t-fpga-led-web) | T-FPGA LED Web | `lilygo/t-fpga` | `777cfa9a-c279-405f-bf0b-b97dc15dd20c` |

## Official LILYGO examples

[Xinyuan-LilyGO/T-FPGA](https://github.com/Xinyuan-LilyGO/T-FPGA/tree/4ac8907f99a156b6b7dc4ad86cc0ef34f89166cf) (commit `4ac8907`, MIT) has no factory demo and no native ESP-IDF example. Its ESP32-S3 examples, `example/ESP32-S3/turn_on_power`, `i2c_blink` and `spi_blink`, are PlatformIO-Arduino sketches built on XPowersLib; they are not ported here. `t-fpga-led-web` is the board's EspHub demo instead.

## Local Validation & Build

```bash
npm run validate
npm test
python3 scripts/build.py --all --out dist
```

## Return to EspHub Bootloader

For an in-app **Return to EspHub Bootloader** action, include `eh_agent.h` and call `eh_enter_bootloader()` after `eh_agent_start()` succeeds. The device restarts on success. If the call returns an error, report it in the application.

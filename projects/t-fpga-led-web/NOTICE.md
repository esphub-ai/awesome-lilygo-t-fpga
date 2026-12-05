# Notice

The board details in `led_web/led_board.h` come from LILYGO's T-FPGA repository. No upstream source file is copied.

- Pins (BOOT on GPIO0, blue LED on GPIO46, AXP2101 I2C on GPIO38/GPIO39) from [Xinyuan-LilyGO/T-FPGA](https://github.com/Xinyuan-LilyGO/T-FPGA/tree/4ac8907f99a156b6b7dc4ad86cc0ef34f89166cf) at commit `4ac8907f99a156b6b7dc4ad86cc0ef34f89166cf`, `example/ESP32-S3/turn_on_power/pins_config.h`, and the LED wiring (D3 on GPIO46 through 2 kOhm, D1 on the AXP2101 CHGLED pin, D2 on FPGA pin IOB5A) from `schematic/T-FPGA-V1.0 CORE.pdf`. That repository is MIT licensed: Copyright (c) 2023 Xinyuan-LilyGO.
- The AXP2101 CHGLED register layout (REG 69H) follows the AXP2101 datasheet V1.4 and `setChargingLedMode()` in [lewisxhe/XPowersLib](https://github.com/lewisxhe/XPowersLib/tree/17132a58605034281a47c4015f0d4fe08de5ac57) at commit `17132a58605034281a47c4015f0d4fe08de5ac57` (MIT, Copyright (c) 2022 lewis he). No XPowersLib code is used.

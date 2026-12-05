# kiosk

C++ firmware for the CYD: joins the broker, holds one record per utility, draws a
grid of entries from the hub's config message with one full-screen view behind each,
and publishes taps as intents.

The layers and the rule that keeps them apart are in
[Kiosk architecture](../docs/concepts/kiosk-architecture.md).

## Build and test

| Task                     | Command          |
| ------------------------ | ---------------- |
| Host tests               | `make kiosk-test` |
| Layer rules              | `make kiosk-lint` |
| Build the firmware       | `pio run`         |
| Flash                    | `make kiosk-flash` |
| Flash the ST7789 revision | `cd kiosk && pio run -e cyd28_st7789 -t upload` |

Wi-Fi credentials and the broker address are compile-time. Copy `.env.example` to
`.env` and fill it in: `.env` is gitignored, and it is read by
`scripts/load_site_env.py` at build time. [Build and flash the
kiosk](../docs/how-to/build-and-flash.md) covers the keys.
| Watch the serial log     | `make kiosk-monitor` |

`pio run` needs network access the first time, to fetch the ESP32 platform and the
four libraries in `platformio.ini`.

The host build compiles `src/domain`, `src/wire`, `src/app` and `src/ports` only.
Those four have no Arduino, LVGL or MQTT in their include graph, so they build with
a plain g++ and run against the payload fixtures in `../fixtures/events`.

`src/board`, `src/mqtt`, `src/storage` and `src/ui` need the real toolchain plus
LVGL and TFT_eSPI. They have been syntax-checked against stand-in headers and
nothing more. Nothing has been flashed onto a panel, so the panel driver,
the pin map and the touch calibration in `platformio.ini` and
`include/board_pins.h` are the documented values for a 2.8" CYD and not a
measurement. [Build and flash the kiosk](../docs/how-to/build-and-flash.md) lists
what to check first.

# Kiosk structure

The kiosk is a PlatformIO project in `kiosk/`, C++17 for the CYD. Why the layers
are split this way is [Kiosk architecture](../../concepts/kiosk-architecture.md);
this page states where things are and what each file may include.

## Tree

```text
kiosk/
├── platformio.ini
├── .env.example            copy to .env; gitignored, holds the Wi-Fi password
├── scripts/                site_env.py and the SCons loader that reads .env
├── include/
│   ├── board_pins.h        screen size, backlight, touch pins and calibration
│   └── lv_conf.h           LVGL 8 configuration: colour depth, fonts, widgets
├── src/
│   ├── main.cpp            construct, then tick forever
│   ├── board/              the device: display.cpp, touch.cpp, wifi.cpp
│   ├── mqtt/transport.cpp  the socket, the reconnect loop, the inbound queue
│   ├── wire/               envelope, topics, payload decoding, intent encoding
│   ├── domain/             the store, status, intents, overlays, the view model
│   ├── app/                runtime.cpp (the tick), consumers.cpp (the three consumers)
│   ├── ports/              clock.h, transport.h, view.h
│   ├── ui/                 screen, tiles, overlay, theme, value formatting
│   └── storage/nvs.cpp     kiosk id, broker host
└── test/native/            the host build: harness, fakes, and the cases
```

## Layers

| Layer      | Holds                                                            | May include                                    |
| ---------- | ---------------------------------------------------------------- | ---------------------------------------------- |
| `domain/`  | Records, derived status, intent table, overlay queue, view model   | `domain/` and the C++ standard library          |
| `wire/`    | Topic parsing, envelope, decoders, intent encoding, the registry   | `domain/` and `wire/`                           |
| `app/`     | The tick, the three consumers, the intent path                     | `domain/`, `wire/`, `ports/`                    |
| `ports/`   | Three abstract classes: `Clock`, `Transport`, `View`               | `domain/`                                       |
| `ui/`      | LVGL widgets, layout, theme, value formatting                      | `ui/` (plus LVGL)                               |
| `mqtt/`    | PubSubClient, reconnect, subscribe, ring buffer                    | `ports/`, `wire/topics.h`, `board/wifi.h`       |
| `board/`   | Panel init, the flush callback, the touch driver, Wi-Fi station     | Arduino, TFT_eSPI, LVGL, SPI                    |
| `storage/` | NVS reads and writes                                              | Preferences                                     |

`main.cpp` is the only file that sees every layer. `app::Runtime` holds the store,
the intents, the overlays, the model, the clock, the transport and the view, and
runs one pass of the loop.

## Include rules

`make kiosk-lint` runs `scripts/check-kiosk-layers.sh`, which greps the includes
and exits non-zero:

| Rule                                                                          |
| ----------------------------------------------------------------------------- |
| `domain/` includes no other layer and no platform header                       |
| `wire/` does not include `domain/store.h`, `domain/model.h`, `domain/overlay.h`, `domain/intent.h` |
| `ui/` does not include `mqtt/`, `wire/` or `app/`                              |
| `mqtt/` does not include `domain/store.h`, `domain/model.h`, `domain/event.h`, `domain/value.h`, `wire/decode.h` or `wire/registry.h` |

The `domain/` rule is the one that matters most: it is what lets the store, the
decoders and the tick compile for a host with a plain g++, which is how
`make kiosk-test` runs with no toolchain installed.

## Fixed limits

Compile-time, in `domain/limits.h` and the owning headers. Nothing allocates after
boot.

| Constant             | Value | Where                         |
| -------------------- | ----- | ----------------------------- |
| `kMaxTiles`          | 8     | `domain/limits.h`             |
| `kMaxIntents`        | 8     | `domain/intent.h`             |
| `kMaxOverlays`       | 4     | `domain/overlay.h`            |
| `kIntentTimeoutMs`   | 5000  | `domain/intent.h`             |
| `kDrainPerTick`      | 4     | `app/runtime.h`               |
| `kHousekeepIntervalMs` | 1000 | `app/runtime.h`              |
| `kQueueDepth`        | 8     | `mqtt/transport.h`            |
| `kPayloadCapacity`   | 768   | `ports/transport.h`           |

The kiosk draws at most `kMaxTiles` entries. A config message with more is
truncated at eight and the rest are dropped and counted, the same as a utility this
build has no decoder for. The hub does not cap its list to match, so nine utilities
in the YAML means the ninth is drawn nowhere and nothing says so.

## The loop

[Kiosk loop](loop.md) states the tick's steps, its budgets, the counters, and where
a tap is handled.

## Memory

Sizes as the host build reports them. Nothing allocates after boot, so these are
the whole cost.

| Table          | Size                                                  |
| -------------- | ----------------------------------------------------- |
| `Store`        | 3.8 KB (8 records of 232 bytes, plus a rebuild scratch array) |
| Inbound queue  | 6.7 KB (8 messages of 834 bytes)                      |
| Intent table   | 0.7 KB (8 of 88 bytes)                                |
| Overlay queue  | 0.6 KB (4 of 146 bytes)                               |
| LVGL buffers   | 24 lines of 320 pixels, in `board/display.cpp`         |

The touch controller has no library. `board/touch.cpp` speaks the XPT2046
protocol directly, because the usual library claims the default SPI pins rather
than this board's and cannot be handed a bus.

`platformio.ini` pins the platform to `espressif32@6.9.0`, the last line on Arduino
core 2.x. TFT_eSPI 2.5.43 does not compile against a 3.x core. `include/lv_conf.h`
is found through `-DLV_CONF_INCLUDE_SIMPLE` plus `-I${PROJECT_DIR}/include`, because
the project's `include/` directory reaches project sources but not the LVGL library
build.

Its sections split by what changes:

| Section       | Holds                                                          |
| ------------- | -------------------------------------------------------------- |
| `[platformio]`| `default_envs`, and `extra_configs` for an optional local override |
| `[site]`      | The committed defaults for the per-install values, and the fallback for `.env` |
| `[env]`       | Platform, framework, and the library versions                   |
| `[device]`    | Every panel, LVGL and include flag. Shared by every environment |
| `[env:cyd28]` | The board, the panel driver, `${device.build_flags}`, and the three `[site]` values as `-D` |
| `[env:cyd28_st7789]` | The same for the two-port CYD revision, whose panel is an ST7789 |
| `[env:cyd28_selftest]` | `cyd28` plus `KIOSK_PANEL_SELFTEST`, which draws colour bands before LVGL starts |

`[device]` exists so a second kiosk environment pulls the same flags with
`${device.build_flags}` instead of copying them. `build_flags` replaces rather than
appends when reassigned, which is why each environment names it explicitly.

`extra_scripts = pre:scripts/load_site_env.py` under `[env]` supplies six more flags
at build time. It reads `kiosk/.env` (gitignored) and falls back to `[site]`, then appends
`-DKIOSK_DEFAULT_*` and `-DKIOSK_WIFI_*`, plus `-DKIOSK_SITE_CONFIGURED=1`, to
`BUILD_FLAGS`. It has to be in `[env]`: under `[platformio]` PlatformIO ignores it
with a warning and the build quietly uses the fallbacks. That is why no `-DKIOSK_*`
line appears in any environment: doing it in Python keeps a Wi-Fi password out of
the INI parser. [Build and flash the kiosk](../../how-to/build-and-flash.md) covers
the file's contents.

## Scripts

| File                    | Job                                                       |
| ----------------------- | --------------------------------------------------------- |
| `scripts/site_env.py`   | Parses `.env`, merges `[site]`, formats the `-D` flags. Plain Python, so `make kiosk-test` covers it |
| `scripts/load_site_env.py` | The SCons pre-script that calls it and appends to `BUILD_FLAGS` |

The pre-script gets no `__file__`, because PlatformIO runs extra scripts through
`exec` with its own globals, so it locates itself through `$PROJECT_DIR`.
`test_load_site_env.py` reproduces that `exec` environment on the host, which is what
catches a name SCons does not provide before it costs a flash.

A full-frame buffer at 320×240 would be 150 KB, so LVGL draws in bands. That is
the one number worth rechecking before raising `kBufferLines`.

## Adding a utility

Four edits, in this order:

| Step | File                                                  |
| ---- | ----------------------------------------------------- |
| 1    | `domain/value.h`: a member in the union and a `ValueKind` |
| 2    | `wire/decode.cpp`: a decoder, declared in `wire/decode.h` |
| 3    | `ui/`: what the value looks like in a tile              |
| 4    | `wire/registry.cpp`: one row joining name, kind and decoder |

The registry is the only table. `wire/decode.cpp` is where `decodeConfig` looks a
utility up, so a name it does not know is dropped and counted rather than drawn.

## Tests

| Command           | What it runs                                                       |
| ----------------- | ------------------------------------------------------------------ |
| `make kiosk-test` | Builds `domain/`, `wire/`, `app/`, `ports/` with g++ and runs the cases, then runs the two Python suites covering the build-time settings scripts |
| `make kiosk-lint` | The include rules above                                            |
| `make kiosk-flash`| Builds and uploads. Needs the ESP32 toolchain and the libraries in `platformio.ini` |
| `make kiosk-monitor` | The serial log. Boot lines only appear if this is attached before a reset |

[Build and flash the kiosk](../../how-to/build-and-flash.md) covers the toolchain,
the compiled-in settings, and what to check when the panel stays dark.

The fixtures in `fixtures/events/` are read by both sides. A payload change that
breaks one fails the other, which is the point of keeping them in one directory.

`test/native/` holds `harness.h` (a small runner: `TEST`, `EXPECT_TRUE`,
`EXPECT_EQ`, `EXPECT_STREQ`), `fakes.h` (a fake clock, transport and view, plus the
fixture reader), and one file per layer under test: `wire_test.cpp`,
`domain_test.cpp` and `runtime_test.cpp`.

## What the device build adds

`main.cpp` owns the only `Clock` implementation, so `millis()` is read in exactly
one place. It also prints one line a minute:

```text
kiosk=kitchen heap=91344 received=812 dropped=2 intents=3 timeouts=0 maxTickMs=41
```

Those six numbers are what answers whether one loop is enough. See
[Kiosk architecture](../../concepts/kiosk-architecture.md#why-one-loop) for what
each one tells you.

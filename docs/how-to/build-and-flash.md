# Build and flash the kiosk

The firmware has not been run on a panel yet. This page takes you from a fresh
checkout to a lit screen, and then through the four things most likely to be wrong
the first time.

## What you need

- The board. `[env:cyd28]` in `kiosk/platformio.ini` is the ESP32-2432S028R, the
  2.8" CYD with a resistive touch panel.
- A USB data cable. A charge-only cable gives a port that appears and an upload
  that fails.
- Network access for the first build. PlatformIO downloads the ESP32 platform and
  three libraries; without it the build stops at the download, not at the code.

The platform is pinned to `espressif32@6.9.0` on purpose. TFT_eSPI 2.5.43 uses
`HSPI_HOST`, which the Arduino core renamed to `SPI2_HOST` in 3.x, so a newer
platform fails to compile the library rather than the project. Raising this version
means patching or replacing TFT_eSPI first.

## Build

```bash
pip install platformio     # or: brew install platformio
cd kiosk
pio run
```

The first run takes several minutes. It ends with `SUCCESS` and a `.bin` under
`.pio/build/cyd28/`.

Before that, check the portable layer on the host, which needs no toolchain and
catches most mistakes in the store and the decoders:

```bash
make kiosk-test    # 48 cases, plain g++
make kiosk-lint    # the layer rules
```

## Configure the device

Five values are compiled into the firmware:

| Key             | Flag it becomes              | Meaning                                  |
| --------------- | ---------------------------- | ---------------------------------------- |
| `KIOSK_ID`      | `KIOSK_DEFAULT_ID`           | The topic segment and the hub's kiosk id |
| `BROKER_HOST`   | `KIOSK_DEFAULT_BROKER_HOST`  | The broker's address                     |
| `BROKER_PORT`   | `KIOSK_DEFAULT_BROKER_PORT`  | The broker's port                        |
| `WIFI_SSID`     | `KIOSK_WIFI_SSID`            | The 2.4 GHz network to join              |
| `WIFI_PASSWORD` | `KIOSK_WIFI_PASSWORD`        | Its password                             |

`storage::load` uses them when NVS holds nothing, which is the case on a fresh
board. `KIOSK_ID` must match a `kiosks:` entry in the hub's `config.yaml`, because
the hub publishes to `kiosk/<id>/…` and nothing discovers the id. A mismatch is
silent: the kiosk connects, receives nothing, and logs `received=0` forever.

Changing any of them means a rebuild and a reflash. They are compile-time constants,
not settings the board reads back.

### From a .env file

Copy `kiosk/.env.example` to `kiosk/.env` and fill it in:

```ini
KIOSK_ID=kitchen
BROKER_HOST=192.168.1.10
BROKER_PORT=1883
WIFI_SSID=MyNetwork
WIFI_PASSWORD=correct horse battery staple
TEMPERATURE_UNITS=imperial
```

`.env` is gitignored, so this is where the password goes. Then flash:

```bash
make kiosk-flash
```

Every build prints what it resolved, and never the password:

```text
site: kiosk=kitchen broker=192.168.1.10:1883 wifi=MyNetwork units=imperial
```

If that line does not appear at the start of the build, the settings never reached
the compiler and the firmware is running on the fallbacks in `nvs.cpp`. The cause is
almost always `extra_scripts` sitting under `[platformio]` instead of `[env]`:
PlatformIO warns `Ignore unknown configuration option` and otherwise carries on, so
the build succeeds and the board silently uses the wrong network. The boot log says
so too:

```text
settings: WARNING no .env or [site] values reached the build
```

A value may contain `#`, `;`, `$` or `%` without being mangled, because
`scripts/load_site_env.py` reads the file and builds the `-D` flags in Python, so
the INI parser never sees it. A quoted value keeps its spaces; an unquoted one drops
a trailing `#` comment.

Nothing else changes between machines. `.env` is the whole difference.

### Temperature units

`TEMPERATURE_UNITS` is `imperial` or `metric`, and anything else fails the build
with a message naming the field. It defaults to `imperial`, which is the value
committed in `[site]`. It only changes what the panel prints: the hub publishes
celsius whatever this is set to, so one hub can serve a metric kitchen display and
an imperial one.

```ini
TEMPERATURE_UNITS=metric
```

Set it in `.env` per device, or in `[site]` to change the default for every build.
Like the other `[site]` values it is compiled in, so changing it means a rebuild and
a reflash. The boot log prints the scale it was built with:

```text
settings: nvs+build kiosk=kitchen broker=192.168.1.10:1883 units=imperial
```

### Without a .env file

The `[site]` section of `kiosk/platformio.ini` is the committed fallback, and `.env`
overrides it key by key. Editing `[site]` directly works for everything except a
password containing a character the INI parser treats specially, which is why `.env`
is the recommended route.

`kiosk/platformio_override.ini` also works, and is gitignored:

```ini
[site]
broker_host = 10.0.0.5
kiosk_id = hall
```

**Do not redeclare `build_flags` in the override file.** PlatformIO replaces an
option wholesale rather than appending to it, so a `build_flags` line there drops
every TFT_eSPI pin flag and the panel goes dark. Override `[site]` keys only.

### Several boards from one checkout

`.env` feeds every environment in the file, so it is per checkout, not per board. For
two boards with different networks, give each its own section and reuse the panel
flags from `[device]`:

```ini
[site_hall]
kiosk_id = hall
broker_host = 10.0.0.5
broker_port = 1883

[env:cyd28_hall]
board = esp32dev
build_flags =
  ${device.build_flags}
  -DKIOSK_DEFAULT_ID=\"${site_hall.kiosk_id}\"
  -DKIOSK_DEFAULT_BROKER_HOST=\"${site_hall.broker_host}\"
  -DKIOSK_DEFAULT_BROKER_PORT=${site_hall.broker_port}
```

Flash one at a time with `pio run -e cyd28_hall -t upload`. `build_flags` cannot be
appended to, which is why each environment names `${device.build_flags}` explicitly.

### Credentials stay on the board

`WiFi.begin(ssid, password)` writes the network to the ESP32's NVS, so the board
keeps it across a reflash. Flash once with credentials, then delete `.env` and keep
flashing normally: with none compiled in, the firmware calls `WiFi.begin()` and
reuses the saved network. NVS wins whenever both have a value.

The ESP32 is 2.4 GHz only. A network that is 5 GHz only never appears, and the
failure looks exactly like a wrong password.

### Check what a build will use

The `site:` line at the top of a build is the resolved answer. For the full flag list:

```bash
cd kiosk
pio run -t envdump
```

## Flash

```bash
cd kiosk
pio run -t upload
pio device monitor
```

If the port is not found, `pio device list` names what the host sees. A board that
needs a manual bootloader shows up only while held in boot mode: hold **BOOT**,
tap **RST**, release **BOOT**, then upload.

The monitor prints one line a minute:

```text
kiosk=kitchen heap=91344 received=812 dropped=2 intents=3 timeouts=0 maxTickMs=41
```

`received` climbing means the broker connection works. `received=0` with the board
powered means a network or broker problem; `dropped` climbing faster than `received`
means the hub is publishing something the kiosk rejects.

## View the logs

Nothing on the device keeps a log. The firmware writes to the serial port and
forgets it, so the boot lines exist only if the monitor was attached when the board
started. There is no flash log to pull afterwards.

That leaves one rule: **attach first, then reset.**

```bash
make kiosk-monitor        # opens the monitor, stamped with the time
```

Then press **RST** on the board. You see the boot lines:

```text
14:22:31.010 > cyd-kiosk boot
14:22:31.014 > settings: build kiosk=kitchen broker=192.168.1.10:1883
14:22:31.180 > display: initialised
14:22:31.201 > boot: done
```

`pio run -t upload -t monitor` usually catches them too, because the board resets
after an upload and the monitor starts immediately after. It is not guaranteed; the
handoff can miss the first lines.

**You can still get the totals without the boot lines.** The counters in the minute
line are cumulative since boot, not since you attached:

```text
kiosk=kitchen heap=91344 link=3 flushes=2 received=812 dropped=2 intents=3 timeouts=0 maxTickMs=41
```

So attaching late still tells you how many messages have been received since power
on, and how many flushes the panel has had. Only the four boot lines are lost.

### Keeping a log

```bash
cd kiosk
pio device monitor -f default -f time -f log2file
```

`time` stamps each line, `log2file` writes a dated file under `kiosk/logs/`, which
is gitignored. Useful when the board resets in a loop and the output scrolls past
faster than you can read it.

### When it reboots instead of printing

A crash produces a backtrace rather than readable output. Decode it in the monitor:

```bash
cd kiosk
pio device monitor -f esp32_exception_decoder
```

That turns the address dump into function names and line numbers, which is what
makes a boot loop diagnosable.

### Attaching without resetting

If your board resets when the monitor opens and you want to watch a session that is
already running, stop it resetting:

```bash
cd kiosk
pio device monitor --rts 0 --dtr 0
```

You will see nothing until the next minute line, because the boot output is already
gone. That is the trade.

The first line after any reset is usually unreadable. The ESP32's ROM bootloader
prints at 74880 baud before the application switches to 115200, so garbage there is
normal and does not mean the firmware failed.

## A white screen

White, not dark, is the important detail. A working panel with nothing to draw is
dark; white means the panel is lit but has never been sent a frame, so this is the
display path and not the network.

Triage it in this order, and do not skip the first step.

**1. Is the firmware running at all?** Open the monitor and press **RST**:

```bash
pio device monitor
```

You should see, within a second:

```text
cyd-kiosk boot
settings: build kiosk=kitchen broker=192.168.1.10:1883
panel: driver=ILI9341 size=320x240 cs=15 dc=2 sclk=14 mosi=13 bl=21
display: initialised
wifi: credentials from build or nvs ssid=MyNetwork
boot: done
```

- **Nothing at all:** the board is not running this firmware. A wrong board
  selection, a failed upload, or a reset loop. Check the baud rate is 115200 and
  try `pio run -t upload` again while holding **BOOT**.
- **Some lines, then it restarts:** something between those lines crashes. The
  last line printed names where.

**2. Is LVGL reaching the panel?** Wait a minute for the status line:

```text
kiosk=kitchen heap=91344 link=1 flushes=0 received=0 ...
```

`flushes` is the number of areas LVGL has pushed to the panel since boot.

- **`flushes=0`:** LVGL never rendered. The renderer is not being driven, so no
  wiring change will help. That is a software fault; check that `refresh()` is
  called from `loop()` and that `lv_tick_inc` is fed. The host tests cannot catch
  this one, because LVGL is not in the host build.
- **`flushes` non-zero and steady, screen still white:** LVGL has pushed frames and
  the panel is not showing them. This is the common case, and it is almost always
  the controller.

`link` and `received` say whether anything is getting through at all. `link=1` with
`received=0` is no Wi-Fi: either nothing is configured and nothing is saved, or the
credentials are wrong. The boot line tells those apart,
`wifi: no credentials, using saved network` naming the first.

**Read the panel line.** The boot output names what was compiled:

```text
panel: driver=ILI9341 size=320x240 cs=15 dc=2 sclk=14 mosi=13 bl=21
```

That is the configuration, not the panel's own answer. TFT_eSPI has no portable way
to read a controller's id, and reading a driver-specific register returns nonsense
when the configured driver is the wrong one, which is the case being diagnosed. So
this line tells you which build you flashed, and the selftest below answers the
other half.

**Check the driver against the board revision.** `ESP32-2432S028R` comes in
two revisions with different panels, and the difference is visible on the board
itself:

| Board                                                  | Panel   | Build                     |
| ------------------------------------------------------ | ------- | ------------------------- |
| One micro-USB port                                      | ILI9341 | `pio run -e cyd28`        |
| One micro-USB and one USB-C port ("CYD2USB")            | ST7789  | `pio run -e cyd28_st7789` |

An ILI9341 flashed as ST7789, or the reverse, initialises cleanly and leaves the
screen white with no error. That is exactly the symptom here.

**If both drivers are white, prove the panel separately.** `cyd28_selftest` draws
four colour bands from TFT_eSPI before LVGL starts:

```bash
cd kiosk
pio run -e cyd28_selftest -t upload -t monitor
```

- **Bands appear:** the panel and its wiring are fine. The fault is between LVGL
  and the flush callback.
- **Still white:** nothing reaches the panel. It is the pins, `TFT_RST`, or
  `-DSPI_FREQUENCY=40000000` being too fast for the board's traces. Try
  `-DSPI_FREQUENCY=27000000` in `[device]`.

**3. Is the backlight actually on?** If `flushes` is climbing and the screen is
*black*, the panel is working and the backlight is off. That is `kBacklightPin` in
`include/board_pins.h` or `-DTFT_BACKLIGHT_ON`.

## The four things most likely to be wrong

The pins and panel driver in `platformio.ini` are the documented pinout for the
2.8" CYD, not a measurement. These are the symptoms and the one flag to change for
each.

**The screen stays dark.** Check `kBacklightPin` in `kiosk/include/board_pins.h`
against the board, then try `-DTFT_BACKLIGHT_ON=LOW`.

**The image is there but the colours are inverted.** Add `-DTFT_INVERSION_ON=1`.
If red and blue are swapped instead, the environment's `-DTFT_RGB_ORDER` is wrong
for the panel: `cyd28` uses `TFT_RGB` and `cyd28_st7789` uses `TFT_BGR`.

**The colours look wrong in a way that is not inversion, or the image is diagonal
noise.** That is byte order between LVGL and the panel, not a wrong colour. The
flush callback passes `true` for the swap argument, which is right for
`LV_COLOR_DEPTH 16` and `LV_COLOR_16_SWAP` off. If it misbehaves, add
`-DLV_COLOR_16_SWAP=1` to `platformio.ini` and change that `true` to `false`, which
is the other working pairing.

**The image is mirrored or rotated.** `tft.setRotation(1)` in
`board/display.cpp` is landscape. `0` and `2` are the other landscape-orientation
options; `1` and `3` are the two portrait ones.

**Taps land in the wrong place.** Two independent causes, and it is worth telling
them apart before changing anything. If the tap lands at the mirrored position, the
axes are wrong: swap or negate `point.x` and `point.y` in `readTouch` in
`board/display.cpp`. If the tap is close but drifts towards the edges, the
calibration is wrong: adjust `kTouchMinRaw` and `kTouchMaxRaw` in
`kiosk/include/board_pins.h`.

**Nothing responds to touch at all.** The controller is on its own SPI bus, so a
wrong pin shows up here rather than on the screen. Check `kTouchClkPin`,
`kTouchMosiPin`, `kTouchMisoPin` and `kTouchCsPin` in `board_pins.h` against the
board, then log `board::touch::Point` from `read()` to see whether readings arrive
at all and what range they cover. A `z` that stays at 0 while pressing means the bus
is wrong, not the calibration.

## What "working" looks like

1. A minute after boot, `received` is climbing.
2. Before any config arrives, the screen says why: `No Wi-Fi`, `Broker
   unreachable`, or `Waiting for the hub`. It is never blank.
3. The hub's config message replaces that with the utilities grid: one icon per
   utility in its list, in order. More than six entries scrolls.
4. Tapping an icon opens that utility on the whole screen. The back button in the
   top-right corner returns to the grid.
5. A weather view shows current conditions and the day's range. A Home Assistant
   view shows the entity and one toggle; tapping it publishes an intent, the hub
   logs it, and the view clears its `Sending...` marker when the reply lands or
   after five seconds.
6. Stopping the hub leaves the last value in each view, and a utility goes stale
   after its own `staleness` window. The grid marks a stale entry with `!` without
   opening it.

# Kiosk UI

What the panel shows, how one screen leads to another, and what each tap does. The
reasoning is [Tiles](../../concepts/tiles.md) and
[Kiosk architecture](../../concepts/kiosk-architecture.md); this page states the
behaviour.

## Screens

The panel shows one of three screens at a time. Which one is decided from the view
model, not chosen by the user.

| Screen         | Shown when                        | Covers        |
| -------------- | --------------------------------- | ------------- |
| Status         | The model has no utilities        | The whole panel |
| Utilities grid | There is at least one utility     | The whole panel |
| Utility view   | A grid entry has been tapped      | The whole panel |

A fourth element, the overlay, draws above whichever screen is current. It is not a
screen: it reports something and goes away.

### Status

One heading and one paragraph, centred on an empty panel. It exists so a kiosk that
is not working is never blank. There are four of them, chosen from the connection
state:

| Link state | Heading             | Says                                              |
| ---------- | ------------------- | ------------------------------------------------- |
| `offline`  | `Starting`          | Bringing up the panel and the network.            |
| `noNetwork`| `No Wi-Fi`          | Check the Wi-Fi credentials saved on the device.  |
| `noBroker` | `Broker unreachable`| Check `broker_host` in `platformio.ini`.          |
| `ready`    | `Waiting for the hub` | Connected, no config yet, so there are no utilities. |

The status screen replaces the grid, never a utility view. Config arriving with at
least one entry dismisses it.

### Utilities grid

The root screen. One cell per utility in the config message, in config order, two
per row. Each cell is a rounded panel with an icon, the utility's title, and a
warning marker in its top-right corner when the utility is not current.

- Six cells fit without scrolling. More than six scroll vertically; nothing is
  dropped until the eighth, which is the firmware's limit.
- The icon is the utility's own artwork when it has some (weather does) and a font
  glyph otherwise. Both are drawn in the accent colour.
- The marker is `!` for stale or failed and `?` for no reading yet. It is the only
  status the grid shows, and it is enough to see before opening anything.
- A tap opens that utility's view. Nothing is published.

### Utility view

One utility on the whole screen. The frame is the same for every type:

- A title bar across the top with the utility's title on the left and a back button
  in the top-right corner.
- A body below it, holding whatever that utility type draws.

The back button returns to the grid. It is the only way out, it is on every utility
view, and a utility type cannot omit it: the frame draws it, not the body.

| Type            | Body                                                                |
| --------------- | ------------------------------------------------------------------- |
| `weather`       | Temperature, the condition, the day's high and low, and a note when the reading is stale or missing. Read-only. |
| `homeassistant` | The entity id, its state, and one toggle button. Tapping it publishes an intent. |
| Any other       | The value, and a line saying this kiosk has no layout for the utility. |

A utility view is built when it opens and destroyed when it closes, so at most one
utility's widgets exist at a time.

### Overlay

A panel in the middle of the screen with a title, a message, and a Close button. It
reports a failed tap, a tap that was never answered, or a report from the hub.
Closing it returns to the screen that was behind it.

The hub can raise one for any kiosk. A retryable failure clears itself when a fresh
reading arrives; the rest wait for the Close button.

## Navigation

```text
        no config
            |
            v
     +-------------+   config with entries   +-------------+
     |   status    | ----------------------> |    grid     |
     +-------------+                         +-------------+
                                                   |    ^
                                        tap a cell |    | back button
                                                   v    |
                                             +-------------+
                                             |  utility    |
                                             +-------------+
```

Six rules cover every transition:

| From          | Action                              | Result                        |
| ------------- | ----------------------------------- | ----------------------------- |
| Any screen    | Config arrives with at least one entry | Status gives way to the grid |
| Grid          | Tap a cell                          | That utility's view opens      |
| Utility view  | Tap the back button                 | The grid returns              |
| Utility view  | Tap a control in the body           | Nothing moves; an intent goes to the hub |
| Any screen    | The hub raises an overlay           | The overlay draws above it     |
| Any screen    | The overlay closes or expires       | The screen underneath returns  |

Tapping a cell or the back button changes the screen and nothing else. Neither
publishes to the hub, so the hub never learns which screen the panel is on.

Navigation state is inside `ui/`, in `ui/nav.h`. It is not in the view model, so
nothing the hub sends chooses a screen directly.

### What interrupts what

- **Config repeats every five minutes.** A repeat that still names the open utility
  leaves it open and repaints it. A repeat that drops it returns to the grid, because
  its record is gone.
- **Config empties.** The status screen returns, and the open utility is forgotten,
  so the next config lands on the grid.
- **Boot.** Always status, then grid. The last open utility is not restored: the
  panel is for glancing at, and the grid is what someone walking past needs.
- **A utility goes stale while open.** The view stays and says so. No screen
  changes on a timer.

## Degrees of interaction

| Element                | Tappable | Publishes            |
| ---------------------- | -------- | -------------------- |
| Grid cell              | Yes      | Nothing              |
| Back button            | Yes      | Nothing              |
| Overlay Close          | Yes      | A close, to the app  |
| Weather body           | No       | Nothing              |
| Home Assistant toggle  | Yes      | One intent           |
| Status screen          | No       | Nothing              |

## Related

- [Kiosk styling](styling.md) states the colours, sizes and widgets.
- [Kiosk structure](structure.md) says which file draws which part.
- [Kiosk loop](loop.md) says where in a tick a tap is handled.

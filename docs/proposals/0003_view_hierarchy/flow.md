# Navigation flow

The kiosk has two view levels and one overlay. This file states the states, the
events that move between them, and where the state lives.

## States

```text
 +-----------+  config with entries  +-----------+   tap icon   +----------------+
 |  status   | --------------------> |    grid   | -----------> |  utility view  |
 +-----------+                       +-----------+ <----------- +----------------+
       ^                                   ^          back icon
       |                                   |
       +-----------------------------------+
               config is empty

 an overlay draws above the grid or the utility view, whichever is
 current, and closing it returns to that view
```

- **status** is the existing message screen. It shows while there is no config,
  and says whether the kiosk is unconfigured or the broker is unreachable.
- **grid** is the utilities view: one icon and label per config entry, in config
  order. It is the root. It is never left by a timer.
- **utility view** fills the screen with one utility. Its content depends on the
  utility's type. It has a title bar with the utility's title and a back icon
  button in the top-right corner.
- **overlay** draws above whichever view is current. It is not a level: it is
  queued above one.

## Events

| From         | Event                        | To             |
| ------------ | ---------------------------- | -------------- |
| status       | config with at least one entry | grid          |
| grid, utility view | config arrives, current view still valid | same view, repainted |
| status       | state message, no config     | status, value held until config arrives |
| grid         | tap on an icon               | utility view   |
| utility view | tap on the back icon         | grid           |
| utility view | tap on a control             | stays, publishes an intent |
| any          | overlay queued               | same view, overlay above it |
| any          | overlay closed or expired    | the view underneath |

Taps on the grid and the back button do not publish an intent. They change the
view and nothing else. Intents stay what they are: a request to the hub.

## Where the state lives

The current view is `ui/` state, held next to the widget tree. It is not in
`domain/store` and not in the view model the hub can influence. The one exception
is an overlay, which already comes through the store because the hub and the
transport can raise one.

Navigation state is three values:

- `Showing { grid, utility }`.
- The utility name when showing a utility view. The name is enough: the store
  already holds the record, and the type comes from the config entry.
- The overlay in flight, which `domain/overlay` already tracks.

## Edge cases

- **Config removes the utility that is open.** Drop the utility view and return to
  the grid. The record it pointed at is gone, and a view of a missing utility is a
  blank screen with a back button.
- **Config changes but the open utility survives.** Repaint it in place. Do not
  return to the grid; a config repeat every five minutes would otherwise kick the
  user out of the screen they are reading.
- **Config empties.** Go to status, and forget the open view: the next config lands
  on the grid. A grid with no entries is not a useful screen, and status already
  explains why.
- **State arrives for an open utility.** Apply it as usual. This is the normal
  case, once per heartbeat, which is every 30 s by default.
- **State arrives for an unknown utility.** Hold it as the kiosk does today. The
  grid only shows config entries, so it becomes visible when config names it.
- **Unknown utility.** An entry whose name has no registry row never becomes a
  config entry, so the grid has no icon for it. It is skipped, not opened.
- **Boot.** Always status, then grid. Never restore the last open utility. The
  panel is glanceable; the grid is what someone walking past needs to see.
- **Tap outside a utility view's controls.** Nothing. There is no gesture to
  dismiss, because the back button is the only way out and it always works.

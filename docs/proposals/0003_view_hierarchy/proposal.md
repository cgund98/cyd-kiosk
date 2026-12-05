# The kiosk has two view levels: a utilities grid and one view per utility

Status: Accepted
Date: 2026-12-05
Author: Callum

Implemented in [Tiles](../../concepts/tiles.md) and
[Kiosk structure](../../reference/kiosk/structure.md).

## Problem

The kiosk has one view. `kiosk/src/ui/screen.cpp` builds a container per config
entry, lays them out two per row, and paints the value and age of each one. It
divides the panel height by the number of rows, so eight utilities get tiles a
quarter the height they get with two. There is nowhere else to go. A tap on a
tile publishes an intent and nothing on screen changes.

That works for weather, which is read-only and fits in a tile. It does not work for
the utilities in [Scope](../../concepts/scope.md): a calendar needs a list of the
day's events, and Home Assistant controls need one control per device. Neither fits
in a tile at readable size, and neither can grow without the grid turning into the
crowded thing the scope rules out.

The config message already carries what a view needs. `wire/registry.cpp` maps each
entry's `name` to a `ValueKind` and a state decoder, and the kiosk skips an entry it
has no row for. That mapping is the natural key for a view: one view per
`ValueKind`. Nothing in the wire format has to change.

The navigation flow itself is in [Flow](flow.md): the states, the events that move
between them, and where the current-view state lives.

## Options

### Option A: every utility stays a tile, with the tile growing into a detail panel

A tap expands the tapped tile to fill the screen in place, reusing the widgets that
are already there. No second view level, no back button.

Cheap to build, and it keeps one widget tree. It does not scale: the expanded tile
is still one value plus a title, so a calendar or a list of lights needs new
widgets inside the same slot, and the slot has to know about every utility type
anyway. It also leaves no place to hang a second-level interaction, because the
expanded tile is the same object that draws the collapsed one.

### Option B: two view levels, one view per utility type

The kiosk draws either the utilities grid or one utility view. The grid is a page
of icons, one per config entry, in config order. A tap opens that utility's view,
which fills the screen. A back icon button in the top-right corner of every utility
view returns to the grid.

Each utility type has its own view class. Weather keeps the read-only layout it has
today, a calendar view draws events, a Home Assistant view draws controls. The grid
draws all of them the same way, so adding a utility type touches one new file plus
the type table, and the grid does not change.

Cost: a second view level, a back button on every utility view, and a decision
about which widgets exist at once. The grid also has to hold more entries than fit
on one screen sooner than a tile list would.

### Option C: one view plus a horizontal pager

Each utility is a full-screen page and the user swipes left and right between them.
No grid, no back button.

This fits the panel and needs no home screen. It hides the list: with six utilities
the user has to page through up to five screens to find the one they want, and the
order only means something if the config order is deliberate. It also drops the
one thing the grid gives for free, which is seeing what exists without navigating.

## Recommendation

Option B. The grid answers what is available; the utility view answers what that
utility holds. The two questions need different layouts, and separating them is
what lets a utility view be as large as it needs to be.

Two levels is also the smallest number that satisfies the requirement. A third
level, such as a settings page under a utility, is not part of this change and
should not be invented early.

The specific decisions:

- **The grid is the root.** Startup shows the utilities grid, not the first
  utility. A kiosk that boots into one view hides the rest.
- **The grid is a grid of icons and labels, not tiles with values.** A tile with a
  value is what the utility view now shows. Each entry draws the icon for its
  `ValueKind`, from the theme.
- **One utility view per `ValueKind`.** The view is chosen from the same registry
  row as the decoder, not from the display title.
- **The back button is an icon button in the top-right corner of every utility
  view.** It is drawn by the shared utility view frame, so no per-type view can
  forget it.
- **The current view is UI state.** It lives in `ui/` next to the widget tree and
  is never published to the hub. The hub has no business knowing which screen the
  panel is on.
- **A utility view is built when it is opened and destroyed when it closes.**
  The grid's objects stay alive but hidden. At most one utility view exists at a
  time, which bounds the widget memory.
- **A utility this build cannot draw does not appear at all.** The config decoder
  already skips an entry whose name is not in its table, and the grid keeps that
  rule. An icon that opens nothing is worse than no icon.

## Consequences

- No wire change. `ValueKind` gains a second job, picking the view as well as the
  decoder, so the comment in `kiosk/src/domain/value.h` and the "Adding a utility is
  one row" note in `wire/registry.cpp` gain a step.
- `ui/screen.cpp` splits into a grid view, a per-type utility view module, and a
  shared frame that owns the back button and the title bar.
  [Kiosk structure](../../reference/kiosk/structure.md) gains the new files and
  the include rule that a utility view may not include another utility view.
- [Tiles](../../concepts/tiles.md) is now about the grid entry, not about the
  value. The rules it states about config order, hiding, staleness and held state
  all still apply, and the utility view reads the same record.
- The overlay draws above whichever level is current. Closing an overlay returns
  to the view behind it, not to the grid. Overlays stay where they are.
- The no-config status view stays as it is. It replaces the grid, not a utility
  view.
- Each new utility type is one view file plus one table entry. That is the point of
  the split.
- A grid of more entries than fit needs scrolling or paging. The grid scrolls;
  paging is not worth the extra state for a set this small.
- The scope statement in [Scope](../../concepts/scope.md) still holds. A grid of
  icons is not a dashboard builder.

## How we know it worked

- The kiosk boots to the grid, with one icon per config entry, in config order.
- Tapping an icon opens that utility's view and the back button returns to the
  grid, with no intent published by either action.
- Weather opens and shows the same value and age it shows today.
- Config naming a utility this build does not know still skips that entry and
  lists the rest, as it does today.
- `make kiosk-test` covers the navigation state machine on the host: grid to
  utility, utility to grid by back, and the overlay close path. It does not cover
  pixels, which is what the flash-and-look check is for.

## Out of scope

- A third navigation level, such as a settings page or a detail page under a
  utility view.
- Swipe gestures, a physical back button, or timed return to the grid.
- Per-utility configuration on the kiosk. Utility options stay in the hub's YAML.
- Reordering or hiding utilities from the panel.
- Icons beyond a placeholder per type.

## Links

- [Scope](../../concepts/scope.md) describes which utilities exist and what they
  are for.
- [Tiles](../../concepts/tiles.md) describes what the config and state messages
  mean. It needs rewording once the grid and the utility view are separate.
- [Kiosk architecture](../../concepts/kiosk-architecture.md) covers the loop the
  view runs inside.
- [Kiosk structure](../../reference/kiosk/structure.md) lists the files and the
  include rules this adds to.
- [Proposal 0002](../0002_kiosk_firmware_structure/proposal.md) settled the layering
  that this fits inside.

# cyd-kiosk documentation

cyd-kiosk turns a CYD (Cheap Yellow Display) into a small always-on kiosk. It
shows the things you want to glance at from across a room: a calendar, Home
Assistant controls, and other simple utilities you choose. It is not a general
purpose computer or a full dashboard builder. It does a few things well on a
cheap screen.

New here? Start with the [First run](tutorials/first-run.md) tutorial.

## Tutorials

Learning-oriented. A tutorial takes you from nothing to a working result and
assumes no prior knowledge.

- [First run](tutorials/first-run.md) — flash the device and reach the kiosk screen.

## How-to guides

Task-oriented. A how-to guide assumes you already have a working setup and
answers one question: how do I do this specific thing?

- [Configure the device](how-to/configure-the-device.md) — set the options that
  differ between installs.
- [Configure the hub](how-to/configure-the-hub.md) — point the hub at your broker
  and choose the utilities that run.
- [Show the weather](how-to/show-the-weather.md) — add the weather utility.
- [Build and flash the kiosk](how-to/build-and-flash.md) — from a fresh
  checkout to a lit screen, and the four faults to check first.

## Reference

Information-oriented. Reference pages state facts: keys, defaults, routes,
pins, file paths. No teaching, no opinions.

- [Configuration](reference/configuration.md) — every setting and its default.
- [Events](reference/events.md) — the message envelope, types, topics, and
  payloads.
- [Hub structure](reference/hub/structure.md) — the package tree, the import
  rules, and where a change goes.
- [Kiosk structure](reference/kiosk/structure.md) — the file tree, the layer
  rules, the fixed limits, and where a change goes.
- [Kiosk loop](reference/kiosk/loop.md) — the tick's steps, the counters, and
  where a tap is handled.
- [Kiosk UI](reference/kiosk/ui.md) — the screens, how one leads to another, and
  what each tap does.
- [Kiosk styling](reference/kiosk/styling.md) — the palette, sizes, spacing, and
  the widgets available.

## Concepts

Understanding-oriented. Concept pages cover why the system works the way it
does: design decisions, trade-offs, and how the parts fit.

- [Scope](concepts/scope.md) — what the kiosk is for and what it leaves out.
- [Architecture](concepts/architecture.md) — how the hub and kiosk fit
  together.
- [Hub architecture](concepts/hub-architecture.md) — why the hub runs a loop per
  utility and keeps a failed value.
- [Kiosk architecture](concepts/kiosk-architecture.md) — why one loop, why
  revisions, and why status is derived.
- [Tiles](concepts/tiles.md) — what exists versus what a tile shows, and the grid behind them.

## How these docs are organized

The split follows [Diátaxis](https://diataxis.fr): each page serves one kind of
need. A page that teaches belongs in Tutorials, a page that answers a task
belongs in How-to guides, and so on. The folders use the Diátaxis names, except
`concepts/`, which is its Explanation quadrant. When a page fits two sections,
split it.

Every page is listed in `SUMMARY.md`. A page that is not listed does not render.

Proposals live in `docs/proposals/` but are not part of the book: only pages
listed in `SUMMARY.md` render. A proposal argues for a change before the code
exists and is not kept up to date. Once the change lands, the book describes it
and the proposal stays as a record.

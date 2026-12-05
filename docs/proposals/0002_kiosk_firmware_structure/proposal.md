# The kiosk keeps one store between the wire and the screen

Status: Accepted
Date: 2026-12-05
Author: Callum

Implemented in [Kiosk architecture](../../concepts/kiosk-architecture.md).

## Problem

There is no firmware yet. [Proposal 0001](../0001_hub_and_kiosk/proposal.md) and
[Architecture](../../concepts/architecture.md) settle what the kiosk must do: join
the broker, hold one status per utility, draw a tile per config entry, send taps
as intents. Neither says where any of it lives.

`components.md` in 0001 gives one sentence of shape: "a network layer that owns
the MQTT client and its reconnect loop, a state store keyed by utility, and a
view layer that redraws one utility at a time." That sentence is a starting
point for a file layout, not a layout. It does not say which module owns the
5 s intent deadline, where the overlay queue lives, or who notices that a tile
crossed its `staleness` threshold. Nor does it say which module may include
whose header.

Left alone, that ambiguity resolves the same way it did in CYDesk: a tile that
wants the current light state reaches for the network module and reads it
directly. That works until the second utility, at which point staleness is
implemented twice, the overlay queue is re-entered from three files, and none of
it can be run without the panel attached. See
[scratch/cydesk-analysis/architecture.md](../../../scratch/cydesk-analysis/architecture.md)
for how far that pattern gets in a project an order of magnitude simpler than
this one.

The rest of the design is in the files beside this one:

- [Structure](structure.md): the directory tree, what each module holds, and the
  include rules that keep the layers apart.
- [Flow](flow.md): one tick of the loop, from a byte on the socket to a repainted
  tile, and the intent path back out.
- [Testing](testing.md): what runs on a host, and what it cannot prove.

## Options

### Option A: staged pipeline in one loop

One thread. `loop()` drains a fixed queue of inbound messages into a pure
reducer, the reducer updates a store and bumps a revision counter per utility,
and the view repaints the utilities whose revision changed. Three layers with a
one-way dependency: wire to store, store to view model, view model to pixels.

The reducer, the decoders and the view model are plain C++ with no Arduino,
LVGL or MQTT in the include graph, so they compile for the host and run under
`pio test -e native`.

Cost: a plumbing layer that a 12 k-line sketch would not need, and a reader who
wants to know what a tile shows has to follow three files instead of one.

### Option B: FreeRTOS task per layer

Network in one task, store and view in another, a mutex around the store.

It buys the property that a blocking reconnect cannot stall the panel. That is a
real risk: a PubSubClient connect attempt against a broker that is switched off
blocks for the socket timeout.

Cost: two stacks out of a DRAM budget that already pays for LVGL's draw buffers,
a mutex on every read of the store, and host tests that need threads. It also
makes the ordering between two writers explicit at every call site, which is a
lot of care for a program whose whole job is to copy eight small structs.

Option A reaches the same property when it needs to. The queue between the
transport and the reducer is already the seam: moving the transport into its own
task with a queue on the other side is one adapter file, not a redesign. Take
Option B when a measurement says the panel stutters during a reconnect, not
before.

### Option C: page modules that call services, CYDesk shape

The shape described in
[scratch/cydesk-analysis/architecture.md](../../../scratch/cydesk-analysis/architecture.md):
each page draws, each service fetches and holds its own state, and `main.cpp`
polls the services and redraws on a generation change. No bus, no ports.

It reads well at that size and it is less code. It does not carry over because
the state here does not arrive by fetch. It arrives on a subscription the page
does not own, it is shared by the tile, the overlay queue and the intent
deadline, and each utility has its own `staleness` window. Three consumers of one
record is the case a store is for.

Cost if taken anyway: every page re-derives staleness and failure, and no tile
can be tested without the broker.

### Option D: redraw the whole screen on every change

No dirty tracking. The view repaints all tiles whenever the store changes.

Cost: a full-frame flush at 320×240 on every heartbeat, for eight utilities on
independent schedules. That is the flicker and the jank that CYDesk spends its
`update()` signature checks avoiding. It also throws away the one thing the
design already guarantees: a change is per utility, so a repaint should be per
utility too.

## Recommendation

Option A.

The rule the layers enforce is short enough to remember:

- **`mqtt/` knows bytes and topics.** It owns PubSubClient, the reconnect loop,
  the subscriptions, and nothing else.
- **`wire/` knows the envelope.** Topic plus payload to a typed event, and back
  for an intent. No state, no pixels.
- **`domain/` knows what is true.** One record per utility, the status derived
  from it, the pending intent table, the overlay queue. No I/O of any kind.
- **`ui/` knows what it looks like.** It reads a view model and paints. It never
  publishes, never parses JSON, and never asks for a value.

A consumer in this design is not a subscriber with a callback. It is a function
that turns one inbound message into one store mutation, and there are three of
them, one per topic kind the kiosk subscribes to: state, event, config.

Rendering and the view are separate layers too. `board/display` owns the panel,
the draw buffers and the flush; `ui/` owns the widget tree, the layout and the
taps. LVGL stays the renderer, as 0001 already assumes with its draw-buffer
budget, and it sits behind the `view` port and one `refresh()` call so the
choice is a file to revisit, not a rewrite of the store.

## Consequences

- A new `kiosk/` PlatformIO project with the tree in [Structure](structure.md),
  and a `native` environment beside the device one.
- Everything is fixed size: a tile table of 8, an inbound queue of 8, 8 pending
  intents, 4 queued overlays. No `new` after boot, and a compile error when two
  of those numbers disagree about the utility count.
- The decoder for each utility is pure and lives in `wire/`. Adding a utility is
  four edits: a `Value` variant member, a decoder, a tile view, and a row in the
  registry. The device build fails to link if the registry names a decoder that
  is missing.
- The store owns the value, so the kiosk needs no payload arena. 0001's first
  open question, whether one arena is enough for two payloads whose lifetimes
  overlap, does not arise: a decode writes into the tile's own slot and the value
  lives there for as long as the tile does. The DRAM cost is the tile table, not
  a separate pool.
- `staleness` becomes a 1 Hz housekeeping tick that bumps a revision when a tile
  crosses its threshold, because the crossing has no message behind it.
- Adding a check that keeps the layers honest costs a script over the include
  graph plus a CI step, run next to `make docs-check`.
- The hub does not change. If this proposal needs a hub edit, the split is wrong.
- Cost accepted: more files, and a first-time reader following a value from
  socket to pixel walks through five of them.

## How we know it worked

- `pio test -e native` runs the reducer, the decoders and the intent deadline
  with a fake clock and no board attached, from the fixtures in `fixtures/events/`.
- `pio run -e native` fails on an `#include <Arduino.h>`, `<lvgl.h>` or
  `<PubSubClient.h>` anywhere under `domain/` or `wire/`, and the include-check
  script fails on `ui/` including anything from `mqtt/` or `wire/`.
- A retained state message replayed before the config message lands in the store
  and raises no tile until config names the utility. Replaying config then draws
  it, with the value it arrived with.
- Replaying a state message for a utility that is not in config leaves the screen
  unchanged and logs one line. No tile, no repaint.
- Two utilities changing in one tick produce two tile repaints, not a full frame.
  A heartbeat that changes nothing produces none.
- Removing a tile from the config message hides it on the next config message
  with no reboot.
- A tap publishes one intent and marks the tile busy. Five seconds later with no
  reply, the timeout overlay appears and the busy marker clears. A late reply
  with the same `correlationid` is dropped.
- Killing the broker for a minute stalls nothing: the tokens keep ticking,
  tiles go `stale` on schedule, and the panel responds to touch throughout.
- `ESP.getMaxAllocHeap()` logged hourly for a day of heartbeats and several
  reconnects shows no downward trend, since nothing allocates after boot.

## Out of scope

- Which CYD variant ships first, pin maps, and the touch driver. `board/` holds
  that and this proposal only reserves the directory.
- OTA, the web installer, the first-run portal and the settings page. All of it
  is CYDesk territory that
  [scratch/cydesk-analysis/takeaways.md](../../../scratch/cydesk-analysis/takeaways.md)
  already argues about.
- Theme, fonts, palette, and the exact look of a tile or a warning icon. The
  view gets a view model; what it draws with it is settled on the panel.
- Any hub-side change, and any new event type.
- Whether LVGL is the right renderer. This proposal only contains the choice
  behind a port.

## Open questions

1. Does the whole store fit in a view model, or does the view want a separate
   formatting step? Formatting a temperature to one decimal has to happen
   somewhere, and `ui/` is the wrong place for a host test.
2. Is 8 tiles enough for the first install, or does the tile table need to be
   sized from the config message's own maximum? A compile-time cap is simpler and
   the config message can cap the hub side to match.
3. Should the queue carry whole messages or already-decoded events? Decoding on
   the way in keeps the queue small and the decode failure visible at the socket.

## Links

- [Proposal 0001: hub owns the APIs](../0001_hub_and_kiosk/proposal.md)
- [Components](../0001_hub_and_kiosk/components.md): the one sentence this
  proposal expands.
- [State](../0001_hub_and_kiosk/state.md): the four statuses, staleness, the
  overlay rules, and the intent deadline.
- [Intents](../0001_hub_and_kiosk/intents.md): the 5 s deadline and the
  `correlationid` match.
- [Events](../../reference/events.md): envelope, types and topics.
- [CYDesk analysis](../../../scratch/cydesk-analysis/architecture.md): the shape
  Option C rejects and the reason.
- Pages that change when this lands: [Architecture](../../concepts/architecture.md),
  and a new page under `docs/concepts/` for the firmware layers.

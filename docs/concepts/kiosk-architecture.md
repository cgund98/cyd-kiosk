# Kiosk architecture

The kiosk is C++ in `kiosk/`, built with PlatformIO for the CYD. It subscribes to
its own topics, keeps one record per utility, draws a grid entry per entry in the
config message with one view behind it, and publishes taps as intents. Where each file sits, which includes are
allowed, and the fixed limits are in
[Kiosk structure](../reference/kiosk/structure.md).

## Why one loop

One task, no mutex, one pass per `loop()`. The alternative was a FreeRTOS task for
the socket and another for the store, with a lock between them, which buys one
thing: a reconnect attempt cannot stall the panel. A PubSubClient connect against a
switched-off broker does block for the socket timeout.

It was not worth the price. Two stacks come out of a DRAM budget already paying for
LVGL's draw buffers, every read of the store takes a lock, and the host tests would
need threads to prove anything. What the single loop costs instead is bounded, and
the bound is visible: a tick that stalls is the one that tried to connect, and the
watchdog says so.

The seam is already in place if a measurement ever changes the answer. The
transport puts inbound messages on a queue, so moving it to its own task means
putting a real queue on the other side of that adapter. Nothing in `domain/`,
`wire/` or `ui/` would move.

## Order within a tick

Drain, expire, housekeep, paint, then flush. The three steps in front of the paint
each change what it should show, and doing them first means a tick that receives a
value and an error for the same utility paints once, in the final state.

The flush is last, and outside the tick, so a slow panel is never the reason the
next drain is late. [Kiosk loop](../reference/kiosk/loop.md) has the steps and their
budgets.

## Consumers are functions

A consumer turns one inbound message into one store mutation. There are three, one
per topic kind, and they take no callback, no interface and no registration. That
is the whole extension point.

The reason is not brevity. A subscriber list would have to define what happens when
one subscriber changes the store another is reading, and on one task that question
has no good answer. A function that runs to completion has no such question, and
its result applied/ignored/malformed is something a test can assert.

## Revisions are the whole dirty tracker

Every record carries a revision, bumped when something a tile draws changes. The
view keeps the revision it last painted per tile and repaints the mismatches.

This replaces the CYDesk habit of hashing a page's inputs in its own `update()`.
Each page there computed its own signature, in its own way, and a change that
touched two inputs could redraw twice. One counter in the store, bumped by whoever
changed something, gives every tile the same answer with no per-tile code.

A heartbeat that changes nothing bumps nothing, so it paints nothing. That is what
makes eight utilities on independent schedules affordable on one panel.

## Status is derived, never sent

`failed`, `unknown`, `stale` and `current` are computed from the record. The hub
sends a value, an age, and a staleness window, and the kiosk decides the rest.

`unknown` is separate from `stale` on purpose: a tile that has never received
anything has no old value to grey out, and drawing a retained value as if it were
current is the lie the design exists to avoid.

The one transition with no message behind it is a tile crossing its staleness
window, which is why there is a housekeeping step at all. It recomputes and bumps
only when the answer changed.

## Which tile an error belongs to

An error payload names its utility, so one broken service marks one tile and the
others keep updating.

Two cases have no name: an envelope the hub could not read far enough to see a
utility, and a hub too old to send the field. Then the kiosk raises one overlay and
marks no tile, because marking the wrong tile is worse than marking none. Staleness
still marks a broken tile by itself, so the tile reads as stale either way. A name
this kiosk has no tile for is dropped: the hub runs utilities the screen does not
draw, and an overlay about one of them is noise.

## What the protocol does not carry

Which entity a Home Assistant tile controls. The state payload carries the value,
not the entity id. The kiosk reads an optional `entity` field and falls back to the
utility name as the tap target, which the hub refuses as a bad request.

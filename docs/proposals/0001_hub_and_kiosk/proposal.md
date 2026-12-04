# Hub owns the APIs, MQTT carries the events

Status: Accepted
Date: 2026-12-04
Author: Callum

## Decision

The system has two processes. A hub, written in Go, holds every credential and
makes every outbound API call. It publishes state changes as CloudEvents over
MQTT. A kiosk, C++ via PlatformIO on a CYD, subscribes, renders, and publishes
taps back as intents. An intent asks the hub to change something upstream: the
kiosk never talks to an API. The broker sits between them and is assumed to be
external.

This is settled. What follows is the reasoning, so the code does not drift from
it, and the decisions that are still open. The mechanics live in the files beside
this one; [Details](#details) lists them.

## Why the kiosk cannot own the APIs

The alternative was one process: the firmware booted, joined Wi-Fi, and called
each API itself. That does not survive contact with the services we want to
show:

- The calendar and Home Assistant both want credentials. Credentials in
  `platformio.ini` or a header mean every device holds a copy, and rotating a
  token means reflashing.
- Both need OAuth refresh, which is a token store, a clock, and retry logic. An
  ESP32 has the clock and a few hundred kilobytes of RAM for the rest.
- TLS handshakes and JSON parsing of a calendar response are the two most
  expensive things the device could do, and it does them with a display refresh
  waiting.
- Nothing survives a reboot. A screen that has lost power shows nothing until
  its first upstream call returns.
- Adding a utility means writing C++ and reflashing. A second kiosk means
  duplicating every upstream call and every credential.

The device is not where the data lives. It is where the data is shown.

The split follows one rule: anything that needs a secret, a retry, or more than
a few kilobytes of buffering happens on the hub. Anything that needs the panel,
the touch controller, or the Wi-Fi stack happens on the kiosk.

## Details

The rest of the design lives in the files beside this one. They are supporting
material for this proposal, not pages of the book.

- [Components](components.md): the hub, broker and kiosk, and the rule for which
  work belongs on which.
- [Events](events.md): the CloudEvents envelope, JSON encoding, how payloads are
  defined twice by hand, and the topic layout.
- [Intents](intents.md): the kiosk-to-hub direction, why drawing is not
  optimistic, the 5 s deadline, and the three outcomes.
- [State](state.md): the heartbeat, per-utility status, staleness and `age`, and
  what a lost link looks like.
- [Testing](testing.md): running the payload layer on a host, and what that
  cannot prove.

## Consequences

- The repository grows a `hub/` Go module and a `kiosk/` PlatformIO project.
- Firmware config shrinks to Wi-Fi, broker URL, kiosk id, and display settings.
  Every API credential moves to hub config, which must not be committed.
- The kiosk needs a render loop that redraws on event and stays responsive. That
  is the hardest new firmware work.
- The hub needs a per-utility timer, and needs to track when it last verified each
  value so it can publish an honest `age`. That is per-utility state on the hub
  that the design did not otherwise need.
- The hub needs to know whether the last refresh succeeded, so it can choose
  between a state event and an error event on each tick.
- Each utility's `interval` and `staleness` become configuration, which means
  `docs/reference/configuration.md` gains a per-utility section.
- Every interactive control needs a busy state, because a tap produces no
  immediate visual change.
- Every tile needs a status and an age of its own. That is more state on the
  device than one screen-level flag, and it is what stops one broken utility from
  disfiguring the rest of the screen.
- The hub and the broker must both be running for the screen to show anything
  new. When either is down, the kiosk keeps the last retained state and marks it
  stale rather than going blank.
- Failure handling stays per utility. There is no shared retry policy or error
  classifier, because a rule that fits one service misfits the next. Each utility
  owns its own retry, backoff, and `retryable` decision.
- The payload layer needs a static arena sized at compile time, and the kiosk's
  DRAM budget has to pay for it alongside LVGL's draw buffers.
- Payload shapes exist twice, in Go and in C++, and are kept in step by hand.
  Golden fixtures catch drift in CI, but only for payloads that have a fixture.
- A payload change is two edits in two languages in one commit, plus a fixture.
  That is the cost this design accepts in exchange for a toolchain that works.

## How we know it worked

- A kiosk boots, subscribes, and paints the last retained state before the hub
  has made a fresh upstream call.
- Toggling a light on the kiosk produces one intent on the bus and one state
  event back. The tile does not change until the state event arrives, and it does
  not flicker when it does.
- An intent the hub rejects shows an error before the deadline, and an intent
  sent to a hub that is not running shows a timeout error rather than a stuck
  control.
- Two controls of the same utility tapped a second apart each clear their own
  marker when their own reply arrives. Neither clears the other's.
- A rename of a payload field fails `pio test -e native` and the Go tests, with a
  fixture that no longer parses, before any device is flashed.
- `ESP.getMaxAllocHeap()` on the device, logged hourly across a day of
  heartbeats and several broker reconnects, never falls below the largest single
  allocation the firmware makes. Total free heap is not the metric: fragmentation
  shows up as the largest free block shrinking while the total stays flat.
- A tile left alone past its `staleness` shows the warning icon, and the value
  stays as readable as it was before. The icon clears when the hub comes back.
- Breaking a utility's credentials raises one overlay, not one per heartbeat, and
  the overlay stays until closed.
- A refused tap raises a different overlay from an upstream failure, and both take
  a tap on the close button to dismiss.
- Stopping Home Assistant raises a retryable overlay, and restarting it clears the
  overlay with no tap.
- Pulling the broker's power with a tap in flight produces a timeout overlay, and
  the same tap is not retried when the link returns.
- Rotating a calendar token is a hub config edit and a restart. Nothing is
  reflashed.
- Killing the broker for a minute then restarting it leaves both ends
  reconnected without manual intervention.
- Restarting the hub while a kiosk is connected republishes every utility, and
  each tile ends up showing a value fetched after the restart, not the retained
  value from before it.
- Breaking one utility's upstream credentials marks only that tile as failed. The
  other tiles keep updating, and the failed tile still shows its last good value.
- Stopping the hub leaves the retained state on the broker, and every tile goes
  `stale` after two heartbeat intervals rather than freezing as if current.
- A calendar whose poll fails for twenty minutes shows a growing age on the tile
  while the hub keeps its heartbeat running.
- Restoring a broken credential clears the failed tile on the next heartbeat,
  with no restart of the kiosk or the hub, and no message other than the state
  event.

## Out of scope

- Which broker to run and how to secure it. Plain MQTT on the LAN first, then
  TLS and per-device credentials once the shape is settled.
- Multiple hubs, clustering, or hub-to-hub sync.
- History on the hub. State is the current value, held in memory and mirrored by
  the broker's retained messages.
- Any protocol other than MQTT between hub and kiosk.

## Open questions

1. Is one fixed arena enough for the whole payload layer, or does the hub ever
   send two payloads whose lifetimes overlap on the kiosk? One arena assumes never.
2. How much DRAM is left for the arena once LVGL's draw buffers and the Wi-Fi and
   MQTT stacks have taken theirs? That number decides whether the arena approach
   survives contact with the real firmware.

## Links

- [Proposals README](../README.md)
- [Architecture](../../concepts/architecture.md) — the page this lands on.
- [Scope](../../concepts/scope.md) — what the kiosk shows.
- CloudEvents [specification](https://github.com/cloudevents/spec/blob/main/cloudevents/spec.md)
  and [MQTT protocol binding](https://github.com/cloudevents/spec/blob/main/cloudevents/bindings/mqtt-protocol-binding.md).

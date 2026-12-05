# Flow

Part of [proposal 0002](proposal.md). One tick of the loop, from a byte on the
socket to a repainted tile, and the intent path back out.

## The tick

`app::Runtime::tick()` runs the same five steps in the same order every pass.

```text
1. poll     gTransport.poll()            publish and receive, honour reconnect
2. drain    up to 4 messages              consumer -> store / intents / overlays
3. expire   gIntents.expire(now)          deadlines past 5 s raise an overlay
4. house-   1 Hz only                     status flip when a tile crosses staleness
   keeping
5. paint    gView.apply(model(gStore))    repaint tiles whose revision moved
            board::display::refresh()     flush what LVGL marked dirty
```

Every step has a fixed budget: 4 messages, one housekeep per second. Repaints are
bounded by the drain, since only a message or a status crossing can move a
revision. `refresh()` runs once per tick whatever the budget spent, so a tick
that repainted nothing still nudges LVGL's timers. `loop()` then returns and the
Arduino runtime feeds the watchdog and the Wi-Fi stack. No step blocks for longer
than a single LVGL flush.

The order matters. Draining before painting means a tick that receives a state
change and an error for the same utility paints once, in the final state. Expiring
before painting means a tap that times out in the same tick as a repaint raises
its overlay immediately instead of on the next pass.

## Inbound: byte to tile

```text
PubSubClient callback
  -> mqtt::Transport pushes {topic, payload} onto a ring buffer   [mqtt/]
  -> app::consume(raw, ...) picks a consumer by topic kind        [app/]
       kiosk/<id>/state/<utility>  -> StateConsumer
       kiosk/<id>/event            -> EventConsumer
       kiosk/<id>/config           -> ConfigConsumer
  -> wire::parseEnvelope + wire::registry.decode                  [wire/]
  -> domain::Event {kind, utility, value | failure | config | reply}
  -> store.apply(event, nowMs)                                    [domain/]
       state   writes value, ageMs, receivedAtMs, revision++
       event   writes failure, or answers a pending intent
       config  rebuilds the record table in message order, revision++ per change
  -> revision moved, so step 5 repaints that tile
```

The transport's ring buffer is the only queue in the system. It is 8 slots of
48 + 512 bytes, so a burst larger than that drops its oldest message and logs.
A dropped state message is harmless because the next heartbeat republishes it.
A dropped config message holds the previous layout until the hub's next config
message, which is why the hub retains it.

### The three consumers

A consumer is a function, not a class with a callback. It returns one of three
things: applied, ignored, or malformed. Malformed logs a line and drops; the
kiosk does not answer, because it has nothing to answer with.

**State.** Parses the envelope, takes `age`, looks the utility up in the
registry, decodes the payload into the record's `Value`, and sets status to
`current` with `receivedAtMs = now - age`. A state for a utility with no record
is dropped with a log line: config names the tiles, not the broker.

**Event.** Parses the envelope. A `correlationid` that matches a pending intent
ends it: `error.refused` or `error.failed` both raise an overlay, with the
`retryable` flag deciding whether it auto-closes. No match means a reply to
something already timed out, which is dropped.

Without a `correlationid` the event is a heartbeat failure, and here the wire
format falls short of the design: `error.failed` names a code and a message, not a
utility, so the kiosk cannot tell which tile is broken. The consumer reads an
optional `utility` field and writes the `Failure` into that record, raising an
overlay only when the tile was not already `failed`. With no field it raises one
overlay for the kiosk and marks no tile, because marking the wrong tile is worse
than marking none. Staleness marks a tile on its own, so a broken utility still
shows. The hub gaining a `utility` field is the fix, and it needs no kiosk change.

**Config.** Rebuilds the record table in the message's order, applying each
entry's `staleness`. A utility already in the old table keeps its value and its
`revision` is carried over rather than reset, so a config message that only adds
a tile does not repaint the ones that were already right. A utility missing from
the new table is dropped, which is how a removed tile leaves the screen.

That last point is why config is applied last in the loop's drain and why it
rebuilds rather than mutates: the table's order is the screen's order.

## Outbound: tap to intent

```text
ui::TileView touch callback
  -> app callback handed in at construction
  -> gIntents.request(target, verb, nowMs)
       builds id "t-<n>", stores deadline nowMs + 5000, marks the tile busy
  -> wire::encodeIntent -> gTransport.publish(IntentTopic(kioskId), json)
```

The view never sees the transport. `ui::Screen::begin` takes a
`void (*onIntent)(const char* target, const char* verb)` and that is the only way
data leaves the screen. The busy marker lives on the record, not in the LVGL
object, so a repaint mid-flight keeps it.

Three outcomes, from [Intents](../0001_hub_and_kiosk/intents.md):

| Reply                    | Effect                                              |
| ------------------------ | --------------------------------------------------- |
| State event, same tile   | Clears busy. The value changes when the value changes. |
| `error.refused`          | Clears busy, raises an overlay that needs a tap.     |
| Nothing for 5 s          | Clears busy, raises a timeout overlay.               |

Nothing is retried. The intent id is monotonic and wraps at 10,000, so a very old
reply cannot match a new intent that happened to reuse its number: a pending
entry records the id it is waiting for alongside its deadline, and only a
matching id ends it.

## Status and staleness

`Store::derive` computes status on read and stores nothing but the inputs:

```text
failed    failure.present && failure.atMs >= receivedAtMs
unknown   receivedAtMs == 0
stale     (ageMs + (nowMs - receivedAtMs)) > stalenessMs
current   otherwise
```

Two consequences. A clock that wraps does not corrupt anything, since every
comparison is over differences of `uint32_t` millis. And housekeeping exists only
to notice the `current` to `stale` transition, which has no message behind it: it
bumps the revision when `derive` changes and does nothing otherwise. Scanning
eight records once a second costs nothing.

## Overlays

`domain::Overlays` is a ring of 4. Pushing when full drops the oldest, because
the newest failure is the one worth reading.

Auto-close follows the rule in
[State](../0001_hub_and_kiosk/state.md): a retryable failure closes on that
utility's next state event, and everything else waits for the close button. The
queue holds one bit per entry saying which, and the state consumer clears retryable
entries for its own utility when a value lands.

The view model carries only the front entry. `apply` shows it when the front
entry changed since the last call and hides it when the queue empties. That means
the view has one overlay object, created once, whose text is rewritten in place.

## What the view does with it

`ui::Screen::apply` keeps one slot per tile with the revision it last painted.

```text
for each tile in model:
  if slot.never_created          -> create LVGL objects for kind
  if slot.kind != tile.kind      -> delete and recreate
  if slot.revision != tile.revision -> repaint value, warning slot, busy marker
```

No full-screen redraw exists in the code except at boot and on a palette change.
A status flip repaints one tile's chrome. A value change repaints one label. The
warning slot is created hidden and sized once, so its appearance does not reflow
the value beside it.

## Boot

1. `storage::load` reads the kiosk id; absent means the device shows a setup
   placeholder and stops here.
2. `board::display` initialises the panel and LVGL, then paints an empty screen.
3. `board::wifi` starts the station. Boot does not wait for it.
4. `mqtt::Transport::begin` subscribes to the four topics. It does not wait for
   the connection either.
5. The first `poll` connects when Wi-Fi is up, and retained state and config
   arrive in any order. A state with no config is held in a `pending` slot, one
   message, last one wins, and is dropped into the table when config names it.

Nothing at boot is blocking, so the screen is lit before the network exists. That
is the property 0001 asks for: a kiosk repaints the retained state before the hub
makes a fresh call.

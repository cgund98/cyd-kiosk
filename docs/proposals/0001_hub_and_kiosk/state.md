# State

Part of [proposal 0001](proposal.md). How current state reaches a tile:
the heartbeat, per-utility status, staleness, and what happens when the
link goes.

## Hub start

On start the hub publishes a state event for every utility, not only the ones
whose value has changed, and then keeps republishing on each utility's
[heartbeat](#the-heartbeat). A start is the first heartbeat, not a special case.

Retained messages outlive the hub. If the hub dies, the broker keeps serving the
last state it saw, and a kiosk that reconnects in that window paints values of
unknown age with no way to tell. Republishing on start overwrites them with
values that came from an upstream call made after the restart, so a kiosk's
state is never older than the hub's own process.

The order matters. A utility publishes its first state event after its first
refresh succeeds, not when it is registered. Publishing an empty state at
registration would clear the retained value and blank a tile that was showing
something useful. A utility whose first refresh fails publishes an error event
and leaves the retained state alone.

The cost is that a hub restart makes every kiosk redraw at once. On a couple of
tiles that is invisible. On a large screen it would need staggering, which is
not worth building until there is a screen large enough to notice.

## Failures are reported per utility

There is no whole-screen error state. Each utility carries its own status, and
its tile draws it. A failure in one utility never changes another tile.

The kiosk keeps four states per utility:

| State     | Meaning                                                       | Tile draws                     |
| --------- | ------------------------------------------------------------- | ------------------------------ |
| `unknown` | No state event has arrived since boot.                         | A placeholder                  |
| `current` | `age` plus elapsed time is under this utility's `staleness`.    | The value                      |
| `stale`   | `age` plus elapsed time has passed this utility's `staleness`.  | The value, and a warning       |
| `failed`  | The last error event is newer than the last state event.        | The last value, and a warning  |


`unknown` is separate from `stale` on purpose. A tile that has never received
anything has no old value to grey out, and drawing the last retained value as if
it were current would be the lie this design exists to avoid.

### A warning when a tile is not current

A tile that is not `current` shows a warning icon in colour. There is no age text
and no counter.

The icon is small: a single glyph in a corner of the tile, a few pixels across.
A plain shape from the panel's built-in font rather than a bitmap, since a bitmap
needs a source file, a conversion step, and flash per size. If a glyph cannot be
made to look right that small, a bitmap is the fallback and nothing else about the
design changes.

The marker is the whole signal. A number invites reading, comparison, and
arithmetic: is four minutes bad? It depends on the utility, and the kiosk already
made that judgement through `staleness`. Showing the raw age hands the question to
someone glancing at a screen from across a room, which is the wrong place for it.
A marker says only that this tile deserves a second look.

The value itself never dims or greys out. The kiosk exists to be read from
distance, and a dimmed string is unreadable at four metres while a warning marker
beside it is not. The warning is additive; it does not alter the value.

The icon is orange or red so it stands out against the tile background. The exact
shade, the size, and whether `stale` and `failed` differ in colour or only in shape
are all undecided. Styling here is trial and error on the real panel, which is the
only thing that can show how a colour reads at four metres in the room it will sit
in. Nothing else in the design depends on the answer: both states are already
distinct in the state machine, so a view change costs one branch and no messages.

What that trial is looking for: a colour that reads as a warning without being
mistaken for part of the tile, and a size that is visible without crowding the
value. Cheap panels undersaturate and shift hue, so a shade that looks right on a
monitor can be wrong on the device.

`failed` also raises an overlay, so the icon is not the only signal that something
upstream is down. The icon marks the tile; the overlay says why.

Staleness still comes from `age` plus elapsed time since receipt, compared against
the utility's `staleness`. The number is computed and never drawn. That comparison
is the only reason the kiosk needs `age` at all, which is why `age` stays in the
envelope now that the display no longer shows it.

Drawing gets simpler once there is no counter: the icon appears when a tile
becomes `stale` or `failed`, and disappears when it returns to `current`. That is
one repaint per transition, not one per second, and nothing has to be reserved at
layout time for a number that grows.

The icon needs a fixed slot in the tile layout so its appearance does not push the
value sideways. Its visibility toggles; its position does not.

### Where errors and failures appear

The warning icon is quiet and per tile. Three other things need saying out loud,
and all three appear as an overlay with text and a close button.

| Cause                              | Overlay says                                         |
| ---------------------------------- | ---------------------------------------------------- |
| Intent refused                      | Why the tap was not accepted                         |
| Upstream broken for a utility       | Why the utility cannot be read or cannot be changed   |
| Intent never answered               | That the tap timed out                                |

They are separate overlays because they are separate facts, and conflating them
teaches the user the wrong thing. A refused tap means the kiosk asked for
something the hub would not do, and the fix is usually to tap differently or not
at all. A broken upstream means the hub cannot reach the service, and tapping
again will not help. Word them differently, and style them differently if the
trial above settles on a scheme: a refusal and an upstream failure should not look
alike.

A timeout belongs to neither category. The kiosk sent something and heard nothing,
which might mean the broker dropped it, the hub was down, or a reply was lost on
the way back. Say that, rather than claiming the change did or did not happen.

**An upstream failure raises one overlay per utility, not one per heartbeat.**
Without that rule a broken calendar would open a new overlay every thirty seconds,
and the screen would be unusable. The kiosk raises an overlay when a utility
enters `failed` from something else, and stays quiet while it remains `failed`.

**Overlays queue rather than stack.** More than one can be warranted at once: two
utilities failing on a hub start, say. The kiosk shows them one at a time, oldest
first, and the next appears when the current one is closed.

**Whether an overlay closes itself depends on whether anything will ever confirm
recovery.** One rule covers every case:

| Cause                          | Auto-closes                                  |
| ------------------------------ | -------------------------------------------- |
| Recoverable upstream failure   | Yes, on that utility's next state event      |
| Unrecoverable upstream failure | No, needs the close button                   |
| Refused tap                    | No, needs the close button                   |
| Timeout                        | No, needs the close button                   |

A recoverable failure, an unreachable API returning 503, has a future event that
proves it is over: the next state event for that utility. So the overlay clears
itself then, and an unattended kiosk heals without anyone walking past.

Nothing else has a future event. A credential that the service rejects will keep
being rejected until hub config changes, so the overlay stays until somebody
reads it and closes it. A refusal was answered once and will not be answered
again. A timeout is worse than either, because the kiosk is not even sure the
message ever left: no reply is coming, and nothing will arrive to clear it.

Only the close button closes an overlay that needs closing. Tapping elsewhere does
not, because the tiles underneath are live controls and a stray tap should not
dismiss a report of what went wrong.

So the hub has to say whether a failure is recoverable. Not the hub as a whole:
the utility that failed. This is a `retryable` boolean on the error event, and
there is no shared rule behind it.

There cannot be. What counts as recoverable is a property of the service, not of
the framework. A calendar that has lost its OAuth refresh token and a calendar
whose server returned 503 fail at the same call and look nothing alike to a
reader. One needs a person and a config change; the other needs five minutes.
Only the utility knows which it is looking at, because only it knows what it
asked for and what came back. A shared mapping from status codes to booleans
would be right for one utility and wrong for the next.

So the policy is per utility, alongside the retry logic it depends on. Each
utility decides whether to try again, how long to wait, and whether to call the
failure retryable. A utility that has no basis for the distinction sets `false`,
which shows an overlay until somebody closes it. That is the safe default: a
wrong `true` hides a real problem.

The kiosk has no hub-liveness check and no global transport banner. When the
broker link drops or the hub dies, the utilities simply stop receiving state
events, and each tile goes `stale` on its own once the window passes. Recovery
follows the ordinary path: a new state event puts the tile back to `current`.

This is why there is no distinct "hub restarted" event. A restart that
republishes fresh values clears every tile's staleness by the same rule, and one
that does not republish is indistinguishable from a hub that is still down. That
is the honest thing to show, because nobody knows which it is.

Silence has to mean something for any of this to work, which is what the
heartbeat is for. See [The heartbeat](#the-heartbeat).

## The heartbeat

Every utility republishes its current state on a timer, whether or not the value
changed. This is what makes the rest of the design work. A utility that is
currently failing publishes an error event on the same schedule instead, so the
timer never goes quiet while the hub is alive.

Without it, a quiet utility and a dead hub look the same: no messages. Under a
publish-on-change rule the kiosk has to treat silence as either "nothing changed"
or "something broke", and it cannot tell which. A heartbeat removes the choice.
If a state event arrives every `interval`, then two intervals of silence means
the hub or the link is gone, and that is a fact the kiosk can act on.

Heartbeats also make `age` usable. A calendar polled every five minutes has a
value that is genuinely up to five minutes old at all times. Republishing it every
thirty seconds with an honest `age` lets the kiosk judge whether the value is too
old, rather than guessing from when the message happened to arrive.

**Intervals are per utility, not global.** The calendar polls slowly; Home
Assistant pushes on change and is republished at its heartbeat. Each utility
declares two numbers:

- `interval`: how often to republish.
- `staleness`: the age at which the tile counts as stale, independent of the
  heartbeat. For Home Assistant, a light that has been off for three hours is
  current, not stale, because the hub verified it three hours ago and says so
  in `age`. Age is about verification, not about when the value last changed.

Starting values, in millis:

| Utility        | `poll`   | `interval` | `staleness` | Why                                                    |
| -------------- | -------- | ---------- | ----------- | ------------------------------------------------------ |
| `calendar`     | 15 min   | 30 s       | 20 min      | Polls slowly, so age is expected to reach the poll gap  |
| `homeassistant`| WebSocket | 30 s       | 10 min      | Pushes on change, but verification needs a bound        |
| default        | none     | 30 s       | 10 min      | Anything new starts here and gets tuned                 |

The calendar's `staleness` is longer than its poll interval on purpose. A tile
that goes stale between polls would be permanently stale, since its `age`
climbs to fifteen minutes on every cycle. Twenty minutes covers one failed poll
before the tile admits the data is old.

Home Assistant is different. The value is verified when the WebSocket says so,
which can be hours. The ten minute figure is a bound on the *connection*, not on
the entity: if the socket has been silent that long, the hub is no longer
verifying anything, and the tile should say so.

The default is deliberately short. A new utility that is slow to be tuned shows
an age marker rather than a confident wrong value.

`interval` is the same 30 s everywhere because it exists to detect a dead
connection, and that failure has the same shape for every utility. Only
`staleness` carries per-utility meaning.

That distinction is also the reason `age` belongs to the hub. Only the hub knows when
it last confirmed a value with the upstream API, and only the hub has a clock to
measure it.

A tile goes `stale` when `age` plus elapsed time since receipt exceeds its
utility's `staleness`, and goes `failed` on an error event. Neither is a
whole-screen state.

The cost is one retained message per utility per interval per kiosk. On a LAN
that is nothing, and the display is mains-powered, so it does not compete with a
battery budget.


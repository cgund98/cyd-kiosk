# Kiosk loop

One pass of `loop()`, in order, with what each step touches. The reasoning behind
the shape is [Kiosk architecture](../../concepts/kiosk-architecture.md); this page
states the behaviour.

## Entry points

| File                | Function              | Runs                                |
| ------------------- | --------------------- | ----------------------------------- |
| `src/main.cpp`      | `setup()`             | Once. Loads settings, brings up the panel, wires, calls `Runtime::begin()` |
| `src/main.cpp`      | `loop()`              | Forever. `tick()`, then flush, then a log line |
| `src/app/runtime.cpp` | `Runtime::begin()`  | Once. Resets the store and paints the empty screen |
| `src/app/runtime.cpp` | `Runtime::tick()`   | Once per pass                        |

`loop()` is three calls:

```cpp
runtime.tick();              // the steps below
board::display::refresh();   // lv_timer_handler: flush and dispatch LVGL events
// then, when a minute has passed, one log line
```

## The tick

`Runtime::tick()` reads the clock once and passes that value to every step.

```cpp
const uint32_t start = clock_.nowMs();
drain(start);
expireIntents(start);
housekeep(start);
paint(start);
// maxTickMs = elapsed(clock_.nowMs(), start)
```

The single `nowMs` is deliberate: every message drained in one tick is stamped with
the same time, so the status a tile derives cannot depend on how long the drain
took. The cost is that a drain of four slow messages ages them all to the tick's
start, which is at most one tick behind the truth.

Nothing in the tick waits. The tick ends before the panel is asked to flush, so a
slow flush is not counted in `maxTickMs` and cannot make the next drain late.

### 1. drain

Takes up to `kDrainPerTick` (4) messages from the transport.

| Call                        | Effect                                                    |
| --------------------------- | --------------------------------------------------------- |
| `transport_.receive(message)` | Connects if needed, runs the client loop, copies one message out |
| `counters_.received++`      | Counted whether or not it is applied                      |
| `consume(message, nowMs)`   | Topic kind decides the consumer                            |

`receive` returns false when the queue is empty, and the drain stops there rather
than looping for the rest of the budget.

Polling has no step of its own. The MQTT transport's `receive` is where the socket
advances, so a tick with no messages still ran `client_.loop()` and any pending
reconnect attempt. A blocking connect is therefore felt inside step 1, which is
what `maxTickMs` catches.

`consume` classifies the topic, calls the matching consumer, and counts anything
that did not apply:

```cpp
if (outcome != Outcome::applied) {
  counters_.dropped++;      // ignored and malformed both land here
}
```

### 2. expire

Clears every intent past its deadline. It loops until `expireOne` returns false, so
one pass can expire more than one tap when several were made in the same second.

Per expired intent: the tile's busy marker clears, `counters_.timeouts++`, and a
`No reply` overlay is queued that only the close button dismisses. Nothing is
resent, and a reply that arrives afterwards is dropped by the event consumer because
the correlation id no longer matches.

### 3. housekeep

Runs at most once per `kHousekeepIntervalMs` (1000 ms). It exists for one transition:
a tile whose `age` plus elapsed time has passed its `staleness`. No message causes
that, so something has to look.

`Store::housekeep` recomputes the derived status of every record and bumps the
revision of the ones that changed. A tick inside the interval does nothing here.

The timestamp is set to the current time rather than incremented by the interval, so
a slow tick cannot make the next housekeep come early.

### 4. paint

Unconditional. The runtime does not ask whether anything changed; it builds the view
model and hands it over.

| Call                          | Effect                                                |
| ----------------------------- | ----------------------------------------------------- |
| `model_.build(store, overlays, nowMs)` | Fills the caller-owned view model, pointing at store records |
| `view_.apply(model)`          | The view compares revisions and repaints what moved     |

`Model::build` copies the store's records into `TileView`s but not their values: a
tile's value is a pointer into the store. It allocates nothing.

`ui::Screen::apply` is where the revision comparison happens. It rebuilds the grid
when the entry count, an entry's name, or an entry's kind changed, and otherwise
repaints only the entries whose revision moved. It is also where the drawn level is
chosen: the grid, one utility view, or the status message when there is no config.

`ui::Nav` decides which level that is, and it holds no widgets. A tap on a grid icon
or the back button changes it between ticks, and the next `apply` follows. Nothing
in `app/` knows a view level exists.

## Where a tap is handled

Not in the tick. LVGL dispatches the click from `board::display::refresh()`, which
runs after `tick()` has returned.

A tap on a grid icon or on a utility view's back button stops inside `ui/`: it
changes `Nav` and the next `apply` draws the other level. Only a control inside a
utility view reaches the application.

That path is `Runtime::requestIntent`, which runs between ticks:

1. Claim a slot in the intent table. A full table queues a `Not sent` overlay and
   returns without publishing.
2. `store_.setBusy(utility, true)`, `counters_.intents++`.
3. Encode the envelope and publish immediately, not on the next tick.

The publish is not waited on. If the transport is down, `publish` returns false and
nothing else happens: the intent stays pending and times out after five seconds like
any other unanswered tap. That is the honest outcome, since the kiosk cannot tell a
dropped publish from a dropped message.

A tap that fails to encode leaves the same pending intent and the same timeout.
Encoding only fails if the topic or payload overflows its buffer, which
`make kiosk-test` covers for realistic values.

## Boot

`Runtime::begin()` resets the store, the intent table and the overlay queue, then
paints once. That paint is what puts an empty screen up before the network exists.

`setup()` has already initialised the panel by then, and started Wi-Fi and the
transport without waiting for either. The first connect happens whenever step 1
first finds the station associated, which may be many ticks later.

## Counters

Cumulative since boot, in `app::Counters`. `main.cpp` prints them once a minute.

| Field        | Incremented when                                          |
| ------------ | --------------------------------------------------------- |
| `received`   | A message leaves the transport queue                       |
| `dropped`    | A message is ignored or malformed                          |
| `intents`    | A tap claims a slot in the intent table and tries to publish |
| `timeouts`   | An intent passes its deadline and is expired               |
| `maxTickMs`  | The longest tick so far, measured around `tick()` only      |

The log line:

```text
kiosk=kitchen heap=91344 link=3 flushes=2 received=812 dropped=2 intents=3 timeouts=0 maxTickMs=41
```

`heap` is `ESP.getMaxAllocHeap()`, the largest single block, not the total free
heap. It is there to catch fragmentation: a total that stays flat while this number
falls means the kiosk is losing the ability to make its next allocation, even though
it makes none after boot.

`maxTickMs` includes a reconnect attempt, because a connect blocks inside step 1. It
excludes the flush, because that runs after the tick. A number in the thousands is a
reconnect; a number in the hundreds during steady state means the single loop is not
keeping up.

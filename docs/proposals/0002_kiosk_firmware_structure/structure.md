# Structure

Part of [proposal 0002](proposal.md). The directory tree, what each module holds,
and the include rules that keep the layers apart.

## Tree

```text
kiosk/
├── platformio.ini          device envs, plus `native` for host tests
├── include/
│   └── board_pins.h        chosen at build time, per CYD variant
├── src/
│   ├── main.cpp            wiring only: construct, then tick forever
│   ├── board/
│   │   ├── display.cpp     panel and touch init, LVGL flush callback
│   │   └── wifi.cpp        station connect, reconnect backoff
│   ├── mqtt/
│   │   ├── transport.cpp   PubSubClient, reconnect, subscribe, publish
│   │   └── topics.cpp      topic string build and parse
│   ├── wire/
│   │   ├── envelope.cpp    CloudEvent JSON, structured mode
│   │   ├── decode.cpp      payload to domain value, one function per utility
│   │   ├── encode.cpp      intent JSON out
│   │   └── registry.cpp    utility name to decoder, one table
│   ├── domain/
│   │   ├── value.h         tagged union of decoded payloads
│   │   ├── store.cpp       one record per utility, apply a decoded event
│   │   ├── status.cpp      unknown, current, stale, failed
│   │   ├── intent.cpp      pending table, 5 s deadline, correlation match
│   │   ├── overlay.cpp     queue of at most 4, oldest first
│   │   └── model.cpp       store plus overlays to a view model
│   ├── app/
│   │   ├── runtime.cpp     the tick: poll, drain, expire, housekeep, paint
│   │   └── consumers.cpp   one function per topic kind, message to store call
│   ├── ports/
│   │   ├── transport.h     send an intent, take a raw message
│   │   ├── clock.h         uint32_t nowMs()
│   │   └── view.h          apply the view model
│   ├── ui/
│   │   ├── screen.cpp      LVGL screen, tile placement from config order
│   │   ├── tile.cpp        shared tile chrome: name, value slot, warning slot
│   │   ├── tile_weather.cpp
│   │   ├── tile_homeassistant.cpp
│   │   ├── overlay.cpp     modal with text and a close button
│   │   ├── theme.cpp       palette, fonts, sizes
│   │   └── layout.cpp      geometry for the panel it was built for
│   └── storage/
│       └── nvs.cpp         kiosk id, broker host, Wi-Fi leftovers
└── test/
    ├── native/             the whole domain and wire layer under pio test
    └── fixtures/           symlink or copy of ../../fixtures/events
```

## What each module holds

| Module    | Owns                                                                   | May include                          |
| --------- | ---------------------------------------------------------------------- | ------------------------------------ |
| `board/`  | Panel, touch, Wi-Fi station. Board-specific init and pin maps.          | Arduino, ESP-IDF, LVGL driver, `ui/theme` |
| `mqtt/`   | The socket, the reconnect loop, the subscriptions, topic strings.       | PubSubClient, `ports/`, `wire/envelope` |
| `wire/`   | Envelope parse, payload decode, intent encode, utility registry.        | `domain/value.h`, ArduinoJson, nothing else |
| `domain/` | Records, status, intent table, overlay queue, view model.               | `ports/clock.h`, `<cstdint>`, `<cstring>` |
| `app/`    | The tick, the three consumers, the budget for each pass of the loop.    | `domain/`, `wire/`, `ports/`         |
| `ports/`  | Three interfaces, no implementations.                                   | `domain/model.h`                     |
| `ui/`     | LVGL objects, layout, theme, tiles, overlay.                            | LVGL, `domain/` via the view model, `ui/` |
| `storage/`| NVS reads and writes.                                                   | Preferences, `ports/`                 |
| `main.cpp`| Construction and the loop. The only file that sees every layer.         | Everything                           |

## Include rules

Five rules, checked by a script rather than trusted:

1. **`domain/` includes nothing from `app/`, `mqtt/`, `wire/`, `ui/`, `board/`, `storage/`, Arduino, LVGL or PubSubClient.** Only `ports/clock.h` and the C++ standard library. This is what makes `pio test -e native` possible, and it is the rule most worth failing a build over.
2. **`wire/` never touches the store.** It returns a value or an error. Who applies it is `main.cpp`'s problem.
3. **`ui/` never publishes and never parses.** No include of `mqtt/` or `wire/`. A tap calls a callback that `main.cpp` handed in, which is how intents leave the screen.
4. **`mqtt/` never names a utility.** It filters topics and forwards bytes. The utility name is a topic segment, not a switch statement.
5. **Only `main.cpp` includes more than two top-level modules.** Any other file that needs a third is a sign the layer is wrong.

`scripts/check-kiosk-layers.sh` greps the include graph for rules 1, 3 and 4 and exits non-zero. It runs in CI beside `make docs-check`. The hub has the same shape of guard in `hub/internal/imports_test.go`.

## Rendering is not the view

Two layers, and the reason they are worth naming apart is that one changes with
the board and the other does not.

**Rendering** is `board/display.cpp` plus LVGL itself: panel init, rotation,
draw buffers, the flush callback, and `lv_timer_handler()`. It knows pixels and it
knows this panel's DRAM budget. It knows nothing about utilities.

**UI** is `ui/`: which widgets exist, what text a label holds, where a tile sits,
what a tap means, what the theme says a failure looks like. It knows tiles and it
knows nothing about drivers.

The line between them is one call. `app::Runtime` paints by calling
`gView.apply(model)` and then `board::display::refresh()`. A tile view creates and
updates LVGL objects and returns; it never flushes a buffer, never reads a
`lv_disp_t`, and never blocks. That is what lets a tile be reasoned about on a
different panel, and what lets the panel code be swapped without opening a tile.

## The store

One fixed table, sized at compile time.

```cpp
namespace domain {

enum class Status { unknown, current, stale, failed };

struct Failure {
  bool present;
  bool retryable;
  char code[24];
  char message[96];
  uint32_t atMs;        // local monotonic millis
};

struct Record {
  char name[24];        // utility name, from the config message
  uint32_t stalenessMs; // from config
  uint32_t ageMs;       // from the envelope, at receipt
  uint32_t receivedAtMs;
  uint32_t revision;    // bumped on every change the view must see
  Status status;
  Value value;          // tagged union, one member per utility
  Failure failure;
};

struct Store {
  Record records[kMaxTiles];
  uint8_t count;         // set by the config message, in its order
  Status derive(const Record&, uint32_t nowMs) const;
  uint32_t apply(const Event&, uint32_t nowMs);
};

}
```

`revision` is the whole dirty-tracking mechanism. `apply()` bumps it when it
changes something a tile draws: a new value, a status flip, a new failure. The
view keeps its own copy of the last painted revision per slot and repaints the
mismatches. No callback, no observer.

A tile that is `failed` keeps its `value`. That is the rule from
[State](../0001_hub_and_kiosk/state.md): a broken utility keeps showing its last
good value, with a warning beside it.

## The view model

Built fresh each tick from the store, on the stack, and handed to the view. It
points at the store's records; it does not copy them.

```cpp
namespace domain {

struct TileView {
  const char* name;
  ValueKind kind;
  Status status;
  const Value* value;    // null when unknown
  uint32_t revision;
};

struct OverlayView {
  const char* title;
  const char* body;
  bool autoCloses;
};

struct ViewModel {
  const TileView* tiles;
  uint8_t count;
  const OverlayView* overlay;  // null when the queue is empty
};

}
```

`UiView::apply(const ViewModel&)` is the only method the store's consumer calls.
An LVGL implementation reads the revisions, repaints what changed, and returns.
A host fake records the calls.

## Wiring

`main.cpp` does five things and nothing else:

```cpp
static domain::Store gStore{};
static domain::Intents gIntents{};
static domain::Overlays gOverlays{};
static wire::Registry gRegistry{};
static mqtt::Transport gTransport{...};
static ui::Screen gScreen{};
static app::Runtime gRuntime{gStore, gIntents, gOverlays, gRegistry, gTransport, gScreen};

void setup() { gRuntime.begin(); }
void loop()  { gRuntime.tick(); }
```

`app::Runtime` holds the tick described in [Flow](flow.md). `main.cpp` is the
only place that knows all seven of those names.

## Adding a utility

Four edits, in this order:

1. `domain/value.h`: a member struct in the `Value` union or variant.
2. `wire/decode.cpp`: `bool decodeWeather(JsonObjectConst data, Value& out)`.
3. `ui/tile_weather.cpp`: what the value looks like in a tile.
4. `wire/registry.cpp`: one row joining the name, the decoder, and the tile
   factory.

The device build fails to link if the registry names a decoder with no
definition, and fails to compile if a `Value` member is added without a case in
the tile's switch. There is no runtime path where an unknown utility reaches the
screen: the config message may name one, and the consumer logs a line and skips
it.

## Memory

| Thing              | Size                          |
| ------------------ | ----------------------------- |
| `Store`            | `kMaxTiles` × `sizeof(Record)` |
| Inbound queue      | 8 × (topic 48 + payload 512)   |
| Intent table       | 8 × `sizeof(PendingIntent)`    |
| Overlay queue      | 4 × `sizeof(PendingOverlay)`   |
| LVGL draw buffers  | set in `board/display.cpp`     |

`kMaxTiles` is 8 to start. The hub's config message is capped to the same number,
so the two cannot drift into a state where the hub tells the kiosk to draw a tile
it has no room for.

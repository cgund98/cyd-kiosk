# Testing

Part of [proposal 0002](proposal.md). What runs on a host, and what it cannot
prove.

As built this is `make kiosk-test`, a plain g++ build of `domain/`, `wire/` and
`app/` with the three fakes below, registered cases, and a non-zero exit on
failure. It is not a PlatformIO environment: the device build needs the toolchain,
the host build does not, and keeping them apart is one less thing to install.

## The native environment

`platformio.ini` gets a second environment beside the device ones:

```ini
[env:native]
platform = native
build_flags = -DKIOSK_NATIVE -std=gnu++17
test_filter = native
```

It compiles `domain/`, `wire/` and `app/` against the host toolchain. Nothing
from `board/`, `mqtt/`, `ui/` or `storage/` is in that build, which is why the
include rule in [Structure](structure.md) matters more than the others: if it
breaks, `pio test -e native` stops compiling and the failure is immediate.

Three fakes implement the ports:

- `FakeClock` with a `uint32_t` the test sets, so 5 s deadlines and staleness
  windows are instant and exact.
- `FakeTransport` that yields queued messages from a test, and records what was
  published.
- `FakeView` that records the view model it was handed, so a test can assert
  which tiles changed rather than what pixels appeared.

## What the tests cover

| Test                            | Fed with                                   |
| ------------------------------- | ------------------------------------------ |
| Envelope round trip             | `fixtures/events/*.json`                   |
| Payload decode per utility      | `fixtures/events/weather.state.json`        |
| Unknown utility dropped         | a state message naming `nope`               |
| State before config held        | `weather.state.json` then `config.json`     |
| Tile removed by config          | `config.json` twice, second without weather |
| Staleness crossing              | one state, then `FakeClock` advanced        |
| Failure keeps the last value    | state, then `error.failed`                  |
| Overlay raised once per failure | two `error.failed` for one utility          |
| Overlay queue order             | two failures, then close and close again    |
| Retryable overlay auto-closes    | failure with `retryable`, then a state      |
| Intent deadline                 | tap, advance 5 s, expect one overlay        |
| Late reply dropped              | tap, advance 5 s, then the reply            |
| Refused tap                     | tap, then `error.refused` with its id       |

The fixtures under `fixtures/events/` already exist for the hub's side. The
kiosk build reads the same files, so a payload change that breaks one side fails
both, which is the point of keeping them in one directory.

## What this cannot prove

- **That it draws.** LVGL objects are not in the native build. A tile's layout,
  a warning icon at four metres, and whether a repaint flickers are panel facts.
- **Memory.** A host has no DRAM budget. The tile table's size and the draw
  buffers' size are settled with `ESP.getMaxAllocHeap()` on the device, logged
  hourly, as in [proposal 0001](../0001_hub_and_kiosk/proposal.md).
- **Timing.** The tick's budgets are numbers in a header. Whether 4 messages per
  pass is enough is answered by a broker pushing eight heartbeats at once while
  someone watches the panel.
- **The transport.** PubSubClient's reconnect, its keepalive, and its behaviour
  when the broker vanishes are adapter concerns, tested by unplugging the broker.
- **Touch.** Driver-specific, board-specific, and it needs a finger.

## The one measurement worth building early

A counter on the device, printed on each heartbeat: messages drained, tile
repaints, largest free block, and the longest tick in the last minute. Four
numbers, one log line, and they answer every question above about whether the
single-loop design is holding. If the longest tick climbs past the display's
refresh period during a reconnect, that is the moment to take Option B in
[proposal.md](proposal.md) and move the transport to its own task.

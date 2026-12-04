# Events

Part of [proposal 0001](proposal.md). The message envelope, how payloads
are encoded and defined, and how messages are routed.

## The event envelope

Every message on the bus is a CloudEvent. The envelope is fixed; the payload is
per utility.

- `specversion`: `1.0`.
- `id`: a UUID per message, so the kiosk can drop duplicates after a reconnect.
- `source`: `/hub` for hub-published events, `/kiosk/<kiosk_id>` for intents.
- `type`: `<domain>.state.<utility>` for state, `<domain>.intent.<utility>` for
  intents, `<domain>.error.refused` for an intent the hub would not accept, and
  `<domain>.error.failed` for an intent it accepted but could not carry out. A
  heartbeat is an ordinary state event, not a type of its own. TODO: the domain
  prefix should be a name we control.
- `time`: RFC 3339 from the hub's clock, so late arrivals are visible.
- `datacontenttype`: `application/json`.

Five extensions worth adding now: `subject`, for the entity an event is about (a
calendar event id, a light entity id); `schema`, a URI for the payload;
`correlationid`, the intent `id` an error or state event answers; `age`, in
milliseconds, how long before this publish the hub last confirmed the value was
still true; and `retryable`, a boolean on error events.

`retryable` is how the kiosk decides whether an error overlay clears itself. The
failing utility sets it, and only that utility can: what counts as recoverable
depends on the service, not on the framework. There is no shared rule. Absent
means false, so a missing field never looks like a self-healing failure.

`age` is the only way the kiosk learns whether a value is old, because it has no
wall clock to check the envelope's `time` against. It is an integer of elapsed
milliseconds, not a timestamp, so the kiosk never has to convert anything. A
kiosk computes the age of what it is showing as `age` plus the time since the
event arrived, measured with `millis()`. Both halves are monotonic, so the sum
survives without a clock.

## Encoding

Structured content mode, JSON event format. The MQTT binding makes this mostly
non-negotiable: on MQTT 3.1.1 the content mode is always structured and the
payload must use the JSON event format, because 3.1.1 has no user properties to
carry the `ce-` attributes. Every Arduino MQTT client we would use is 3.1.1.
Protobuf needs MQTT 5.0 at both ends plus a binary-mode mapping, and it would not
shrink these payloads much: a calendar event is a handful of short strings, not a
stream of numbers.

Structured mode also keeps one message in one payload, which is easier to log
and replay than attributes scattered across user properties.

Revisit if a utility ships a payload JSON makes bulky, and if the kiosk's MQTT
client grows MQTT 5.0 support. Moving to protobuf is then a change to the data
encoding only, because the envelope and the topics stay put.

## Payloads are defined twice, by hand

The hub's structs are Go and the kiosk's are C++. Nothing generates one from the
other. The two definitions are kept in step manually, and a change to a payload
is a change in two files in two languages.

This is a constraint, not a preference. The C++ is built by the Arduino
toolchain, and the generators that exist do not target it: quicktype emits for
`nlohmann/json`, which allocates freely and is too heavy for an ESP32, and the
generator for ArduinoJson is a web form rather than a CLI that belongs in a
build. The Go side could be generated from a schema. Generating one side and
hand-writing the other buys nothing, because the disagreement we care about is
between the two.

So the payloads will drift at some point. Three habits keep the damage small:

- **Additive changes only.** Add a field; do not rename one, remove one, or
  change a type. Both sides ignore fields they do not know, so an added optional
  field is nearly free.
- **Golden fixtures.** A checked-in directory of example payloads, one per type,
  parsed by the Go tests and by a host-side C++ test that compiles the same
  parser for the desktop. A rename that breaks the kiosk fails in CI rather than
  on the shelf.
- **One fixed arena, not the heap.** ArduinoJson 7 takes a pointer to an
  `Allocator`, so `JsonDocument` can draw from a fixed buffer instead of
  `malloc`. The kiosk gives it a single static arena, sized from the largest
  fixture, and every parse uses it.

  This removes heap fragmentation from the payload layer by construction rather
  than hoping a soak test would have caught it. A fragmenting heap fails late and
  indirectly, when some unrelated allocation cannot find a contiguous block. A
  fixed arena fails immediately and locally: the parse returns an error, the
  handler rejects the message, and the tile keeps its last value.

  It also costs a fixed amount of RAM, which is the trade: predictable and always
  spent, instead of unpredictable and sometimes spent. On a device with no MMU and
  a few hundred kilobytes of DRAM, predictable is worth more.

  The arena size is a constant the host-side test pins: parse the largest fixture,
  assert the fields survive. Too small is a loud failure, so growing a payload
  breaks a test rather than a device in the field.

A generated header is worth revisiting if ArduinoJson gains a CLI generator, or
if a rename has broken a device twice. Until then the fixtures are cheaper than a
custom emitter.

## Topics

The topic routes; the envelope carries the type.

```text
kiosk/<kiosk_id>/state/<utility>    hub -> kiosk, retained, QoS 1
kiosk/<kiosk_id>/event              hub -> kiosk, one-off, not retained
kiosk/<kiosk_id>/intent             kiosk -> hub, QoS 1
```

State goes on a per-utility topic with `retain` set, so a kiosk that reboots or
reconnects gets the last value without asking. One-off events, such as a toast
or a hub restart, are not retained, because replaying them later would be wrong.
The kiosk subscribes to `kiosk/<kiosk_id>/#` and sets a Last Will on a presence
topic so the hub can tell when it goes offline.

The kiosk id is a config value, not the MAC address, so a device can be replaced
without renaming topics.


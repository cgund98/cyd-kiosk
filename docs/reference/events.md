# Events

Every message is a CloudEvent in structured JSON mode. The envelope is fixed; the
payload depends on the type.

## Envelope

```json
{
  "specversion": "1.0",
  "id": "m-1",
  "source": "/hub",
  "type": "cyd-desk.v1.state.weather",
  "time": "2026-12-04T12:00:00Z",
  "datacontenttype": "application/json",
  "correlationid": "t-1",
  "age": 12000,
  "data": {}
}
```

| Field             | Always | Meaning                                          |
| ----------------- | ------ | ------------------------------------------------ |
| `specversion`     | yes    | `1.0`.                                           |
| `id`              | yes    | Unique per message.                              |
| `source`          | yes    | `/hub`, or `/kiosk/<kiosk_id>` for intents.      |
| `type`            | yes    | See [Types](#types).                             |
| `time`            | yes    | RFC 3339, the hub clock, UTC.                    |
| `datacontenttype` | yes    | `application/json`.                              |
| `correlationid`   | no     | The intent id a reply answers.                   |
| `age`             | no     | Milliseconds since the hub confirmed the value.  |
| `data`            | yes    | The payload.                                     |

`age` is an integer of elapsed milliseconds, so the kiosk never needs a clock. It
appears on state events only. There is no `subject` and no `schema`: the payload
carries whatever identifies it, and the shape is stated here.

## Types

Every type starts with `cyd-desk.v1`. The prefix is a constant
in the code, not a setting.

```text
cyd-desk.v1.state.<utility>
cyd-desk.v1.intent.<utility>
cyd-desk.v1.error.refused
cyd-desk.v1.error.failed
cyd-desk.v1.config
```

A message whose type is not one of these is dropped.

## Topics

```text
kiosk/<kiosk_id>/state/<utility>    hub to kiosk, retained, QoS 1
kiosk/<kiosk_id>/event              hub to kiosk, not retained, QoS 1
kiosk/<kiosk_id>/intent             kiosk to hub, QoS 1
kiosk/<kiosk_id>/config             hub to kiosk, retained, QoS 1
```

State is retained, so a kiosk that reboots gets the last value without asking.
Errors are not retained, because replaying one later would be wrong. The hub
subscribes to `kiosk/+/intent` and takes the kiosk id from the topic.

## Config payload

Sent on start, before the first heartbeat, and again every five minutes.

```json
{
  "utilities": [
    { "type": "weather", "name": "weather", "title": "Bristol", "staleness_ms": 1800000 }
  ]
}
```

| Field          | Meaning                                              |
| -------------- | ---------------------------------------------------- |
| `type`         | The adapter. The kiosk picks the view from this.     |
| `name`         | The state topic segment and the state store key.     |
| `title`        | The label the grid entry draws.                      |
| `staleness_ms` | Age at which the entry counts as stale.              |

`type` and `name` are separate because `name` is a label the user chose: two
weather utilities named `bristol` and `cardiff` are both drawn, both from the
weather view. A payload without `type` is read as if `name` were the type, which is
how the field behaved before it existed.

The split carries into state. A state topic ends in the instance's `name`, while
the event's `type` stays the adapter's: `cyd-desk.v1.state.weather` for both
examples above. So the topic says which entry, and the envelope type says what
shape the payload is. The kiosk normally knows the shape already, from the `type`
config gave that entry, and only falls back to the envelope when a state arrives
before config names it.

Array order is draw order. A utility not in the array is not drawn, even if a
retained state message exists for it.

A kiosk draws at most eight entries, and one whose build has no view for an entry's
`type` skips it. Entries past the limit are dropped on the device, so keep the list
short enough for the smallest kiosk that subscribes.

## Weather payload

```json
{
  "temperature_c": 12.4,
  "high_c": 15.1,
  "low_c": 8.2,
  "condition": "rain",
  "is_day": true
}
```

Temperatures are celsius, rounded to one decimal on the hub. `condition` is one
of `clear`, `mainly_clear`, `cloudy`, `fog`, `drizzle`, `rain`, `heavy_rain`,
`showers`, `thunderstorm`, `snow`. The hub maps the service's WMO code to this
enum, and an unknown code becomes `cloudy`.

## Intent payload

```json
{ "id": "t-1", "target": "light.kitchen", "verb": "toggle" }
```

`target` and `verb` are required. The hub rejects everything else.

## Error payload

```json
{
  "code": "upstream_unavailable",
  "message": "Open-Meteo returned 503",
  "retryable": true,
  "utility": "weather"
}
```

`type` says which kind of error this is: `error.refused` for an intent the hub
would not accept, `error.failed` for one it accepted and could not carry out.
`retryable` appears only on `error.failed`. Absent means false.

`utility` names the tile the error belongs to. The kiosk marks that one tile
`failed` and leaves the others alone, which is what keeps one broken service from
disfiguring the screen. Both error types carry it where the hub knows it:

| Case                            | `utility`                                        |
| ------------------------------- | ------------------------------------------------ |
| A refresh that failed           | The utility that could not be refreshed.          |
| An intent the hub carried out and could not finish | The utility the intent addressed.  |
| An intent the hub refused       | The utility the intent named, when its type parsed. |
| An envelope the hub could not read | Absent. Nothing named a utility.               |

Absent means the kiosk cannot attribute the error, so it reports it once without
marking any tile. Staleness still marks a tile on its own, so a broken service
shows up either way.

## Fixtures

[`fixtures/events/`](../../fixtures/events/) holds one example per message type.
The hub tests parse them, and the kiosk tests parse the same files, so a payload
change that breaks one side fails both.

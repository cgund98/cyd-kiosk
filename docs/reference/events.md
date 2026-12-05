# Events

Every message is a CloudEvent in structured JSON mode. The envelope is fixed; the
payload depends on the type.

## Envelope

```json
{
  "specversion": "1.0",
  "id": "m-1",
  "source": "/hub",
  "type": "com.github.cgund98.cyd-desk.v1.state.weather",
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

Every type starts with `com.github.cgund98.cyd-desk.v1`. The prefix is a constant
in the code, not a setting.

```text
com.github.cgund98.cyd-desk.v1.state.<utility>
com.github.cgund98.cyd-desk.v1.intent.<utility>
com.github.cgund98.cyd-desk.v1.error.refused
com.github.cgund98.cyd-desk.v1.error.failed
com.github.cgund98.cyd-desk.v1.config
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
    { "name": "weather", "title": "Bristol", "staleness_ms": 1800000 }
  ]
}
```

| Field          | Meaning                                              |
| -------------- | ---------------------------------------------------- |
| `name`         | The state topic segment and the state store key.     |
| `title`        | The label the tile draws.                            |
| `staleness_ms` | Age at which the tile counts as stale.               |

Array order is draw order. A utility not in the array is not drawn, even if a
retained state message exists for it.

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
{ "code": "upstream_unavailable", "message": "Open-Meteo returned 503", "retryable": true }
```

`type` says which kind of error this is: `error.refused` for an intent the hub
would not accept, `error.failed` for one it accepted and could not carry out.
`retryable` appears only on `error.failed`. Absent means false.

## Fixtures

[`fixtures/events/`](../../fixtures/events/) holds one example per message type.
The hub tests parse them, and the kiosk tests will parse the same files.

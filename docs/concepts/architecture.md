# Architecture

The system is a hub and a kiosk, connected by MQTT. The hub is a Go program in
`hub/`. The kiosk, C++ on a CYD, does not exist yet. Until it does, this page
describes the hub and the messages it sends.

The split follows one rule: anything that needs a secret, a retry, or more than a
few kilobytes of buffering runs on the hub. Anything that needs the panel, the
touch controller, or the Wi-Fi stack runs on the kiosk.

## Components

- The **broker** delivers messages and retains the last state per utility. It is
  external; the hub only connects to it.
- The **hub** holds every credential, calls each upstream API on a timer, keeps
  the last confirmed value, and answers taps.
- The **kiosk** subscribes, draws the tiles the hub says exist, and publishes taps
  as intents.

Inside the hub, one package per idea:

| Package             | Job                                                   |
| ------------------- | ----------------------------------------------------- |
| `domain`            | Broker, clock, ids, and the state repository. No IO.  |
| `domain/event`      | The CloudEvent envelope, type names, topics, the payload interface. |
| `domain/state`      | What is remembered per utility, and its payloads.     |
| `domain/utility`    | What a utility is, plus its settings, intents, failures, and error payloads. |
| `app`               | Heartbeat loops, config publishing, intent handling.   |
| `factory`           | The YAML file and the table of utility types.          |
| `adapters/mqttbroker` | The broker, over Paho MQTT.                          |
| `adapters/weather`    | The weather utility, backed by Open-Meteo.           |
| `adapters/memstate`   | Last value and last failure, in memory.              |
| `config`, `logging`   | Environment settings and the logger.                 |

`domain` has no IO and no dependency outside the standard library. `app` depends
on interfaces, never on an adapter. Only `cmd/hub` builds adapters and hands them
to `app`, and a test fails if that rule breaks.

## How they fit together

Each registered utility gets its own loop. A loop republishes on its `interval`,
and calls upstream only when its `poll` is due. Weather polls every ten minutes
and republishes every thirty seconds, so the value reaches the kiosk often while
the API is called rarely.

Every publish is a CloudEvent. State goes to a retained per-utility topic; errors
go to a non-retained event topic; `config` goes to a retained topic and lists the
utilities that exist, in draw order. A kiosk draws a tile per config entry and
hides anything else.

Taps arrive as intents. The hub decodes one, checks that the utility exists, and
hands it to that utility. However it ends, the intent gets an answer: a state
event, a refusal, or a failure. Silence is never an outcome, because the kiosk
cannot tell silence from a dead hub.

## Constraints that shaped it

- A utility that fails keeps its last good value. The heartbeat publishes errors
  instead, so a broken tile does not go blank.
- Failure classification is per utility. `retryable` is decided by the code that
  called the service, because what heals itself is a property of the service.
- The CloudEvent type prefix is a constant. Two ends that disagree about the
  protocol cannot talk, so it is not a setting.
- The hub fans out one publish per kiosk. MQTT wildcards work on subscribe, not
  publish, so the hub has to know every kiosk id.

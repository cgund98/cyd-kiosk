# Hub structure

The hub is one Go module in `hub/`. The module path is
`github.com/cgund98/cyd-kiosk/hub`. Why it is shaped this way is
[Hub architecture](../../concepts/hub-architecture.md); this page states where
things are.

## Tree

```text
hub/
├── cmd/hub/main.go         the only file that builds adapters
├── config.example.yaml     copy to config.yaml; gitignored, holds the broker password
├── .env.example            CONFIG_FILE and the broker password, for dotenvx
├── .golangci.yml
├── go.mod
└── internal/
    ├── domain/             interfaces and the types they mention. No IO, no logger
    │   ├── broker.go       Message, Handler, Broker
    │   ├── clock.go        Clock
    │   ├── ids.go          IDSource
    │   ├── repository.go   StateRepository
    │   ├── event/          the CloudEvent envelope, types, topics, Payload
    │   ├── state/          Record, Failure, the config payload
    │   └── utility/        Utility, Settings, Intent, Failure, error payloads
    ├── app/                the use-case layer
    │   ├── hub.go          Hub, Register, Run, Params
    │   ├── heartbeat.go    one loop per utility, poll and republish
    │   ├── intent.go       dispatch, workers, refusal
    │   ├── publisher.go    state and error envelopes onto the broker
    │   └── config.go       the enabled-utilities event
    ├── factory/            the YAML file and the table of utility types
    ├── config/             environment only: CONFIG_FILE
    ├── observability/logging/
    ├── adapters/
    │   ├── mqttbroker/     Broker over Paho, resubscribe on connect
    │   ├── memstate/       StateRepository in memory
    │   ├── weather/        the weather utility over Open-Meteo
    │   ├── systemclock/    Clock
    │   └── uuidsource/     IDSource
    ├── testsupport/        fakes: broker, clock, ids, payload, utility
    └── imports_test.go     the tree-shape check
```

## Import rules

`hub/internal/imports_test.go` runs `go list -deps` on each package and fails when
a rule breaks:

| Package                  | May import                                              |
| ------------------------ | ------------------------------------------------------- |
| `internal/domain`        | Anything. It is the vocabulary.                          |
| `internal/domain/event`  | The standard library, and nothing outside `internal/domain` |
| `internal/domain/state`  | Same                                                     |
| `internal/domain/utility`| Same                                                     |
| `internal/app`           | No package under `internal/adapters/`                    |
| `internal/factory`       | No package under `internal/adapters/`                    |

Two rules follow from the table and are worth saying out loud. A `domain`
subpackage may not import `internal/domain` back, because a subpackage that needs
the root is a cycle waiting to happen. And only `cmd/hub` names a real adapter,
which is what lets `app` be tested against `testsupport` with no socket.

## Where a change goes

| Change                       | Files                                                          |
| ---------------------------- | -------------------------------------------------------------- |
| A new utility                | `adapters/<name>/`, a registration in `cmd/hub/main.go`, and a case in the config docs |
| A new state payload          | `adapters/<name>/events.go`, `DetailType()` returns the type    |
| A new adapter for an existing interface | `adapters/<name>/`, wired in `cmd/hub/main.go`         |
| A change to the envelope     | `domain/event/envelope.go`, then [Events](../events.md) and the fixtures |
| A change to how a loop ticks | `app/heartbeat.go`                                             |
| A change to intent handling  | `app/intent.go`                                                |
| A new setting                | `factory/config.go` and `config/config.go`, then [Configuration](../configuration.md) |

## The interfaces

Four, all in `domain`, and each exists so one thing can be swapped in a test:

```go
type Broker interface {
	Publish(ctx context.Context, m Message) error
	Subscribe(ctx context.Context, filter string, qos byte, h Handler) error
	Close() error
}

type StateRepository interface {
	Set(rec state.Record)
	SetFailure(f state.Failure)
	Get(utility string) (state.Record, bool)
	Failure(utility string) (state.Failure, bool)
}

type Clock interface {
	Now() time.Time
	After(d time.Duration) <-chan time.Time
}

type IDSource interface{ NewID() string }
```

`Clock.After` returns a channel rather than a timer, which is what lets
`testsupport.Clock` drive a heartbeat without a sleep.

## What the hub remembers

Two values per utility, both in the `StateRepository`:

| Type             | Holds                                                                |
| ---------------- | -------------------------------------------------------------------- |
| `state.Record`   | The last confirmed payload and when it was verified.                  |
| `state.Failure`  | The last error: code, message, whether it was a refusal, whether it is retryable, and when. |

`Set` clears the failure; `SetFailure` leaves the record alone. That pair is what
makes a broken utility keep showing its last good value.

## Tests

| Command                | What it runs                                                        |
| ---------------------- | ------------------------------------------------------------------- |
| `make hub-test`        | `go test -race ./...`, including `imports_test.go`                    |
| `make hub-integration` | The broker adapter against a real Mosquitto from `docker-compose.yaml` |

`internal/testsupport` holds the fakes: `Broker` records publishes and delivers
messages on demand, `Clock` is set and advanced by the test, `IDs` counts,
`Payload` is a fixed state payload, and `Utility` scripts a refresh and a list of
intent results. Everything under `internal/app` is tested through those, so only
the broker adapter needs a socket.

## Adding a utility

1. `domain/utility` already has the seam: `Name()`, `Defaults()`,
   `Refresh(ctx)`, `HandleIntent(ctx, in)`. Implement it in `adapters/<name>/`.
2. Give the adapter an `events.go` with a payload whose `DetailType()` is
   `cyd-desk.v1.state.<name>`.
3. Add `FromOptions([]byte, ...)` beside the adapter so the factory can build it.
4. Register the type in `cmd/hub/main.go` as a `factory.Registration`.
5. Add a YAML entry to `config.example.yaml`, a fixture under `fixtures/events/`,
   a row in [Events](../events.md), and a how-to guide under `docs/how-to/`.

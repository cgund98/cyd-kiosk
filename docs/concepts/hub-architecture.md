# Hub architecture

The hub is one Go module in `hub/`. It holds the credentials, does every outbound
call, and publishes the results for the kiosks. What the kiosks see is in
[Architecture](architecture.md). Where each package sits, and which imports are
allowed, is [Hub structure](../reference/hub/structure.md).

## One goroutine per utility

Each registered utility gets its own loop. The loop republishes on its `interval`
and calls upstream only when its `poll` is due, so weather can reach the kiosk every
thirty seconds while Open-Meteo is asked every ten minutes.

Two cadences rather than one because they answer different questions. `interval` is
how often the kiosk needs to hear something, which is what makes silence mean
"broken". `poll` is how often the value can possibly change, which is what the
upstream service charges for. Setting them equal would either hammer the API or
leave a tile quiet long enough to look dead.

The loops share no mutable state except through the state repository, so a slow
upstream call cannot block a tap. `app/refresh` holds no lock across the call, and
each unit's publish path takes its own lock so that publish order matches store
order.

## State is shared, so it fans out

A state event goes to every kiosk on every heartbeat, whether or not that kiosk
asked. There is no per-kiosk subscription to track and no chance of one kiosk
missing a value because it was not listening at the moment it changed.

A republish reuses the stored value and recomputes its age, so a value that has not
changed is still honest about how old it is. That is why `age` is an envelope
attribute rather than a payload field: it belongs to the message, not the value.

## A failure keeps the last good value

The loop publishes an error event instead of overwriting state. A broken tile
therefore keeps showing its old value with a warning, rather than going blank.
`Set` clears the failure and `SetFailure` leaves the record alone, and that pair is
the whole mechanism.

Classification is per utility. The adapter decides whether a failure is `retryable`,
because whether a service heals itself is a property of that service: a calendar
with a revoked token and a calendar whose server returned 503 fail at the same call
and need different things from whoever reads the screen. `app` carries the answer
and never invents one. A utility with no basis for the distinction sets `false`,
which shows an overlay until somebody closes it. A wrong `true` hides a real
problem, so the safe default is the option that annoys.

## Why the factory is not an adapter

`factory` reads the YAML and builds utilities, and it imports no adapter. The table
of types lives in `cmd/hub`, which passes registrations in. That inversion is what
keeps the config format testable without a network, and it is why a new utility is
a registration in `cmd/hub/main.go` rather than an import buried in the file
parser.

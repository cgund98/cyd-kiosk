# Components

Part of [proposal 0001](proposal.md). The pieces of the system and what
each is responsible for.

## The three pieces

| Piece  | Language and tooling        | Responsibility                                                        |
| ------ | --------------------------- | --------------------------------------------------------------------- |
| Hub    | Go                          | Holds credentials, calls upstream APIs, keeps current state, publishes events, handles intents |
| Broker | MQTT 3.1.1 or 5.0           | Delivers events and intents, retains last state per utility           |
| Kiosk  | C++ via PlatformIO, Arduino | Joins Wi-Fi and the broker, renders current state, publishes taps      |

The hub is one process with one goroutine per utility. A utility is a small
interface: `Start(ctx)`, `Refresh(ctx)`, and a handler for intents. The calendar
and Home Assistant are the first two. Nothing in the hub knows what a screen
looks like.

The kiosk is split the same way: a network layer that owns the MQTT client and
its reconnect loop, a state store keyed by utility, and a view layer that
redraws one utility at a time. The view layer never blocks the network layer.


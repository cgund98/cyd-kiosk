# Show the weather

You will end up with a tile showing current conditions and today's high and low.

## Add the entry

```yaml
utilities:
  - type: weather
    name: weather
    title: Bristol
    options:
      latitude: 51.4545
      longitude: -2.5879
```

`title` is what the tile draws. The coordinates are required and are checked
against valid ranges at startup.

## Pick the cadence

The defaults suit most installs:

- `poll: 10m` calls Open-Meteo every ten minutes. The models change hourly at
  best, so faster polling spends calls for nothing.
- `interval: 30s` republishes the last value on the heartbeat.
- `staleness: 30m` marks the tile stale after three missed polls.

Keep `staleness` longer than `poll`, or the tile is stale between every poll.

## Check the result

The hub publishes `config` once at startup and `state` every thirty seconds on
`kiosk/<kiosk_id>/state/weather`. The first state appears after the first
successful call.

## Credit

Weather data comes from [Open-Meteo](https://open-meteo.com/) under
[CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/). If the tile displays
the data to other people, keep a visible credit somewhere in the product.

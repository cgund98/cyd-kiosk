# Show the weather

You will end up with a weather entry on the kiosk's grid, and a view behind it
showing current conditions and today's high and low.

## Add the entry

```yaml
utilities:
  - type: weather
    name: bristol
    title: Bristol
    options:
      latitude: 51.4545
      longitude: -2.5879
```

`title` is the label under the grid icon. `name` is your key for this instance, not
the adapter: `type` is `weather`, and you can name it after the place. Keeping them
distinct is what lets a second weather entry exist alongside this one.

The coordinates are required and are checked against valid ranges at startup.

## Pick the cadence

The defaults suit most installs:

- `poll: 10m` calls Open-Meteo every ten minutes. The models change hourly at
  best, so faster polling spends calls for nothing.
- `interval: 30s` republishes the last value on the heartbeat.
- `staleness: 30m` marks the entry stale after three missed polls.

Keep `staleness` longer than `poll`, or the entry is stale between every poll.

## Check the result

The value arrives in celsius. What the panel prints depends on the device's
`TEMPERATURE_UNITS`, which defaults to `imperial`: see
[Build and flash the kiosk](build-and-flash.md#temperature-units).

The hub publishes `config` once at startup and `state` every thirty seconds on
`kiosk/<kiosk_id>/state/bristol`: the segment is `name`, not `type`. The first state
appears after the first successful call.

## Credit

Weather data comes from [Open-Meteo](https://open-meteo.com/) under
[CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/). If the tile displays
the data to other people, keep a visible credit somewhere in the product.

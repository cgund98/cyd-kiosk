# Configuration

The hub takes two kinds of setting. Deployment and secrets come from the
environment. Everything about this installation, including the broker and the
list of utilities, is in one YAML file.

## Environment

| Variable      | Default       | Meaning                          |
| ------------- | ------------- | -------------------------------- |
| `CONFIG_FILE` | `config.yaml` | Path to the YAML config.         |
| `LOG_LEVEL`   | `INFO`        | `DEBUG`, `INFO`, or `WARN`.      |
| `LOG_FORMAT`  | `JSON`        | `JSON` or `PRETTY`.              |

Only these stay in the environment: the path has to be read before the file is
opened, and the logger reads its settings at startup.

## YAML file

Start from [`hub/config.example.yaml`](../../hub/config.example.yaml). The real
file is `hub/config.yaml`, which is gitignored because it holds secrets.

```yaml
broker:
  url: tcp://192.168.1.10:1883
  username: hub
  password: ${MQTT_PASSWORD}
  client_id: cyd-hub

kiosks:
  - kitchen

utilities:
  - type: weather
    name: weather
    title: Bristol
    interval: 30s
    poll: 10m
    staleness: 30m
    options:
      latitude: 51.4545
      longitude: -2.5879
```

Unknown keys are an error at every level, so a misspelt option fails startup
instead of silently defaulting.

### `broker`

| Key         | Required | Meaning                                                    |
| ----------- | -------- | ---------------------------------------------------------- |
| `url`       | yes      | `tcp`, `ssl`, `ws`, or `wss`.                               |
| `username`  | no       | Set with `password` or not at all.                          |
| `password`  | no       | Normally `${VAR}`.                                          |
| `client_id` | no       | Defaults to `cyd-hub-` plus eight random characters.         |

### `kiosks`

A list of kiosk ids. Every message is published once per id. At least one is
required, and ids match `[A-Za-z0-9_-]+`. The same string is used in the device's
own firmware config.

### `utilities`

| Key         | Required | Meaning                                              |
| ----------- | -------- | ---------------------------------------------------- |
| `type`      | yes      | The adapter. `weather` today.                         |
| `name`      | no       | The instance's key: the state topic segment and the kiosk's store key. Defaults to `type`. Must be unique. |
| `title`     | no       | The label the grid entry draws. Defaults to `name`.   |
| `interval`  | no       | Heartbeat. Defaults to the utility's own value.       |
| `poll`      | no       | Upstream call period. `0s` means every heartbeat.     |
| `staleness` | no       | Age at which the tile counts as stale.                |
| `options`   | no       | The adapter's own block.                              |

Only listed utilities run. An empty list is valid and publishes no state.

`type` and `name` do different jobs. `type` is the adapter, and the kiosk chooses a
view from it. `name` is a label you choose, so `name: bristol` with `type: weather`
is fine, and one type can appear more than once under different names:

```yaml
utilities:
  - type: weather
    name: bristol
    title: Bristol
    options: { latitude: 51.4545, longitude: -2.5879 }
  - type: weather
    name: cardiff
    title: Cardiff
    options: { latitude: 51.4816, longitude: -3.1791 }
```

Adding, removing, renaming, or reordering entries changes what the kiosk draws
without reflashing it. The hub reads this file at startup and publishes the list,
retained, then repeats it every five minutes. Restart the hub to apply an edit; the
kiosk follows within one config message, and a kiosk that reboots picks up the
retained one.

### Weather options

| Key         | Required | Meaning                                   |
| ----------- | -------- | ----------------------------------------- |
| `latitude`  | yes      | -90 to 90.                                 |
| `longitude` | yes      | -180 to 180.                               |
| `base_url`  | no       | Defaults to the public Open-Meteo endpoint. |

Defaults for weather: `poll: 10m`, `interval: 30s`, `staleness: 30m`.

## `${VAR}` expansion

`${VAR}` in the file is replaced with the environment value. An unset variable is
an error, and comment lines are left alone. This is how the broker password and
future API tokens stay out of git.

## Startup log

The hub logs one line naming the utilities and kiosks, then one line per utility
with its resolved settings and its own options:

```text
level=INFO msg="hub started" utilities=2 utility_names="[weather weather_home]" kiosks=[kitchen]
level=INFO msg="utility enabled" utility=weather title=Bristol type=weather \
  interval=30s poll=10m0s staleness=30m0s options.latitude=51.4545 options.longitude=-2.5879
```

`poll="every interval"` means the entry set `poll: 0s`. Credentials never appear:
each adapter decides which of its options are safe to print.

An empty utility list logs a warning, because a hub that publishes nothing is
usually a mistake rather than an intent.

## Precedence

A duration missing from an entry falls back to the utility's own default. Values
in the file always win when present, including an explicit `poll: 0s`.

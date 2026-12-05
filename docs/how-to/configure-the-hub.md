# Configure the hub

You will end up with a hub that connects to your broker and runs the utilities
you choose.

## Write the file

Copy the example and edit it:

```sh
cd hub
cp config.example.yaml config.yaml
```

Set `broker.url` and the kiosk ids. Every kiosk id must match the id in that
device's firmware config.

## Keep secrets out of the file

Put the broker password in the environment and reference it:

```yaml
broker:
  password: ${MQTT_PASSWORD}
```

An unset variable stops startup with a message naming it, rather than connecting
with an empty password.

## Choose the utilities

Add an entry for each utility you want. Remove the ones you do not. A utility that
is not in the list does not run, and its tile does not appear.

## Run it

There is a broker in `docker-compose.yaml` for local use:

```sh
docker compose up -d mosquitto
make hub-run
```

It allows anonymous access and keeps retained messages on a volume, which is what
the hub relies on. Do not expose it.

## Check the result

The hub logs one line at startup naming the utility and kiosk counts. To watch
what it publishes, subscribe to `kiosk/<id>/#` with any MQTT client and look for
`config` and `state`.

## When startup rejects the file

The error names the key. Common ones:

- `broker.url: required`: the `broker` block or `url` is missing.
- `kiosks: at least one kiosk id is required`: add an id.
- `unknown type "..."`: the `type` is not registered; the error lists the ones
  that are.
- `environment variable MQTT_PASSWORD is not set`: export it or change the
  reference.

# cyd-kiosk

A simple kiosk application for a CYD (Cheap Yellow Display). It shows a short
list of glanceable utilities on an always-on screen: a calendar, Home Assistant
controls, and others you choose. It targets a dedicated cheap display, not a
general purpose computer.

The system is a Go hub in `hub/` and a kiosk that does not exist yet. The hub
holds every credential, calls the upstream APIs, and publishes state as
CloudEvents over MQTT. Weather is the first utility built.

```sh
docker compose up -d mosquitto        # a local broker for development
cd hub
cp config.example.yaml config.yaml    # edit broker, kiosks, utilities
make hub-run                          # from the repo root
```

`make hub-test` runs the unit tests. `make hub-integration` runs the MQTT test
against the compose broker.

## Docs

The docs are an mdBook in `docs/`, split by what each page is for.

- **[Tutorials](docs/tutorials/first-run.md)** — learn by doing, from a blank
  device to a working kiosk.
- **[How-to guides](docs/how-to/configure-the-hub.md)** — finish one task.
- **[Reference](docs/reference/configuration.md)** — settings and defaults.
- **[Concepts](docs/concepts/scope.md)** — what the kiosk is for, how it
  works, and why.

Read them in a browser with `make docs-serve`, or build static pages with
`make docs`. The entry point is `docs/index.md`.

Point-in-time proposals, not part of the book, live in
[`docs/proposals/`](docs/proposals/README.md).

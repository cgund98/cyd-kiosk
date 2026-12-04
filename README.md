# cyd-kiosk

A simple kiosk application for a CYD (Cheap Yellow Display). It shows a short
list of glanceable utilities on an always-on screen: a calendar, Home Assistant
controls, and others you choose. It targets a dedicated cheap display, not a
general purpose computer.

TODO: build and run instructions once the code exists.

## Docs

The docs are an mdBook in `docs/`, split by what each page is for.

- **[Tutorials](docs/tutorials/first-run.md)** — learn by doing, from a blank
  device to a working kiosk.
- **[How-to guides](docs/how-to/configure-the-device.md)** — finish one task.
- **[Reference](docs/reference/configuration.md)** — settings and defaults.
- **[Concepts](docs/concepts/scope.md)** — what the kiosk is for, how it
  works, and why.

Read them in a browser with `make docs-serve`, or build static pages with
`make docs`. The entry point is `docs/index.md`.

Point-in-time proposals, not part of the book, live in
[`docs/proposals/`](docs/proposals/README.md).

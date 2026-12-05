# Fixtures

Example payloads, one per message type, checked in so the hub tests and the kiosk
native tests parse the same bytes. A rename that breaks one end fails in CI rather
than on the shelf.

`events/` is the wire format: every message the hub publishes or accepts.
`weather/` holds captured Open-Meteo responses, used only by the weather adapter
tests. The kiosk never reads those.

Payloads are defined twice by hand, in Go and in C++, and the fixtures are what
keeps the two honest.

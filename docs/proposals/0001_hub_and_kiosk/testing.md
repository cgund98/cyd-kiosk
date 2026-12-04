# Testing

Part of [proposal 0001](proposal.md). How the payload layer is tested on a
host, given the firmware targets an ESP32.

## The payload layer

The fixtures need something to run in. PlatformIO already has the mechanism: a
`native` environment built for the desktop, run by `pio test -e native`, using
the Unity framework that comes with PlatformIO.

```ini
[env:native]
platform = native
test_build_src = yes
build_src_filter = +<payload/>
```

The details are plumbing, but one of them is a design constraint. `build_src_filter`
includes only the payload directory, so that directory has to compile without
Arduino headers: no `String`, no `millis()`, no `WiFi`. That is worth arranging
rather than working around, because it pushes the kiosk's fiddly logic into pure
functions.

The three places this bites:

- **Time is a parameter, not a call.** `millis()` cannot appear in host-compiled
  code, so staleness and deadline logic take `uint32_t now_ms` as an argument. The
  host test passes whatever it likes and asserts on the boundary.
- **Strings are `std::string` or `const char*` in that layer**, converted to
  Arduino types at the edge.
- **No globals for state.** The kiosk's per-utility status and pending-intent
  table become structs passed in and out.

The payoff is that the hardest parts of the firmware, the age arithmetic across
`millis()` wrap and the pending-intent expiry, run on a laptop in milliseconds
instead of on a device that has to be watched.

Fixtures live in one directory at the repo root and are read by both suites. The
Go tests load them directly; the native tests read them with `<fstream>`, which
is fine because the host is not the target. CI installs PlatformIO, runs
`pio test -e native`, and runs `go test ./...`.

Two caveats. The native build compiles with the host compiler, so clang locally
and g++ in CI can disagree; pin the C++ standard and enable warnings as errors to
keep them honest. And the native build proves the parser, not the device: it
cannot show that the payload fits in RAM or that ArduinoJson behaves the same on
the ESP32. Compiling the firmware for the target in CI covers the second part.


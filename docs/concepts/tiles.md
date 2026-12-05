# Tiles

The kiosk draws one entry per utility in the config message, and one full-screen
view behind each entry. Two messages decide what they look like, and they answer
different questions.

## What exists, and what it shows

`kiosk/<kiosk_id>/config` says which utilities exist and in what order. It is
published on start, retained, and repeated every five minutes. The hub can only
change it by restarting, so the repeat is for a broker with retain off.

`kiosk/<kiosk_id>/state/<utility>` says what one utility shows. It carries the
value and an `age` in milliseconds, which is how the kiosk knows whether the value
is old without having a clock.

Config is authoritative about existence. State is authoritative about values.

## The two levels

The grid is the root: one icon and one label per config entry, like a phone's home
screen. It answers what is available without opening anything. A tap opens that
utility's view, which fills the screen and holds whatever that type needs, such as
a list of events or a set of controls.

Every utility view has a title bar with a back icon button in the top-right corner,
drawn by the frame rather than by the utility, so no view can lack a way out. The
frame is `ui/utility_view.cpp`; the body for a type is a file in `ui/views/`.
[Kiosk UI](../reference/kiosk/ui.md) lists the screens and every transition between
them.

The grid and the views read the same record, so a stale value shows on the grid
before the view is opened.

## The rules that follow

- Draw an entry per config entry, in array order. File order in the YAML is screen
  order.
- Hide a utility that is not in the config, even when a retained state message
  exists for it. A utility removed from the file leaves its last state on the
  broker, and hiding it on the kiosk is what stops it reappearing.
- Take staleness from config, not from firmware settings. One threshold per
  utility, from one source.
- A state can arrive before config, because the broker replays retained messages
  in its own order. Hold a state that has no tile yet and draw it when config
  names it.
- A utility whose `type` the firmware has no view for is skipped, not drawn as an
  empty screen. The config decoder drops it, so an older kiosk shows fewer entries.
  `name` is only a label, which is why one type can run twice and why renaming an
  entry is a hub-only change.
- Decode a state by the entry's `type`, not by the name in its topic. The name
  identifies the entry; only the type says what the payload looks like. Two weather
  entries keep separate values because each has its own topic, and both are decoded
  by the same weather decoder.

## Why a separate message

A state topic per utility could not say which utilities exist: a topic only tells
you about its own value. Without a list, the kiosk would need its own copy of the
layout, and adding a utility would mean editing the file and reflashing the
device.

One small message fixes that, and it is cheaper than a discovery protocol.

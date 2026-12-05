# Tiles

The kiosk draws one tile per utility. Two messages decide what a tile looks like,
and they answer different questions.

## What exists, and what it shows

`kiosk/<kiosk_id>/config` says which utilities exist and in what order. It is
published on start, retained, and repeated every five minutes. The hub can only
change it by restarting, so the repeat is for a broker with retain off.

`kiosk/<kiosk_id>/state/<utility>` says what one tile shows. It carries the value
and an `age` in milliseconds, which is how the kiosk knows whether the value is
old without having a clock.

Config is authoritative about existence. State is authoritative about values.

## The rules that follow

- Draw a tile per config entry, in array order. File order in the YAML is screen
  order.
- Hide a utility that is not in the config, even when a retained state message
  exists for it. A utility removed from the file leaves its last state on the
  broker, and hiding it on the kiosk is what stops it reappearing.
- Take staleness from config, not from firmware settings. One threshold per
  utility, from one source.
- A state can arrive before config, because the broker replays retained messages
  in its own order. Hold a state that has no tile yet and draw it when config
  names it.

## Why a separate message

A state topic per utility could not say which utilities exist: a topic only tells
you about its own value. Without a list, the kiosk would need its own copy of the
layout, and adding a utility would mean editing the file and reflashing the
device.

One small message fixes that, and it is cheaper than a discovery protocol.

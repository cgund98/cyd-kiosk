# Architecture

The system is a hub, a kiosk, and an MQTT broker between them. The hub is a Go
program in `hub/`. The kiosk is C++ on a CYD in `kiosk/`.

One rule decides what goes where: anything that needs a secret, a retry, or more
than a few kilobytes of buffering runs on the hub. Anything that needs the panel,
the touch controller, or the Wi-Fi stack runs on the kiosk.

## The three parts

- The **broker** delivers messages and retains the last state per utility. It is
  external; the hub only connects to it.
- The **hub** holds every credential, calls each upstream API on a timer, keeps
  the last confirmed value, and answers taps.
- The **kiosk** subscribes, draws the tiles the hub says exist, and publishes taps
  as intents.

## What crosses the link

Four kinds of message travel over MQTT. [Events](../reference/events.md) states
the envelope, types, and topics. The shape of the traffic is here.

- **Config**, hub to kiosk, retained: which utilities exist and in what order.
  A kiosk draws a tile per entry and hides anything else.
- **State**, hub to kiosk, retained, one topic per utility: the value and its
  age in milliseconds.
- **Errors**, hub to kiosk, not retained: a refusal or a failure, answering a
  tap. Errors are not state, so a restart does not replay them.
- **Intents**, kiosk to hub: a tap, in the vocabulary of the utility it belongs
  to.

Every publish is a CloudEvent with the same envelope. The type prefix is a
constant in the code, not a setting, because two ends that disagree about the
protocol cannot talk.

## Boundaries the split depends on

- The kiosk holds no credentials and no upstream URLs. It never calls an API
  directly, so a lost device leaks nothing.
- The kiosk has no clock. The hub puts an age on every state event, and the kiosk
  compares that against a threshold the hub also sends.
- The kiosk keeps no layout. Config is authoritative about which utilities exist;
  a retained state for a removed utility is ignored.
- Silence is never an outcome. However an intent ends, the hub answers it, with
  state, a refusal, or a failure. The kiosk cannot tell a silent hub from a dead
  one.
- The hub fans out one publish per kiosk. MQTT wildcards work on subscribe, not
  publish, so the hub has to know every kiosk id.

This page covers the seam. How each side is built behind it is
[Hub architecture](hub-architecture.md) and [Kiosk architecture](kiosk-architecture.md).

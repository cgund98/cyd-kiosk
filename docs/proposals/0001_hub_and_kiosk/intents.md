# Intents

Part of [proposal 0001](proposal.md). The kiosk-to-hub direction: what an
intent is, when it counts as failed, and what the kiosk waits for.

## What an intent is

An intent is the kiosk asking the hub to change something upstream. It is a
request, not a report: the kiosk publishes "turn on the kitchen light" and the
hub decides whether that is possible before any API is called. The hub then
publishes the resulting state event, which is what the kiosk draws.

The shape keeps the kiosk dumb. It needs no knowledge of entity ids, service
names, or which API a tile maps to. It publishes a utility name, a target, and a
verb; the hub owns the translation.

Intents use one topic per kiosk rather than one per utility, because the
envelope already names the utility and the hub has to demultiplex anyway. State
is per utility because a subscriber wants the last value for one tile without
parsing the rest.

### Intents are not optimistic

The kiosk does not redraw on a tap. It publishes the intent, marks the control
busy, and waits for the state event that follows. Only a state event changes what
is drawn.

This costs snappiness. A tap on a light toggle does nothing visible until the
hub has called Home Assistant and the state event has made the round trip, which
on a slow broker is a visible pause. It buys one thing worth more: what the
screen shows is always something the hub said, so the display cannot disagree
with the truth. Optimistic drawing has a failure mode where the local guess and
the upstream value diverge, and the kiosk has no way to know which is right.

The busy marker is what makes the pause readable. Without it the interface just
looks broken.

It clears on any outcome, and there are only three: a state event, an error
event, or the deadline passing. The deadline is the one duration in the design:
the kiosk records the time when it publishes the intent, and if neither reply
has arrived after that much time, it treats the intent as failed. The busy
marker has no timer of its own.

The deadline is 5000 ms, a compile-time constant in the firmware, not a config
key. Five seconds is long enough to cover a slow Home Assistant call and short
enough that a dead control recovers while the user is still looking at it. It is
a starting value, chosen before there is any measurement behind it, so expect to
change it once real round trips are timed.

The deadline is measured as elapsed milliseconds from the publish, not against
the wall clock. The kiosk has no reliable time source, and an NTP correction
mid-wait would otherwise snap a pending control to failed. On Arduino this means
subtracting two `millis()` values and comparing, which is correct across the
counter's wrap.

**The deadline is tracked per intent, not per utility.** Each pending intent
carries its own publish time and its own `id`. The kiosk keeps a small table of
pending intents and, on every pass of its loop, expires the ones past the
deadline.

Per utility would be simpler and wrong. Two taps on different controls of the
same utility within a second would share one timer, so the first to expire would
clear the second's marker while its own reply is still in flight. A utility with
one control hides the bug, which is why it is worth writing down now rather than
after the second utility lands.

Pending intents are matched replies on `correlationid`, and an `id` is removed
from the table when the first of its three outcomes arrives. A reply naming an
`id` that is no longer pending is dropped: it is either a late answer or a
duplicate, and acting on it would clear a newer tap's marker.

The table is a handful of entries at most, since a person can only tap so fast.
If it would need a hard limit, something else is wrong.

**Every pending intent is treated as a timeout when the link drops.** A reconnect
clears the table: each entry takes the timeout outcome, with the same overlay any
other timeout raises. The kiosk keeps no memory of those intents, so it does not
recognise a late reply after the link returns and shows nothing extra when one
arrives.

That is the only choice that stays honest. The reply to an intent published before
the drop may have been in flight, may have been lost, or may never have been sent,
and the kiosk has no way to tell. Claiming the change happened would be a guess;
claiming it failed would be a different guess. Saying the tap timed out is the
only statement that is true in every case.

The cost is a false timeout for a tap that worked. The user sees a timeout, taps
again, and the second tap is a no-op because the entity is already in the state
they wanted. That is a better failure than an automatic retry, which would toggle
a light off and back on for someone who tapped once.

### Intent outcomes

Every intent ends in exactly one of three ways. In all three, that intent's busy
marker clears and other pending intents are untouched. The three differ in what
the kiosk says afterwards: a state event says nothing, and the other two raise an
overlay. See [Where errors and failures appear](state.md#where-errors-and-failures-appear).

- **State event.** The hub made the change and published the new state. This is
  the only outcome that redraws a tile.
- **Error event.** The hub refused the intent, or the upstream call failed. It
  publishes `<domain>.error.refused` or `<domain>.error.failed` on
  `kiosk/<kiosk_id>/event`, with the original intent's `id` in a `correlationid`
  extension. Not retained, because an error outlives its usefulness the moment the
  tap has timed out, and a retained one would greet a reconnecting kiosk with a
  message about something it has already forgotten.
- **Silence.** Neither reply arrives before the deadline. The kiosk shows a
  timeout error.

Silence being an error is deliberate. A kiosk that waits forever cannot tell a
dropped message from a slow API, and the failure mode is a control that never
recovers. A deadline turns an unknown into a known, and the user can tap again.

A refusal and a broken upstream both arrive as error events, so the envelope has
to say which it is. The `type` separates them: `<domain>.error.refused` for an
intent the hub would not accept, and `<domain>.error.failed` for an intent it
accepted and could not carry out. They are not the same message with different
words, and the kiosk may word them very differently.

The corollary is that the hub must answer every intent it accepts, including the
ones it rejects as malformed. A hub that quietly drops a message with a bad
payload produces the same timeout as a broken network.

Because an error can arrive after the kiosk has given up, the kiosk matches on
`correlationid` and drops errors for intents it is no longer waiting on. That
mostly happens on a slow reply, or after a reconnect has already written the whole
table off as timed out.


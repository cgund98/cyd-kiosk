#pragma once

#include <cstdint>

#include "domain/limits.h"

namespace domain {

constexpr uint8_t kMaxIntents = 8;

// kIntentTimeoutMs is the deadline a tap gets. The hub bounds its own handler at
// 15 s, so a reply after 5 s is one the kiosk has already written off.
constexpr uint32_t kIntentTimeoutMs = 5000;

constexpr size_t kIntentIdSize = 12;

// IntentRequest is a tap, before it has an id.
struct IntentRequest {
  char utility[kNameSize];
  char target[kTargetSize];
  char verb[kVerbSize];
};

// PendingIntent is a tap waiting for an answer.
struct PendingIntent {
  bool active;
  char id[kIntentIdSize];
  char utility[kNameSize];
  char target[kTargetSize];
  char verb[kVerbSize];
  uint32_t deadlineMs;
};

// Intents is the table of taps in flight. It holds no transport and no view: it
// decides what is still waiting, and the caller publishes what it produces.
class Intents {
 public:
  Intents();

  void reset();

  // begin claims a slot and writes the new intent, including its id, into out.
  // It returns false when the table is full, which the caller turns into a refusal
  // on screen rather than a message.
  bool begin(const IntentRequest& request, uint32_t nowMs, PendingIntent& out);

  // resolve finds the intent an answer names and clears it.
  bool resolve(const char* id, uint32_t nowMs, PendingIntent& out);

  // resolveUtility clears the oldest intent for a utility. The hub echoes the
  // intent id, but a state event is a valid answer even when it does not.
  bool resolveUtility(const char* utility, uint32_t nowMs, PendingIntent& out);

  // expireOne clears and returns the oldest deadline that has passed.
  bool expireOne(uint32_t nowMs, PendingIntent& out);

  bool busy(const char* utility) const;
  uint8_t count() const;

 private:
  PendingIntent items_[kMaxIntents];
  uint32_t nextId_;
};

}  // namespace domain

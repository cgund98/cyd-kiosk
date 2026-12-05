#pragma once

#include <cstdint>

#include "domain/limits.h"
#include "domain/value.h"

namespace domain {

// Failure is one thing that went wrong, either for a utility or for an intent.
// There is no timestamp: the store applies a failure and a state in arrival order,
// and the later one wins, so a clock would add nothing a reader could check.
struct Failure {
  bool present;
  bool retryable;
  char code[kCodeSize];
  char message[kMessageSize];
};

// ConfigEntry is one tile, in screen order.
struct ConfigEntry {
  char name[kNameSize];
  char title[kTitleSize];
  uint32_t stalenessMs;
  ValueKind kind;
};

// Config is the enabled-utilities message, decoded.
struct Config {
  uint8_t count;
  ConfigEntry entries[kMaxTiles];
};

// EventKind is the kind of a decoded inbound message.
enum class EventKind : uint8_t { unknown = 0, state, failed, refused };

// Event is one decoded inbound message. wire/ produces it and domain/ consumes it,
// so it carries no JSON and no topic.
struct Event {
  EventKind kind;
  char utility[kNameSize];
  char correlationId[kCorrelationIdSize];
  uint32_t ageMs;
  Value value;
  Failure failure;
};

}  // namespace domain

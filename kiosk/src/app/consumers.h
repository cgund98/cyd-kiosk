#pragma once

#include <cstdint>

#include "domain/intent.h"
#include "domain/overlay.h"
#include "domain/store.h"
#include "ports/transport.h"

namespace app {

// Outcome is what a consumer did with a message.
enum class Outcome : uint8_t { applied = 0, ignored = 1, malformed = 2 };

// Context is everything a consumer may touch. No transport and no view: a consumer
// turns a message into store changes, and nothing else.
struct Context {
  domain::Store& store;
  domain::Intents& intents;
  domain::Overlays& overlays;
  uint32_t nowMs;
};

// consumeState applies a state message for the utility named in its topic.
Outcome consumeState(const ports::Message& message, const char* utility, Context& context);

// consumeEvent applies an error event: it answers an intent, or reports a utility
// the hub could not refresh.
Outcome consumeEvent(const ports::Message& message, Context& context);

// consumeConfig rebuilds the tile table.
Outcome consumeConfig(const ports::Message& message, Context& context);

}  // namespace app

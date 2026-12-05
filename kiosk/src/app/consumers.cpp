#include "app/consumers.h"

#include <cstring>

#include "domain/text.h"
#include "wire/decode.h"
#include "wire/envelope.h"
#include "wire/registry.h"

namespace app {
namespace {

// Overlay wording lives here, not in domain/: the store knows what is true, and
// this file decides how to say it.
void pushOverlay(domain::Overlays& overlays, domain::OverlayKind kind, const char* utility,
                 const char* title, const char* body, bool autoCloses) {
  domain::Overlay overlay{};
  overlay.kind = kind;
  domain::copyText(overlay.utility, utility == nullptr ? "" : utility);
  domain::copyText(overlay.title, title);
  domain::copyText(overlay.body, body);
  overlay.autoCloses = autoCloses;
  overlays.push(overlay);
}

const char* bodyOr(const char* message, const char* fallback) {
  return (message != nullptr && message[0] != '\0') ? message : fallback;
}

}  // namespace

Outcome consumeState(const ports::Message& message, const char* utility, Context& context) {
  wire::Envelope envelope;
  if (!wire::parseEnvelope(message.payload, envelope) || envelope.kind != wire::TypeKind::state) {
    return Outcome::malformed;
  }

  // The topic is the address, so it wins over the type. A state whose type names a
  // different utility than its topic is a message the hub should not send, and the
  // topic is what the subscription matched.
  const char* name = utility;
  if (name == nullptr || name[0] == '\0') {
    name = envelope.utility;
  }

  // The decoder comes from the entry's kind, not from the name. A name is a label
  // the user chose, so "seattleweather" says nothing about the payload shape; the
  // config message said this entry is a weather one.
  //
  // Before config names the utility there is no record to ask, so the envelope's
  // type segment is used instead. For a state event that segment is the adapter
  // type, which is exactly the lookup the registry wants.
  domain::ValueKind kind = context.store.kindOf(name);
  const wire::Entry* entry = kind == domain::ValueKind::none ? wire::find(envelope.utility)
                                                             : wire::forKind(kind);
  if (entry == nullptr) {
    return Outcome::ignored;
  }

  domain::Value value;
  if (!entry->decode(envelope.data, value)) {
    return Outcome::malformed;
  }
  value.kind = entry->kind;

  // A state event is a valid answer to a tap even when it does not echo the intent
  // id, so both lookups are tried.
  domain::PendingIntent answered;
  bool resolved = false;
  if (envelope.hasCorrelation) {
    resolved = context.intents.resolve(envelope.correlationId, context.nowMs, answered);
  }
  if (!resolved) {
    resolved = context.intents.resolveUtility(name, context.nowMs, answered);
  }
  if (resolved) {
    context.store.setBusy(answered.utility, false);
  }

  // The state event is the thing that proves a retryable failure is over. An
  // unattributed failure is cleared by any state event, because a hub that is
  // publishing again is the only evidence there is.
  context.overlays.clearRetryable(name);
  context.overlays.clearRetryable("");

  context.store.applyState(name, value, envelope.hasAge ? envelope.ageMs : 0, context.nowMs);
  return Outcome::applied;
}

Outcome consumeEvent(const ports::Message& message, Context& context) {
  wire::Envelope envelope;
  if (!wire::parseEnvelope(message.payload, envelope)) {
    return Outcome::malformed;
  }
  if (envelope.kind != wire::TypeKind::failed && envelope.kind != wire::TypeKind::refused) {
    return Outcome::ignored;
  }

  domain::Failure failure;
  char named[domain::kNameSize];
  named[0] = '\0';
  if (!wire::decodeFailure(envelope.data, failure, named, sizeof(named))) {
    return Outcome::malformed;
  }

  // An answer to a tap names it by correlation id.
  if (envelope.hasCorrelation) {
    domain::PendingIntent answered;
    if (context.intents.resolve(envelope.correlationId, context.nowMs, answered)) {
      context.store.setBusy(answered.utility, false);
      const bool refused = envelope.kind == wire::TypeKind::refused;
      pushOverlay(context.overlays,
                  refused ? domain::OverlayKind::refused : domain::OverlayKind::failed,
                  answered.utility, refused ? "Not accepted" : "Could not do that",
                  bodyOr(failure.message, failure.code),
                  !refused && failure.retryable);
      return Outcome::applied;
    }
    // A reply to something already timed out is dropped, not shown.
    return Outcome::ignored;
  }

  // A heartbeat failure. The hub sends no utility on these today, so most of them
  // cannot be attributed to a tile and are reported once, on screen, without
  // marking any tile failed. Staleness is what marks a tile, and it needs no help.
  const char* utility = named[0] != '\0' ? named : nullptr;
  if (utility != nullptr) {
    const int index = context.store.indexOf(utility);
    if (index < 0) {
      // The hub runs a utility this kiosk does not draw. Its failures are none of
      // this screen's business, and an overlay for an invisible tile would be noise.
      return Outcome::ignored;
    }

    const domain::Status before =
        context.store.statusOf(static_cast<uint8_t>(index), context.nowMs);
    context.store.applyFailure(utility, failure, context.nowMs);
    if (before != domain::Status::failed) {
      pushOverlay(context.overlays, domain::OverlayKind::failed, utility, "Service problem",
                  bodyOr(failure.message, failure.code), failure.retryable);
    }
    return Outcome::applied;
  }

  const char* body = bodyOr(failure.message, failure.code);
  if (!context.overlays.has(domain::OverlayKind::failed, "Service problem", body)) {
    pushOverlay(context.overlays, domain::OverlayKind::failed, "", "Service problem", body,
                failure.retryable);
  }
  return Outcome::applied;
}

Outcome consumeConfig(const ports::Message& message, Context& context) {
  wire::Envelope envelope;
  if (!wire::parseEnvelope(message.payload, envelope) || envelope.kind != wire::TypeKind::config) {
    return Outcome::malformed;
  }

  domain::Config config;
  uint8_t dropped = 0;
  if (!wire::decodeConfig(envelope.data, config, &dropped)) {
    return Outcome::malformed;
  }

  context.store.applyConfig(config, context.nowMs);
  return Outcome::applied;
}

}  // namespace app

#include "app/runtime.h"

#include <cstdio>

#include "domain/text.h"
#include "domain/time.h"
#include "wire/decode.h"
#include "wire/encode.h"
#include "wire/envelope.h"
#include "wire/topics.h"

namespace app {

using domain::copyText;

Runtime::Runtime(domain::Store& store, domain::Intents& intents, domain::Overlays& overlays,
                 domain::Model& model, ports::Clock& clock, ports::Transport& transport,
                 ports::View& view)
    : store_(store),
      intents_(intents),
      overlays_(overlays),
      model_(model),
      clock_(clock),
      transport_(transport),
      view_(view),
      lastHousekeepMs_(0),
      nextMessageId_(1),
      counters_{} {
  kioskId_[0] = '\0';
}

void Runtime::begin(const char* kioskId) {
  copyText(kioskId_, kioskId);
  counters_ = Counters{};
  nextMessageId_ = 1;

  const uint32_t now = clock_.nowMs();
  lastHousekeepMs_ = now;
  store_.reset();
  intents_.reset();
  overlays_.clear();

  // Paint the status screen before the network exists. A kiosk that shows nothing
  // until its first message looks broken for as long as it takes to connect, and
  // gives no clue whether it is still trying.
  paint(now);
}

void Runtime::tick() {
  const uint32_t start = clock_.nowMs();

  drain(start);
  expireIntents(start);
  housekeep(start);
  paint(start);

  const uint32_t took = domain::elapsed(clock_.nowMs(), start);
  if (took > counters_.maxTickMs) {
    counters_.maxTickMs = took;
  }
}

void Runtime::drain(uint32_t nowMs) {
  ports::Message message;
  for (uint8_t i = 0; i < kDrainPerTick; ++i) {
    if (!transport_.receive(message)) {
      return;
    }
    counters_.received++;
    consume(message, nowMs);
  }
}

void Runtime::consume(const ports::Message& message, uint32_t nowMs) {
  Context context{store_, intents_, overlays_, nowMs};

  char utility[domain::kNameSize];
  const wire::TopicKind kind = wire::classifyTopic(message.topic, kioskId_, utility, sizeof(utility));

  Outcome outcome = Outcome::ignored;
  switch (kind) {
    case wire::TopicKind::state:
      outcome = consumeState(message, utility, context);
      break;
    case wire::TopicKind::event:
      outcome = consumeEvent(message, context);
      break;
    case wire::TopicKind::config:
      outcome = consumeConfig(message, context);
      break;
    case wire::TopicKind::unknown:
    default:
      outcome = Outcome::ignored;
      break;
  }

  if (outcome != Outcome::applied) {
    counters_.dropped++;
  }
}

void Runtime::expireIntents(uint32_t nowMs) {
  domain::PendingIntent expired;
  while (intents_.expireOne(nowMs, expired)) {
    store_.setBusy(expired.utility, false);
    counters_.timeouts++;

    domain::Overlay overlay{};
    overlay.kind = domain::OverlayKind::timeout;
    copyText(overlay.utility, expired.utility);
    copyText(overlay.title, "No reply");
    copyText(overlay.body, "The hub did not answer, so the change may not have happened.");
    overlay.autoCloses = false;
    overlays_.push(overlay);
  }
}

void Runtime::housekeep(uint32_t nowMs) {
  if (domain::elapsed(nowMs, lastHousekeepMs_) < kHousekeepIntervalMs) {
    return;
  }
  lastHousekeepMs_ = nowMs;
  store_.housekeep(nowMs);
}

void Runtime::paint(uint32_t nowMs) {
  const domain::ViewModel& model = model_.build(store_, overlays_, transport_.link(), nowMs);
  view_.apply(model);
}

void Runtime::requestIntent(const char* utility, const char* target, const char* verb) {
  if (utility == nullptr || target == nullptr || verb == nullptr) {
    return;
  }

  domain::IntentRequest request{};
  copyText(request.utility, utility);
  copyText(request.target, target);
  copyText(request.verb, verb);

  const uint32_t now = clock_.nowMs();
  domain::PendingIntent pending{};
  if (!intents_.begin(request, now, pending)) {
    domain::Overlay overlay{};
    overlay.kind = domain::OverlayKind::refused;
    copyText(overlay.utility, utility);
    copyText(overlay.title, "Not sent");
    copyText(overlay.body, "Too many taps are already waiting for an answer.");
    overlay.autoCloses = false;
    overlays_.push(overlay);
    return;
  }

  store_.setBusy(pending.utility, true);
  counters_.intents++;
  publishIntent(request, pending);
}

void Runtime::publishIntent(const domain::IntentRequest& request,
                            const domain::PendingIntent& pending) {
  char messageId[12];
  std::snprintf(messageId, sizeof(messageId), "m-%u",
                static_cast<unsigned>(nextMessageId_));
  nextMessageId_ = nextMessageId_ % 100000u + 1u;

  char topic[wire::kTopicSize];
  if (!wire::intentTopic(kioskId_, topic, sizeof(topic))) {
    return;
  }

  char payload[ports::kPayloadCapacity];
  if (!wire::encodeIntent(kioskId_, messageId, pending.id, request, payload, sizeof(payload))) {
    return;
  }

  transport_.publish(topic, payload);
}

void Runtime::closeOverlay() { overlays_.closeFront(); }

void Runtime::onCloseOverlay(void* context) {
  if (context == nullptr) {
    return;
  }
  static_cast<Runtime*>(context)->closeOverlay();
}

void Runtime::onIntent(void* context, const char* utility, const char* target, const char* verb) {
  if (context == nullptr) {
    return;
  }
  static_cast<Runtime*>(context)->requestIntent(utility, target, verb);
}

}  // namespace app

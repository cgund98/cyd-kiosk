#include "domain/intent.h"

#include <cstdio>
#include <cstring>

#include "domain/text.h"
#include "domain/time.h"

namespace domain {
namespace {

void clearPending(PendingIntent& p) {
  std::memset(&p, 0, sizeof(p));
  p.active = false;
}

}  // namespace

Intents::Intents() : nextId_(1) {
  for (uint8_t i = 0; i < kMaxIntents; ++i) {
    clearPending(items_[i]);
  }
}

void Intents::reset() {
  for (uint8_t i = 0; i < kMaxIntents; ++i) {
    clearPending(items_[i]);
  }
  nextId_ = 1;
}

bool Intents::begin(const IntentRequest& request, uint32_t nowMs, PendingIntent& out) {
  for (uint8_t i = 0; i < kMaxIntents; ++i) {
    if (items_[i].active) {
      continue;
    }

    PendingIntent& item = items_[i];
    clearPending(item);
    item.active = true;

    // t-<n> identifies the tap, not the message. The id wraps well below the
    // buffer size, and an id that old cannot still be pending.
    std::snprintf(item.id, sizeof(item.id), "t-%u", static_cast<unsigned>(nextId_));
    nextId_ = nextId_ % 100000u + 1u;

    copyText(item.utility, request.utility);
    copyText(item.target, request.target);
    copyText(item.verb, request.verb);
    item.deadlineMs = nowMs + kIntentTimeoutMs;
    out = item;
    return true;
  }
  return false;
}

bool Intents::resolve(const char* id, uint32_t nowMs, PendingIntent& out) {
  (void)nowMs;
  for (uint8_t i = 0; i < kMaxIntents; ++i) {
    if (items_[i].active && equalText(items_[i].id, id)) {
      out = items_[i];
      clearPending(items_[i]);
      return true;
    }
  }
  return false;
}

bool Intents::resolveUtility(const char* utility, uint32_t nowMs, PendingIntent& out) {
  (void)nowMs;
  for (uint8_t i = 0; i < kMaxIntents; ++i) {
    if (items_[i].active && equalText(items_[i].utility, utility)) {
      out = items_[i];
      clearPending(items_[i]);
      return true;
    }
  }
  return false;
}

bool Intents::expireOne(uint32_t nowMs, PendingIntent& out) {
  for (uint8_t i = 0; i < kMaxIntents; ++i) {
    if (!items_[i].active) {
      continue;
    }
    // A deadline is reached when now is at or past it. after() compares the
    // signed difference, so this survives the millis clock wrapping.
    if (!after(items_[i].deadlineMs, nowMs)) {
      out = items_[i];
      clearPending(items_[i]);
      return true;
    }
  }
  return false;
}

bool Intents::busy(const char* utility) const {
  for (uint8_t i = 0; i < kMaxIntents; ++i) {
    if (items_[i].active && equalText(items_[i].utility, utility)) {
      return true;
    }
  }
  return false;
}

uint8_t Intents::count() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < kMaxIntents; ++i) {
    if (items_[i].active) {
      n++;
    }
  }
  return n;
}

}  // namespace domain

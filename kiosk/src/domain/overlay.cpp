#include "domain/overlay.h"

#include <cstring>

#include "domain/text.h"

namespace domain {

Overlays::Overlays() : count_(0) { clear(); }

void Overlays::clear() {
  std::memset(items_, 0, sizeof(items_));
  count_ = 0;
}

void Overlays::push(const Overlay& overlay) {
  if (count_ == kMaxOverlays) {
    removeAt(0);
  }
  items_[count_] = overlay;
  count_++;
}

bool Overlays::front(Overlay& out) const {
  if (count_ == 0) {
    return false;
  }
  out = items_[0];
  return true;
}

void Overlays::closeFront() {
  if (count_ == 0) {
    return;
  }
  removeAt(0);
}

bool Overlays::has(OverlayKind kind, const char* title, const char* body) const {
  for (uint8_t i = 0; i < count_; ++i) {
    if (items_[i].kind == kind && equalText(items_[i].title, title) &&
        equalText(items_[i].body, body)) {
      return true;
    }
  }
  return false;
}

bool Overlays::clearRetryable(const char* utility) {
  bool removed = false;
  for (uint8_t i = 0; i < count_;) {
    if (items_[i].autoCloses && equalText(items_[i].utility, utility)) {
      removeAt(i);
      removed = true;
      continue;
    }
    i++;
  }
  return removed;
}

void Overlays::removeAt(uint8_t index) {
  for (uint8_t i = index; i + 1 < count_; ++i) {
    items_[i] = items_[i + 1];
  }
  if (count_ > 0) {
    count_--;
    std::memset(&items_[count_], 0, sizeof(items_[count_]));
  }
}

}  // namespace domain

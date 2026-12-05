#pragma once

#include <cstdint>

#include "domain/limits.h"

namespace domain {

constexpr uint8_t kMaxOverlays = 4;
constexpr size_t kOverlayTitleSize = 32;

// OverlayKind is where an overlay came from. The three are separate facts and the
// view words them differently.
enum class OverlayKind : uint8_t { refused = 0, failed = 1, timeout = 2 };

// Overlay is one message that needs reading.
struct Overlay {
  OverlayKind kind;
  char utility[kNameSize];
  char title[kOverlayTitleSize];
  char body[kMessageSize];

  // autoCloses is set only for a failure that something will later confirm is
  // over: the next state event for that utility. Everything else needs a tap.
  bool autoCloses;
};

// Overlays is the queue. They are shown one at a time, oldest first, because a
// hub restart can warrant more than one at once.
class Overlays {
 public:
  Overlays();

  void clear();

  // push appends an overlay. When the queue is full the oldest is dropped: the
  // newest failure is the one worth reading.
  void push(const Overlay& overlay);

  bool empty() const { return count_ == 0; }
  uint8_t count() const { return count_; }

  // front copies the overlay being shown.
  bool front(Overlay& out) const;

  void closeFront();

  // has reports whether an identical overlay is already queued. A failure
  // republished on every heartbeat must not queue one copy per heartbeat.
  bool has(OverlayKind kind, const char* title, const char* body) const;

  // clearRetryable removes a self-closing failure for one utility. It is called
  // when a state event for that utility arrives, which is the event that proves
  // the failure is over. Returns true when something was removed.
  bool clearRetryable(const char* utility);

 private:
  void removeAt(uint8_t index);

  Overlay items_[kMaxOverlays];
  uint8_t count_;
};

}  // namespace domain

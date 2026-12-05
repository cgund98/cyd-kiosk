#pragma once

#include <cstdint>

#include "domain/link.h"
#include "domain/limits.h"
#include "domain/overlay.h"
#include "domain/store.h"
#include "domain/value.h"

namespace domain {

// TileView is one tile, as the view needs it. It points at the store's record, so
// nothing is copied.
struct TileView {
  uint8_t slot;
  const char* name;
  const char* title;
  ValueKind kind;
  Status status;
  const Value* value;  // null until the first state arrives
  uint32_t revision;
  bool busy;
};

// OverlayView is the overlay being shown, if any.
struct OverlayView {
  OverlayKind kind;
  const char* title;
  const char* body;
  bool autoCloses;
};

// ViewModel is one frame's worth of state. It is rebuilt every tick and handed to
// the view, which compares revisions against what it last painted.
struct ViewModel {
  const TileView* tiles;
  uint8_t count;
  const OverlayView* overlay;  // null when nothing is queued

  // link and hasConfig are what the view draws when count is zero. A screen with
  // no tiles has to say why, or an unconfigured kiosk and a broken one look alike.
  Link link;
  bool hasConfig;
};

// Model builds the view model in caller-owned storage.
class Model {
 public:
  Model();

  const ViewModel& build(const Store& store, const Overlays& overlays, Link link,
                         uint32_t nowMs);

 private:
  TileView tiles_[kMaxTiles];
  // overlayCopy_ is the queue's front entry, copied here so the pointers in the
  // view model outlive the call that fetched it.
  Overlay overlayCopy_;
  OverlayView overlay_;
  ViewModel model_;
};

}  // namespace domain

#include "domain/model.h"

#include <cstring>

namespace domain {

Model::Model() {
  std::memset(tiles_, 0, sizeof(tiles_));
  std::memset(&overlay_, 0, sizeof(overlay_));
  model_.tiles = tiles_;
  model_.count = 0;
  model_.overlay = nullptr;
  model_.link = Link::offline;
  model_.hasConfig = false;
}

const ViewModel& Model::build(const Store& store, const Overlays& overlays, Link link,
                               uint32_t nowMs) {
  model_.count = store.count();
  model_.link = link;
  model_.hasConfig = store.count() > 0;

  for (uint8_t i = 0; i < store.count(); ++i) {
    const Record& record = store.at(i);
    TileView& tile = tiles_[i];
    tile.slot = i;
    tile.name = record.name;
    tile.title = record.title;
    tile.kind = record.kind;
    tile.status = store.statusOf(i, nowMs);
    tile.value = record.hasValue ? &record.value : nullptr;
    tile.revision = record.revision;
    tile.busy = record.busy;
  }

  if (overlays.front(overlayCopy_)) {
    overlay_.kind = overlayCopy_.kind;
    overlay_.title = overlayCopy_.title;
    overlay_.body = overlayCopy_.body;
    overlay_.autoCloses = overlayCopy_.autoCloses;
    model_.overlay = &overlay_;
  } else {
    model_.overlay = nullptr;
  }

  return model_;
}

}  // namespace domain

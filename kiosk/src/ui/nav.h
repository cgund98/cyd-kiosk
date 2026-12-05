#pragma once

#include <cstdint>

#include "domain/limits.h"
#include "domain/text.h"

namespace ui {

// Level is the view the screen shows. Status is not one of these: the screen draws
// it while the model has no tiles, so it is a property of the frame rather than a
// place the user went to.
enum class Level : uint8_t { grid = 0, utility = 1 };

// Nav is where the user is. It holds no widgets and includes no LVGL, so the
// transitions are tested on a host. The screen asks Nav what to draw and reports
// taps and config to it; nothing else writes it.
class Nav {
 public:
  Nav() : level_(Level::grid) { open_[0] = '\0'; }

  Level level() const { return level_; }

  // utility is the open utility's name, empty on the grid.
  const char* utility() const { return open_; }

  // open moves from the grid to one utility. An empty name is ignored: it is what
  // a half-read config entry leaves behind, and a view of nothing is a blank
  // screen with a back button.
  void open(const char* name) {
    if (name == nullptr || name[0] == '\0') {
      return;
    }
    domain::copyText(open_, name);
    level_ = Level::utility;
  }

  // back returns to the grid. It is the only way out of a utility view.
  void back() {
    level_ = Level::grid;
    open_[0] = '\0';
  }

  // configChanged closes the open utility when config no longer names it: its
  // record is gone, so there is nothing left to draw. Returns true when it closed
  // a view, which is what the caller uses to rebuild the frames.
  bool configChanged(const char* const* names, uint8_t count) {
    if (level_ == Level::grid) {
      return false;
    }
    for (uint8_t i = 0; i < count; ++i) {
      if (names[i] != nullptr && domain::equalText(names[i], open_)) {
        return false;
      }
    }
    back();
    return true;
  }

 private:
  Level level_;
  char open_[domain::kNameSize];
};

}  // namespace ui

#pragma once

#include <lvgl.h>

#include "domain/value.h"
#include "ui/assets/weather.h"

namespace ui {

// Icon is what one utility draws on the grid. Exactly one of image and glyph is
// set: an icon with its own artwork uses image, everything else falls back to a
// glyph from the built-in symbol font.
//
// A glyph costs no flash and no asset, which is why it is still the default. An
// image costs its bitmap and is worth it only where the shape says what the
// utility is, as a sun behind a cloud does for weather.
struct Icon {
  const lv_img_dsc_t* image;
  const char* glyph;
};

inline Icon kindIcon(domain::ValueKind kind) {
  switch (kind) {
    case domain::ValueKind::weather:
      // kiosk/assets/weather.svg, rasterized by kiosk/scripts/icon_from_svg.py.
      return Icon{&assets::weather, nullptr};
    case domain::ValueKind::homeassistant:
      return Icon{nullptr, LV_SYMBOL_HOME};
    case domain::ValueKind::none:
    default:
      return Icon{nullptr, LV_SYMBOL_FILE};
  }
}

// backGlyph is the icon on every utility view's back button.
inline const char* backGlyph() { return LV_SYMBOL_LEFT; }

}  // namespace ui

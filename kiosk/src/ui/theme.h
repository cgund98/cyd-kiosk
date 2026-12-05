#pragma once

#include <lvgl.h>

namespace ui {
namespace theme {

// Palette in RGB565, fixed. A user accent is not worth a settings page yet.
// lv_color_make is not constexpr, so these are inline rather than constexpr.
inline lv_color_t background() { return lv_color_make(0x10, 0x12, 0x16); }
inline lv_color_t panel() { return lv_color_make(0x1c, 0x20, 0x28); }
inline lv_color_t text() { return lv_color_make(0xf2, 0xf4, 0xf8); }
inline lv_color_t muted() { return lv_color_make(0x8a, 0x92, 0xa2); }
inline lv_color_t warning() { return lv_color_make(0xff, 0xb0, 0x2e); }
inline lv_color_t accent() { return lv_color_make(0x4c, 0xc2, 0xff); }

constexpr int kTileGap = 4;
constexpr int kTilePadding = 6;

}  // namespace theme
}  // namespace ui

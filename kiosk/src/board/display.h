#pragma once

#include <cstdint>

namespace board {
namespace display {

// begin brings up the panel and LVGL. The screen is usable when it returns.
bool begin();

// refresh runs one pass of LVGL's timers, which flushes whatever was marked dirty.
// It is called once per tick, after the view has updated its widgets.
void refresh();

void setBacklight(uint8_t percent);

// flushCount is how many areas LVGL has pushed to the panel since boot. Zero after
// a few seconds means the renderer never reached the panel; a rising count with a
// blank screen means the panel wiring or driver is wrong instead.
uint32_t flushCount();

int width();
int height();

}  // namespace display
}  // namespace board

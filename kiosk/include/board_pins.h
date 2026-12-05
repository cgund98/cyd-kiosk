// Board facts that are not TFT_eSPI's business. The panel's own pin map lives in
// platformio.ini as -D flags, because TFT_eSPI reads those and nothing else.
//
// Everything here is for the ESP32-2432S028R, the 2.8" CYD: a 240x320 panel on
// HSPI and an XPT2046 touch controller on VSPI.
#pragma once

namespace board {

constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 240;

// The backlight is a plain GPIO, not a panel register.
constexpr int kBacklightPin = 21;

// The touch controller is on its own SPI peripheral, which is why these four are
// duplicated from the panel's pins rather than shared.
constexpr int kTouchIrqPin = 36;
constexpr int kTouchCsPin = 33;
constexpr int kTouchClkPin = 25;
constexpr int kTouchMosiPin = 32;
constexpr int kTouchMisoPin = 39;

// The XPT2046 reports 12-bit values that land well inside the full range on a
// real panel. These are the bounds to map from, and they are the one thing that
// needs a finger on the glass: if a tap is accurate in the middle and drifts at
// the edges, these two pairs are the numbers to change.
constexpr int kTouchMinRaw = 200;
constexpr int kTouchMaxRaw = 3800;

}  // namespace board

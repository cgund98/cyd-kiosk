#include "board/display.h"

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <lvgl.h>

#include "board/touch.h"
#include "board_pins.h"

namespace board {
namespace display {
namespace {

TFT_eSPI tft;

// Two draw buffers of a few lines each. A full 320x240 buffer is 150 KB, which is
// not affordable beside the Wi-Fi and MQTT stacks, and LVGL renders fine in bands.
constexpr int kBufferLines = 24;
lv_color_t drawBuffer[kScreenWidth * kBufferLines];
lv_disp_draw_buf_t drawBufferDesc;
lv_disp_drv_t displayDriver;
lv_indev_drv_t touchDriver;

// LVGL's own clock, fed from millis(). LV_TICK_CUSTOM is off in lv_conf.h, so
// without this lv_timer_handler never sees time pass and nothing ever redraws.
uint32_t lastTickMs;

uint32_t flushes;

void flush(lv_disp_drv_t* driver, const lv_area_t* area, lv_color_t* pixels) {
  const int32_t width = area->x2 - area->x1 + 1;
  const int32_t height = area->y2 - area->y1 + 1;

  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, width, height);
  tft.pushColors(reinterpret_cast<uint16_t*>(pixels), static_cast<uint32_t>(width * height), true);
  tft.endWrite();

  flushes++;
  lv_disp_flush_ready(driver);
}

// scale maps one raw axis onto the screen, clamped. A raw reading outside the
// calibrated pair is a press at the edge of the glass, not a press off the screen.
int32_t scale(int raw, int rawMin, int rawMax, int32_t size) {
  if (raw <= rawMin) {
    return 0;
  }
  if (raw >= rawMax) {
    return size - 1;
  }
  return (static_cast<int32_t>(raw) - rawMin) * (size - 1) / (rawMax - rawMin);
}

// readTouch is LVGL's pointer callback. The controller reports in its own
// orientation, so the axes are swapped to match the panel's landscape rotation.
// This is the one place that mapping happens.
void readTouch(lv_indev_drv_t* driver, lv_indev_data_t* data) {
  (void)driver;

  board::touch::Point point;
  if (!board::touch::read(point)) {
    data->state = LV_INDEV_STATE_REL;
    return;
  }

  data->point.x = scale(point.y, board::kTouchMinRaw, board::kTouchMaxRaw, kScreenWidth);
  data->point.y = scale(point.x, board::kTouchMinRaw, board::kTouchMaxRaw, kScreenHeight);
  data->state = LV_INDEV_STATE_PR;
}

}  // namespace

bool begin() {
  tft.init();
  tft.setRotation(1);

  // What was compiled, not what the panel is: TFT_eSPI has no portable "read the
  // controller id" call, and reading a driver-specific register returns nonsense
  // when the configured driver is the wrong one, which is exactly the case being
  // diagnosed. `cyd28_selftest` answers the other half by drawing without LVGL.
  Serial.printf("panel: driver=%s size=%dx%d cs=%d dc=%d sclk=%d mosi=%d bl=%d\n",
                KIOSK_PANEL_DRIVER_NAME, tft.width(), tft.height(), TFT_CS, TFT_DC, TFT_SCLK,
                TFT_MOSI, TFT_BL);

#ifdef KIOSK_PANEL_SELFTEST
  // Four bands, straight from TFT_eSPI with no LVGL involved. If these appear, the
  // panel and its wiring are fine and the fault is in the renderer. If they do not,
  // nothing above LVGL matters yet.
  const int band = kScreenHeight / 4;
  tft.fillRect(0, 0, kScreenWidth, band, TFT_RED);
  tft.fillRect(0, band, kScreenWidth, band, TFT_GREEN);
  tft.fillRect(0, band * 2, kScreenWidth, band, TFT_BLUE);
  tft.fillRect(0, band * 3, kScreenWidth, band, TFT_WHITE);
  Serial.println("panel: selftest bands drawn");
  delay(3000);
  tft.fillScreen(TFT_BLACK);
#endif

  pinMode(board::kBacklightPin, OUTPUT);
  digitalWrite(board::kBacklightPin, HIGH);

  lv_init();
  lastTickMs = millis();
  lv_disp_draw_buf_init(&drawBufferDesc, drawBuffer, nullptr, kScreenWidth * kBufferLines);

  lv_disp_drv_init(&displayDriver);
  displayDriver.hor_res = kScreenWidth;
  displayDriver.ver_res = kScreenHeight;
  displayDriver.flush_cb = flush;
  displayDriver.draw_buf = &drawBufferDesc;
  lv_disp_drv_register(&displayDriver);

  // The touch controller is on its own SPI peripheral, which board::touch owns.
  board::touch::begin();

  lv_indev_drv_init(&touchDriver);
  touchDriver.type = LV_INDEV_TYPE_POINTER;
  touchDriver.read_cb = readTouch;
  lv_indev_drv_register(&touchDriver);

  return true;
}

void refresh() {
  const uint32_t now = millis();
  lv_tick_inc(now - lastTickMs);
  lastTickMs = now;

  lv_timer_handler();
}

void setBacklight(uint8_t percent) {
  // The CYD backlight is a plain GPIO, so this is on or off. Kept as a percentage
  // so a panel with a PWM backlight can dim later without changing callers.
  digitalWrite(board::kBacklightPin, percent > 0 ? HIGH : LOW);
}

uint32_t flushCount() { return flushes; }

int width() { return kScreenWidth; }

int height() { return kScreenHeight; }

}  // namespace display
}  // namespace board

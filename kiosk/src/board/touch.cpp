// A direct XPT2046 driver.
//
// PaulStoffregen's XPT2046_Touchscreen is the usual choice and this follows its
// protocol exactly, including the two-measurement pressure check and the
// best-of-three averaging. It is not used because its begin() calls SPI.begin()
// with no arguments, which claims the default VSPI pins rather than the ones this
// board wires the controller to, and it offers no way to pass a bus.
#include "board/touch.h"

#include <Arduino.h>
#include <SPI.h>

#include "board_pins.h"

namespace board {
namespace touch {
namespace {

// The controller is happy at 2 MHz and unreliable above it on this board's
// unshielded traces.
constexpr uint32_t kSpiHz = 2000000;

// Below this pressure reading nothing is touching the panel. It is the value the
// reference driver uses.
constexpr int kZThreshold = 400;

// Repeated within this window are served from the last sample, so one LVGL read
// and one application read do not double the bus traffic.
constexpr uint32_t kMinIntervalMs = 3;

SPIClass touchSpi(VSPI);

int16_t lastX = 0;
int16_t lastY = 0;
int16_t lastZ = 0;
uint32_t lastReadMs = 0;
bool sampled = false;

// bestOfThree returns the average of the pair closest together, which discards the
// one bad sample of three.
int16_t bestOfThree(int16_t a, int16_t b, int16_t c) {
  const int16_t ab = a > b ? a - b : b - a;
  const int16_t ac = a > c ? a - c : c - a;
  const int16_t bc = b > c ? b - c : c - b;

  if (ab <= ac && ab <= bc) {
    return static_cast<int16_t>((a + b) >> 1);
  }
  if (ac <= ab && ac <= bc) {
    return static_cast<int16_t>((a + c) >> 1);
  }
  return static_cast<int16_t>((b + c) >> 1);
}

// sample runs one full read. The chip needs a whole transaction per reading and
// the first measurement after a press is always noisy, hence the spare read.
void sample() {
  const uint32_t now = millis();
  if (sampled && (now - lastReadMs) < kMinIntervalMs) {
    return;
  }

  touchSpi.beginTransaction(SPISettings(kSpiHz, MSBFIRST, SPI_MODE0));
  digitalWrite(board::kTouchCsPin, LOW);

  // Pressure: Z1 plus the full scale, minus Z2.
  touchSpi.transfer(0xB1);
  const int16_t z1 = touchSpi.transfer16(0xC1) >> 3;
  int z = z1 + 4095;
  const int16_t z2 = touchSpi.transfer16(0x91) >> 3;
  z -= z2;

  if (z < kZThreshold) {
    // Power the chip down and report nothing.
    touchSpi.transfer16(0xD0);
    digitalWrite(board::kTouchCsPin, HIGH);
    touchSpi.endTransaction();

    lastZ = 0;
    lastReadMs = now;
    sampled = true;
    return;
  }

  touchSpi.transfer16(0x91);  // the first reading after a press is not usable
  const int16_t y0 = touchSpi.transfer16(0xD1) >> 3;
  const int16_t x0 = touchSpi.transfer16(0x91) >> 3;
  const int16_t y1 = touchSpi.transfer16(0xD1) >> 3;
  const int16_t x1 = touchSpi.transfer16(0x91) >> 3;
  const int16_t y2 = touchSpi.transfer16(0xD0) >> 3;  // the last read powers down
  const int16_t x2 = touchSpi.transfer16(0) >> 3;

  digitalWrite(board::kTouchCsPin, HIGH);
  touchSpi.endTransaction();

  lastX = bestOfThree(x0, x1, x2);
  lastY = bestOfThree(y0, y1, y2);
  lastZ = static_cast<int16_t>(z > 255 ? 255 : z);
  lastReadMs = now;
  sampled = true;
}

}  // namespace

void begin() {
  touchSpi.begin(board::kTouchClkPin, board::kTouchMisoPin, board::kTouchMosiPin,
                 board::kTouchCsPin);
  pinMode(board::kTouchCsPin, OUTPUT);
  digitalWrite(board::kTouchCsPin, HIGH);

  // The interrupt pin is left alone. Polling at LVGL's 30 ms read period is cheaper
  // than an ISR per press, and it keeps the driver to one entry point.
  sampled = false;
  lastReadMs = 0;
}

bool read(Point& out) {
  sample();

  out.x = lastX < 0 ? 0 : static_cast<uint16_t>(lastX);
  out.y = lastY < 0 ? 0 : static_cast<uint16_t>(lastY);
  out.z = lastZ < 0 ? 0 : static_cast<uint8_t>(lastZ);
  return lastZ >= 1;
}

}  // namespace touch
}  // namespace board

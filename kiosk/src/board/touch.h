#pragma once

#include <cstdint>

namespace board {
namespace touch {

// Point is one raw reading. x and y are 12-bit values from the controller, not
// screen coordinates: board::display maps them, because only it knows the panel's
// rotation.
struct Point {
  uint16_t x;
  uint16_t y;
  uint8_t z;  // pressure; 0 means untouched
};

// begin claims the touch bus. It is a separate SPI peripheral from the panel's.
void begin();

// read samples the controller and returns true when the panel is pressed. It
// costs one SPI transaction of about 20 bytes.
bool read(Point& out);

}  // namespace touch
}  // namespace board

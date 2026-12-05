#pragma once

#include <cstdint>

namespace domain {

// Units is the temperature scale the display uses. It is a property of the
// install, not of a utility: one device shows one or the other.
enum class Units : uint8_t { imperial = 0, metric = 1 };

// kTemperatureUnitIsMetric comes from the build. [site] in platformio.ini holds
// the committed default and TEMPERATURE_UNITS in .env overrides it per device,
// the same way the kiosk id and broker address arrive.
#ifndef KIOSK_TEMPERATURE_UNITS_METRIC
#define KIOSK_TEMPERATURE_UNITS_METRIC 0
#endif

constexpr Units kDefaultUnits =
    KIOSK_TEMPERATURE_UNITS_METRIC ? Units::metric : Units::imperial;

// unitSuffix is the letter after the number.
constexpr const char* unitSuffix(Units units) { return units == Units::metric ? "C" : "F"; }

// unitName is the word for the startup log and for errors.
constexpr const char* unitName(Units units) {
  return units == Units::metric ? "metric" : "imperial";
}

// toDisplayTemperature converts a reading to the scale the install uses.
//
// The wire is always celsius, so the hub does not need to know which unit a
// display shows. 12.4 C becomes 54.32 F here, and the formatter decides the
// decimal place.
constexpr float toDisplayTemperature(float celsius, Units units) {
  return units == Units::metric ? celsius : celsius * 9.0f / 5.0f + 32.0f;
}

}  // namespace domain

#include "ui/format.h"

#include <cstdio>

namespace ui {

void writeValue(const domain::Value& value, char* out, size_t cap, domain::Units units) {
  if (out == nullptr || cap == 0) {
    return;
  }

  switch (value.kind) {
    case domain::ValueKind::weather:
      std::snprintf(out, cap, "%.1f %s",
                    static_cast<double>(
                        domain::toDisplayTemperature(value.weather.temperatureC, units)),
                    domain::unitSuffix(units));
      return;
    case domain::ValueKind::homeassistant:
      std::snprintf(out, cap, "%s", value.homeassistant.on ? "On" : "Off");
      return;
    case domain::ValueKind::none:
    default:
      std::snprintf(out, cap, "--");
      return;
  }
}

void writeCondition(const domain::WeatherValue& weather, char* out, size_t cap) {
  if (out == nullptr || cap == 0) {
    return;
  }
  // The hub sends the condition in lower case, so the first letter is raised for
  // the label. Anything else is passed through as it arrived.
  size_t i = 0;
  for (; i + 1 < cap && weather.condition[i] != '\0'; ++i) {
    const char c = weather.condition[i];
    out[i] = (i == 0 && c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
  }
  out[i] = '\0';
}

void writeRange(const domain::WeatherValue& weather, char* out, size_t cap,
                domain::Units units) {
  if (out == nullptr || cap == 0) {
    return;
  }
  std::snprintf(out, cap, "High %.1f %s  Low %.1f %s",
                static_cast<double>(domain::toDisplayTemperature(weather.highC, units)),
                domain::unitSuffix(units),
                static_cast<double>(domain::toDisplayTemperature(weather.lowC, units)),
                domain::unitSuffix(units));
}

const char* warningGlyph(domain::Status status) {
  switch (status) {
    case domain::Status::stale:
    case domain::Status::failed:
      // A built-in font glyph, not a bitmap: a bitmap needs an asset, a conversion
      // step, and flash per size.
      return "!";
    case domain::Status::unknown:
      return "?";
    case domain::Status::current:
    default:
      return "";
  }
}

const char* statusNote(domain::Status status) {
  switch (status) {
    case domain::Status::stale:
      return "Stale";
    case domain::Status::failed:
      return "Unavailable";
    case domain::Status::unknown:
      return "No reading yet";
    case domain::Status::current:
    default:
      return "";
  }
}

}  // namespace ui

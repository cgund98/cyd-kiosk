#include "ui/format.h"

#include <cstdio>

namespace ui {

void writeValue(const domain::Value& value, char* out, size_t cap) {
  if (out == nullptr || cap == 0) {
    return;
  }

  switch (value.kind) {
    case domain::ValueKind::weather:
      std::snprintf(out, cap, "%.1f C", static_cast<double>(value.weather.temperatureC));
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

}  // namespace ui

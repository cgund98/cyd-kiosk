#pragma once

#include <cstdint>

#include "domain/limits.h"

namespace domain {

// ValueKind is what a tile knows how to draw. It comes from config, by way of the
// decoder registry, not from the last state: a tile exists before its first value
// arrives, so it cannot learn its own kind from a value it does not have.
enum class ValueKind : uint8_t { none = 0, weather = 1, homeassistant = 2 };

// WeatherValue is the decoded weather state payload.
struct WeatherValue {
  float temperatureC;
  float highC;
  float lowC;
  bool isDay;
  char condition[kConditionSize];
};

// HomeAssistantValue is the decoded state of one Home Assistant entity. entity is
// the id a tap addresses, and it stays empty until the hub puts one on the wire.
struct HomeAssistantValue {
  bool on;
  uint8_t brightness;
  char entity[kTargetSize];
};

// Value is one decoded payload. Read the member that matches kind.
struct Value {
  ValueKind kind;
  union {
    WeatherValue weather;
    HomeAssistantValue homeassistant;
  };

  Value() : kind(ValueKind::none) {}
};

}  // namespace domain

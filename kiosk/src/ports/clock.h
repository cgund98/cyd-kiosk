#pragma once

#include <cstdint>

namespace ports {

// Clock is the only source of time the kiosk has. It counts millis from boot and
// wraps after 49 days, which every comparison in domain/ accounts for.
class Clock {
 public:
  virtual ~Clock() = default;
  virtual uint32_t nowMs() const = 0;
};

}  // namespace ports

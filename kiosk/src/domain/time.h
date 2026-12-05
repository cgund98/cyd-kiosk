#pragma once

#include <cstdint>

namespace domain {

// after reports whether a is later than b. Both are millis from a clock that wraps
// every 49 days, so the comparison is on the signed difference.
inline bool after(uint32_t a, uint32_t b) { return static_cast<int32_t>(a - b) > 0; }

// elapsed is how many millis passed between then and now, wrapping correctly.
inline uint32_t elapsed(uint32_t now, uint32_t then) { return now - then; }

}  // namespace domain

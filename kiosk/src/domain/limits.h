// Fixed sizes for everything the store holds. They are compile-time on purpose:
// nothing in domain/ allocates, so every limit is a number the linker can check.
#pragma once

#include <cstddef>
#include <cstdint>

namespace domain {

// kMaxTiles is the most utilities the kiosk will draw. The hub caps its config
// message to the same number, so it cannot name a tile the kiosk has no room for.
constexpr uint8_t kMaxTiles = 8;

constexpr size_t kNameSize = 16;
constexpr size_t kTitleSize = 16;
constexpr size_t kCodeSize = 24;
constexpr size_t kMessageSize = 96;
constexpr size_t kTargetSize = 40;
constexpr size_t kVerbSize = 12;
constexpr size_t kConditionSize = 16;
constexpr size_t kCorrelationIdSize = 12;

}  // namespace domain

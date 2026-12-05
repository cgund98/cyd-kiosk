#include "wire/registry.h"

#include <cstring>

namespace wire {
namespace {

// Adding a utility is one row here, plus a Value member and a tile.
const Entry kEntries[] = {
    {"weather", domain::ValueKind::weather, decodeWeather},
    {"homeassistant", domain::ValueKind::homeassistant, decodeHomeAssistant},
};

constexpr uint8_t kEntryCount = static_cast<uint8_t>(sizeof(kEntries) / sizeof(kEntries[0]));

}  // namespace

const Entry* find(const char* name) {
  if (name == nullptr) {
    return nullptr;
  }
  for (uint8_t i = 0; i < kEntryCount; ++i) {
    if (std::strcmp(kEntries[i].name, name) == 0) {
      return &kEntries[i];
    }
  }
  return nullptr;
}

const Entry* forKind(domain::ValueKind kind) {
  for (uint8_t i = 0; i < kEntryCount; ++i) {
    if (kEntries[i].kind == kind) {
      return &kEntries[i];
    }
  }
  return nullptr;
}

uint8_t count() { return kEntryCount; }

const Entry& at(uint8_t index) { return kEntries[index % kEntryCount]; }

}  // namespace wire

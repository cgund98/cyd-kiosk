#pragma once

#include <cstdint>

#include "domain/event.h"
#include "domain/value.h"
#include "wire/json.h"

namespace wire {

// Decoder turns one payload into one value. It is pure: no state, no I/O, and it
// is what makes a utility's payload testable on a host.
using Decoder = bool (*)(Json data, domain::Value& out);

bool decodeWeather(Json data, domain::Value& out);
bool decodeHomeAssistant(Json data, domain::Value& out);

// decodeFailure reads an error payload. utility is optional on the wire, so a
// failure that names one attributes itself to that tile and one that does not is
// reported without touching a tile.
bool decodeFailure(Json data, domain::Failure& out, char* utility, size_t cap);

// decodeConfig reads the enabled-utilities payload. dropped counts entries naming
// a utility this firmware has no decoder for: config decides what exists, but only
// the build decides what can be drawn.
bool decodeConfig(Json data, domain::Config& out, uint8_t* dropped);

}  // namespace wire

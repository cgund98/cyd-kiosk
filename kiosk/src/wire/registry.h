#pragma once

#include "domain/value.h"
#include "wire/decode.h"

namespace wire {

// Entry is one utility this firmware can decode and draw. The registry is the one
// table that joins a name, a tile kind, and a decoder.
struct Entry {
  const char* name;
  domain::ValueKind kind;
  Decoder decode;
};

const Entry* find(const char* name);
uint8_t count();
const Entry& at(uint8_t index);

}  // namespace wire

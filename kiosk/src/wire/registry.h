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

// find looks up an adapter by its type name, which is what the config message
// carries and what an inbound state event's type segment names.
const Entry* find(const char* name);

// forKind is the lookup for anything addressed by an instance name rather than a
// type: a state arrives on kiosk/<id>/state/<name>, and name is a label the user
// chose, so the decoder has to come from the kind config gave that entry.
const Entry* forKind(domain::ValueKind kind);
uint8_t count();
const Entry& at(uint8_t index);

}  // namespace wire

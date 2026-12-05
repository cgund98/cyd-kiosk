#pragma once

#include <cstddef>

#include "domain/intent.h"

namespace wire {

// encodeIntent writes the CloudEvent the hub expects for one tap. It returns false
// when the buffer is too small, and leaves a NUL-terminated string behind when it
// succeeds.
//
// There is no `time` attribute: the kiosk has no clock, and the hub does not read
// one from an intent.
bool encodeIntent(const char* kioskId, const char* messageId, const char* intentId,
                  const domain::IntentRequest& request, char* out, size_t cap);

}  // namespace wire

#pragma once

#include <cstddef>

#include "domain/store.h"
#include "domain/value.h"

namespace ui {

// writeValue formats a tile's value. Formatting lives here rather than in domain/
// because it is a drawing decision: one decimal place is a panel fact, not a fact
// about the value.
void writeValue(const domain::Value& value, char* out, size_t cap);

// writeWarning is the glyph in the corner of a tile that is not current.
const char* warningGlyph(domain::Status status);

}  // namespace ui

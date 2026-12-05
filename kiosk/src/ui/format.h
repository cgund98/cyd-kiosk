#pragma once

#include <cstddef>

#include "domain/store.h"
#include "domain/units.h"
#include "domain/value.h"

namespace ui {

// writeValue formats a tile's value. Formatting lives here rather than in domain/
// because it is a drawing decision: one decimal place is a panel fact, not a fact
// about the value.
//
// units defaults to the build's setting, so a caller that shows no temperature does
// not have to know about it.
void writeValue(const domain::Value& value, char* out, size_t cap,
                domain::Units units = domain::kDefaultUnits);

// writeCondition is a weather view's one-line description of the sky.
void writeCondition(const domain::WeatherValue& weather, char* out, size_t cap);

// writeRange is the day's high and low, for the weather view.
void writeRange(const domain::WeatherValue& weather, char* out, size_t cap,
                domain::Units units = domain::kDefaultUnits);

// warningGlyph is the glyph in the corner of a grid entry that is not current.
const char* warningGlyph(domain::Status status);

// statusNote is the word a view shows under a value that is not current, or an
// empty string when it is.
const char* statusNote(domain::Status status);

}  // namespace ui

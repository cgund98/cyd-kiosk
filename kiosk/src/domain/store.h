#pragma once

#include <cstdint>

#include "domain/event.h"
#include "domain/limits.h"
#include "domain/value.h"

namespace domain {

// Status is what a tile shows. It is derived from a record, never sent: the hub
// sends a value and an age, and the kiosk decides the rest.
enum class Status : uint8_t { unknown = 0, current = 1, stale = 2, failed = 3 };

// Record is one tile's state.
struct Record {
  char name[kNameSize];
  char title[kTitleSize];
  ValueKind kind;
  uint32_t stalenessMs;

  // ageMs is the age the hub reported at receipt; receivedAtMs is when that was,
  // on the local millis clock. A value older than staleness is stale.
  uint32_t ageMs;
  uint32_t receivedAtMs;
  bool hasValue;

  // status is a cache of derive(), refreshed on every change and once a second.
  // It exists so housekeeping can notice a crossing with no message behind it.
  Status status;

  // revision is bumped whenever something a tile draws changes. The view paints
  // the tiles whose revision it has not seen. That is the whole dirty-tracking
  // mechanism: no callback, no observer.
  uint32_t revision;

  bool busy;  // an intent for this tile is in flight

  Value value;
  Failure failure;
};

// Store is every tile the kiosk knows about, in screen order.
class Store {
 public:
  Store();

  void reset();

  uint8_t count() const { return count_; }
  const Record& at(uint8_t index) const { return records_[index]; }
  int indexOf(const char* name) const;
  Status statusOf(uint8_t index, uint32_t nowMs) const;

  // kindOf is what config said this utility is. A state arrives under the
  // instance name, so this is the only way to know which decoder it needs.
  ValueKind kindOf(const char* name) const;

  // applyConfig rebuilds the table in the message's order. A utility already
  // present keeps its value and its revision; one that disappears is dropped.
  // Returns the number of records whose revision moved.
  uint32_t applyConfig(const Config& config, uint32_t nowMs);

  // applyState writes a decoded value and clears any failure, because a state that
  // arrives after one is the proof that it is over. A state for a utility no config
  // names yet is held, one message, last one wins, until config names it. Returns
  // the number of records whose revision moved: 0 or 1.
  uint32_t applyState(const char* utility, const Value& value, uint32_t ageMs, uint32_t nowMs);

  // applyFailure records a failure for one utility. It never clears the value: a
  // broken utility keeps showing its last good value.
  uint32_t applyFailure(const char* utility, const Failure& failure, uint32_t nowMs);

  uint32_t setBusy(const char* utility, bool busy);

  // housekeep recomputes every status and bumps the ones that crossed a threshold.
  uint32_t housekeep(uint32_t nowMs);

  bool hasPendingState() const { return pending_.present; }

 private:
  static Status derive(const Record& record, uint32_t nowMs);
  uint32_t refreshStatus(Record& record, uint32_t nowMs);

  Record records_[kMaxTiles];
  uint8_t count_;
  uint32_t nextRevision_;

  // scratch is the rebuild target for applyConfig, so a config message is built
  // whole and then swapped in. One array, never a stack copy of the table.
  Record scratch_[kMaxTiles];

  struct Pending {
    bool present;
    char name[kNameSize];
    Value value;
    uint32_t ageMs;
  };
  Pending pending_;
};

}  // namespace domain

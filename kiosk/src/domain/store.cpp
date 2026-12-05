#include "domain/store.h"

#include <cstring>

#include "domain/text.h"
#include "domain/time.h"

namespace domain {
namespace {

constexpr float kValueEpsilon = 0.05f;

bool equalValue(const Value& a, const Value& b) {
  if (a.kind != b.kind) {
    return false;
  }
  switch (a.kind) {
    case ValueKind::weather: {
      const WeatherValue& x = a.weather;
      const WeatherValue& y = b.weather;
      const float dt = x.temperatureC - y.temperatureC;
      const float dh = x.highC - y.highC;
      const float dl = x.lowC - y.lowC;
      const float big = dt > 0 ? dt : -dt;
      const float bigH = dh > 0 ? dh : -dh;
      const float bigL = dl > 0 ? dl : -dl;
      return big < kValueEpsilon && bigH < kValueEpsilon && bigL < kValueEpsilon &&
             x.isDay == y.isDay && equalText(x.condition, y.condition);
    }
    case ValueKind::homeassistant:
      return a.homeassistant.on == b.homeassistant.on &&
             a.homeassistant.brightness == b.homeassistant.brightness &&
             equalText(a.homeassistant.entity, b.homeassistant.entity);
    case ValueKind::none:
    default:
      return true;
  }
}

void clearRecord(Record& record) {
  record.name[0] = '\0';
  record.title[0] = '\0';
  record.kind = ValueKind::none;
  record.stalenessMs = 0;
  record.ageMs = 0;
  record.receivedAtMs = 0;
  record.hasValue = false;
  record.status = Status::unknown;
  record.revision = 0;
  record.busy = false;
  record.value = Value();
  record.failure = Failure{};
}

}  // namespace

Store::Store() : count_(0), nextRevision_(0) {
  for (uint8_t i = 0; i < kMaxTiles; ++i) {
    clearRecord(records_[i]);
    clearRecord(scratch_[i]);
  }
  pending_.present = false;
  pending_.name[0] = '\0';
  pending_.ageMs = 0;
}

void Store::reset() {
  for (uint8_t i = 0; i < kMaxTiles; ++i) {
    clearRecord(records_[i]);
    clearRecord(scratch_[i]);
  }
  count_ = 0;
  nextRevision_ = 0;
  pending_.present = false;
  pending_.name[0] = '\0';
  pending_.ageMs = 0;
}

int Store::indexOf(const char* name) const {
  if (name == nullptr) {
    return -1;
  }
  for (uint8_t i = 0; i < count_; ++i) {
    if (equalText(records_[i].name, name)) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

Status Store::derive(const Record& record, uint32_t nowMs) {
  // A failure wins over the value it sits beside, so a broken tile keeps showing
  // its last good value with a warning. applyState clears the flag, so a state that
  // arrives after a failure is the thing that ends it: the two are applied in
  // arrival order, which is the whole rule.
  if (record.failure.present) {
    return Status::failed;
  }
  if (!record.hasValue) {
    return Status::unknown;
  }
  // A staleness of zero means the hub sent no window, which reads as "no window".
  if (record.stalenessMs == 0) {
    return Status::current;
  }
  const uint32_t age = record.ageMs + elapsed(nowMs, record.receivedAtMs);
  if (age >= record.stalenessMs) {
    return Status::stale;
  }
  return Status::current;
}

Status Store::statusOf(uint8_t index, uint32_t nowMs) const {
  if (index >= count_) {
    return Status::unknown;
  }
  return derive(records_[index], nowMs);
}

uint32_t Store::refreshStatus(Record& record, uint32_t nowMs) {
  const Status next = derive(record, nowMs);
  if (next == record.status) {
    return 0;
  }
  record.status = next;
  record.revision = ++nextRevision_;
  return 1;
}

ValueKind Store::kindOf(const char* name) const {
  const int index = indexOf(name);
  return index < 0 ? ValueKind::none : records_[index].kind;
}

uint32_t Store::applyConfig(const Config& config, uint32_t nowMs) {
  uint32_t bumped = 0;
  uint8_t next = 0;

  for (uint8_t i = 0; i < config.count && next < kMaxTiles; ++i) {
    const ConfigEntry& entry = config.entries[i];
    Record& dst = scratch_[next];
    const int old = indexOf(entry.name);

    if (old >= 0) {
      dst = records_[old];
      bool changed = false;
      if (!equalText(dst.title, entry.title)) {
        copyText(dst.title, entry.title);
        changed = true;
      }
      if (dst.stalenessMs != entry.stalenessMs) {
        dst.stalenessMs = entry.stalenessMs;
        changed = true;
      }
      if (dst.kind != entry.kind) {
        dst.kind = entry.kind;
        changed = true;
      }
      if (changed) {
        dst.revision = ++nextRevision_;
        bumped++;
      }
    } else {
      clearRecord(dst);
      copyText(dst.name, entry.name);
      copyText(dst.title, entry.title);
      dst.kind = entry.kind;
      dst.stalenessMs = entry.stalenessMs;
      dst.revision = ++nextRevision_;
      bumped++;
    }
    next++;
  }

  for (uint8_t i = 0; i < kMaxTiles; ++i) {
    records_[i] = scratch_[i];
  }
  count_ = next;

  // A changed staleness can cross a threshold on its own, and a rebuild can move a
  // tile. Both are repaint reasons with no message behind them.
  for (uint8_t i = 0; i < count_; ++i) {
    bumped += refreshStatus(records_[i], nowMs);
  }

  // A state that arrived before config named its utility lands now, with the age
  // it arrived with.
  if (pending_.present && indexOf(pending_.name) >= 0) {
    char name[kNameSize];
    copyText(name, pending_.name);
    const Value value = pending_.value;
    const uint32_t ageMs = pending_.ageMs;
    pending_.present = false;
    bumped += applyState(name, value, ageMs, nowMs);
  }

  return bumped;
}

uint32_t Store::applyState(const char* utility, const Value& value, uint32_t ageMs, uint32_t nowMs) {
  const int index = indexOf(utility);
  if (index < 0) {
    pending_.present = true;
    copyText(pending_.name, utility);
    pending_.value = value;
    pending_.ageMs = ageMs;
    return 0;
  }

  Record& record = records_[index];
  const bool changed = !record.hasValue || !equalValue(record.value, value);
  const Status before = record.status;

  record.value = value;
  record.ageMs = ageMs;
  record.receivedAtMs = nowMs;
  record.hasValue = true;
  record.failure.present = false;
  record.status = derive(record, nowMs);

  // One repaint per change, whichever of the two moved.
  if (changed || record.status != before) {
    record.revision = ++nextRevision_;
    return 1;
  }
  return 0;
}

uint32_t Store::applyFailure(const char* utility, const Failure& failure, uint32_t nowMs) {
  const int index = indexOf(utility);
  if (index < 0) {
    return 0;
  }

  Record& record = records_[index];
  const bool changed = !record.failure.present ||
                       !equalText(record.failure.code, failure.code) ||
                       !equalText(record.failure.message, failure.message) ||
                       record.failure.retryable != failure.retryable;
  const Status before = record.status;

  record.failure.present = true;
  record.failure.retryable = failure.retryable;
  copyText(record.failure.code, failure.code);
  copyText(record.failure.message, failure.message);
  record.status = derive(record, nowMs);

  if (changed || record.status != before) {
    record.revision = ++nextRevision_;
    return 1;
  }
  return 0;
}

uint32_t Store::setBusy(const char* utility, bool busy) {
  const int index = indexOf(utility);
  if (index < 0) {
    return 0;
  }
  Record& record = records_[index];
  if (record.busy == busy) {
    return 0;
  }
  record.busy = busy;
  record.revision = ++nextRevision_;
  return 1;
}

uint32_t Store::housekeep(uint32_t nowMs) {
  uint32_t bumped = 0;
  for (uint8_t i = 0; i < count_; ++i) {
    bumped += refreshStatus(records_[i], nowMs);
  }
  return bumped;
}

}  // namespace domain

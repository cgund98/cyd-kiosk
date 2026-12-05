#pragma once

#include <cstddef>
#include <cstdint>

#include "domain/limits.h"
#include "wire/json.h"

namespace wire {

// kNamespace is the leading part of every type. It is a constant, not a setting:
// two ends that disagree about the protocol cannot talk.
constexpr const char* kNamespace = "cyd-desk.v1";
constexpr const char* kSpecVersion = "1.0";
constexpr size_t kTypeSize = 48;

// TypeKind is the kind encoded in an event type.
enum class TypeKind : uint8_t { unknown = 0, state, intent, refused, failed, config };

// Envelope is a parsed CloudEvent. data is a view into the payload buffer, so the
// payload must outlive it.
struct Envelope {
  TypeKind kind;
  char type[kTypeSize];
  char utility[domain::kNameSize];
  char correlationId[domain::kCorrelationIdSize];
  bool hasCorrelation;
  bool hasAge;
  uint32_t ageMs;
  Json data;
};

// parseType splits a type into its kind and, for state and intent types, the
// utility name.
bool parseType(const char* type, TypeKind& kind, char* utility, size_t cap);

// parseEnvelope checks the specversion, parses the type, and validates that data is
// an object. It returns false for anything it would not act on, including messages
// from another producer on the same broker.
bool parseEnvelope(const char* payload, Envelope& out);

}  // namespace wire

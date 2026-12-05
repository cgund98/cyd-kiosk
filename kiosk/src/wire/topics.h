#pragma once

#include <cstddef>
#include <cstdint>

#include "domain/limits.h"

namespace wire {

// TopicKind is what a subscribed topic carries. The kiosk subscribes to one
// filter and sorts what arrives by kind.
enum class TopicKind : uint8_t { unknown = 0, state, event, config };

// kKioskIdSize bounds a kiosk id. It matches the hub's own topic-segment rule.
constexpr size_t kKioskIdSize = 24;
constexpr size_t kTopicSize = 64;

// validKioskId reports whether id is safe to use as a topic segment.
bool validKioskId(const char* id);

bool stateTopic(const char* kioskId, const char* utility, char* out, size_t cap);
bool eventTopic(const char* kioskId, char* out, size_t cap);
bool intentTopic(const char* kioskId, char* out, size_t cap);
bool configTopic(const char* kioskId, char* out, size_t cap);

// subscriptionFilter is kiosk/<id>/#: every topic this kiosk could care about.
bool subscriptionFilter(const char* kioskId, char* out, size_t cap);

// classifyTopic decides what an inbound topic carries and, for a state topic,
// which utility it belongs to. A topic for another kiosk is unknown.
TopicKind classifyTopic(const char* topic, const char* kioskId, char* utility, size_t cap);

}  // namespace wire

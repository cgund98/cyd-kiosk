#include "wire/topics.h"

#include <cstdio>
#include <cstring>

namespace wire {

bool validKioskId(const char* id) {
  if (id == nullptr || *id == '\0') {
    return false;
  }
  for (const char* p = id; *p != '\0'; ++p) {
    const bool ok = (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                    (*p >= '0' && *p <= '9') || *p == '_' || *p == '-';
    if (!ok) {
      return false;
    }
  }
  return true;
}

namespace {

bool make(const char* kioskId, const char* suffix, const char* utility, char* out, size_t cap) {
  if (out == nullptr || cap == 0) {
    return false;
  }
  const int written = utility == nullptr
                          ? std::snprintf(out, cap, "kiosk/%s/%s", kioskId, suffix)
                          : std::snprintf(out, cap, "kiosk/%s/%s/%s", kioskId, suffix, utility);
  if (written < 0 || static_cast<size_t>(written) >= cap) {
    out[0] = '\0';
    return false;
  }
  return true;
}

}  // namespace

bool stateTopic(const char* kioskId, const char* utility, char* out, size_t cap) {
  return make(kioskId, "state", utility, out, cap);
}

bool eventTopic(const char* kioskId, char* out, size_t cap) {
  return make(kioskId, "event", nullptr, out, cap);
}

bool intentTopic(const char* kioskId, char* out, size_t cap) {
  return make(kioskId, "intent", nullptr, out, cap);
}

bool configTopic(const char* kioskId, char* out, size_t cap) {
  return make(kioskId, "config", nullptr, out, cap);
}

bool subscriptionFilter(const char* kioskId, char* out, size_t cap) {
  if (out == nullptr || cap == 0) {
    return false;
  }
  const int written = std::snprintf(out, cap, "kiosk/%s/#", kioskId);
  if (written < 0 || static_cast<size_t>(written) >= cap) {
    out[0] = '\0';
    return false;
  }
  return true;
}

TopicKind classifyTopic(const char* topic, const char* kioskId, char* utility, size_t cap) {
  if (utility != nullptr && cap > 0) {
    utility[0] = '\0';
  }
  if (topic == nullptr || kioskId == nullptr) {
    return TopicKind::unknown;
  }

  const char* p = topic;
  if (std::strncmp(p, "kiosk/", 6) != 0) {
    return TopicKind::unknown;
  }
  p += 6;

  const size_t idLen = std::strlen(kioskId);
  if (std::strncmp(p, kioskId, idLen) != 0 || p[idLen] != '/') {
    return TopicKind::unknown;
  }
  p += idLen + 1;

  const char* slash = std::strchr(p, '/');
  const size_t leafLen = slash == nullptr ? std::strlen(p) : static_cast<size_t>(slash - p);

  if (leafLen == 5 && std::strncmp(p, "event", 5) == 0 && slash == nullptr) {
    return TopicKind::event;
  }
  if (leafLen == 6 && std::strncmp(p, "config", 6) == 0 && slash == nullptr) {
    return TopicKind::config;
  }
  if (leafLen == 5 && std::strncmp(p, "state", 5) == 0 && slash != nullptr) {
    if (utility == nullptr || cap == 0) {
      return TopicKind::unknown;
    }
    const char* name = slash + 1;
    if (*name == '\0' || std::strchr(name, '/') != nullptr) {
      return TopicKind::unknown;
    }
    const size_t nameLen = std::strlen(name);
    if (nameLen + 1 > cap) {
      return TopicKind::unknown;
    }
    std::memcpy(utility, name, nameLen + 1);
    return TopicKind::state;
  }

  return TopicKind::unknown;
}

}  // namespace wire

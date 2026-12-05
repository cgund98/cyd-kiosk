#include "wire/envelope.h"

#include <cstring>

#include "domain/text.h"

namespace wire {
namespace {

bool startsWith(const char* text, const char* prefix) {
  return std::strncmp(text, prefix, std::strlen(prefix)) == 0;
}

bool validUtility(const char* name) {
  if (name == nullptr || *name < 'a' || *name > 'z') {
    return false;
  }
  for (const char* p = name + 1; *p != '\0'; ++p) {
    const bool ok = (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '_';
    if (!ok) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool parseType(const char* type, TypeKind& kind, char* utility, size_t cap) {
  kind = TypeKind::unknown;
  if (utility != nullptr && cap > 0) {
    utility[0] = '\0';
  }
  if (type == nullptr) {
    return false;
  }

  const size_t prefixLen = std::strlen(kNamespace);
  if (std::strncmp(type, kNamespace, prefixLen) != 0 || type[prefixLen] != '.') {
    return false;
  }
  const char* rest = type + prefixLen + 1;

  if (std::strcmp(rest, "config") == 0) {
    kind = TypeKind::config;
    return true;
  }
  if (std::strcmp(rest, "error.refused") == 0) {
    kind = TypeKind::refused;
    return true;
  }
  if (std::strcmp(rest, "error.failed") == 0) {
    kind = TypeKind::failed;
    return true;
  }

  const char* name = nullptr;
  if (startsWith(rest, "state.")) {
    kind = TypeKind::state;
    name = rest + 6;
  } else if (startsWith(rest, "intent.")) {
    kind = TypeKind::intent;
    name = rest + 7;
  } else {
    return false;
  }

  if (!validUtility(name)) {
    kind = TypeKind::unknown;
    return false;
  }
  if (utility != nullptr && cap > 0) {
    domain::copyTextInto(utility, cap, name);
  }
  return true;
}

bool parseEnvelope(const char* payload, Envelope& out) {
  out.kind = TypeKind::unknown;
  out.type[0] = '\0';
  out.utility[0] = '\0';
  out.correlationId[0] = '\0';
  out.hasCorrelation = false;
  out.hasAge = false;
  out.ageMs = 0;
  out.data = Json();

  const Json root(payload);
  if (!root.isObject()) {
    return false;
  }

  char spec[8];
  if (!root.find("specversion").str(spec, sizeof(spec)) ||
      std::strcmp(spec, kSpecVersion) != 0) {
    return false;
  }

  char type[kTypeSize];
  if (!root.find("type").str(type, sizeof(type))) {
    return false;
  }

  TypeKind kind = TypeKind::unknown;
  char utility[domain::kNameSize];
  if (!parseType(type, kind, utility, sizeof(utility)) || kind == TypeKind::unknown) {
    return false;
  }

  const Json data = root.find("data");
  if (!data.isObject()) {
    return false;
  }

  out.kind = kind;
  domain::copyText(out.type, type);
  domain::copyText(out.utility, utility);

  const Json correlation = root.find("correlationid");
  if (correlation.valid() && correlation.str(out.correlationId, sizeof(out.correlationId))) {
    out.hasCorrelation = out.correlationId[0] != '\0';
  }

  const Json age = root.find("age");
  uint32_t ageMs = 0;
  if (age.uint32(&ageMs)) {
    out.hasAge = true;
    out.ageMs = ageMs;
  }

  out.data = data;
  return true;
}

}  // namespace wire

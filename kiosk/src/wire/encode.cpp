#include "wire/encode.h"

#include <cstdio>
#include <cstring>

#include "wire/envelope.h"

namespace wire {
namespace {

// append copies text into out at *offset, escaping what JSON cannot carry raw.
bool appendEscaped(char* out, size_t cap, size_t& offset, const char* text) {
  for (const char* p = text; *p != '\0'; ++p) {
    const char* piece = nullptr;
    char single[8];
    switch (*p) {
      case '"':
        piece = "\\\"";
        break;
      case '\\':
        piece = "\\\\";
        break;
      case '\n':
        piece = "\\n";
        break;
      case '\r':
        piece = "\\r";
        break;
      case '\t':
        piece = "\\t";
        break;
      default:
        if (static_cast<unsigned char>(*p) < 0x20) {
          std::snprintf(single, sizeof(single), "\\u%04x", static_cast<unsigned>(*p));
          piece = single;
        } else {
          single[0] = *p;
          single[1] = '\0';
          piece = single;
        }
        break;
    }
    const size_t length = std::strlen(piece);
    if (offset + length + 1 >= cap) {
      return false;
    }
    std::memcpy(out + offset, piece, length);
    offset += length;
  }
  out[offset] = '\0';
  return true;
}

bool appendRaw(char* out, size_t cap, size_t& offset, const char* text) {
  const size_t length = std::strlen(text);
  if (offset + length + 1 >= cap) {
    return false;
  }
  std::memcpy(out + offset, text, length);
  offset += length;
  out[offset] = '\0';
  return true;
}

}  // namespace

bool encodeIntent(const char* kioskId, const char* messageId, const char* intentId,
                  const domain::IntentRequest& request, char* out, size_t cap) {
  if (out == nullptr || cap == 0) {
    return false;
  }
  out[0] = '\0';
  size_t offset = 0;

  const bool ok =
      appendRaw(out, cap, offset, "{\"specversion\":\"") &&
      appendRaw(out, cap, offset, kSpecVersion) &&
      appendRaw(out, cap, offset, "\",\"id\":\"") &&
      appendRaw(out, cap, offset, messageId) &&
      appendRaw(out, cap, offset, "\",\"source\":\"/kiosk/") &&
      appendRaw(out, cap, offset, kioskId) &&
      appendRaw(out, cap, offset, "\",\"type\":\"") &&
      appendRaw(out, cap, offset, kNamespace) &&
      appendRaw(out, cap, offset, ".intent.") &&
      appendRaw(out, cap, offset, request.utility) &&
      appendRaw(out, cap, offset, "\",\"datacontenttype\":\"application/json\"") &&
      appendRaw(out, cap, offset, ",\"correlationid\":\"") &&
      appendRaw(out, cap, offset, intentId) &&
      appendRaw(out, cap, offset, "\",\"data\":{\"id\":\"") &&
      appendRaw(out, cap, offset, intentId) &&
      appendRaw(out, cap, offset, "\",\"target\":\"") &&
      appendEscaped(out, cap, offset, request.target) &&
      appendRaw(out, cap, offset, "\",\"verb\":\"") &&
      appendEscaped(out, cap, offset, request.verb) &&
      appendRaw(out, cap, offset, "\"}}");

  if (!ok) {
    out[0] = '\0';
    return false;
  }
  return true;
}

}  // namespace wire

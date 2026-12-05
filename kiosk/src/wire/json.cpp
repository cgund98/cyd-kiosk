#include "wire/json.h"

#include <cstring>

namespace wire {
namespace {

const char* skipSpace(const char* p) {
  while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
    ++p;
  }
  return p;
}

// skipString takes a pointer to the opening quote and returns one past the
// closing quote.
const char* skipString(const char* p) {
  ++p;
  while (*p != '\0' && *p != '"') {
    if (*p == '\\' && p[1] != '\0') {
      ++p;
    }
    ++p;
  }
  return (*p == '"') ? p + 1 : p;
}

const char* skipValue(const char* p) {
  p = skipSpace(p);
  switch (*p) {
    case '"':
      return skipString(p);
    case '{':
    case '[': {
      const char closer = (*p == '{') ? '}' : ']';
      p = skipSpace(p + 1);
      if (*p == closer) {
        return p + 1;
      }
      for (;;) {
        if (closer == '}') {
          p = skipSpace(p);
          if (*p != '"') {
            return p;
          }
          p = skipSpace(skipString(p));
          if (*p != ':') {
            return p;
          }
          p = skipValue(p + 1);
        } else {
          p = skipValue(p);
        }
        p = skipSpace(p);
        if (*p == ',') {
          ++p;
          continue;
        }
        return (*p == closer) ? p + 1 : p;
      }
    }
    default: {
      while (*p != '\0' && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\t' &&
             *p != '\n' && *p != '\r') {
        ++p;
      }
      return p;
    }
  }
}

bool keyEquals(const char* begin, const char* closingQuote, const char* key) {
  const size_t len = std::strlen(key);
  if (static_cast<size_t>(closingQuote - begin) != len) {
    return false;
  }
  return std::memcmp(begin, key, len) == 0;
}

int hexDigit(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  if (c >= 'A' && c <= 'F') {
    return c - 'A' + 10;
  }
  return -1;
}

}  // namespace

bool Json::isObject() const { return valid() && *begin_ == '{'; }

bool Json::isArray() const { return valid() && *begin_ == '['; }

Json Json::find(const char* key) const {
  if (!isObject()) {
    return Json();
  }

  const char* p = skipSpace(begin_ + 1);
  while (*p != '\0' && *p != '}') {
    if (*p != '"') {
      return Json();
    }
    const char* keyBegin = p + 1;
    const char* afterKey = skipString(p);
    p = skipSpace(afterKey);
    if (*p != ':') {
      return Json();
    }
    const char* valueBegin = skipSpace(p + 1);
    const char* valueEnd = skipValue(valueBegin);
    if (keyEquals(keyBegin, afterKey - 1, key)) {
      return Json(valueBegin, valueEnd);
    }
    p = skipSpace(valueEnd);
    if (*p == ',') {
      p = skipSpace(p + 1);
      continue;
    }
    break;
  }
  return Json();
}

Json Json::at(size_t index) const {
  if (!isArray()) {
    return Json();
  }

  const char* p = skipSpace(begin_ + 1);
  size_t i = 0;
  while (*p != '\0' && *p != ']') {
    const char* valueBegin = skipSpace(p);
    const char* valueEnd = skipValue(valueBegin);
    if (i == index) {
      return Json(valueBegin, valueEnd);
    }
    i++;
    p = skipSpace(valueEnd);
    if (*p == ',') {
      p = skipSpace(p + 1);
      continue;
    }
    break;
  }
  return Json();
}

size_t Json::size() const {
  if (!valid()) {
    return 0;
  }
  if (!isObject() && !isArray()) {
    return 0;
  }

  const char closer = isObject() ? '}' : ']';
  const char* p = skipSpace(begin_ + 1);
  size_t n = 0;
  while (*p != '\0' && *p != closer) {
    if (closer == '}') {
      if (*p != '"') {
        break;
      }
      p = skipSpace(skipString(p));
      if (*p != ':') {
        break;
      }
      p = skipValue(p + 1);
    } else {
      p = skipValue(p);
    }
    n++;
    p = skipSpace(p);
    if (*p == ',') {
      p = skipSpace(p + 1);
      continue;
    }
    break;
  }
  return n;
}

bool Json::str(char* out, size_t cap) const {
  if (!valid() || *begin_ != '"' || cap == 0) {
    return false;
  }

  size_t n = 0;
  for (const char* p = begin_ + 1; *p != '\0' && *p != '"'; ++p) {
    char c = *p;
    if (c == '\\' && p[1] != '\0') {
      ++p;
      switch (*p) {
        case 'n':
          c = '\n';
          break;
        case 't':
          c = '\t';
          break;
        case 'r':
          c = '\r';
          break;
        case 'b':
          c = '\b';
          break;
        case 'f':
          c = '\f';
          break;
        case 'u': {
          int value = 0;
          for (int i = 0; i < 4; ++i) {
            const int digit = hexDigit(p[1 + i]);
            if (digit < 0) {
              break;
            }
            value = value * 16 + digit;
          }
          // Only the ASCII range is kept. A payload with anything else in it is a
          // message this device could not draw anyway.
          c = (value > 0 && value < 0x80) ? static_cast<char>(value) : '?';
          p += 4;
          break;
        }
        default:
          c = *p;
          break;
      }
    }
    if (n + 1 < cap) {
      out[n++] = c;
    }
  }
  out[n] = '\0';
  return true;
}

bool Json::number(double* out) const {
  if (!valid() || out == nullptr) {
    return false;
  }

  const char* p = begin_;
  bool negative = false;
  if (*p == '-') {
    negative = true;
    ++p;
  }
  if (*p < '0' || *p > '9') {
    return false;
  }

  double value = 0;
  while (*p >= '0' && *p <= '9') {
    value = value * 10 + (*p - '0');
    ++p;
  }
  if (*p == '.') {
    ++p;
    double scale = 0.1;
    while (*p >= '0' && *p <= '9') {
      value += (*p - '0') * scale;
      scale /= 10;
      ++p;
    }
  }
  if (*p == 'e' || *p == 'E') {
    ++p;
    bool negativeExponent = false;
    if (*p == '+' || *p == '-') {
      negativeExponent = (*p == '-');
      ++p;
    }
    int exponent = 0;
    while (*p >= '0' && *p <= '9') {
      exponent = exponent * 10 + (*p - '0');
      ++p;
    }
    for (int i = 0; i < exponent; ++i) {
      value = negativeExponent ? value / 10 : value * 10;
    }
  }

  *out = negative ? -value : value;
  return true;
}

bool Json::boolean(bool* out) const {
  if (!valid()) {
    return false;
  }
  if (std::strncmp(begin_, "true", 4) == 0) {
    *out = true;
    return true;
  }
  if (std::strncmp(begin_, "false", 5) == 0) {
    *out = false;
    return true;
  }
  return false;
}

bool Json::uint32(uint32_t* out) const {
  if (!valid()) {
    return false;
  }

  const char* p = begin_;
  if (*p < '0' || *p > '9') {
    return false;
  }

  uint32_t value = 0;
  while (*p >= '0' && *p <= '9') {
    value = value * 10u + static_cast<uint32_t>(*p - '0');
    ++p;
  }
  if (*p == '.' || *p == 'e' || *p == 'E') {
    return false;
  }
  *out = value;
  return true;
}

}  // namespace wire

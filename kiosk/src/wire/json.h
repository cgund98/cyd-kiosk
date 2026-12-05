#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace wire {

// Json is a view over one JSON value inside a caller-owned, NUL-terminated buffer.
// Nothing is allocated and nothing is copied: every lookup is a scan over the
// bytes. Strings are unescaped only when the caller asks for a copy.
class Json {
 public:
  Json() : begin_(nullptr), end_(nullptr) {}
  Json(const char* begin, const char* end) : begin_(begin), end_(end) {}
  explicit Json(const char* text)
      : begin_(text), end_(text == nullptr ? nullptr : text + std::strlen(text)) {}

  bool valid() const { return begin_ != nullptr && end_ != nullptr && begin_ < end_; }
  bool isObject() const;
  bool isArray() const;

  // find returns an object member's value, or an invalid Json when it is absent.
  Json find(const char* key) const;

  // at returns the index'th array element, or an invalid Json when out of range.
  Json at(size_t index) const;

  // size is the number of object members or array elements.
  size_t size() const;

  // Each reader returns false when the value is the wrong type. str truncates to
  // the buffer rather than failing: a long message should not drop a whole event.
  bool str(char* out, size_t cap) const;
  bool number(double* out) const;
  bool boolean(bool* out) const;
  bool uint32(uint32_t* out) const;

 private:
  const char* begin_;
  const char* end_;
};

}  // namespace wire

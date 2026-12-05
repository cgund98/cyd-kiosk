// A test runner small enough to read. It is not a framework: a case registers
// itself, the binary runs every case in registration order, and the exit code is
// the number of failures.
#pragma once

#include <cstdio>
#include <cstring>
#include <vector>

namespace testing {

using Fn = void (*)();

struct Case {
  const char* name;
  Fn fn;
};

inline std::vector<Case>& cases() {
  static std::vector<Case> all;
  return all;
}

inline int& failures() {
  static int count = 0;
  return count;
}

inline const char*& currentCase() {
  static const char* name = "";
  return name;
}

struct Registrar {
  Registrar(const char* name, Fn fn) { cases().push_back(Case{name, fn}); }
};

inline void fail(const char* file, int line, const char* expression) {
  std::printf("  FAIL %s:%d in %s: %s\n", file, line, currentCase(), expression);
  failures()++;
}

inline int run() {
  for (const Case& c : cases()) {
    currentCase() = c.name;
    const int before = failures();
    c.fn();
    std::printf("%s %s\n", failures() == before ? "ok  " : "FAIL", c.name);
  }
  if (failures() == 0) {
    std::printf("\n%d cases passed\n", static_cast<int>(cases().size()));
    return 0;
  }
  std::printf("\n%d failures in %d cases\n", failures(), static_cast<int>(cases().size()));
  return 1;
}

}  // namespace testing

#define TEST(name)                                        \
  static void name();                                     \
  static ::testing::Registrar registrar_##name(#name, name); \
  static void name()

#define EXPECT_TRUE(expression)                                  \
  do {                                                           \
    if (!(expression)) {                                         \
      ::testing::fail(__FILE__, __LINE__, #expression);          \
    }                                                            \
  } while (0)

#define EXPECT_FALSE(expression) EXPECT_TRUE(!(expression))

#define EXPECT_EQ(expected, actual)                                            \
  do {                                                                         \
    const auto expected_ = (expected);                                          \
    const auto actual_ = (actual);                                              \
    if (!(expected_ == actual_)) {                                              \
      ::testing::fail(__FILE__, __LINE__, #expected " == " #actual);            \
    }                                                                          \
  } while (0)

#define EXPECT_STREQ(expected, actual)                                         \
  do {                                                                         \
    const char* expected_ = (expected);                                         \
    const char* actual_ = (actual);                                             \
    if (expected_ == nullptr || actual_ == nullptr ||                           \
        std::strcmp(expected_, actual_) != 0) {                                 \
      ::testing::fail(__FILE__, __LINE__, #expected " equals " #actual);        \
    }                                                                          \
  } while (0)

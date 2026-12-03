#pragma once
#include <cstdio>
#include <cstring>
#include <cstddef>
namespace test {
inline unsigned checks = 0;
inline unsigned failures = 0;
inline void check(bool condition, const char* expression, int line) {
  ++checks;
  if (!condition) { ++failures; std::fprintf(stderr, "line %d: %s\n", line, expression); }
}
struct Suite { const char* name; void (*run)(); };
// A binary with an existing no-argument entry can name its default suite.
// Every selected suite must execute at least one check.
template<std::size_t N>
int runSuites(int argc, char** argv, const Suite (&suites)[N], const char* defaultSuite = nullptr) {
  if (argc != 2 && !(argc == 1 && defaultSuite)) { return 2; }
  const char* selected = argc == 2 ? argv[1] : defaultSuite;
  bool found = false;
  if (std::strcmp(selected, "--verify-failure-path") == 0) {
    check(false, "Intentional Release failure probe", __LINE__);
    found = true;
  } else {
    for (const auto& suite : suites) {
      if (std::strcmp(selected, suite.name) == 0) { suite.run(); found = true; break; }
    }
  }
  if (!found) { return 2; }
  std::printf("%u checks; %u failures\n", checks, failures);
  if (checks == 0U) {
    std::fprintf(stderr, "Suite %s executed zero checks\n", selected);
    return 1;
  }
  return failures == 0U ? 0 : 1;
}
}
#define CHECK(expression) test::check(static_cast<bool>(expression), #expression, __LINE__)

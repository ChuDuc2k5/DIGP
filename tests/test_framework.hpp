#pragma once

#include <exception>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace test_framework {

using TestFunction = void (*)();

struct TestCase {
  string name;
  TestFunction function;
};

inline vector<TestCase>& registry() {
  static vector<TestCase> tests;
  return tests;
}

struct Registrar {
  Registrar(const char* name, TestFunction function) {
    registry().push_back({name, function});
  }
};

class Failure : public runtime_error {
 public:
  using runtime_error::runtime_error;
};

inline string location(const char* file, int line) {
  return string(file) + ":" + to_string(line) + ": ";
}

[[noreturn]] inline void fail(const char* file, int line,
                              const string& message) {
  throw Failure(location(file, line) + message);
}

template <typename Actual, typename Expected>
[[noreturn]] void fail_equal(const char* file, int line, const char* actual_expr,
                             const char* expected_expr, const Actual& actual,
                             const Expected& expected) {
  ostringstream output;
  output << "CHECK_EQ(" << actual_expr << ", " << expected_expr
         << ") failed: " << actual << " != " << expected;
  fail(file, line, output.str());
}

inline int run_all() {
  int passed = 0;
  int failed = 0;

  for (const auto& test : registry()) {
    try {
      test.function();
      ++passed;
      cout << "[PASS] " << test.name << '\n';
    } catch (const exception& error) {
      ++failed;
      cout << "[FAIL] " << test.name << ": " << error.what() << '\n';
    } catch (...) {
      ++failed;
      cout << "[FAIL] " << test.name << ": unknown exception\n";
    }
  }

  cout << "Summary: " << passed << " passed, " << failed << " failed\n";
  return failed == 0 ? 0 : 1;
}

}  // namespace test_framework

#define TEST_FRAMEWORK_CONCAT_INNER(a, b) a##b
#define TEST_FRAMEWORK_CONCAT(a, b) TEST_FRAMEWORK_CONCAT_INNER(a, b)

#define TEST_CASE(name)                                                        \
  static void TEST_FRAMEWORK_CONCAT(test_function_, __LINE__)();              \
  static const ::test_framework::Registrar TEST_FRAMEWORK_CONCAT(             \
      test_registrar_, __LINE__)(                                              \
      name, &TEST_FRAMEWORK_CONCAT(test_function_, __LINE__));                 \
  static void TEST_FRAMEWORK_CONCAT(test_function_, __LINE__)()

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      ::test_framework::fail(__FILE__, __LINE__,                               \
                             "CHECK(" #condition ") failed");                 \
    }                                                                          \
  } while (false)

#define CHECK_EQ(actual, expected)                                             \
  do {                                                                         \
    const auto& test_actual = (actual);                                        \
    const auto& test_expected = (expected);                                    \
    if (!(test_actual == test_expected)) {                                     \
      ::test_framework::fail_equal(__FILE__, __LINE__, #actual, #expected,     \
                                   test_actual, test_expected);                 \
    }                                                                          \
  } while (false)

#define CHECK_THROWS_AS(expression, exception_type)                            \
  do {                                                                         \
    bool test_caught_expected = false;                                         \
    try {                                                                      \
      (void)(expression);                                                      \
    } catch (const exception_type&) {                                          \
      test_caught_expected = true;                                             \
    } catch (...) {                                                            \
    }                                                                          \
    if (!test_caught_expected) {                                               \
      ::test_framework::fail(                                                  \
          __FILE__, __LINE__,                                                  \
          "CHECK_THROWS_AS(" #expression ", " #exception_type ") failed");  \
    }                                                                          \
  } while (false)

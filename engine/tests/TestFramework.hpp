#pragma once

// Minimal self-contained test harness: no external test framework, works on
// every platform the engine supports, prints a readable summary and returns a
// non-zero exit code when anything fails.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <ostream>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace vstgtest
{
    struct TestCase
    {
        std::string name;

        void (*function)();
    };

    inline std::vector<TestCase> &registry()
    {
        static std::vector<TestCase> tests;
        return tests;
    }

    inline bool &registrationEnabled()
    {
        static bool enabled = true;
        return enabled;
    }

    inline void registerTest(const char *name, void (*function)())
    {
        if (registrationEnabled()) { registry().push_back(TestCase{name, function}); }
    }

    struct Failure
    {
        std::string message;
    };

    inline int &failureCount()
    {
        static int count = 0;
        return count;
    }

    inline const char *&currentTest()
    {
        static const char *name = "";
        return name;
    }

    inline void fail(const char *file, int line, const std::string &message)
    {
        ++failureCount();
        std::fprintf(stderr, "    %s:%d: %s\n", file, line, message.c_str());
    }

    template<typename T, typename = void>
    struct IsStreamable : std::false_type {};

    template<typename T>
    struct IsStreamable<T, std::void_t<decltype(std::declval<std::ostream &>() << std::declval<const T &>())> >
            : std::true_type {};

    template<typename T>
    inline void printValue(std::ostream &stream, const T &value)
    {
        if constexpr (IsStreamable<T>::value) { stream << value; } else { stream << "<unprintable value>"; }
    }

    template<typename A, typename B>
    inline void checkEqual(const char *file, int line, const char *expression, const A &actual,
                           const B &expected)
    {
        if (!(actual == expected))
        {
            std::ostringstream stream;
            stream << expression << " mismatch: actual=";
            printValue(stream, actual);
            stream << " expected=";
            printValue(stream, expected);
            fail(file, line, stream.str());
        }
    }

    inline void checkNear(const char *file, int line, const char *expression, double actual, double expected,
                          double tolerance)
    {
        const double delta = actual > expected ? actual - expected : expected - actual;
        if (!(delta <= tolerance))
        {
            std::ostringstream stream;
            stream << expression << " out of tolerance: actual=" << actual << " expected=" << expected
                    << " tolerance=" << tolerance;
            fail(file, line, stream.str());
        }
    }

    inline void checkTrue(const char *file, int line, const char *expression, bool condition)
    {
        if (!condition) { fail(file, line, std::string("expected true: ") + expression); }
    }

    inline void checkFalse(const char *file, int line, const char *expression, bool condition)
    {
        if (condition) { fail(file, line, std::string("expected false: ") + expression); }
    }
} // namespace vstgtest

#define VSTG_TEST(name)                                                                              \
    static void name();                                                                              \
    static const bool vstg_register_##name =                                                         \
        (::vstgtest::registerTest(#name, &name), true);                                              \
    static void name()

#define VSTG_CHECK(condition)                                                                        \
    do {                                                                                             \
        if (!(condition)) {                                                                          \
            ::vstgtest::fail(__FILE__, __LINE__, "CHECK failed: " #condition);                       \
        }                                                                                            \
    } while (false)

#define VSTG_REQUIRE(condition)                                                                      \
    do {                                                                                             \
        if (!(condition)) {                                                                          \
            ::vstgtest::fail(__FILE__, __LINE__, "REQUIRE failed: " #condition);                     \
            return;                                                                                  \
        }                                                                                            \
    } while (false)

#define VSTG_CHECK_EQ(actual, expected)                                                              \
    ::vstgtest::checkEqual(__FILE__, __LINE__, #actual " == " #expected, (actual), (expected))

#define VSTG_CHECK_NEAR(actual, expected, tolerance)                                                 \
    ::vstgtest::checkNear(__FILE__, __LINE__, #actual " ~= " #expected, (actual), (expected),         \
                          (tolerance))

#define VSTG_CHECK_TRUE(condition) ::vstgtest::checkTrue(__FILE__, __LINE__, #condition, (condition))
#define VSTG_CHECK_FALSE(condition) ::vstgtest::checkFalse(__FILE__, __LINE__, #condition, (condition))

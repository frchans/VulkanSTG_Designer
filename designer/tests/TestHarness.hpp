#pragma once

// =============================================================================
// TestHarness — minimal dependency-free test harness for the Designer framework
// tests.
//
// The superproject vendors no test framework (no Catch2 / gtest), so this header
// provides just enough to write deterministic, self-reporting tests:
//
//   TEST(some_name) { ... }   registers a test case; the identifier is also the
//                             reported test name.
//   EXPECT(cond)              records a failure for the current test and keeps
//                             running.
//   CHECK(cond)               records a failure and returns from the test
//                             (fatal, like REQUIRE/ASSERT).
//   EXPECT_EQ(a, b)           equality with both values in the failure message.
//   EXPECT_NEAR(a, b, eps)    floating point comparison with an absolute epsilon.
//   WARN(message)             records a known framework defect. In normal (quick)
//                             mode it is reported but does not fail the suite; run
//                             with VSTG_DESIGNER_TESTS_STRICT=1 to promote all
//                             known-defect warnings to failures.
//   NOTE(message)             informational line in the report (never a failure).
//
// All checks report `file:line`, the per-test outcome is summarised by
// TestMain.cpp, and the process exits non-zero when any test failed. Test state
// lives in TestMain.cpp; the registry is a function-local static so it is safe
// to use from static initialisers in every translation unit.
// =============================================================================

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <cmath>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace vstg_test
{
    struct TestCase
    {
        std::string name;

        void (*function)();
    };

    struct TestResult
    {
        int failures{0};
        int warnings{0};
    };

    struct Registrar
    {
        Registrar(const char *name, void (*function)());
    };

    [[nodiscard]] std::vector<TestCase> &registry();

    // Called by the runner around each test function.
    void beginTest(const char *name);

    [[nodiscard]] TestResult endTest();

    [[nodiscard]] int totalChecks();

    [[nodiscard]] bool strictMode();

    void setStrictMode(bool strict);

    void recordFailure(const char *file, int line, const std::string &message);

    void recordWarning(const char *file, int line, const std::string &message);

    void recordNote(const std::string &message);

    // ---------------------------------------------------------------------------
    // Value rendering for failure messages. Types without a readable form degrade
    // to "<value>" instead of breaking compilation.
    // ---------------------------------------------------------------------------

    inline std::string describe(const std::string &value) { return value; }

    inline std::string describe(const char *value)
    {
        return value != nullptr ? std::string(value) : std::string("<null>");
    }

    inline std::string describe(const QString &value) { return value.toStdString(); }
    inline std::string describe(const QStringList &value) { return value.join(QStringLiteral(", ")).toStdString(); }

    inline std::string describe(const QJsonObject &value)
    {
        return QString::fromUtf8(QJsonDocument(value).toJson(QJsonDocument::Compact)).toStdString();
    }

    inline std::string describe(const QJsonArray &value)
    {
        return QString::fromUtf8(QJsonDocument(value).toJson(QJsonDocument::Compact)).toStdString();
    }

    template<typename T>
    std::string describe(const T &value)
    {
        if constexpr (std::is_same_v<T, bool>) { return value ? "true" : "false"; } else if constexpr (std::is_enum_v<
            T>) { return std::to_string(static_cast<long long>(value)); } else if constexpr (std::is_arithmetic_v<T>)
        {
            std::ostringstream stream;
            stream.precision(12);
            stream << value;
            return stream.str();
        } else { return "<value>"; }
    }

    // ---------------------------------------------------------------------------
    // Assertions (implemented by TestMain.cpp)
    // ---------------------------------------------------------------------------

    [[nodiscard]] bool checkCondition(const char *file, int line, const char *expression,
                                      bool condition);

    template<typename Expected, typename Actual>
    bool checkEqual(const char *file, int line, const char *expectedExpression,
                    const char *actualExpression, const Expected &expected, const Actual &actual)
    {
        if (expected == actual) return true;
        recordFailure(file, line, std::string("expected ") + expectedExpression + " == " +
                                  actualExpression + ", got " + describe(expected) + " vs " +
                                  describe(actual));
        return false;
    }

    template<typename Expected, typename Actual>
    bool checkNotEqual(const char *file, int line, const char *unexpectedExpression,
                       const char *actualExpression, const Expected &unexpected,
                       const Actual &actual)
    {
        if (!(unexpected == actual)) return true;
        recordFailure(file, line, std::string("expected ") + unexpectedExpression + " != " +
                                  actualExpression + ", both are " + describe(actual));
        return false;
    }

    [[nodiscard]] bool checkNear(const char *file, int line, const char *expectedExpression,
                                 const char *actualExpression, double expected, double actual,
                                 double tolerance);
} // namespace vstg_test

#define VSTG_TEST_DETAIL_CONCAT_INNER(a, b) a##b
#define VSTG_TEST_DETAIL_CONCAT(a, b) VSTG_TEST_DETAIL_CONCAT_INNER(a, b)

#define TEST(name)                                                                        \
    static void VSTG_TEST_DETAIL_CONCAT(vstgTest_, name)();                               \
    [[maybe_unused]] static const ::vstg_test::Registrar                                  \
        VSTG_TEST_DETAIL_CONCAT(vstgTestRegistrar_, name)(#name,                          \
                                                          &VSTG_TEST_DETAIL_CONCAT(vstgTest_, name)); \
    static void VSTG_TEST_DETAIL_CONCAT(vstgTest_, name)()

#define EXPECT(condition)                                                                 \
    (void)::vstg_test::checkCondition(__FILE__, __LINE__, #condition,                     \
                                      static_cast<bool>(condition))

#define EXPECT_TRUE(condition) EXPECT(condition)
#define EXPECT_FALSE(condition) EXPECT(!(static_cast<bool>(condition)))

#define CHECK(condition)                                                                  \
    do {                                                                                  \
        if (!::vstg_test::checkCondition(__FILE__, __LINE__, #condition,                  \
                                         static_cast<bool>(condition)))                    \
            return;                                                                       \
    } while (false)

#define EXPECT_EQ(expected, actual)                                                       \
    (void)::vstg_test::checkEqual(__FILE__, __LINE__, #expected, #actual, (expected),     \
                                  (actual))

#define CHECK_EQ(expected, actual)                                                        \
    do {                                                                                  \
        if (!::vstg_test::checkEqual(__FILE__, __LINE__, #expected, #actual, (expected),  \
                                     (actual)))                                            \
            return;                                                                       \
    } while (false)

#define EXPECT_NE(unexpected, actual)                                                     \
    (void)::vstg_test::checkNotEqual(__FILE__, __LINE__, #unexpected, #actual,            \
                                     (unexpected), (actual))

#define CHECK_NE(unexpected, actual)                                                      \
    do {                                                                                  \
        if (!::vstg_test::checkNotEqual(__FILE__, __LINE__, #unexpected, #actual,         \
                                        (unexpected), (actual)))                           \
            return;                                                                       \
    } while (false)

#define EXPECT_NEAR(expected, actual, tolerance)                                          \
    (void)::vstg_test::checkNear(__FILE__, __LINE__, #expected, #actual, (expected),      \
                                 (actual), (tolerance))

#define CHECK_NEAR(expected, actual, tolerance)                                           \
    do {                                                                                  \
        if (!::vstg_test::checkNear(__FILE__, __LINE__, #expected, #actual, (expected),   \
                                    (actual), (tolerance)))                                \
            return;                                                                       \
    } while (false)

#define WARN(message) ::vstg_test::recordWarning(__FILE__, __LINE__, (message))
#define NOTE(message) ::vstg_test::recordNote(message)

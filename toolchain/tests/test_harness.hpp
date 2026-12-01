#ifndef VSTG_TOOLCHAINS_TESTS_TEST_HARNESS_HPP_
#define VSTG_TOOLCHAINS_TESTS_TEST_HARNESS_HPP_

// Tiny dependency-free test harness used by the vstg_toolchains test suite.
// Each test executable registers VSTG_TEST cases and links this harness, which
// provides main() and a deterministic pass/fail report.

#include <exception>
#include <sstream>
#include <string>
#include <vector>

namespace vstg::test
{
    class TestFailure : public std::exception
    {
    public:
        explicit TestFailure(std::string message);

        ~TestFailure() override;

        [[nodiscard]] const char *what() const noexcept override;

    private:
        std::string message_;
    };

    struct TestCase
    {
        const char *name = nullptr;

        void (*function)() = nullptr;
    };

    std::vector<TestCase> &registry();

    struct Registrar
    {
        Registrar(const char *name, void (*function)());
    };

    /// Run every registered test.  Returns 0 when all pass, 1 otherwise.
    int runAllTests(int argc, char **argv);

    [[noreturn]] void failCheck(const std::string &message, const char *file, int line);

    template<typename Actual, typename Expected>
    void checkEqual(const Actual &actual,
                    const Expected &expected,
                    const char *actualExpression,
                    const char *expectedExpression,
                    const char *file,
                    int line)
    {
        if (actual == expected) { return; }
        std::ostringstream message;
        message << file << ":" << line << ": CHECK_EQ(" << actualExpression << ", " << expectedExpression
                << ") failed: " << actual << " != " << expected;
        throw TestFailure(message.str());
    }

    template<typename ExceptionType, typename Function>
    void checkThrows(Function &&function, const char *expression, const char *file, int line)
    {
        try { function(); } catch (const ExceptionType &) { return; } catch (const std::exception &other)
        {
            std::ostringstream message;
            message << file << ":" << line << ": CHECK_THROWS_AS(" << expression
                    << ") threw a different exception: " << other.what();
            throw TestFailure(message.str());
        } catch (...)
        {
            std::ostringstream message;
            message << file << ":" << line << ": CHECK_THROWS_AS(" << expression
                    << ") threw a non-std exception";
            throw TestFailure(message.str());
        }
        std::ostringstream message;
        message << file << ":" << line << ": CHECK_THROWS_AS(" << expression << ") did not throw";
        throw TestFailure(message.str());
    }
} // namespace vstg::test

#define VSTG_TEST(name)                                                          \
    static void name();                                                          \
    static const ::vstg::test::Registrar vstg_test_registrar_##name(#name, name); \
    static void name()

#define CHECK_TRUE(expression)                                                                    \
    do {                                                                                          \
        if (!(expression)) {                                                                      \
            ::vstg::test::failCheck(std::string("CHECK_TRUE failed: ") + #expression, __FILE__,   \
                                    __LINE__);                                                    \
        }                                                                                         \
    } while (false)

#define CHECK_FALSE(expression)                                                                   \
    do {                                                                                          \
        if ((expression)) {                                                                       \
            ::vstg::test::failCheck(std::string("CHECK_FALSE failed: ") + #expression, __FILE__,  \
                                    __LINE__);                                                    \
        }                                                                                         \
    } while (false)

#define CHECK_EQ(actual, expected) \
    ::vstg::test::checkEqual((actual), (expected), #actual, #expected, __FILE__, __LINE__)

#define CHECK_THROWS_AS(statement, exceptionType) \
    ::vstg::test::checkThrows<exceptionType>([&]() { (void)(statement); }, #statement, __FILE__, __LINE__)

#endif  // VSTG_TOOLCHAINS_TESTS_TEST_HARNESS_HPP_

#include "test_harness.hpp"

#include <iostream>
#include <utility>

namespace vstg::test
{
    TestFailure::TestFailure(std::string message) : message_(std::move(message)) {}

    TestFailure::~TestFailure() = default;

    const char *TestFailure::what() const noexcept { return message_.c_str(); }

    std::vector<TestCase> &registry()
    {
        static std::vector<TestCase> tests;
        return tests;
    }

    Registrar::Registrar(const char *name, void (*function)()) { registry().push_back(TestCase{name, function}); }

    void failCheck(const std::string &message, const char *file, int line)
    {
        std::ostringstream text;
        text << file << ":" << line << ": " << message;
        throw TestFailure(text.str());
    }

    int runAllTests(int /*argc*/, char ** /*argv*/)
    {
        const std::vector<TestCase> &tests = registry();
        std::size_t passed = 0;
        std::size_t failed = 0;
        std::cout << "Running " << tests.size() << " test case(s)\n";
        for (const TestCase &test: tests)
        {
            std::cout << "[ RUN      ] " << test.name << "\n";
            std::cout.flush();
            try
            {
                test.function();
                ++passed;
                std::cout << "[       OK ] " << test.name << "\n";
            } catch (const TestFailure &failure)
            {
                ++failed;
                std::cout << "[  FAILED  ] " << test.name << "\n  " << failure.what() << "\n";
            } catch (const std::exception &error)
            {
                ++failed;
                std::cout << "[  FAILED  ] " << test.name << " (unexpected exception): " << error.what() << "\n";
            } catch (...)
            {
                ++failed;
                std::cout << "[  FAILED  ] " << test.name << " (unexpected non-std exception)\n";
            }
            std::cout.flush();
        }
        std::cout << "\n" << passed << " passed, " << failed << " failed, " << tests.size() << " total\n";
        return failed == 0 ? 0 : 1;
    }
} // namespace vstg::test

int main(int argc, char **argv) { return vstg::test::runAllTests(argc, argv); }

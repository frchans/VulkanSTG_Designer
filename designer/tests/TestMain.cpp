// =============================================================================
// TestMain — process entry point and runner for the Designer framework tests.
//
// Responsibilities:
//   * force a headless Qt session (offscreen platform) before QApplication exists,
//   * put QStandardPaths into Qt's test mode (and a per-process application
//     name) so no test can read or write the developer's real Designer
//     configuration and concurrent suite runs cannot interfere with each other,
//   * create the one QApplication the framework classes need (QAction, styles,
//     palettes, signal/slot), then run every registered TEST() in registry order,
//   * report pass/fail per test plus a summary, and exit non-zero on failure.
//
// Tests are expected to be deterministic and fast: no network, no GUI windows, no
// timers, no sleeps. Optional arguments filter tests by substring, e.g.
//     vstg_designer_tests expression
//     vstg_designer_tests i18n shortcuts
// =============================================================================

#include "TestHarness.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>
#include <QtGlobal>

#include <cmath>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

namespace vstg_test
{
    namespace
    {
        struct Failure
        {
            std::string file;
            int line{0};
            std::string message;
        };

        struct Warning
        {
            std::string file;
            int line{0};
            std::string message;
        };

        struct State
        {
            std::vector<Failure> failures;
            std::vector<Warning> warnings;
            int checks{0};
            bool strict{false};
        };

        State &state()
        {
            static State instance;
            return instance;
        }

        void printFailure(const Failure &failure)
        {
            std::printf("           %s:%d: %s\n", failure.file.c_str(), failure.line,
                        failure.message.c_str());
        }
    } // namespace

    std::vector<TestCase> &registry()
    {
        static std::vector<TestCase> cases;
        return cases;
    }

    Registrar::Registrar(const char *name, void (*function)()) { registry().push_back({name, function}); }

    void beginTest(const char * /*name*/)
    {
        state().failures.clear();
        state().warnings.clear();
    }

    TestResult endTest()
    {
        TestResult result;
        result.failures = static_cast<int>(state().failures.size());
        result.warnings = static_cast<int>(state().warnings.size());
        for (const Warning &warning: state().warnings)
        {
            std::printf("           WARN %s:%d: %s\n", warning.file.c_str(), warning.line,
                        warning.message.c_str());
        }
        state().failures.clear();
        state().warnings.clear();
        return result;
    }

    int totalChecks() { return state().checks; }

    bool strictMode() { return state().strict; }

    void setStrictMode(bool strict) { state().strict = strict; }

    void recordFailure(const char *file, int line, const std::string &message)
    {
        Failure failure;
        failure.file = file != nullptr ? file : "<unknown>";
        failure.line = line;
        failure.message = message;
        state().failures.push_back(failure);
        printFailure(failure);
    }

    void recordWarning(const char *file, int line, const std::string &message)
    {
        if (state().strict)
        {
            recordFailure(file, line, std::string("[known framework defect] ") + message);
            return;
        }
        Warning warning;
        warning.file = file != nullptr ? file : "<unknown>";
        warning.line = line;
        warning.message = message;
        state().warnings.push_back(warning);
    }

    void recordNote(const std::string &message) { std::printf("           NOTE %s\n", message.c_str()); }

    bool checkCondition(const char *file, int line, const char *expression, bool condition)
    {
        ++state().checks;
        if (condition) return true;
        recordFailure(file, line, std::string("CHECK failed: ") + expression);
        return false;
    }

    bool checkNear(const char *file, int line, const char *expectedExpression,
                   const char *actualExpression, double expected, double actual,
                   double tolerance)
    {
        ++state().checks;
        if (std::fabs(expected - actual) <= tolerance) return true;
        recordFailure(file, line,
                      std::string("expected ") + expectedExpression + " ~= " + actualExpression +
                      ", got " + describe(expected) + " vs " + describe(actual) + " (tolerance " +
                      describe(tolerance) + ")");
        return false;
    }
} // namespace vstg_test

namespace
{
    bool matchesFilters(const std::string &name, const std::vector<std::string> &filters)
    {
        if (filters.empty()) return true;
        for (const std::string &filter: filters) { if (name.find(filter) != std::string::npos) return true; }
        return false;
    }
} // namespace

int main(int argc, char **argv)
{
    // Headless first: set before anything can create a platform integration.
    qputenv("QT_QPA_PLATFORM", "offscreen");
    // Test-mode standard paths are only honoured by Qt when the application
    // identity is set before QApplication and test mode is enabled first (macOS).
    QCoreApplication::setOrganizationName(QStringLiteral("VSTG"));
    // Unique application name per process: QStandardPaths test mode is still a
    // per-user directory, so two concurrent suite runs (e.g. a direct run and a
    // ctest run) would otherwise share one settings file and race.
    QCoreApplication::setApplicationName(
        QStringLiteral("VulkanSTG_Designer_Tests_%1").arg(QCoreApplication::applicationPid()));
    QStandardPaths::setTestModeEnabled(true);

    QApplication application(argc, argv);
    Q_UNUSED(application);

    const QString settingsPath =
            QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) +
            QStringLiteral("/designer.json");
    const bool isolated = settingsPath.contains(QStringLiteral("qttest"));
    const bool strict = qEnvironmentVariableIsSet("VSTG_DESIGNER_TESTS_STRICT");
    vstg_test::setStrictMode(strict);
    // Never leave a stale configuration behind from an earlier aborted run.
    QFile::remove(settingsPath);

    std::printf("VulkanSTG Designer framework tests\n");
    std::printf("  Qt %s | platform \"%s\" | %s mode\n", qVersion(),
                qgetenv("QT_QPA_PLATFORM").constData(), strict ? "strict" : "quick");
    std::printf("  config: %s%s\n", qPrintable(settingsPath),
                isolated ? " (Qt test mode)" : "  <-- WARNING: real user config");
    if (!isolated)
    {
        vstg_test::recordNote(
            "Qt test-mode path redirection is inactive; on-disk settings tests will refuse to "
            "run rather than touch the real user configuration.");
    }

    std::vector<std::string> filters;
    for (int index = 1; index < argc; ++index)
    {
        if (argv[index] != nullptr && argv[index][0] != '\0') { filters.emplace_back(argv[index]); }
    }

    int run = 0;
    int passed = 0;
    int failed = 0;
    int warnings = 0;
    for (const vstg_test::TestCase &test: vstg_test::registry())
    {
        if (!matchesFilters(test.name, filters)) continue;
        ++run;
        std::printf("[ RUN      ] %s\n", test.name.c_str());
        vstg_test::beginTest(test.name.c_str());
        try { test.function(); } catch (const std::exception &exception)
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     std::string("uncaught std::exception: ") + exception.what());
        } catch (...) { vstg_test::recordFailure(__FILE__, __LINE__, "uncaught non-standard exception"); }
        const vstg_test::TestResult result = vstg_test::endTest();
        if (result.failures == 0)
        {
            ++passed;
            std::printf("[       OK ] %s\n", test.name.c_str());
        } else
        {
            ++failed;
            std::printf("[  FAILED  ] %s (%d failure(s))\n", test.name.c_str(), result.failures);
        }
        warnings += result.warnings;
    }

    std::printf("\n[ SUMMARY ] %d test(s), %d passed, %d failed, %d warning(s), %d check(s)\n", run,
                passed, failed, warnings, vstg_test::totalChecks());
    if (!strict && warnings > 0)
    {
        std::printf(
            "[  KNOWN  ] %d known framework defect warning(s); rerun with "
            "VSTG_DESIGNER_TESTS_STRICT=1 to fail on them.\n",
            warnings);
    }
    if (run == 0)
    {
        std::printf("[  RESULT ] no test matched the filter arguments\n");
        return 2;
    }
    std::printf("[  RESULT ] %s\n", failed == 0 ? "PASSED" : "FAILED");

    // Cleanup: the suite exercises EditorSettings::save(); remove the per-process
    // test configuration directory so no state leaks between runs.
    QFile::remove(settingsPath);
    QDir(QFileInfo(settingsPath).absolutePath()).removeRecursively();
    return failed == 0 ? 0 : 1;
}

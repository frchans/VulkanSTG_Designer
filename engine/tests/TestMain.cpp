#include "TestFramework.hpp"

#include <cstdio>
#include <cstring>
#include <string>

#include "vstg/Version.hpp"

int main(int argc, char** argv) {
    const char* filter = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--filter") == 0 && i + 1 < argc) {
            filter = argv[++i];
        } else if (std::strcmp(argv[i], "--list") == 0) {
            for (const auto& test : vstgtest::registry()) {
                std::printf("%s\n", test.name.c_str());
            }
            return 0;
        } else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            std::printf("usage: %s [--filter SUBSTRING] [--list]\n", argv[0]);
            return 0;
        }
    }

    std::printf("VulkanSTG_Engine tests (v%d.%d.%d)\n", vstg::kVersionMajor, vstg::kVersionMinor,
                vstg::kVersionPatch);
    int executed = 0;
    int failedTests = 0;
    for (const auto& test : vstgtest::registry()) {
        if (filter != nullptr && test.name.find(filter) == std::string::npos) {
            continue;
        }
        ++executed;
        std::printf("[ RUN      ] %s\n", test.name.c_str());
        const int before = vstgtest::failureCount();
        vstgtest::currentTest() = test.name.c_str();
        try {
            test.function();
        } catch (const std::exception& exception) {
            vstgtest::fail(__FILE__, __LINE__, std::string("uncaught exception: ") + exception.what());
        } catch (...) {
            vstgtest::fail(__FILE__, __LINE__, "uncaught unknown exception");
        }
        const int failures = vstgtest::failureCount() - before;
        if (failures == 0) {
            std::printf("[       OK ] %s\n", test.name.c_str());
        } else {
            ++failedTests;
            std::printf("[  FAILED  ] %s (%d check%s failed)\n", test.name.c_str(), failures,
                        failures == 1 ? "" : "s");
        }
    }
    std::printf("\n%d test(s) executed, %d failed, %d check failure(s)\n", executed, failedTests,
                vstgtest::failureCount());
    return failedTests == 0 && vstgtest::failureCount() == 0 ? 0 : 1;
}

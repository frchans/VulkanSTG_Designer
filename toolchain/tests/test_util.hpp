#ifndef VSTG_TOOLCHAINS_TESTS_TEST_UTIL_HPP_
#define VSTG_TOOLCHAINS_TESTS_TEST_UTIL_HPP_

// Shared helpers for the vstg_toolchains tests: fixture paths and RAII temp
// directories.  Header-only so every test executable stays self-contained.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <stdexcept>
#include <system_error>
#include <vector>

#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/path_util.hpp"

#ifndef VSTG_TEST_FIXTURES_DIR
#error "VSTG_TEST_FIXTURES_DIR must be defined by the tests CMakeLists.txt"
#endif

namespace vstg::test
{
    namespace fs = std::filesystem;

    /// Absolute path of tests/fixtures/<relative>.
    inline fs::path fixturePath(std::string_view relative = {})
    {
        const fs::path root(VSTG_TEST_FIXTURES_DIR);
        if (relative.empty()) { return root; }
        return root / fs::path(std::string(relative));
    }

    /// Unique temporary directory removed (recursively) on destruction.
    class TempDir
    {
    public:
        TempDir()
        {
            static std::atomic<std::uint64_t> counter{0};
            const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
            const std::string name = "vstg-test-" + std::to_string(static_cast<long long>(ticks)) + "-" +
                                     std::to_string(counter.fetch_add(1, std::memory_order_relaxed));
            std::error_code error;
            path_ = fs::temp_directory_path(error) / name;
            if (error) { path_ = fs::path(".") / name; }
            fs::create_directories(path_, error);
            if (error) { throw std::runtime_error("cannot create test temp directory: " + error.message()); }
        }

        ~TempDir()
        {
            std::error_code ignored;
            std::filesystem::remove_all(path_, ignored);
        }

        TempDir(const TempDir &) = delete;

        TempDir &operator=(const TempDir &) = delete;

        [[nodiscard]] const fs::path &path() const noexcept { return path_; }
        [[nodiscard]] fs::path file(std::string_view relative) const { return path_ / fs::path(std::string(relative)); }

        void write(std::string_view relative, std::string_view contents) const
        {
            vstg::toolchains::writeTextFile(file(relative), contents);
        }

        void writeBytes(std::string_view relative, const std::vector<std::uint8_t> &bytes) const
        {
            vstg::toolchains::writeFileBytes(file(relative), bytes);
        }

    private:
        fs::path path_;
    };

    /// Sorted '/'-separated relative paths of all regular files below `root`.
    inline std::vector<std::string> listFiles(const fs::path &root)
    {
        std::vector<std::string> files = vstg::toolchains::collectRegularFiles(root);
        std::sort(files.begin(), files.end());
        return files;
    }
} // namespace vstg::test

#endif  // VSTG_TOOLCHAINS_TESTS_TEST_UTIL_HPP_

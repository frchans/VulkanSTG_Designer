#pragma once

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "vstg/core/Input.hpp"

namespace vstgtest
{
    inline std::filesystem::path sampleContentDir()
    {
        const char *fromEnvironment = std::getenv("VSTG_TEST_CONTENT_DIR");
        if (fromEnvironment != nullptr && *fromEnvironment != '\0') { return std::filesystem::path(fromEnvironment); }
#ifdef VSTG_TEST_CONTENT_DIR
        return std::filesystem::path(VSTG_TEST_CONTENT_DIR);
#else
        return std::filesystem::path("assets/content");
#endif
    }

    inline std::filesystem::path makeTempDir(const std::string &prefix)
    {
        static std::atomic<unsigned> counter{0};
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::filesystem::path base = std::filesystem::temp_directory_path();
        for (int attempt = 0; attempt < 100; ++attempt)
        {
            const std::filesystem::path candidate =
                    base / (prefix + "_" + std::to_string(stamp) + "_" +
                            std::to_string(counter.fetch_add(1)));
            std::error_code error;
            if (std::filesystem::create_directories(candidate, error)) { return candidate; }
        }
        throw std::runtime_error("cannot create temporary directory for tests");
    }

    inline void removeTree(const std::filesystem::path &path)
    {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }

    inline void writeTextFile(const std::filesystem::path &path, const std::string &text)
    {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        if (!stream) { throw std::runtime_error("cannot write test file " + path.string()); }
        stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    }

    inline std::vector<std::uint8_t> readBinaryFile(const std::filesystem::path &path)
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        if (!stream) { throw std::runtime_error("cannot read file " + path.string()); }
        const auto size = stream.tellg();
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        stream.seekg(0, std::ios::beg);
        if (!bytes.empty())
        {
            stream.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        }
        return bytes;
    }

    // Small deterministic pseudo-random input generator for scripted gameplay tests.
    struct ScriptedInput
    {
        std::uint32_t state{0x12345678u};

        std::uint32_t next()
        {
            state = state * 1664525u + 1013904223u;
            return state;
        }

        vstg::InputFrame frame(int tick) const
        {
            vstg::InputFrame input;
            if ((tick / 45) % 2 == 0) input.press(vstg::Button::Right);
            else input.press(vstg::Button::Left);
            if ((tick / 30) % 3 == 0) input.press(vstg::Button::Down);
            if (tick % 4 < 3) input.press(vstg::Button::Shot);
            if (tick % 240 == 200) input.press(vstg::Button::Bomb);
            if (tick % 90 == 30) input.press(vstg::Button::Slow);
            return input;
        }
    };
} // namespace vstgtest

// =============================================================================
// Tests for vstg::core UTF-8 helpers and the GameFont / FontLibrary text stack.
//
// No Vulkan device is required: font loading, metrics, measuring and wrapping
// are pure CPU paths. Drawing is exercised only when the renderer has an active
// frame (a stub renderer in the standalone verification harness); with a
// default-constructed Renderer2D the draw calls are asserted to be safe no-ops.
//
// A tiny clean-room TTF is embedded below (base64, see kFixtureFontBase64):
// 1000 units/em, ascender 800, descender -200, Latin advance 600 (= 12 px at
// pixelSize 20), space 300 (= 6 px), CJK advance 1000 (= 20 px). It covers
// a-z, 0-9, ".,!?-", selected CJK ideographs/kana/hangul and CJK punctuation,
// which makes every expected metric in this file an exact integer. Additional
// tests use a real system font when one is installed and skip gracefully
// otherwise (VSTG_TEST_FONT overrides the search).
// =============================================================================

#include "TestFramework.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "TestUtils.hpp"
#include "vstg/core/Utf8.hpp"
#include "vstg/gfx/Font.hpp"
#include "vstg/gfx/Renderer.hpp"

using namespace vstg;

namespace
{
    // ---- embedded fixture font -------------------------------------------------

    const char *const kFixtureFontBase64[] = {
        "AAEAAAAKAIAAAwAgT1MvMkfNTskAAAEoAAAAYGNtYXBxfUVBAAAClAAAAYpnbHlm9y/xlgAABNgAAAkKaGVhZDFltk4AAACsAAAA"
        "NmhoZWEHCgN/AAAA5AAAACRobXR4bAIU8AAAAYgAAAEMbG9jYWbVZJkAAAQgAAAAtm1heHAAXAAGAAABCAAAACBuYW1lsiCSygAA"
        "DeQAAAGtcG9zdKBQe4kAAA+UAAADlgABAAAAAQAAiHrdzl8PPPUAAwPoAAAAAOczOVkAAAAA5zM5WQAy/84DtgLuAAAAAwACAAAA"
        "AAAAAAEAAAMg/zgAAAPoADIAMgO2AAEAAAAAAAAAAAAAAAAAAAAsAAEAAABaAAQAAQAAAAAAAgAAAAAAAAAAAAAAAAAAAAAAAwMm"
        "AZAABQAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABCQcAAAAAABAAAAAAPz8/PwAAACD/DAMg/zgAAAMgAMgA"
        "AAAAAAAAAAH0ArwAAAAgAAACWAA8ASwAAAJYAGQCWABkAlgAZAJYAGQCWABkAlgAZAJYAGQCWABkAlgAZAJYAGQCWABkAlgAZAJY"
        "AGQCWABkAlgAZAJYAGQCWABkAlgAZAJYAGQCWABkAlgAZAJYAGQCWABkAlgAZAJYAGQCWABkAlgAZAJYAGQCWABkAlgAZAJYAGQC"
        "WABkAlgAZAJYAGQCWABkAlgAZAJYAGQCWABkAlgAZAJYAGQCWABkA+gAMgAyADIAMgAyADIAMgAyADIAMgAyADIAMgAyADIAMgAy"
        "ADIAMgAyADIAMgAyADIAMgAyADIAMgAyADIAMgAyADIAMgAyADIAMgAyADIAMgAyADIAMgAyADIAMgAyAAAAAgAAAAMAAAAUAAMA"
        "AQAAABQABAF2AAAAUABAAAUAEAAhAC4AOQA/AHowAjANMEIwRDBGMEgwVTBXMFkwWzBdMPxOAE4JThZOLU6MTpRPYFbbWX1iEWXl"
        "Zyx1TIqerACwmLLkt3y5yLwUwKz/DP//AAAAIAAsADAAPwBhMAEwDDBCMEQwRjBIMEowVzBZMFswXTD8TgBOCU4WTi1OjE6UT2BW"
        "21l9YhFl5WcsdUyKnqwAsJiy5Ld8uci8FMCs/wz//wAAAAD/7P/q/6EAANBLz/fP9s/1z/QAAM/tz+zP68/qz12yK7Iksh6yBrGg"
        "sZuw0alTprWeH5pRmQuK6XWaVE1Ptk1rSNRGiUQ+P6cBSgABAFAAUgAAAAAAAABQAAAAAAAAAAAAAABIAAAAAAAAAAAAAAAAAAAA"
        "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAQAoACcAKgAmAFUAVAA9AD4ASAA/AEkAQABKAEEASwBC"
        "AEwAQwAAAAAADQANABoAJwA0AEEATgBbAGgAdQCCAI8AnACpALYAwwDQAN0A6gD3AQQBEQEeASsBOAFFAVIBXwFsAXkBhgGTAaAB"
        "rQG6AccB1AHhAe4B+wIIAhUCIgIvAjwCSQJWAmMCcAJ9AooClwKkArECvgLLAtgC5QLyAv8DDAMZAyYDMwNAA00DWgNnA3QDgQOO"
        "A5sDqAO1A8IDzwPcA+kD9gQDBBAEHQQqBDcERARRBF4EawR4BIUAAAABADwAAAIcArwAAwAAMxEhETwB4AK8/UQAAAEAZAAAAfQC"
        "WAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQAAAH0AlgAAwAAMxEhEWQBkAJY/agAAAEAZAAA"
        "AfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQAAAH0AlgAAwAAMxEhEWQBkAJY/agAAAEA"
        "ZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQAAAH0AlgAAwAAMxEhEWQBkAJY/agA"
        "AAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQAAAH0AlgAAwAAMxEhEWQBkAJY"
        "/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQAAAH0AlgAAwAAMxEhEWQB"
        "kAJY/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQAAAH0AlgAAwAAMxEh"
        "EWQBkAJY/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQAAAH0AlgAAwAA"
        "MxEhEWQBkAJY/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQAAAH0AlgA"
        "AwAAMxEhEWQBkAJY/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQAAAH0"
        "AlgAAwAAMxEhEWQBkAJY/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAABAGQA"
        "AAH0AlgAAwAAMxEhEWQBkAJY/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2oAAAB"
        "AGQAAAH0AlgAAwAAMxEhEWQBkAJY/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZACWP2o"
        "AAABAGQAAAH0AlgAAwAAMxEhEWQBkAJY/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFkAZAC"
        "WP2oAAABAGQAAAH0AlgAAwAAMxEhEWQBkAJY/agAAAEAZAAAAfQCWAADAAAzESERZAGQAlj9qAAAAQBkAAAB9AJYAAMAADMRIRFk"
        "AZACWP2oAAABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAXESERMgOEMgMg/OAAAQAy/84DtgLuAAMAABcR"
        "IREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAXESERMgOEMgMg/OAAAQAy/84DtgLuAAMA"
        "ABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAXESERMgOEMgMg/OAAAQAy/84DtgLu"
        "AAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAXESERMgOEMgMg/OAAAQAy/84D"
        "tgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAXESERMgOEMgMg/OAAAQAy"
        "/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAXESERMgOEMgMg/OAA"
        "AQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAXESERMgOEMgMg"
        "/OAAAQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAXESERMgOE"
        "MgMg/OAAAQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAXESER"
        "MgOEMgMg/OAAAQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gADAAAX"
        "ESERMgOEMgMg/OAAAQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC7gAD"
        "AAAXESERMgOEMgMg/OAAAQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/OA7YC"
        "7gADAAAXESERMgOEMgMg/OAAAQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEAMv/O"
        "A7YC7gADAAAXESERMgOEMgMg/OAAAQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzgAAEA"
        "Mv/OA7YC7gADAAAXESERMgOEMgMg/OAAAQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDIDIPzg"
        "AAEAMv/OA7YC7gADAAAXESERMgOEMgMg/OAAAQAy/84DtgLuAAMAABcRIREyA4QyAyD84AABADL/zgO2Au4AAwAAFxEhETIDhDID"
        "IPzgAAEAMv/OA7YC7gADAAAXESERMgOEMgMg/OAAAAAAAAwAlgABAAAAAAABAAwAAAABAAAAAAACAAcADAABAAAAAAADABgAEwAB"
        "AAAAAAAEABQAKwABAAAAAAAFAAsAPwABAAAAAAAGABMASgADAAEECQABABgAXQADAAEECQACAA4AdQADAAEECQADADAAgwADAAEE"
        "CQAEACgAswADAAEECQAFABYA2wADAAEECQAGACYA8VZTVEcgRml4dHVyZVJlZ3VsYXJWU1RHIEZpeHR1cmUgUmVndWxhciAxLjBW"
        "U1RHIEZpeHR1cmUgUmVndWxhclZlcnNpb24gMS4wVlNUR0ZpeHR1cmUtUmVndWxhcgBWAFMAVABHACAARgBpAHgAdAB1AHIAZQBS"
        "AGUAZwB1AGwAYQByAFYAUwBUAEcAIABGAGkAeAB0AHUAcgBlACAAUgBlAGcAdQBsAGEAcgAgADEALgAwAFYAUwBUAEcAIABGAGkA"
        "eAB0AHUAcgBlACAAUgBlAGcAdQBsAGEAcgBWAGUAcgBzAGkAbwBuACAAMQAuADAAVgBTAFQARwBGAGkAeAB0AHUAcgBlAC0AUgBl"
        "AGcAdQBsAGEAcgAAAAACAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAFoAAAADAQIBAwEEAQUBBgEHAQgBCQEKAQsBDAEN"
        "AQ4BDwEQAREBEgETARQBFQEWARcBGAEZARoBGwEcAR0BHgEfASABIQEiASMBJAElASYBJwEoASkBKgErASwBLQEuAS8BMAExATIB"
        "MwE0ATUBNgE3ATgBOQE6ATsBPAE9AT4BPwFAAUEBQgFDAUQBRQFGAUcBSAFJAUoBSwFMAU0BTgFPAVABUQFSAVMBVAFVAVYBVwFY"
        "AVkHdW5pMDA2MQd1bmkwMDYyB3VuaTAwNjMHdW5pMDA2NAd1bmkwMDY1B3VuaTAwNjYHdW5pMDA2Nwd1bmkwMDY4B3VuaTAwNjkH"
        "dW5pMDA2QQd1bmkwMDZCB3VuaTAwNkMHdW5pMDA2RAd1bmkwMDZFB3VuaTAwNkYHdW5pMDA3MAd1bmkwMDcxB3VuaTAwNzIHdW5p"
        "MDA3Mwd1bmkwMDc0B3VuaTAwNzUHdW5pMDA3Ngd1bmkwMDc3B3VuaTAwNzgHdW5pMDA3OQd1bmkwMDdBB3VuaTAwMzAHdW5pMDAz"
        "MQd1bmkwMDMyB3VuaTAwMzMHdW5pMDAzNAd1bmkwMDM1B3VuaTAwMzYHdW5pMDAzNwd1bmkwMDM4B3VuaTAwMzkHdW5pMDAyRQd1"
        "bmkwMDJDB3VuaTAwMjEHdW5pMDAzRgd1bmkwMDJEB3VuaTRFMDAHdW5pNEU4Qwd1bmk0RTA5B3VuaTU2REIHdW5pNEU5NAd1bmk2"
        "MjExB3VuaTRGNjAHdW5pNTk3RAd1bmk0RTJEB3VuaTRFMTYHdW5pNzU0Qwd1bmk2NUU1B3VuaTY3MkMHdW5pOEE5RQd1bmkzMDQy"
        "B3VuaTMwNDQHdW5pMzA0Ngd1bmkzMDQ4B3VuaTMwNEEHdW5pMzA0Qgd1bmkzMDREB3VuaTMwNEYHdW5pMzA1MQd1bmkzMDUzB3Vu"
        "aTMwNTUHdW5pMzA1Nwd1bmkzMDU5B3VuaTMwNUIHdW5pMzA1RAd1bmkzMDRDB3VuaTMwNEUHdW5pMzA1MAd1bmkzMDUyB3VuaTMw"
        "NTQHdW5pQUMwMAd1bmlCMDk4B3VuaUIyRTQHdW5pQjc3Qwd1bmlCOUM4B3VuaUJDMTQHdW5pQzBBQwd1bmkzMDAyB3VuaTMwMDEH"
        "dW5pRkYwQwd1bmkzMDBDB3VuaTMwMEQHdW5pMzBGQwAA"
    };

    std::vector<std::uint8_t> decodeBase64(std::string_view encoded)
    {
        auto valueOf = [](char character) -> int
        {
            if (character >= 'A' && character <= 'Z') return character - 'A';
            if (character >= 'a' && character <= 'z') return character - 'a' + 26;
            if (character >= '0' && character <= '9') return character - '0' + 52;
            if (character == '+') return 62;
            if (character == '/') return 63;
            return -1;
        };
        std::vector<std::uint8_t> bytes;
        bytes.reserve(encoded.size() * 3u / 4u + 3u);
        std::uint32_t buffer = 0;
        int bits = 0;
        for (const char character: encoded)
        {
            if (character == '=') { break; }
            const int value = valueOf(character);
            if (value < 0)
            {
                continue; // whitespace / line breaks between chunks
            }
            buffer = (buffer << 6u) | static_cast<std::uint32_t>(value);
            bits += 6;
            if (bits >= 8)
            {
                bits -= 8;
                bytes.push_back(static_cast<std::uint8_t>((buffer >> bits) & 0xFFu));
            }
        }
        return bytes;
    }

    std::vector<std::uint8_t> fixtureFontBytes()
    {
        std::string encoded;
        for (const char *chunk: kFixtureFontBase64) { encoded += chunk; }
        return decodeBase64(encoded);
    }

    // Writes the embedded font once per process; the temp directory is removed on
    // process exit (tests never depend on the file outliving the run).
    struct FixtureFont
    {
        std::filesystem::path directory{};
        std::filesystem::path file{};

        FixtureFont()
        {
            directory = vstgtest::makeTempDir("vstg_font_fixture");
            file = directory / "vstg_fixture.ttf";
            const std::vector<std::uint8_t> bytes = fixtureFontBytes();
            std::ofstream stream(file, std::ios::binary | std::ios::trunc);
            if (!stream) { throw std::runtime_error("cannot write fixture font to " + file.string()); }
            stream.write(reinterpret_cast<const char *>(bytes.data()),
                         static_cast<std::streamsize>(bytes.size()));
            if (!stream) { throw std::runtime_error("cannot write fixture font bytes"); }
        }

        ~FixtureFont()
        {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
        }

        FixtureFont(const FixtureFont &) = delete;

        FixtureFont &operator=(const FixtureFont &) = delete;
    };

    const std::filesystem::path &fixtureFontPath()
    {
        static const FixtureFont fixture;
        return fixture.file;
    }

    // Renderer + font library pair used by every font test. No initialization is
    // performed, so this stays valid on machines without a Vulkan device.
    struct FontContext
    {
        gfx::Renderer2D renderer{};
        gfx::FontLibrary library{renderer};
    };

    gfx::GameFont *loadFixtureFont(FontContext &context, int pixelSize = 20)
    {
        return context.library.load(fixtureFontPath(), pixelSize);
    }

    // ---- system font discovery (best effort) -----------------------------------

    std::vector<std::filesystem::path> systemFontCandidates()
    {
        std::vector<std::filesystem::path> candidates;
        const char *environment = std::getenv("VSTG_TEST_FONT");
        if (environment != nullptr && *environment != '\0') { candidates.emplace_back(environment); }
#ifdef VSTG_TEST_ASSET_DIR
        const std::filesystem::path assetFontDir =
                std::filesystem::path(VSTG_TEST_ASSET_DIR) / "fonts";
        std::error_code assetError;
        if (std::filesystem::is_directory(assetFontDir, assetError))
        {
            for (const auto &entry: std::filesystem::directory_iterator(assetFontDir, assetError))
            {
                const auto extension = entry.path().extension().string();
                if (extension == ".ttf" || extension == ".otf") { candidates.push_back(entry.path()); }
            }
        }
#endif
        static const char *const known[] = {
            "/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
            "/System/Library/Fonts/Geneva.ttf",
            "/System/Library/Fonts/Monaco.ttf",
            "/System/Library/Fonts/Supplemental/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        };
        for (const char *path: known)
        {
            std::error_code error;
            if (std::filesystem::is_regular_file(path, error)) { candidates.emplace_back(path); }
        }
        return candidates;
    }

    // Returns the first system font from `candidates` that FontLibrary can load,
    // or nullptr when there is none (test then skips instead of failing).
    gfx::GameFont *loadFirstSystemFont(FontContext &context,
                                       const std::vector<std::filesystem::path> &candidates,
                                       int pixelSize)
    {
        for (const std::filesystem::path &path: candidates)
        {
            if (gfx::GameFont *font = context.library.load(path, pixelSize)) { return font; }
        }
        return nullptr;
    }

    // A system font that actually contains CJK glyphs, for the multilingual metric
    // checks. Returns nullptr when none is available.
    std::vector<std::filesystem::path> cjkFontCandidates()
    {
        static const char *const known[] = {
            "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
            "/System/Library/Fonts/PingFang.ttc",
            "/System/Library/Fonts/Hiragino Sans GB.ttc",
            "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        };
        std::vector<std::filesystem::path> candidates;
        for (const char *path: known)
        {
            std::error_code error;
            if (std::filesystem::is_regular_file(path, error)) { candidates.emplace_back(path); }
        }
        return candidates;
    }
} // namespace

// ===========================================================================
// UTF-8 codec
// ===========================================================================

VSTG_TEST (Utf8DecodesAsciiAndMultibyte){
    {
        const core::Utf8Codepoint decoded = core::decode("A", 0);
        VSTG_CHECK_TRUE(decoded.valid);
        VSTG_CHECK_EQ(decoded.length, static_cast<std::size_t>(1));
        VSTG_CHECK_EQ(decoded.codepoint, static_cast<std::uint32_t>(0x41u));

    }
    {
        // "é" = U+00E9, "中" = U+4E2D, "😀" = U+1F600.
        const core::Utf8Codepoint decoded = core::decode("\xC3\xA9", 0);
        VSTG_CHECK_TRUE(decoded.valid);
        VSTG_CHECK_EQ(decoded.length, static_cast<std::size_t>(2));
        VSTG_CHECK_EQ(decoded.codepoint, static_cast<std::uint32_t>(0x00E9u));

    }
    {
        const core::Utf8Codepoint decoded = core::decode("\xE4\xB8\xAD", 0);
        VSTG_CHECK_TRUE(decoded.valid);
        VSTG_CHECK_EQ(decoded.length, static_cast<std::size_t>(3));
        VSTG_CHECK_EQ(decoded.codepoint, static_cast<std::uint32_t>(0x4E2Du));

    }
    {
        const core::Utf8Codepoint decoded = core::decode("\xF0\x9F\x98\x80", 0);
        VSTG_CHECK_TRUE(decoded.valid);
        VSTG_CHECK_EQ(decoded.length, static_cast<std::size_t>(4));
        VSTG_CHECK_EQ(decoded.codepoint, static_cast<std::uint32_t>(0x1F600u));

    }
    {
        // Offset decoding: the second code point of a mixed string.
        const std::string_view text = "a\xE4\xB8\xAD\xF0\x9F\x98\x80";
        std::size_t offset = 0;
        VSTG_CHECK_EQ(core::nextCodepoint(text, offset), static_cast<std::uint32_t>(U'a'));
        VSTG_CHECK_EQ(offset, static_cast<std::size_t>(1));
        VSTG_CHECK_EQ(core::nextCodepoint(text, offset), static_cast<std::uint32_t>(0x4E2Du));
        VSTG_CHECK_EQ(offset, static_cast<std::size_t>(4));
        VSTG_CHECK_EQ(core::nextCodepoint(text, offset), static_cast<std::uint32_t>(0x1F600u));
        VSTG_CHECK_EQ(offset, text.size());
        VSTG_CHECK_EQ(core::codepointCount(text), static_cast<std::size_t>(3));

    }
    {
        // Decoding past the end is a total operation.
        const core::Utf8Codepoint decoded = core::decode("a", 1);
        VSTG_CHECK_TRUE(decoded.atEnd());
        VSTG_CHECK_EQ(decoded.length, static_cast<std::size_t>(0));

    }
    {
        const core::Utf8Codepoint decoded = core::decode("a", 99);
        VSTG_CHECK_TRUE(decoded.atEnd());

    }
}

VSTG_TEST (Utf8RejectsMalformedInput)
{
    // Overlong, surrogate, out-of-range, truncated and stray bytes.
    static const char *const invalid[] = {
        "\xC0\x80", // overlong NUL
        "\xE0\x80\x80", // overlong 3-byte
        "\xED\xA0\x80", // UTF-16 surrogate U+D800
        "\xF4\x90\x80\x80", // U+110000, above the Unicode range
        "\xF5\x80\x80\x80", // invalid lead byte
        "\xE4\xB8", // truncated 3-byte sequence
        "\x80", // stray continuation byte
        "ok\xFFok", // invalid byte in the middle
    };
    for (const char *text: invalid) { VSTG_CHECK_FALSE(core::isValid(text)); }
    // The decoder reports U+FFFD and consumes exactly one byte per bad byte.
    {
        const core::Utf8Codepoint decoded = core::decode("\xC0\x80", 0);
        VSTG_CHECK_FALSE(decoded.valid);
        VSTG_CHECK_EQ(decoded.codepoint, core::kReplacementCharacter);
        VSTG_CHECK_EQ(decoded.length, static_cast<std::size_t>(1));
    }
    VSTG_CHECK_EQ(core::codepointCount("\xE4\xB8"), static_cast<std::size_t>(2));

    // isValid() accepts every well-formed shape, including 1/2/3/4-byte forms.
    VSTG_CHECK_TRUE(core::isValid(""));
    VSTG_CHECK_TRUE(core::isValid("plain ascii"));
    VSTG_CHECK_TRUE(core::isValid("\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80"));
    VSTG_CHECK_FALSE(core::isValid("\xE4\xB8")); // truncated sequence
}

VSTG_TEST (Utf8EncodeRoundTripsEveryScalarValue)
{
    char encoded[4]{};
    for (std::uint32_t codepoint = 1; codepoint <= 0x10FFFFu; ++codepoint)
    {
        if (codepoint >= 0xD800u && codepoint <= 0xDFFFu)
        {
            VSTG_CHECK_EQ(core::encode(codepoint, encoded), static_cast<std::size_t>(0));
            continue;
        }
        const std::size_t length = core::encode(codepoint, encoded);
        VSTG_CHECK_TRUE(length >= 1 && length <= 4);
        const core::Utf8Codepoint decoded = core::decode(std::string_view(encoded, length), 0);
        if (!decoded.valid)
        {
            VSTG_CHECK_EQ(codepoint, core::kReplacementCharacter); // never happens
            break;
        }
        if (decoded.codepoint != codepoint || decoded.length != length)
        {
            VSTG_CHECK_EQ(decoded.codepoint, codepoint);
            VSTG_CHECK_EQ(decoded.length, length);
            break;
        }
    }
    // Surrogates / invalid scalar values are rejected, fromCodepoint() degrades
    // to U+FFFD instead of producing invalid UTF-8.
    VSTG_CHECK_EQ(core::encode(0xD800u, encoded), static_cast<std::size_t>(0));
    VSTG_CHECK_EQ(core::encode(0x110000u, encoded), static_cast<std::size_t>(0));
    VSTG_CHECK_EQ(core::fromCodepoint(0x4E2Du), std::string("\xE4\xB8\xAD"));
    VSTG_CHECK_TRUE(core::isValid(core::fromCodepoint(0xD800u)));
    VSTG_CHECK_EQ(core::fromCodepoint(0xD800u), core::fromCodepoint(core::kReplacementCharacter));

    std::string built;
    core::append(built, static_cast<std::uint32_t>(U'a'));
    core::append(built, static_cast<std::uint32_t>(0x4E2Du));
    core::append(built, static_cast<std::uint32_t>(0x1F600u));
    VSTG_CHECK_TRUE(core::isValid(built));
    VSTG_CHECK_EQ(core::codepointCount(built), static_cast<std::size_t>(3));
}

VSTG_TEST (Utf8CodepointRangeIterates)
{
    std::vector<std::uint32_t> values;
    std::vector<bool> validity;
    for (const core::Utf8Codepoint &codepoint: core::codepoints("a\xE4\xB8\xAD\xF0\x9F\x98\x80"))
    {
        values.push_back(codepoint.codepoint);
        validity.push_back(codepoint.valid);
    }
    VSTG_REQUIRE(values.size() == 3);
    VSTG_CHECK_EQ(values[0], static_cast<std::uint32_t>(U'a'));
    VSTG_CHECK_EQ(values[1], static_cast<std::uint32_t>(0x4E2Du));
    VSTG_CHECK_EQ(values[2], static_cast<std::uint32_t>(0x1F600u));
    VSTG_CHECK_TRUE(validity[0] && validity[1] && validity[2]);

    // Malformed bytes become individual U+FFFD entries.
    std::size_t replacementCount = 0;
    std::size_t iterationCount = 0;
    for (const core::Utf8Codepoint &codepoint: core::codepoints("a\xFF\x80z"))
    {
        ++iterationCount;
        if (!codepoint.valid && codepoint.codepoint == core::kReplacementCharacter) { ++replacementCount; }
    }
    VSTG_CHECK_EQ(iterationCount, static_cast<std::size_t>(4));
    VSTG_CHECK_EQ(replacementCount, static_cast<std::size_t>(2));

    std::size_t emptyCount = 0;
    for ([[maybe_unused]] const core::Utf8Codepoint &codepoint: core::codepoints("")) { ++emptyCount; }
    VSTG_CHECK_EQ(emptyCount, static_cast<std::size_t>(0));
}

// ===========================================================================
// Font metrics / measuring (no GPU required)
// ===========================================================================

VSTG_TEST (FixtureFontLoadsWithExactMetrics)
{
    FontContext context;
    gfx::GameFont *font = loadFixtureFont(context, 20);
    VSTG_REQUIRE(font != nullptr);
    VSTG_CHECK_TRUE(font->valid());
    VSTG_CHECK_TRUE(font->error().empty());
    VSTG_CHECK_NEAR(font->ascent(1.0f), 16.0f, 0.001f);
    VSTG_CHECK_NEAR(font->descent(1.0f), 4.0f, 0.001f);
    VSTG_CHECK_NEAR(font->lineHeight(1.0f), 20.0f, 0.001f);
    // Everything scales linearly.
    VSTG_CHECK_NEAR(font->ascent(2.0f), 32.0f, 0.001f);
    VSTG_CHECK_NEAR(font->descent(2.0f), 8.0f, 0.001f);
    VSTG_CHECK_NEAR(font->lineHeight(2.0f), 40.0f, 0.001f);

    // Glyph coverage of the fixture: Latin, CJK, punctuation in, uppercase out.
    VSTG_CHECK_TRUE(font->hasGlyph(static_cast<std::uint32_t>(U'a')));
    VSTG_CHECK_TRUE(font->hasGlyph(static_cast<std::uint32_t>(0x4E2Du))); // 中
    VSTG_CHECK_TRUE(font->hasGlyph(static_cast<std::uint32_t>(0x3001u))); // 、
    VSTG_CHECK_TRUE(font->hasGlyph(static_cast<std::uint32_t>(0xAC00u))); // 가
    VSTG_CHECK_FALSE(font->hasGlyph(static_cast<std::uint32_t>(U'Z'))); // not in the subset
    VSTG_CHECK_FALSE(font->hasGlyph(static_cast<std::uint32_t>(0x0041u))); // 'A'
    VSTG_CHECK_FALSE(font->hasGlyph(static_cast<std::uint32_t>(0)));
}

VSTG_TEST (FixtureFontMeasureText)
{
    FontContext context;
    gfx::GameFont *font = loadFixtureFont(context, 20);
    VSTG_REQUIRE(font != nullptr);

    VSTG_CHECK_NEAR(font->measureText(""), 0.0f, 0.001f);
    VSTG_CHECK_NEAR(font->measureText("hello"), 60.0f, 0.001f); // 5 * 12 px
    VSTG_CHECK_NEAR(font->measureText("hello "), 60.0f, 0.001f); // trailing spaces trimmed
    VSTG_CHECK_NEAR(font->measureText("hello world"), 126.0f, 0.001f); // 60 + 6 + 60
    VSTG_CHECK_NEAR(font->measureText("\xE4\xBD\xA0\xE5\xA5\xBD\xE4\xB8\x96\xE7\x95\x8C"), 80.0f,
                    0.001f); // 你好世界: 4 * 20 px
    VSTG_CHECK_NEAR(font->measureText("\xE4\xBD\xA0" "a"), 32.0f, 0.001f); // 你 + a
    // measureText reports the widest visual line, explicit newlines included.
    VSTG_CHECK_NEAR(font->measureText("hello\nhi"), 60.0f, 0.001f);
    VSTG_CHECK_NEAR(font->measureText("a\r\nhello"), 60.0f, 0.001f);
    // Trailing whitespace (spaces and tabs) is trimmed from measured widths...
    VSTG_CHECK_NEAR(font->measureText("\t"), 0.0f, 0.001f);
    VSTG_CHECK_NEAR(font->measureText("a\t"), 12.0f, 0.001f);
    // ...while a tab in the middle jumps to the next 4-space tab stop:
    // tabWidth = 4 * 6 px = 24 px, pen after 'a' is 12 px, so the tab adds 12 px.
    VSTG_CHECK_NEAR(font->measureText("a\tb"), 36.0f, 0.001f);
    VSTG_CHECK_NEAR(font->measureText("\tb"), 36.0f, 0.001f);
    VSTG_CHECK_NEAR(font->measureText("hello", 2.0f), 120.0f, 0.001f);
    // Invalid UTF-8 must not produce negative/NaN widths.
    VSTG_CHECK_NEAR(font->measureText("\xFF\xFE"), 0.0f, 0.001f);
    VSTG_CHECK_TRUE(std::isfinite(font->measureText("a\xFF" "b")));
}

VSTG_TEST (FixtureFontMeasureTextIsMonotonic)
{
    FontContext context;
    gfx::GameFont *font = loadFixtureFont(context, 20);
    VSTG_REQUIRE(font != nullptr);

    // Each sample is a prefix-extension of the previous one within its script,
    // so width must never shrink as text grows.
    const auto checkNonDecreasing = [&](const std::vector<std::string> &samples)
    {
        for (std::size_t index = 1; index < samples.size(); ++index)
        {
            const float previous = font->measureText(samples[index - 1]);
            const float current = font->measureText(samples[index]);
            VSTG_CHECK_TRUE(current >= previous - 0.001f);
        }
    };
    checkNonDecreasing({
        "a", "ab", "abc", "hello", "hello ", "hello w", "hello wo",
        "hello world"
    });
    checkNonDecreasing({
        std::string("\xE4\xBD\xA0"), // 你
        std::string("\xE4\xBD\xA0\xE5\xA5\xBD"), // 你好
        std::string("\xE4\xBD\xA0\xE5\xA5\xBD\xE4\xB8\x96\xE7\x95\x8C")
    });
    checkNonDecreasing({
        std::string("ab\xE4\xBD\xA0"),
        std::string("ab\xE4\xBD\xA0\xE5\xA5\xBD")
    });

    // Prefixes of one string never shrink either.
    const std::string text = "wrap the text";
    float previous = 0.0f;
    for (std::size_t length = 0; length <= text.size(); ++length)
    {
        const float width = font->measureText(std::string_view(text).substr(0, length));
        VSTG_CHECK_TRUE(width >= previous - 0.001f);
        previous = width;
    }
}

VSTG_TEST (FixtureFontCountLines)
{
    FontContext context;
    gfx::GameFont *font = loadFixtureFont(context, 20);
    VSTG_REQUIRE(font != nullptr);

    // maxWidth <= 0 disables automatic wrapping; explicit newlines still split.
    VSTG_CHECK_EQ(font->countLines("", 1.0f, 0.0f), 0);
    VSTG_CHECK_EQ(font->countLines("hello", 1.0f, 0.0f), 1);
    VSTG_CHECK_EQ(font->countLines("hello world", 1.0f, 0.0f), 1);
    VSTG_CHECK_EQ(font->countLines("hello\nworld", 1.0f, 0.0f), 2);
    VSTG_CHECK_EQ(font->countLines("a\n\nb", 1.0f, 0.0f), 3);
    VSTG_CHECK_EQ(font->countLines("a\n", 1.0f, 0.0f), 1); // trailing newline adds no extra line

    // Latin breaks at spaces.
    VSTG_CHECK_EQ(font->countLines("hello world", 1.0f, 126.0f), 1);
    VSTG_CHECK_EQ(font->countLines("hello world", 1.0f, 70.0f), 2);
    VSTG_CHECK_EQ(font->countLines("hello world", 1.0f, 66.0f), 2);
    // No spaces to break at -> hard break every 3 glyphs: hel / lo / wor / ld.
    VSTG_CHECK_EQ(font->countLines("hello world", 1.0f, 40.0f), 4);
    VSTG_CHECK_EQ(font->countLines("hello", 1.0f, 40.0f), 2); // hel / lo

    // CJK breaks anywhere.
    VSTG_CHECK_EQ(font->countLines("\xE4\xBD\xA0\xE5\xA5\xBD\xE4\xB8\x96\xE7\x95\x8C", 1.0f, 80.0f),
                  1);
    VSTG_CHECK_EQ(font->countLines("\xE4\xBD\xA0\xE5\xA5\xBD\xE4\xB8\x96\xE7\x95\x8C", 1.0f, 40.0f),
                  2);
    VSTG_CHECK_EQ(font->countLines("\xE4\xBD\xA0\xE5\xA5\xBD\xE4\xB8\x96\xE7\x95\x8C", 1.0f, 20.0f),
                  4);
    // Mixed Latin/CJK: Latin words stay intact, CJK may start a new line.
    VSTG_CHECK_EQ(font->countLines("ab\xE4\xBD\xA0\xE5\xA5\xBD", 1.0f, 44.0f), 2);
    // A single glyph wider than maxWidth still occupies exactly one line.
    VSTG_CHECK_EQ(font->countLines("\xE4\xBD\xA0", 1.0f, 5.0f), 1);
    VSTG_CHECK_EQ(font->countLines("hello", 1.0f, 5.0f), 5);
}

VSTG_TEST (FixtureFontKinsokuKeepsPunctuationWithPrevious)
{
    FontContext context;
    gfx::GameFont *font = loadFixtureFont(context, 20);
    VSTG_REQUIRE(font != nullptr);

    // "ab。c" at 40 px: "ab" would fill 36 px and leave "。c" on the next line.
    // Kinsoku moves 'b' down with the period -> "a" / "b。" / "c" (3 lines).
    // Without the rule the ASCII-only wrapper would emit 2 lines.
    VSTG_CHECK_EQ(font->countLines("ab\xE3\x80\x82" "c", 1.0f, 40.0f), 3);
    // '。' never starts a line: "你好。" cannot wrap as "你好" / "。".
    VSTG_CHECK_EQ(font->countLines("\xE4\xBD\xA0\xE5\xA5\xBD\xE3\x80\x82", 1.0f, 45.0f), 2);
}

VSTG_TEST (FontLibraryCachesAndReportsErrors)
{
    FontContext context;
    const std::filesystem::path &fixture = fixtureFontPath();

    gfx::GameFont *first = context.library.load(fixture, 20);
    VSTG_REQUIRE(first != nullptr);
    gfx::GameFont *second = context.library.load(fixture, 20);
    VSTG_CHECK_TRUE(second == first); // cached, same object
    VSTG_CHECK_TRUE(context.library.find(fixture, 20) == first);
    VSTG_CHECK_TRUE(context.library.find(fixture, 21) == nullptr);
    VSTG_CHECK_TRUE(context.library.lastError().empty());

    gfx::GameFont *larger = context.library.load(fixture, 40);
    VSTG_REQUIRE(larger != nullptr);
    VSTG_CHECK_TRUE(larger != first);
    VSTG_CHECK_NEAR(larger->lineHeight(1.0f), 40.0f, 0.001f);
    VSTG_CHECK_NEAR(first->lineHeight(1.0f), 20.0f, 0.001f);

    // Failures set lastError() and return nullptr.
    VSTG_CHECK_TRUE(context.library.load(fixture, 0) == nullptr);
    VSTG_CHECK_FALSE(context.library.lastError().empty());

    gfx::FontRequest missing;
    missing.file = fixture.parent_path() / "does_not_exist.ttf";
    missing.pixelSize = 20;
    VSTG_CHECK_TRUE(context.library.load(missing) == nullptr);
    VSTG_CHECK_FALSE(context.library.lastError().empty());

    gfx::FontRequest emptyPath;
    emptyPath.pixelSize = 20;
    VSTG_CHECK_TRUE(context.library.load(emptyPath) == nullptr);

    // A file that is not a font at all must be rejected cleanly.
    const std::filesystem::path bogus = fixture.parent_path() / "bogus.ttf";
    {
        std::ofstream stream(bogus, std::ios::binary | std::ios::trunc);
        const char text[] = "this is not a truetype font";
        stream.write(text, static_cast<std::streamsize>(sizeof(text) - 1u));
    }
    VSTG_CHECK_TRUE(context.library.load(bogus, 20) == nullptr);
    VSTG_CHECK_FALSE(context.library.lastError().empty());

    // clear() drops the cache.
    context.library.clear();
    VSTG_CHECK_TRUE(context.library.find(fixture, 20) == nullptr);
    gfx::GameFont *reloaded = context.library.load(fixture, 20);
    VSTG_REQUIRE(reloaded != nullptr);
    VSTG_CHECK_TRUE(reloaded->valid());
}

VSTG_TEST (GameFontDefaultIsInvalidButSafe)
{
    gfx::GameFont font;
    VSTG_CHECK_FALSE(font.valid());
    VSTG_CHECK_FALSE(font.error().empty());
    VSTG_CHECK_NEAR(font.lineHeight(), 0.0f, 0.001f);
    VSTG_CHECK_NEAR(font.ascent(), 0.0f, 0.001f);
    VSTG_CHECK_NEAR(font.descent(), 0.0f, 0.001f);
    VSTG_CHECK_NEAR(font.measureText("anything"), 0.0f, 0.001f);
    VSTG_CHECK_EQ(font.countLines("anything", 1.0f, 100.0f), 0);
    VSTG_CHECK_FALSE(font.hasGlyph(static_cast<std::uint32_t>(U'a')));
    // Moved-from fonts are also safe.
    gfx::GameFont moved = std::move(font);
    VSTG_CHECK_FALSE(font.valid());
    VSTG_CHECK_FALSE(moved.valid());
}

// ===========================================================================
// Drawing (needs an active frame; otherwise the calls are safe no-ops)
// ===========================================================================

VSTG_TEST (FontDrawCallsAreSafe)
{
    FontContext context;
    gfx::GameFont *font = loadFixtureFont(context, 20);
    VSTG_REQUIRE(font != nullptr);
    const bool frameActive = context.renderer.frameActive();

    // Empty / invalid text and non-positive scale must never crash.
    font->drawText(context.renderer, "", Vec2f{10.0f, 10.0f}, Color::White);
    font->drawText(context.renderer, "hello", Vec2f{10.0f, 10.0f}, Color::White, 0.0f);
    font->drawText(context.renderer, "\xFF\xFE", Vec2f{10.0f, 10.0f}, Color::White);

    font->drawText(context.renderer, "hello world", Vec2f{10.0f, 10.0f}, Color::White);
    font->drawText(context.renderer, "\xE4\xBD\xA0\xE5\xA5\xBD", Vec2f{10.0f, 40.0f},
                   Color::Yellow);
    font->drawText(context.renderer, "tab\there", Vec2f{10.0f, 70.0f}, Color::White);
    font->drawTextShadowed(context.renderer, "shadow", Vec2f{10.0f, 100.0f}, Color::White);
    font->drawWrappedText(context.renderer, "hello world hello world", Vec2f{10.0f, 130.0f},
                          70.0f, Color::White);
    font->drawWrappedText(context.renderer, "\xE4\xBD\xA0\xE5\xA5\xBD\xE4\xB8\x96\xE7\x95\x8C",
                          Vec2f{10.0f, 200.0f}, 40.0f, Color::Cyan);

    // The returned box is always the measured box, even without an active frame.
    const Rect single = font->drawWrappedText(context.renderer, "hello", Vec2f{10.0f, 20.0f},
                                              1000.0f, Color::White);
    VSTG_CHECK_NEAR(single.x, 10.0f, 0.001f);
    VSTG_CHECK_NEAR(single.y, 20.0f, 0.001f);
    VSTG_CHECK_NEAR(single.w, 60.0f, 0.001f);
    VSTG_CHECK_NEAR(single.h, 20.0f, 0.001f);

    const gfx::GameFont *const observe = font;
    const int lines = observe->countLines("hello world", 1.0f, 70.0f);
    const Rect wrapped = observe->drawWrappedText(context.renderer, "hello world",
                                                  Vec2f{0.0f, 0.0f}, 70.0f, Color::White);
    VSTG_CHECK_NEAR(wrapped.h, 20.0f + static_cast<float>(lines - 1) * 20.0f, 0.001f);
    VSTG_CHECK_NEAR(wrapped.w, 60.0f, 0.001f);
    if (frameActive)
    {
        // Stub renderer harness (active frame): atlas glyphs were uploaded and
        // drawn, so measureText must remain stable afterwards.
        VSTG_CHECK_NEAR(font->measureText("hello world"), 126.0f, 0.001f);
        VSTG_CHECK_TRUE(font->hasGlyph(static_cast<std::uint32_t>(0x4E2Du)));
    }
}

// ===========================================================================
// Optional real system fonts (skip gracefully)
// ===========================================================================

VSTG_TEST (SystemFontMetricsWhenAvailable)
{
    FontContext context;
    gfx::GameFont *font = loadFirstSystemFont(context, systemFontCandidates(), 24);
    if (font == nullptr)
    {
        return; // no font installed: skip, the embedded fixture covers the API
    }
    VSTG_CHECK_TRUE(font->valid());
    VSTG_CHECK_TRUE(font->lineHeight(1.0f) > 0.0f);
    VSTG_CHECK_TRUE(font->ascent(1.0f) > 0.0f);
    VSTG_CHECK_TRUE(font->descent(1.0f) >= 0.0f);
    VSTG_CHECK_TRUE(font->lineHeight(1.0f) >= font->ascent(1.0f));
    VSTG_CHECK_TRUE(font->hasGlyph(static_cast<std::uint32_t>(U'A')));
    const float hello = font->measureText("Hello");
    VSTG_CHECK_TRUE(hello > 0.0f);
    VSTG_CHECK_TRUE(font->measureText("Hello, world!") > hello);
    VSTG_CHECK_TRUE(font->countLines("one two three four five", 1.0f, 60.0f) >= 2);
    VSTG_CHECK_TRUE(font->countLines("one two", 1.0f, 100000.0f) == 1);
    VSTG_CHECK_NEAR(font->measureText("Hello", 2.0f), hello * 2.0f, 0.5f);
}

VSTG_TEST (FontRequestRasterizationOptions)
{
    FontContext context;
    gfx::FontRequest request;
    request.file = fixtureFontPath();
    request.pixelSize = 20;
    request.pixelArt = true; // thresholded rasterization (verified in the GPU harness)
    request.hinting = false; // keep fractional advances instead of pixel snapping
    gfx::GameFont *font = context.library.load(request);
    VSTG_REQUIRE(font != nullptr);
    // The fixture's metrics are integral at 20 px, so both modes agree exactly.
    VSTG_CHECK_TRUE(font->valid());
    VSTG_CHECK_NEAR(font->ascent(), 16.0f, 0.001f);
    VSTG_CHECK_NEAR(font->lineHeight(), 20.0f, 0.001f);
    VSTG_CHECK_NEAR(font->measureText("hello"), 60.0f, 0.001f);
    // The cache is keyed by (canonical path, pixelSize): a second load with the
    // same size returns the cached font regardless of the raster flags.
    VSTG_CHECK_TRUE(context.library.load(fixtureFontPath(), 20, false) == font);
}

VSTG_TEST (SystemOpenTypeFontWhenAvailable)
{
    FontContext context;
    // The engine supports OpenType/CFF outlines as well as TrueType.
    static const char *const candidates[] = {
        "/System/Library/Fonts/Supplemental/STIXGeneral.otf",
        "/System/Library/Fonts/Supplemental/DejaVuSerif.otf",
        "/usr/share/fonts/opentype/stix/STIXGeneral.otf",
        "/usr/share/fonts/opentype/noto/NotoSerifCJK-Regular.ttc",
    };
    gfx::GameFont *font = nullptr;
    for (const char *candidate: candidates)
    {
        std::error_code error;
        if (!std::filesystem::is_regular_file(candidate, error)) { continue; }
        font = context.library.load(candidate, 24);
        if (font != nullptr) { break; }
    }
    if (font == nullptr)
    {
        return; // no OpenType font installed: skip
    }
    VSTG_CHECK_TRUE(font->valid());
    VSTG_CHECK_TRUE(font->ascent() > 0.0f);
    VSTG_CHECK_TRUE(font->measureText("ABC xyz") > 0.0f);
    VSTG_CHECK_TRUE(font->countLines("one two three four", 1.0f, 40.0f) >= 2);
}

VSTG_TEST (SystemFontCjkMetricsWhenAvailable)
{
    FontContext context;
    const std::vector<std::filesystem::path> candidates = cjkFontCandidates();
    gfx::GameFont *font = nullptr;
    for (const std::filesystem::path &path: candidates)
    {
        gfx::GameFont *candidate = context.library.load(path, 24);
        if (candidate != nullptr && candidate->hasGlyph(static_cast<std::uint32_t>(0x4E2Du)) &&
            candidate->hasGlyph(static_cast<std::uint32_t>(0xAC00u)))
        {
            font = candidate;
            break;
        }
    }
    if (font == nullptr)
    {
        return; // no CJK-capable font installed: skip
    }
    const std::string_view chinese = "\xE4\xBD\xA0\xE5\xA5\xBD\xE4\xB8\x96\xE7\x95\x8C"; // 你好世界
    VSTG_CHECK_TRUE(font->measureText(chinese) > 0.0f);
    VSTG_CHECK_TRUE(font->measureText(chinese) > font->measureText("a"));
    // CJK text wraps without spaces.
    VSTG_CHECK_TRUE(font->countLines(chinese, 1.0f, font->measureText("a") * 2.0f) >= 2);
    VSTG_CHECK_TRUE(font->hasGlyph(static_cast<std::uint32_t>(0x65E5u))); // 日
}

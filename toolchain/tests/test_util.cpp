#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "test_harness.hpp"
#include "test_util.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/path_util.hpp"
#include "vstg/toolchains/string_util.hpp"

using namespace vstg::toolchains;
using namespace vstg::test;

VSTG_TEST(utf8Validation) {
    CHECK_TRUE(isValidUtf8(""));
    CHECK_TRUE(isValidUtf8("plain ascii"));
    CHECK_TRUE(isValidUtf8("caf\xC3\xA9"));              // café
    CHECK_TRUE(isValidUtf8("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"));  // Japanese
    CHECK_TRUE(isValidUtf8("\xF0\x9F\x98\x80"));          // emoji
    CHECK_FALSE(isValidUtf8("\xFF"));
    CHECK_FALSE(isValidUtf8("\xC3"));                    // truncated
    CHECK_FALSE(isValidUtf8("\xC0\xAF"));                // overlong '/'
    CHECK_FALSE(isValidUtf8("\xED\xA0\x80"));            // UTF-16 surrogate
}

VSTG_TEST(pathSafety) {
    CHECK_TRUE(isSafeRelativePath("game.json"));
    CHECK_TRUE(isSafeRelativePath("characters/player.json"));
    CHECK_TRUE(isSafeRelativePath("textures/bg sky.png"));
    CHECK_TRUE(isSafeRelativePath("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.png"));

    CHECK_FALSE(isSafeRelativePath(""));
    CHECK_FALSE(isSafeRelativePath("../evil"));
    CHECK_FALSE(isSafeRelativePath("a/../../evil"));
    CHECK_FALSE(isSafeRelativePath("/absolute"));
    CHECK_FALSE(isSafeRelativePath("C:/windows"));
    CHECK_FALSE(isSafeRelativePath("a//b"));
    CHECK_FALSE(isSafeRelativePath("a/./b"));
    CHECK_FALSE(isSafeRelativePath("a/"));
    CHECK_FALSE(isSafeRelativePath("a\\b"));
    CHECK_FALSE(isSafeRelativePath("con"));
    CHECK_FALSE(isSafeRelativePath("dir/LPT1.txt"));
    CHECK_FALSE(isSafeRelativePath("trailing."));
    CHECK_FALSE(isSafeRelativePath("trailing "));
    CHECK_FALSE(isSafeRelativePath("has?star"));
    CHECK_FALSE(isSafeRelativePath(std::string("control\x01char")));
    CHECK_FALSE(validateSafeRelativePath("../evil").empty());
    CHECK_TRUE(validateSafeRelativePath("a/b.txt").empty());
}

VSTG_TEST(globMatching) {
    CHECK_TRUE(globMatch("*.json", "game.json"));
    CHECK_FALSE(globMatch("*.json", "a/game.json"));
    CHECK_TRUE(globMatch("**/*.json", "a/game.json"));
    CHECK_TRUE(globMatch("**/*.json", "game.json"));
    CHECK_TRUE(globMatch("**", "a/b/c"));
    CHECK_TRUE(globMatch("a/**", "a/b/c"));
    CHECK_TRUE(globMatch("a/**", "a/b"));
    CHECK_TRUE(globMatch("a/**", "a/b/c"));
    CHECK_FALSE(globMatch("*", "a/b"));
    CHECK_TRUE(globMatch("?.txt", "a.txt"));
    CHECK_FALSE(globMatch("?.txt", "ab.txt"));
    CHECK_FALSE(globMatch("?.txt", "/.txt"));
    CHECK_TRUE(globMatch("data/*/x.bin", "data/a/x.bin"));
    CHECK_FALSE(globMatch("data/*/x.bin", "data/a/b/x.bin"));
    CHECK_TRUE(globMatch("exact.txt", "exact.txt"));
    CHECK_FALSE(globMatch("exact.txt", "exact.txt.bak"));
}

VSTG_TEST(excludePatterns) {
    const std::vector<std::string> normalized =
        normalizeExcludePatterns({" raw/ ", "\\cache\\**", "./*.tmp", "", "  "});
    CHECK_EQ(normalized.size(), std::size_t(3));
    CHECK_EQ(normalized[0], std::string("raw/**"));
    CHECK_EQ(normalized[1], std::string("cache/**"));
    CHECK_EQ(normalized[2], std::string("*.tmp"));

    CHECK_TRUE(isExcluded("a/readme.md", {"*.md"}));
    CHECK_TRUE(isExcluded("readme.md", {"*.md"}));
    CHECK_FALSE(isExcluded("a/readme.txt", {"*.md"}));
    CHECK_TRUE(isExcluded("raw/data.bin", {"raw/**"}));
    CHECK_FALSE(isExcluded("cooked/data.bin", {"raw/**"}));
    CHECK_TRUE(isExcluded("a/b/c.tmp", {"*.tmp"}));
}

VSTG_TEST(slugAndIdentifiers) {
    CHECK_EQ(slugify("My First Game!"), std::string("my_first_game"));
    CHECK_EQ(slugify("  Vulkan STG  "), std::string("vulkan_stg"));
    CHECK_EQ(slugify("already_slug-2"), std::string("already_slug_2"));
    CHECK_EQ(slugify("!!!"), std::string(""));

    CHECK_EQ(sanitizeIdentifier("triangle.vert"), std::string("triangle_vert"));
    CHECK_EQ(sanitizeIdentifier("1abc"), std::string("_1abc"));
    CHECK_EQ(sanitizeIdentifier(""), std::string("spv"));
    CHECK_EQ(sanitizeIdentifier("a-b c"), std::string("a_b_c"));
}

VSTG_TEST(hexAndTimestamp) {
    CHECK_EQ(hex32(0u), std::string("00000000"));
    CHECK_EQ(hex32(0xDEADBEEFu), std::string("deadbeef"));
    CHECK_EQ(hex64(0x0123456789ABCDEFull), std::string("0123456789abcdef"));
    CHECK_EQ(formatUtcTimestamp(0), std::string("1970-01-01T00:00:00Z"));
    CHECK_EQ(formatUtcTimestamp(1700000000), std::string("2023-11-14T22:13:20Z"));
}

VSTG_TEST(safeJoinBehaviour) {
    const std::filesystem::path root = "/tmp/vstg-root";
    CHECK_EQ(safeJoin(root, "a/b.txt"), root / std::filesystem::path("a/b.txt"));
    CHECK_THROWS_AS(safeJoin(root, "../escape"), Error);
    CHECK_THROWS_AS(safeJoin(root, "C:/absolute"), Error);
}

VSTG_TEST(trimAndCaseHelpers) {
    CHECK_EQ(trimAscii("  hello \t\r\n"), std::string("hello"));
    CHECK_EQ(trimAscii(""), std::string(""));
    CHECK_EQ(toLowerAscii("HeLLo 123"), std::string("hello 123"));
    CHECK_TRUE(startsWith("vstgpack", "vstg"));
    CHECK_FALSE(startsWith("vstg", "vstgpack"));
    CHECK_TRUE(endsWith("content.vstgpack", ".vstgpack"));
    CHECK_FALSE(endsWith("content", ".vstgpack"));
}

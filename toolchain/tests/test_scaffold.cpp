#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "test_harness.hpp"
#include "test_util.hpp"
#include "vstg/toolchains/content_validator.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/pack_file.hpp"
#include "vstg/toolchains/project_scaffold.hpp"

using namespace vstg::toolchains;
using namespace vstg::test;

VSTG_TEST(scaffoldCreatesValidProjectTree) {
    TempDir temp;
    const std::filesystem::path project = temp.file("my_game");
    const ScaffoldResult result = ProjectScaffold::create(project, "Test Game");
    CHECK_EQ(result.gameId, std::string("test_game"));
    CHECK_EQ(result.files.size(), std::size_t(8));

    const std::vector<std::string> expected = {
        "README.md",                 "backgrounds/bg_main.json", "characters/player.json",
        "danmaku/pattern_basic.json", "dialogue/intro.json",      "game.json",
        "stages/stage1.json",         "textures/README.md",
    };
    const std::vector<std::string> actual = listFiles(project);
    CHECK_TRUE(actual == expected);

    const std::string gameJson = readTextFile(project / "game.json");
    CHECK_TRUE(gameJson.find("\"id\": \"test_game\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"title\": \"Test Game\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"characters\": [") != std::string::npos);
    CHECK_TRUE(readTextFile(project / "README.md").find("Test Game") != std::string::npos);

    const ContentValidator validator;
    const ValidationReport report = validator.validate(project);
    CHECK_TRUE(report.valid());
    CHECK_EQ(report.errorCount(), std::size_t(0));
    CHECK_EQ(report.filesChecked, std::size_t(6));

    ContentValidationOptions strictOptions;
    strictOptions.strictWarnings = true;
    const ContentValidator strict(strictOptions);
    CHECK_TRUE(strict.validate(project).valid());
}

VSTG_TEST(scaffoldRefusesNonEmptyDirectoryWithoutForce) {
    TempDir temp;
    const std::filesystem::path project = temp.file("guarded");
    (void)ProjectScaffold::create(project, "First Name");
    bool threw = false;
    try {
        const ScaffoldResult ignored = ProjectScaffold::create(project, "Second Name");
        (void)ignored;
    } catch (const Error& error) {
        threw = true;
        CHECK_EQ(static_cast<int>(error.kind()), static_cast<int>(ErrorKind::Usage));
    }
    CHECK_TRUE(threw);

    const ScaffoldResult forced = ProjectScaffold::create(project, "Second Name", true);
    CHECK_EQ(forced.gameId, std::string("second_name"));
    CHECK_TRUE(readTextFile(project / "game.json").find("\"id\": \"second_name\"") != std::string::npos);
    const ContentValidator validator;
    CHECK_TRUE(validator.validate(project).valid());
}

VSTG_TEST(scaffoldPacksAndUnpacksCleanly) {
    TempDir temp;
    const std::filesystem::path project = temp.file("packable");
    (void)ProjectScaffold::create(project, "Packable Game");

    PackFile::BuildOptions options;
    options.excludePatterns = {"*.md"};
    const PackFile pack = PackFile::buildFromDirectory(project, options);
    CHECK_EQ(pack.size(), std::size_t(6));
    CHECK_EQ(pack.entries()[0].path, std::string("backgrounds/bg_main.json"));
    CHECK_TRUE(pack.find("README.md") == nullptr);
    CHECK_TRUE(pack.find("textures/README.md") == nullptr);

    const std::filesystem::path packPath = temp.file("packable.vstgpack");
    pack.save(packPath);
    CHECK_TRUE(PackFile::verifyFile(packPath).ok(false));

    const std::filesystem::path unpacked = temp.file("unpacked");
    const PackFile loaded = PackFile::load(packPath);
    CHECK_EQ(loaded.unpackTo(unpacked), std::size_t(6));

    const ContentValidator validator;
    const ValidationReport report = validator.validate(unpacked);
    CHECK_TRUE(report.valid());
    const std::vector<std::string> unpackedFiles = listFiles(unpacked);
    std::vector<std::string> packedPaths;
    for (const PackFile::Entry& entry : loaded.entries()) {
        packedPaths.push_back(entry.path);
    }
    CHECK_TRUE(unpackedFiles == packedPaths);
}

VSTG_TEST(scaffoldSupportsCustomIds) {
    TempDir temp;
    const std::filesystem::path project = temp.file("custom");
    ScaffoldOptions options;
    options.name = "Custom Project";
    options.gameId = "custom_game";
    options.characterId = "hero";
    options.backgroundId = "bg_custom";
    options.dialogueId = "talk";
    options.patternId = "shots";
    options.stageId = "level_one";
    const ScaffoldResult result = ProjectScaffold::create(project, options);
    CHECK_EQ(result.gameId, std::string("custom_game"));
    const std::string gameJson = readTextFile(project / "game.json");
    CHECK_TRUE(gameJson.find("\"characters\": [\n    \"hero\"\n  ]") != std::string::npos);
    CHECK_TRUE(readFileBytes(project / "characters" / "hero.json").size() > 0);
    CHECK_TRUE(readFileBytes(project / "stages" / "level_one.json").size() > 0);

    const ContentValidator validator;
    CHECK_TRUE(validator.validate(project).valid());
    const std::string stageJson = readTextFile(project / "stages" / "level_one.json");
    CHECK_TRUE(stageJson.find("\"background\": \"bg_custom\"") != std::string::npos);
    CHECK_TRUE(stageJson.find("\"pattern\": \"shots\"") != std::string::npos);
    CHECK_TRUE(stageJson.find("\"dialogue\": \"talk\"") != std::string::npos);
}

VSTG_TEST(scaffoldRejectsInvalidInput) {
    TempDir temp;
    CHECK_THROWS_AS(ProjectScaffold::create(temp.file("empty_name"), ""), Error);

    ScaffoldOptions badId;
    badId.name = "Bad Id";
    badId.gameId = "not/a/valid/id";
    CHECK_THROWS_AS(ProjectScaffold::create(temp.file("bad_id"), badId), Error);
}

// Tests for the project generator: the generated folder, its schema-v2 content,
// its build-system wiring and the Designer-facing non-throwing API.

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>
#include <vector>

#if !defined(_WIN32)
#include <sys/wait.h>
#endif

#include "test_harness.hpp"
#include "test_util.hpp"
#include "vstg/toolchains/content_validator.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/pack_file.hpp"
#include "vstg/toolchains/path_util.hpp"
#include "vstg/toolchains/project_generator.hpp"
#include "vstg/toolchains/string_util.hpp"

using namespace vstg::toolchains;
using namespace vstg::test;

namespace
{
#if defined(VSTG_TEST_ENGINE_DIR)
    constexpr bool kHasEngineDir = true;
    constexpr const char *kEngineDir = VSTG_TEST_ENGINE_DIR;
#else
    constexpr bool kHasEngineDir = false;
    constexpr const char *kEngineDir = "";
#endif

    constexpr const char *kTestProjectId = "6f1c0e2a-1234-4abc-9def-0123456789ab";

    bool fileExists(const std::filesystem::path &path)
    {
        std::error_code error;
        return std::filesystem::is_regular_file(path, error) && !error;
    }

    // Relative '/'-separated JSON documents below `root` (sorted).
    std::vector<std::string> jsonFiles(const std::filesystem::path &root)
    {
        std::vector<std::string> files = collectRegularFiles(root);
        std::vector<std::string> result;
        for (const std::string &file: files)
        {
            if (!endsWith(toLowerAscii(file), ".json")) { continue; }
            // Content documents plus the project manifest; build-system JSON
            // (CMakePresets.json) is not a content document.
            if (file == "project.vstg.json" || startsWith(file, "Content/")) { result.push_back(file); }
        }
        std::sort(result.begin(), result.end());
        return result;
    }

    bool hasCode(const ValidationReport &report, const std::string &code)
    {
        for (const Diagnostic &diagnostic: report.diagnostics.diagnostics())
        {
            if (diagnostic.code == code) { return true; }
        }
        return false;
    }

    std::size_t countCode(const ValidationReport &report, const std::string &code)
    {
        std::size_t count = 0;
        for (const Diagnostic &diagnostic: report.diagnostics.diagnostics())
        {
            if (diagnostic.code == code) { ++count; }
        }
        return count;
    }

    // Runs `command`, redirecting stdout/stderr to `logPath`; returns the process
    // exit code (-1 when it could not be started).
    int runCommand(const std::string &command, const std::filesystem::path &logPath)
    {
        std::cout << "  running: " << command << "\n";
        const std::string redirected = command + " > \"" + logPath.generic_string() + "\" 2>&1";
        const int status = std::system(redirected.c_str());
#if defined(_WIN32)
        return status;
#else
        if (status == -1) { return -1; }
        return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
    }

    // Minimal schema-v2 content root (game.json + config/default.json only) used to
    // exercise the validator's GameScreenLayout rules without generating a project.
    void writeMinimalContentRoot(const std::filesystem::path &root, const std::string &configBody)
    {
        const std::string game = R"({
  "formatVersion": 2,
  "id": "layout_test",
  "title": { "en": "Layout Test" },
  "logicalWidth": 960,
  "logicalHeight": 720,
  "tickRate": 60,
  "defaultLocale": "en",
  "locales": ["en"],
  "gameConfig": "default"
}
)";
        writeTextFile(root / "game.json", game);
        writeTextFile(root / "config" / "default.json", configBody);
    }

    std::string minimalConfig(const std::string &layoutJson)
    {
        std::string config = R"({
  "formatVersion": 2,
  "id": "default",
  "title": { "en": "Default Configuration" })";
        if (!layoutJson.empty())
        {
            config += ",\n  \"layout\": ";
            config += layoutJson;
        }
        config += "\n}\n";
        return config;
    }

    ProjectSpec makeSpec(const std::filesystem::path &directory)
    {
        ProjectSpec spec;
        spec.name = "Test Game";
        spec.id = kTestProjectId;
        spec.directory = directory;
        spec.vendorEngine = false;
        if (kHasEngineDir) { spec.engineSourceDir = std::filesystem::path(kEngineDir); }
        return spec;
    }
} // namespace

VSTG_TEST (generatorCreatesCompleteProjectTree)
{
    TempDir temp;
    const std::filesystem::path project = temp.file("test_game");
    const ProjectOutput output = ProjectGenerator::generate(makeSpec(project));

    CHECK_EQ(output.projectId, std::string(kTestProjectId));
    CHECK_EQ(output.gameId, std::string("test_game"));
    CHECK_EQ(output.executableName, std::string("test_game"));
    CHECK_EQ(output.directory, project);
    CHECK_EQ(output.projectManifest, project / "project.vstg.json");
    CHECK_EQ(output.contentRoot, project / "Content");
    CHECK_EQ(output.sourceRoot, project / "Source");
    CHECK_TRUE(output.vendoredEnginePath.empty());
    CHECK_TRUE(output.fileCount() >= 40);

    const std::vector<std::string> required = {
        ".gitignore",
        "CMakeLists.txt",
        "CMakePresets.json",
        "README.md",
        "Source/GameApp.cpp",
        "Source/GameApp.hpp",
        "Source/GameInfo.hpp",
        "Source/HudStrings.hpp",
        "Source/main.cpp",
        "cmake/ProjectDefaults.cmake",
        "project.vstg.json",
        "scripts/build.bat",
        "scripts/build.sh",
        "scripts/run.bat",
        "scripts/run.sh",
        "Content/game.json",
        "Content/config/default.json",
        "Content/backgrounds/bg_night.json",
        "Content/characters/player.json",
        "Content/characters/boss.json",
        "Content/dialogue/intro.json",
        "Content/danmaku/pattern_intro.json",
        "Content/danmaku/pattern_boss.json",
        "Content/bullets/shapes/bullet_orb.json",
        "Content/bullets/motions/drift_a.json",
        "Content/bullets/lasers/boss_laser.json",
        "Content/bullets/advanced/bullet_burst.json",
        "Content/spellcards/boss_spell.json",
        "Content/screens/splash.json",
        "Content/screens/title.json",
        "Content/screens/main_menu.json",
        "Content/screens/hud.json",
        "Content/screens/game_over.json",
        "Content/screens/ending.json",
        "Content/stages/stage_01.json",
        "Content/stories/main_story.json",
        "Content/fonts/main_font.json",
        "Content/audio/bgm_night.json",
        "Content/audio/bgm_battle.json",
        "Content/audio/bgm_boss.json",
        "Content/audio/sfx_shot.json",
        "Content/audio/bgm/night_theme.wav",
        "Content/audio/bgm/battle_theme.wav",
        "Content/audio/bgm/boss_theme.wav",
        "Content/audio/sfx/shot.wav",
        "Content/textures/player_ship.png",
        "Content/textures/player_ship_focus.png",
        "Content/textures/bullet_orb.png",
        "Content/textures/enemy_fairy.png",
        "Content/textures/boss_night.png",
        "Content/textures/bg_stars.png",
        "Content/textures/portrait_player.png",
        "Content/textures/portrait_boss.png",
        "Content/textures/README.md",
    };
    for (const std::string &relative: required)
    {
        if (!fileExists(project / relative)) { std::cout << "missing generated file: " << relative << "\n"; }
        CHECK_TRUE(fileExists(project / relative));
        CHECK_TRUE(readFileBytes(project / relative).size() > 0);
    }

    // Starter binary formats really are PNG / RIFF WAV.
    const std::vector<std::uint8_t> png = readFileBytes(project / "Content/textures/player_ship.png");
    CHECK_TRUE(png.size() > 8);
    CHECK_EQ(static_cast<int>(png[0]), 0x89);
    CHECK_EQ(static_cast<int>(png[1]), 0x50); // 'P'
    const std::vector<std::uint8_t> wav = readFileBytes(project / "Content/audio/bgm/night_theme.wav");
    CHECK_TRUE(wav.size() > 44);
    CHECK_EQ(static_cast<int>(wav[0]), 'R');
    CHECK_EQ(static_cast<int>(wav[1]), 'I');
    CHECK_EQ(static_cast<int>(wav[2]), 'F');
    CHECK_EQ(static_cast<int>(wav[3]), 'F');

    // project.vstg.json is the Designer entry point and records the engine.
    const std::string projectJson = readTextFile(project / "project.vstg.json");
    CHECK_TRUE(projectJson.find("\"projectId\": \"" + std::string(kTestProjectId) + "\"") !=
               std::string::npos);
    CHECK_TRUE(projectJson.find("\"contentRoot\": \"Content\"") != std::string::npos);
    CHECK_TRUE(projectJson.find("\"sourceRoot\": \"Source\"") != std::string::npos);
    CHECK_TRUE(projectJson.find("\"vendoredEngine\": false") != std::string::npos);
    if (kHasEngineDir) { CHECK_TRUE(projectJson.find("\"enginePath\": \"") != std::string::npos); } else
    {
        CHECK_TRUE(projectJson.find("\"enginePath\": \"\"") != std::string::npos);
    }
    CHECK_TRUE(projectJson.find("\"locales\": [") != std::string::npos);
    CHECK_TRUE(projectJson.find("\"en\"") != std::string::npos);

    // game.json is schema v2 with localized text.
    const std::string gameJson = readTextFile(project / "Content/game.json");
    CHECK_TRUE(gameJson.find("\"formatVersion\": 2") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"title\": {") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"defaultLocale\": \"en\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"splashScreen\": \"splash\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"startupStage\": \"stage_01\"") != std::string::npos);

    // The generated GameConfig carries a complete game screen layout block
    // (UPGRADE_SPEC §2) with the default touhou_classic preset.
    const std::string configJson = readTextFile(project / "Content/config/default.json");
    CHECK_TRUE(configJson.find("\"layout\": {") != std::string::npos);
    CHECK_TRUE(configJson.find("\"preset\": \"touhou_classic\"") != std::string::npos);
    CHECK_TRUE(configJson.find("\"playfield\": {") != std::string::npos);
    CHECK_TRUE(configJson.find("\"sidebarVisible\": true") != std::string::npos);
    CHECK_TRUE(configJson.find("\"hudOverlayScreen\": \"\"") != std::string::npos);
    CHECK_TRUE(configJson.find("\"drawSidebarHud\": true") != std::string::npos);
    CHECK_TRUE(configJson.find("\"sidebarTitle\": {") != std::string::npos);

    // Build-system wiring.
    const std::string cmakeLists = readTextFile(project / "CMakeLists.txt");
    CHECK_TRUE(cmakeLists.find("VSTG_ENGINE_DIR") != std::string::npos);
    CHECK_TRUE(cmakeLists.find("vendor/VulkanSTG_Engine") != std::string::npos);
    CHECK_TRUE(cmakeLists.find("add_subdirectory") != std::string::npos);
    CHECK_TRUE(cmakeLists.find("vstg_engine") != std::string::npos);
    CHECK_TRUE(cmakeLists.find("Source/GameApp.cpp") != std::string::npos);
    CHECK_TRUE(cmakeLists.find("VSTG_GAME_CONTENT_DIR") != std::string::npos);
    const std::string presets = readTextFile(project / "CMakePresets.json");
    CHECK_TRUE(presets.find("\"debug\"") != std::string::npos);
    CHECK_TRUE(presets.find("\"release\"") != std::string::npos);
    CHECK_TRUE(presets.find("Builds") != std::string::npos);
    const std::string buildScript = readTextFile(project / "scripts/build.sh");
    CHECK_TRUE(buildScript.find("set -euo pipefail") != std::string::npos);
    CHECK_TRUE(buildScript.find("cmake --preset") != std::string::npos);
    CHECK_TRUE(buildScript.find("Builds/$PRESET/bin/test_game") != std::string::npos);
    CHECK_TRUE(readTextFile(project / "scripts/build.bat").find("cmake --preset") !=
               std::string::npos);
    CHECK_TRUE(readTextFile(project / "README.md").find("project.vstg.json") != std::string::npos);
    if (kHasEngineDir)
    {
        const std::string defaults = readTextFile(project / "cmake/ProjectDefaults.cmake");
        CHECK_TRUE(defaults.find("VSTG_PROJECT_ENGINE_DIR") != std::string::npos);
    }

    // The generated game source uses the public engine API the task requires.
    const std::string gameApp = readTextFile(project / "Source/GameApp.cpp");
    CHECK_TRUE(gameApp.find("vstg::stg::GameSession") != std::string::npos);
    CHECK_TRUE(gameApp.find("vstg::render::drawSession") != std::string::npos);
    CHECK_TRUE(gameApp.find("vstg::audio::AudioEngine") != std::string::npos);
    CHECK_TRUE(gameApp.find("bgmStyles") != std::string::npos);
    CHECK_TRUE(gameApp.find("resolve(locale_)") != std::string::npos);
    CHECK_TRUE(gameApp.find("layoutMetrics(") != std::string::npos);
    CHECK_TRUE(gameApp.find("setDrawOffset(") != std::string::npos);
    CHECK_TRUE(gameApp.find("playfieldOffset()") != std::string::npos);
    CHECK_TRUE(gameApp.find("drawSidebarHud(") != std::string::npos);
    CHECK_TRUE(gameApp.find("hudOverlayScreen") != std::string::npos);
    CHECK_TRUE(readTextFile(project / "Source/main.cpp").find("layoutMetrics(") !=
               std::string::npos);
    CHECK_TRUE(readTextFile(project / "Source/main.cpp").find("vstg::Application") !=
               std::string::npos);
}

VSTG_TEST (generatorContentValidatesStrictly)
{
    TempDir temp;
    const std::filesystem::path project = temp.file("validated_game");
    const ProjectOutput output = ProjectGenerator::generate(makeSpec(project));

    const std::size_t jsonCount = jsonFiles(project).size();
    CHECK_TRUE(jsonCount >= 28);

    ContentValidationOptions options;
    options.strictWarnings = true;
    const ContentValidator validator(options);

    // Project folder: project.vstg.json + the Content/ tree it points at.
    const ValidationReport projectReport = validator.validate(project);
    if (!projectReport.valid()) { std::cout << projectReport.toText(); }
    CHECK_TRUE(projectReport.valid());
    CHECK_EQ(projectReport.errorCount(), std::size_t(0));
    CHECK_EQ(projectReport.warningCount(), std::size_t(0));
    CHECK_EQ(projectReport.filesChecked, jsonCount);

    // Content root alone.
    const ValidationReport contentReport = validator.validate(output.contentRoot);
    CHECK_TRUE(contentReport.valid());
    CHECK_EQ(contentReport.errorCount(), std::size_t(0));
    CHECK_EQ(contentReport.warningCount(), std::size_t(0));

    // Every generated document validates on its own too.
    const ContentValidator lenient;
    for (const std::string &relative: jsonFiles(project))
    {
        const ValidationReport report = lenient.validate(project / relative);
        if (!report.valid()) { std::cout << "invalid generated document: " << relative << "\n" << report.toText(); }
        CHECK_TRUE(report.valid());
    }

    // project.vstg.json is also a valid standalone document (info-only note).
    const ValidationReport manifestReport = lenient.validate(project / "project.vstg.json");
    CHECK_TRUE(manifestReport.valid());

    // Strict validation must also pass on the archived-pack workflow.
    PackFile::BuildOptions packOptions;
    packOptions.excludePatterns = {"*.md", "Builds/**"};
    const PackFile pack = PackFile::buildFromDirectory(output.contentRoot, packOptions);
    CHECK_TRUE(pack.size() > 20);
    const std::filesystem::path packPath = temp.file("content.vstgpack");
    pack.save(packPath);
    CHECK_TRUE(PackFile::verifyFile(packPath).ok(false));
}

VSTG_TEST (generatorCreatesEmptyProjectTree)
{
    TempDir temp;
    const std::filesystem::path project = temp.file("empty_game");
    ProjectSpec spec = makeSpec(project);
    spec.templateName = "empty";
    const ProjectOutput output = ProjectGenerator::generate(spec);

    // The blank template keeps the self-building project but drops example content.
    const std::vector<std::string> required = {
        ".gitignore",
        "CMakeLists.txt",
        "CMakePresets.json",
        "README.md",
        "Source/GameApp.cpp",
        "Source/GameApp.hpp",
        "Source/GameInfo.hpp",
        "Source/HudStrings.hpp",
        "Source/main.cpp",
        "cmake/ProjectDefaults.cmake",
        "project.vstg.json",
        "scripts/build.bat",
        "scripts/build.sh",
        "scripts/run.bat",
        "scripts/run.sh",
        "Content/game.json",
        "Content/config/default.json",
        "Content/backgrounds/bg_default.json",
        "Content/screens/splash.json",
        "Content/screens/title.json",
        "Content/fonts/main_font.json",
    };
    for (const std::string &relative: required)
    {
        CHECK_TRUE(fileExists(project / relative));
    }
    CHECK_TRUE(output.fileCount() >= required.size());

    // No example gameplay documents or binary starter assets.
    const std::vector<std::string> absent = {
        "Content/stages/stage_01.json",
        "Content/characters/player.json",
        "Content/characters/boss.json",
        "Content/dialogue/intro.json",
        "Content/danmaku/pattern_intro.json",
        "Content/spellcards/boss_spell.json",
        "Content/stories/main_story.json",
        "Content/screens/main_menu.json",
        "Content/audio/bgm_night.json",
        "Content/textures/player_ship.png",
        "Content/audio/bgm/night_theme.wav",
    };
    for (const std::string &relative: absent)
    {
        CHECK_FALSE(fileExists(project / relative));
    }

    const std::string gameJson = readTextFile(project / "Content/game.json");
    CHECK_TRUE(gameJson.find("\"splashScreen\": \"splash\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"titleScreen\": \"title\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"startupStage\": \"\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"story\": \"\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"characters\"") == std::string::npos);

    // The blank tree is still schema-valid with zero warnings.
    ContentValidationOptions options;
    options.strictWarnings = true;
    const ContentValidator validator(options);
    const ValidationReport report = validator.validate(project);
    if (!report.valid()) { std::cout << report.toText(); }
    CHECK_TRUE(report.valid());
    CHECK_EQ(report.errorCount(), std::size_t(0));
    CHECK_EQ(report.warningCount(), std::size_t(0));
}

VSTG_TEST (generatorIsDeterministic)
{
    TempDir temp;
    const std::filesystem::path first = temp.file("first");
    const std::filesystem::path second = temp.file("second");
    ProjectSpec spec = makeSpec(first);
    ProjectSpec other = spec;
    other.directory = second;
    const ProjectOutput firstOutput = ProjectGenerator::generate(spec);
    const ProjectOutput secondOutput = ProjectGenerator::generate(other);
    CHECK_EQ(firstOutput.files.size(), secondOutput.files.size());
    for (std::size_t index = 0; index < firstOutput.files.size(); ++index)
    {
        CHECK_EQ(firstOutput.files[index].relativePath, secondOutput.files[index].relativePath);
        const std::vector<std::uint8_t> left = readFileBytes(firstOutput.files[index].path);
        const std::vector<std::uint8_t> right = readFileBytes(secondOutput.files[index].path);
        CHECK_TRUE(left == right);
    }
}

VSTG_TEST (generatorRespectsCustomization)
{
    TempDir temp;
    ProjectSpec spec;
    spec.name = "Crimson Shrine";
    spec.directory = temp.file("custom");
    spec.locales = {"en", "ja"};
    spec.defaultLocale = "ja";
    spec.logicalWidth = 1280;
    spec.logicalHeight = 720;
    spec.tickRate = 60;
    spec.templateName = "starter";
    spec.layoutPreset = "pc98_classic";
    const ProjectOutput output = ProjectGenerator::generate(spec);

    CHECK_EQ(output.gameId, std::string("crimson_shrine"));
    const std::string gameJson = readTextFile(output.contentRoot / "game.json");
    CHECK_TRUE(gameJson.find("\"defaultLocale\": \"ja\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"zh-CN\"") == std::string::npos);
    CHECK_TRUE(gameJson.find("\"ja\": \"Crimson Shrine\"") != std::string::npos);
    CHECK_TRUE(gameJson.find("\"logicalWidth\": 1280") != std::string::npos);
    const std::string configJson = readTextFile(output.contentRoot / "config" / "default.json");
    CHECK_TRUE(configJson.find("\"preset\": \"pc98_classic\"") != std::string::npos);
    CHECK_TRUE(configJson.find("\"y\": 720") != std::string::npos);
    CHECK_TRUE(configJson.find("\"height\": 140") != std::string::npos);

    const ContentValidator validator;
    CHECK_TRUE(validator.validate(output.contentRoot).valid());
}

VSTG_TEST (generatorRejectsInvalidSpecs)
{
    TempDir temp;

    ProjectSpec emptyName;
    emptyName.name = "   ";
    emptyName.directory = temp.file("empty_name");
    CHECK_THROWS_AS(ProjectGenerator::generate(emptyName), Error);

    ProjectSpec badLocale;
    badLocale.name = "Bad Locale";
    badLocale.directory = temp.file("bad_locale");
    badLocale.locales = {"en", "xx-YY"};
    CHECK_THROWS_AS(ProjectGenerator::generate(badLocale), Error);

    ProjectSpec missingDefault;
    missingDefault.name = "Missing Default";
    missingDefault.directory = temp.file("missing_default");
    missingDefault.locales = {"en", "ja"};
    missingDefault.defaultLocale = "ko";
    CHECK_THROWS_AS(ProjectGenerator::generate(missingDefault), Error);

    ProjectSpec badTemplate;
    badTemplate.name = "Bad Template";
    badTemplate.directory = temp.file("bad_template");
    badTemplate.templateName = "space-shooter";
    CHECK_THROWS_AS(ProjectGenerator::generate(badTemplate), Error);

    ProjectSpec badId;
    badId.name = "Bad Id";
    badId.directory = temp.file("bad_id");
    badId.id = "not a uuid/id";
    CHECK_THROWS_AS(ProjectGenerator::generate(badId), Error);

    // Non-empty target without force.
    (void) ProjectGenerator::generate(makeSpec(temp.file("existing")));
    ProjectSpec spec = makeSpec(temp.file("existing"));
    CHECK_THROWS_AS(ProjectGenerator::generate(spec), Error);
    spec.force = true;
    CHECK_TRUE(!ProjectGenerator::generate(spec).files.empty());
}

VSTG_TEST (designerApiNeverThrows)
{
    TempDir temp;
    ProjectGenerationOptions options;
    options.directory = temp.file("designer_project");
    options.name = "Designer Project";
    options.projectId = kTestProjectId;
    options.vendorEngine = false;
    if (kHasEngineDir) { options.engineSourceDir = std::filesystem::path(kEngineDir); }
    ProjectGenerationResult result = generateProject(options);
    CHECK_TRUE(result.ok);
    CHECK_TRUE(result.error.empty());
    CHECK_TRUE(result.createdFiles.size() >= 40);
    for (const std::filesystem::path &file: result.createdFiles)
    {
        CHECK_TRUE(std::filesystem::path(file).is_absolute());
        CHECK_TRUE(fileExists(file));
    }

    // Same directory again without overwrite: reported, not thrown.
    ProjectGenerationResult duplicate = generateProject(options);
    CHECK_FALSE(duplicate.ok);
    CHECK_TRUE(duplicate.error.find("not empty") != std::string::npos);

    options.overwrite = true;
    ProjectGenerationResult overwritten = generateProject(options);
    CHECK_TRUE(overwritten.ok);
    CHECK_TRUE(overwritten.error.empty());

    // Invalid input: reported, not thrown.
    options.directory = temp.file("bad");
    options.name.clear();
    ProjectGenerationResult invalid = generateProject(options);
    CHECK_FALSE(invalid.ok);
    CHECK_TRUE(!invalid.error.empty());
}

VSTG_TEST (designerApiVendorsEngine)
{
    if (!kHasEngineDir)
    {
        std::cout << "  (skipped: no VSTG_TEST_ENGINE_DIR configured)\n";
        return;
    }
    TempDir temp;
    ProjectGenerationOptions options;
    options.directory = temp.file("vendored_project");
    options.name = "Vendored Game";
    options.engineSourceDir = std::filesystem::path(kEngineDir);
    options.vendorEngine = true;
    const ProjectGenerationResult result = generateProject(options);
    if (!result.ok) { std::cout << "  generateProject error: " << result.error << "\n"; }
    CHECK_TRUE(result.ok);

    const std::filesystem::path vendorRoot =
            options.directory / "vendor" / "VulkanSTG_Engine";
    CHECK_TRUE(fileExists(vendorRoot / "CMakeLists.txt"));
    CHECK_TRUE(fileExists(vendorRoot / "include" / "vstg" / "data" / "Types.hpp"));
    CHECK_TRUE(fileExists(vendorRoot / "src" / "data" / "ContentDatabase.cpp"));
    const std::string projectJson = readTextFile(options.directory / "project.vstg.json");
    CHECK_TRUE(projectJson.find("\"vendoredEngine\": true") != std::string::npos);
    CHECK_TRUE(projectJson.find("\"enginePath\": \"vendor/VulkanSTG_Engine\"") !=
               std::string::npos);

    // Vendor mode is still a valid project/content tree.
    ContentValidationOptions validationOptions;
    validationOptions.strictWarnings = true;
    const ContentValidator validator(validationOptions);
    CHECK_TRUE(validator.validate(options.directory).valid());
}

VSTG_TEST (generatorIdentityHelpers)
{
    const std::string uuid = ProjectGenerator::makeProjectId();
    CHECK_EQ(uuid.size(), std::size_t(36));
    CHECK_TRUE(ProjectGenerator::isValidProjectId(uuid));
    CHECK_TRUE(ProjectGenerator::isValidProjectId("6f1c0e2a-1234-4abc-9def-0123456789ab"));
    CHECK_FALSE(ProjectGenerator::isValidProjectId("not-a-uuid"));
    CHECK_FALSE(ProjectGenerator::isValidProjectId(""));

    CHECK_EQ(ProjectGenerator::executableNameFor("My Game!"), std::string("my_game"));
    CHECK_EQ(ProjectGenerator::executableNameFor("2 Fast"), std::string("g_2_fast"));
    CHECK_EQ(ProjectGenerator::executableNameFor(""), std::string("vstg_game"));

    ProjectTemplate parsed = ProjectTemplate::Starter;
    CHECK_TRUE(parseProjectTemplate("starter", parsed));
    CHECK_EQ(std::string(projectTemplateName(parsed)), std::string("starter"));
    CHECK_TRUE(parseProjectTemplate("empty", parsed));
    CHECK_TRUE(parsed == ProjectTemplate::Empty);
    CHECK_TRUE(parseProjectTemplate("minimal", parsed));
    CHECK_TRUE(parsed == ProjectTemplate::Empty);
    CHECK_EQ(std::string(projectTemplateName(ProjectTemplate::Empty)), std::string("empty"));
    CHECK_TRUE(!parseProjectTemplate("unknown", parsed));
    CHECK_EQ(std::string(projectTemplateName(ProjectTemplate::Starter)), std::string("starter"));
}

VSTG_TEST (generatorLayoutPresets)
{
    TempDir temp;
    const char *presets[] = {
        "touhou_classic", "touhou_wide", "pc98_classic", "full_canvas",
        "custom"
    };
    for (const char *preset: presets)
    {
        ProjectSpec spec = makeSpec(temp.file(std::string("layout_") + preset));
        spec.layoutPreset = preset;
        const ProjectOutput output = ProjectGenerator::generate(spec);
        const std::string configJson =
                readTextFile(output.contentRoot / "config" / "default.json");
        const std::string presetLine = "\"preset\": \"" + std::string(preset) + "\"";
        if (configJson.find(presetLine) == std::string::npos)
        {
            std::cout << "missing " << presetLine << " in " << preset << " config\n";
        }
        CHECK_TRUE(configJson.find(presetLine) != std::string::npos);
        CHECK_TRUE(configJson.find("\"playfield\": {") != std::string::npos);
        CHECK_TRUE(configJson.find("\"sidebar\": {") != std::string::npos);
        CHECK_TRUE(configJson.find("\"sidebarColor\": [") != std::string::npos);
        CHECK_TRUE(configJson.find("\"sidebarTitle\": {") != std::string::npos);

        const ProjectGenerator::LayoutPresetGeometry geometry =
                ProjectGenerator::layoutPresetGeometry(preset);
        const std::string sidebarVisible =
                geometry.sidebarVisible ? "\"sidebarVisible\": true" : "\"sidebarVisible\": false";
        CHECK_TRUE(configJson.find(sidebarVisible) != std::string::npos);

        ContentValidationOptions validationOptions;
        validationOptions.strictWarnings = true;
        const ContentValidator validator(validationOptions);
        const ValidationReport report = validator.validate(output.contentRoot);
        if (!report.valid()) { std::cout << report.toText(); }
        CHECK_TRUE(report.valid());
    }

    // Preset API used by the CLI/Designer.
    const std::vector<std::string> ids = ProjectGenerator::layoutPresetIds();
    CHECK_EQ(ids.size(), std::size_t(5));
    for (const std::string &id: ids) { CHECK_TRUE(ProjectGenerator::isKnownLayoutPreset(id)); }
    CHECK_FALSE(ProjectGenerator::isKnownLayoutPreset("bogus"));
    CHECK_EQ(ProjectGenerator::layoutPresetGeometry("touhou_classic").canvasWidth, 1280);
    CHECK_EQ(ProjectGenerator::layoutPresetGeometry("touhou_classic").canvasHeight, 720);
    CHECK_EQ(ProjectGenerator::layoutPresetGeometry("touhou_wide").canvasWidth, 1440);
    CHECK_EQ(ProjectGenerator::layoutPresetGeometry("pc98_classic").canvasWidth, 960);
    CHECK_EQ(ProjectGenerator::layoutPresetGeometry("pc98_classic").canvasHeight, 860);
    CHECK_EQ(ProjectGenerator::layoutPresetGeometry("full_canvas").canvasWidth, 960);
    CHECK_FALSE(ProjectGenerator::layoutPresetGeometry("full_canvas").sidebarVisible);
    CHECK_TRUE(ProjectGenerator::layoutPresetGeometry("touhou_classic").sidebarVisible);

    ProjectSpec badLayout = makeSpec(temp.file("bad_layout"));
    badLayout.layoutPreset = "bogus";
    CHECK_THROWS_AS(ProjectGenerator::generate(badLayout), Error);
}

VSTG_TEST (validatorLayoutSchemas)
{
    TempDir temp;
    const ContentValidator lenient;
    ContentValidationOptions strictOptions;
    strictOptions.strictWarnings = true;
    const ContentValidator strict(strictOptions);

    // Legacy content without a layout block stays valid (runtime defaults to
    // full_canvas).
    writeMinimalContentRoot(temp.file("no_layout"), minimalConfig(""));
    CHECK_TRUE(strict.validate(temp.file("no_layout")).valid());

    // Every known preset validates strictly.
    for (const char *preset: {
             "full_canvas", "touhou_classic", "touhou_wide", "pc98_classic",
             "custom"
         })
    {
        const std::filesystem::path root = temp.file(std::string("preset_") + preset);
        const std::string layout = std::string("{\"preset\":\"") + preset +
                                   "\",\"playfield\":{\"x\":0,\"y\":0,\"width\":960,"
                                   "\"height\":720},\"sidebarVisible\":true,"
                                   "\"sidebar\":{\"x\":960,\"y\":0,\"width\":320,\"height\":720},"
                                   "\"sidebarColor\":[0.06,0.05,0.08,1.0],"
                                   "\"drawSidebarHud\":true}";
        writeMinimalContentRoot(root, minimalConfig(layout));
        const ValidationReport report = strict.validate(root);
        if (!report.valid()) { std::cout << report.toText(); }
        CHECK_TRUE(report.valid());
    }

    // Unknown preset: warning, not error (forward-compatible content).
    writeMinimalContentRoot(
        temp.file("unknown"),
        minimalConfig("{\"preset\":\"not_a_preset\",\"playfield\":{\"x\":0,\"y\":0,\"width\":960,"
            "\"height\":720},\"sidebarVisible\":false}"));
    const ValidationReport unknown = lenient.validate(temp.file("unknown"));
    CHECK_TRUE(unknown.valid());
    CHECK_EQ(unknown.errorCount(), std::size_t(0));
    CHECK_TRUE(countCode(unknown, "schema.unknownEnumValue") >= 1);
    CHECK_FALSE(strict.validate(temp.file("unknown")).valid());

    // Geometry ranges: width/height are 0..8192.
    writeMinimalContentRoot(
        temp.file("bad_range"),
        minimalConfig("{\"preset\":\"touhou_classic\",\"playfield\":{\"x\":0,\"y\":0,"
            "\"width\":9000,\"height\":720}}"));
    const ValidationReport badRange = lenient.validate(temp.file("bad_range"));
    CHECK_FALSE(badRange.valid());
    CHECK_TRUE(hasCode(badRange, "schema.invalidRange"));

    // Malformed rect/color types are errors.
    writeMinimalContentRoot(temp.file("bad_type"),
                            minimalConfig("{\"preset\":\"touhou_classic\",\"playfield\":\"nope\"}"));
    CHECK_TRUE(hasCode(lenient.validate(temp.file("bad_type")), "schema.invalidType"));
    writeMinimalContentRoot(
        temp.file("bad_color"),
        minimalConfig("{\"preset\":\"touhou_classic\",\"sidebarColor\":[2.0,0.0,0.0,1.0]}"));
    CHECK_TRUE(hasCode(lenient.validate(temp.file("bad_color")), "schema.invalidColor"));

    // hudOverlayScreen must reference a screen document.
    writeMinimalContentRoot(
        temp.file("bad_overlay"),
        minimalConfig("{\"preset\":\"touhou_classic\",\"hudOverlayScreen\":\"missing_screen\"}"));
    const ValidationReport badOverlay = lenient.validate(temp.file("bad_overlay"));
    CHECK_FALSE(badOverlay.valid());
    CHECK_TRUE(hasCode(badOverlay, "content.missingReference"));
}

// Integration (opt-in): configure + build the generated project against the
// real Designer engine, then run `--smoke 900` for both touhou_classic and
// full_canvas and assert the layout metrics reported at runtime.  Requires a
// GUI session (Vulkan window creation); set VSTG_TOOLCHAINS_RUN_INTEGRATION=1.
VSTG_TEST (generatedProjectConfiguresBuildsAndRunsLayouts)
{
    if (!kHasEngineDir)
    {
        std::cout << "  (skipped: no VSTG_TEST_ENGINE_DIR configured)\n";
        return;
    }
    const char *run = std::getenv("VSTG_TOOLCHAINS_RUN_INTEGRATION");
    if (run == nullptr || std::string(run) != "1")
    {
        std::cout << "  (skipped: set VSTG_TOOLCHAINS_RUN_INTEGRATION=1 to build/run the "
                "generated project against the engine)\n";
        return;
    }
    TempDir temp;
    const std::filesystem::path project = temp.file("cmake_project");
    ProjectSpec spec = makeSpec(project);
    spec.name = "Layout Integration Game";
    spec.layoutPreset = "touhou_classic";
    ProjectOutput output = ProjectGenerator::generate(spec);
    const std::filesystem::path buildDirectory = project / "build";
    const std::filesystem::path binary = buildDirectory / "bin" / output.executableName;
    const std::string engineDir(kEngineDir);

    const auto configureAndBuild = [&]()
    {
        const std::string configure = "cmake -S \"" + project.generic_string() + "\" -B \"" +
                                      buildDirectory.generic_string() +
                                      "\" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DVSTG_ENGINE_DIR=\"" +
                                      engineDir + "\" -DVSTG_BUILD_AUDIO=OFF";
        if (runCommand(configure, temp.file("configure.log")) != 0)
        {
            std::cout << "  configure failed:\n" << readTextFile(temp.file("configure.log")) << "\n";
            CHECK_TRUE(false);
            return false;
        }
        const std::string build = "cmake --build \"" + buildDirectory.generic_string() + "\"";
        if (runCommand(build, temp.file("build.log")) != 0)
        {
            std::cout << "  build failed:\n" << readTextFile(temp.file("build.log")) << "\n";
            CHECK_TRUE(false);
            return false;
        }
        return true;
    };

    const auto runSmoke = [&](const char *label, const char *expectedPreset,
                              const char *expectedCanvas)
    {
        const std::string logPath = temp.file(std::string("smoke_") + label + ".log").generic_string();
        const std::string command =
                "\"" + binary.generic_string() + "\" --smoke 900";
        const int exitCode = runCommand(command, logPath);
        const std::string log = readTextFile(logPath);
        if (exitCode != 0) { std::cout << "  smoke run (" << label << ") failed:\n" << log << "\n"; }
        CHECK_EQ(exitCode, 0);
        const std::string presetNeedle = std::string("preset '") + expectedPreset + "'";
        const std::string canvasNeedle = std::string("canvas ") + expectedCanvas;
        if (log.find(presetNeedle) == std::string::npos || log.find(canvasNeedle) == std::string::npos)
        {
            std::cout << "  unexpected layout log (" << label << "):\n" << log << "\n";
        }
        CHECK_TRUE(log.find(presetNeedle) != std::string::npos);
        CHECK_TRUE(log.find(canvasNeedle) != std::string::npos);
        CHECK_TRUE(log.find("stage 'stage_01' started") != std::string::npos);
    };

    CHECK_TRUE(configureAndBuild());
    runSmoke("touhou_classic", "touhou_classic", "1280x720");

    // Regenerate the same project with full_canvas (content-only change) and
    // verify the runtime honours the new layout after a rebuild.
    ProjectSpec fullCanvas = spec;
    fullCanvas.layoutPreset = "full_canvas";
    fullCanvas.force = true;
    output = ProjectGenerator::generate(fullCanvas);
    CHECK_TRUE(configureAndBuild());
    runSmoke("full_canvas", "full_canvas", "960x720");
}

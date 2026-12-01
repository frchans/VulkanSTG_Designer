#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "test_harness.hpp"
#include "test_util.hpp"
#include "vstg/toolchains/content_validator.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/project_scaffold.hpp"

using namespace vstg::toolchains;
using namespace vstg::test;

namespace
{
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

    bool hasCodeSeverity(const ValidationReport &report, const std::string &code, Severity severity)
    {
        for (const Diagnostic &diagnostic: report.diagnostics.diagnostics())
        {
            if (diagnostic.code == code && diagnostic.severity == severity) { return true; }
        }
        return false;
    }
} // namespace

VSTG_TEST (validContentRootPasses)
{
    const ContentValidator validator;
    const ValidationReport report = validator.validate(fixturePath("valid_content"));
    CHECK_TRUE(report.valid());
    CHECK_EQ(report.errorCount(), std::size_t(0));
    CHECK_EQ(report.warningCount(), std::size_t(0));
    CHECK_EQ(report.filesChecked, std::size_t(6));
    CHECK_TRUE(report.toText().find("summary: valid") != std::string::npos);
}

VSTG_TEST (validSingleFilePassesWithCrossCheckNote)
{
    const ContentValidator validator;
    const ValidationReport report =
            validator.validate(fixturePath("valid_content/characters/player.json"));
    CHECK_TRUE(report.valid());
    CHECK_EQ(report.errorCount(), std::size_t(0));
    CHECK_TRUE(hasCodeSeverity(report, "content.crossFileChecksSkipped", Severity::Info));
}

VSTG_TEST (invalidSingleFilesReportExpectedCodes)
{
    struct Case
    {
        const char *file;
        const char *expectedCode;
    };
    const Case cases[] = {
        {"bad_format_version.json", "schema.formatVersion"},
        {"missing_id.json", "schema.missingField"},
        {"bad_color.json", "schema.invalidColor"},
        {"bad_enum.json", "schema.invalidEnum"},
        {"negative_tick.json", "schema.invalidRange"},
        {"zero_count.json", "schema.invalidRange"},
        {"bad_type.json", "schema.invalidType"},
    };
    const ContentValidator validator;
    for (const Case &testCase: cases)
    {
        const ValidationReport report = validator.validate(fixturePath("invalid") / testCase.file);
        CHECK_FALSE(report.valid());
        CHECK_TRUE(report.errorCount() > 0);
        if (!hasCode(report, testCase.expectedCode))
        {
            std::cout << "  missing expected code " << testCase.expectedCode << " for " << testCase.file
                    << "\n"
                    << report.toText();
        }
        CHECK_TRUE(hasCode(report, testCase.expectedCode));
    }
}

VSTG_TEST (invalidContentRootDetectsReferencesAndDuplicates)
{
    const ContentValidator validator;
    const ValidationReport report = validator.validate(fixturePath("invalid_content"));
    CHECK_FALSE(report.valid());
    CHECK_TRUE(countCode(report, "content.missingReference") >= 4);
    CHECK_TRUE(hasCode(report, "content.duplicateId"));
    CHECK_TRUE(hasCode(report, "schema.duplicateId")); // duplicate emitter id
    CHECK_TRUE(hasCode(report, "content.unreferencedFile"));
}

VSTG_TEST (strictModePromotesWarnings)
{
    const ContentValidator lenient;
    const ValidationReport lenientReport = lenient.validate(fixturePath("warnings_content"));
    CHECK_TRUE(lenientReport.valid());
    CHECK_TRUE(lenientReport.warningCount() >= 1);
    CHECK_TRUE(hasCodeSeverity(lenientReport, "content.unreferencedFile", Severity::Warning));

    ContentValidationOptions options;
    options.strictWarnings = true;
    const ContentValidator strict(options);
    const ValidationReport strictReport = strict.validate(fixturePath("warnings_content"));
    CHECK_FALSE(strictReport.valid());
    CHECK_EQ(strictReport.errorCount(), std::size_t(0));
    CHECK_TRUE(strictReport.warningCount() >= 1);
    CHECK_TRUE(strictReport.toText().find("[strict]") != std::string::npos);
}

VSTG_TEST (missingGameJsonIsReported)
{
    TempDir temp;
    const ContentValidator validator;
    const ValidationReport report = validator.validate(temp.path());
    CHECK_FALSE(report.valid());
    CHECK_TRUE(hasCode(report, "content.missingGameJson"));
}

VSTG_TEST (missingInputThrowsIo)
{
    TempDir temp;
    const ContentValidator validator;
    bool threw = false;
    try
    {
        const ValidationReport ignored = validator.validate(temp.file("does-not-exist"));
        (void) ignored;
    } catch (const Error &error)
    {
        threw = true;
        CHECK_EQ(static_cast<int>(error.kind()), static_cast<int>(ErrorKind::Io));
    }
    CHECK_TRUE(threw);
}

VSTG_TEST (jsonReportHasMachineReadableShape)
{
    const ContentValidator validator;
    const ValidationReport report = validator.validate(fixturePath("valid_content"));
    const std::string json = report.toJson();
    CHECK_TRUE(json.find("\"valid\": true") != std::string::npos);
    CHECK_TRUE(json.find("\"filesChecked\": 6") != std::string::npos);
    CHECK_TRUE(json.find("\"issues\": []") != std::string::npos);
    CHECK_TRUE(json.find("\"errorCount\": 0") != std::string::npos);

    const ValidationReport invalid = validator.validate(fixturePath("invalid_content"));
    const std::string invalidJson = invalid.toJson();
    CHECK_TRUE(invalidJson.find("\"valid\": false") != std::string::npos);
    CHECK_TRUE(invalidJson.find("\"issues\": [") != std::string::npos);
}

VSTG_TEST (textureReferencesAreWarnedWhenArtExists)
{
    TempDir temp;
    const std::filesystem::path project = temp.file("art_project");
    const ScaffoldResult scaffoldResult = ProjectScaffold::create(project, "Art Project");
    (void) scaffoldResult;
    const std::vector<std::uint8_t> dummyPng = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    writeFileBytes(project / "textures" / "player_ship.png", dummyPng);

    const ContentValidator validator;
    const ValidationReport report = validator.validate(project);
    CHECK_TRUE(report.valid());
    CHECK_TRUE(hasCode(report, "content.missingTexture"));

    ContentValidationOptions options;
    options.strictWarnings = true;
    const ContentValidator strict(options);
    CHECK_FALSE(strict.validate(project).valid());
}

VSTG_TEST (invalidJsonAndUtf8AreReported)
{
    TempDir temp;
    temp.write("broken.json", "{\"formatVersion\": 1, \"id\": }");
    temp.write("not_utf8.json", std::string("{\"formatVersion\":1,\"id\":\"x\"}\xFF"));
    temp.write("not_object.json", "[1, 2, 3]");
    const ContentValidator validator;
    CHECK_TRUE(hasCode(validator.validate(temp.file("broken.json")), "json.parseError"));
    CHECK_TRUE(hasCode(validator.validate(temp.file("not_utf8.json")), "content.invalidUtf8"));
    CHECK_TRUE(hasCode(validator.validate(temp.file("not_object.json")), "json.rootNotObject"));
}

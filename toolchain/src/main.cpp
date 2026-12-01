// vstg - Vulkan STG build toolchains CLI.
//
// Thin command-line front end over the vstg_toolchains library.  Every command
// is optional except when built with VSTG_TOOLCHAINS_BUILD_CLI=OFF.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "vstg/toolchains/content_validator.hpp"
#include "vstg/toolchains/crc32.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/pack_file.hpp"
#include "vstg/toolchains/path_util.hpp"
#include "vstg/toolchains/project_generator.hpp"
#include "vstg/toolchains/replay_file.hpp"
#include "vstg/toolchains/shader_compiler.hpp"
#include "vstg/toolchains/string_util.hpp"
#include "vstg/toolchains/version.hpp"

namespace
{
    namespace fs = std::filesystem;
    using namespace vstg::toolchains;

    // ---------------------------------------------------------------------------
    // Help text
    // ---------------------------------------------------------------------------

    constexpr const char *kGlobalHelp = R"(vstg - Vulkan STG build toolchains

Usage:
  vstg <command> [options]
  vstg help <command>

Commands:
  pack        Pack a content directory into a deterministic .vstgpack archive
  unpack      Extract a .vstgpack archive
  list        List archive entries with sizes and CRCs
  verify      Verify a .vstgpack archive (magic, bounds, paths, CRC)
  validate    Validate content JSON against the asset format specification
  replay      Inspect, verify or create .vstgreplay files
  shader      Compile GLSL to SPIR-V and optionally embed it as a C++ header
  init        Create a complete, self-building standalone game project
  crc32       Print the CRC-32 (IEEE) of a file
  version     Print version information
  help        Show help for a command

Global options:
  -h, --help     Show this help.
  --version      Print version information.

Exit codes:
  0  success
  1  artifact or content failed validation/verification
  2  usage error (bad arguments, unknown command)
  3  I/O error (missing file, unreadable directory, write failure)
  4  external tool missing (no shader compiler on this system)
  5  external tool failed (shader compiler reported an error)

Run 'vstg help <command>' or 'vstg <command> --help' for command details.
)";

    constexpr const char *kPackUsage =
            "usage: vstg pack <contentDir> -o <out.vstgpack> [--exclude <glob>]...";

    constexpr const char *kPackHelp = R"(vstg pack - pack a content directory into a .vstgpack v1 archive

Usage:
  vstg pack <contentDir> -o <out.vstgpack> [options]

Options:
  -o, --output <file>   Output archive path (required).
  --exclude <glob>      Exclude matching content-relative paths. Repeatable.
                        '*' does not cross '/', '**' does, '?' matches one
                        non-'/' character. A pattern without '/' is also
                        matched against the base name; a trailing '/' excludes
                        a directory subtree.
  -h, --help            Show this help.

The archive is deterministic: entries are sorted by path, payloads are 4-byte
aligned and zero padded, each entry stores a CRC-32 (IEEE), and no timestamps
are embedded. Symlinks are skipped.

Examples:
  vstg pack content -o build/content.vstgpack
  vstg pack content -o build/content.vstgpack --exclude "*.md" --exclude "raw/**"
)";

    constexpr const char *kUnpackUsage = "usage: vstg unpack <pack> -o <directory>";

    constexpr const char *kUnpackHelp = R"(vstg unpack - extract a .vstgpack archive

Usage:
  vstg unpack <pack> -o <directory> [options]

Options:
  -o, --output <dir>   Destination directory (required; created if missing).
  -h, --help           Show this help.

Every entry path is re-validated as traversal-safe before anything is written.

Example:
  vstg unpack build/content.vstgpack -o unpacked/
)";

    constexpr const char *kListUsage = "usage: vstg list <pack> [--json]";

    constexpr const char *kListHelp = R"(vstg list - list .vstgpack entries

Usage:
  vstg list <pack> [options]

Options:
  --json      Print a machine-readable JSON listing.
  -h, --help  Show this help.

The archive index is validated while loading, but payload CRCs are not
recomputed; use 'vstg verify' for integrity checks.
)";

    constexpr const char *kVerifyUsage = "usage: vstg verify <pack> [--json]";

    constexpr const char *kVerifyHelp = R"(vstg verify - verify a .vstgpack archive

Usage:
  vstg verify <pack> [options]

Options:
  --json      Print a machine-readable JSON report.
  -h, --help  Show this help.

Checks the magic, version, reserved fields, index bounds, 4-byte payload
alignment, traversal-safe and duplicate paths, and every entry CRC.

Exit code is 0 when the archive is valid and 1 otherwise.
)";

    constexpr const char *kValidateUsage = "usage: vstg validate <contentDirOrFile> [--json] [--strict]";

    constexpr const char *kValidateHelp = R"(vstg validate - validate schema-v2 project content

Usage:
  vstg validate <contentDirOrFile> [options]

Options:
  --json      Print a machine-readable JSON report.
  --strict    Treat warnings as errors (exit code 1).
  -h, --help  Show this help.

A directory is treated as a content root (it must contain game.json) and gets
full schema + cross-file reference checks for every schema-v2 document:
  game -> screens/story/stage/config/characters, stage -> background, audio,
  dialogue, danmaku patterns, spell cards, boss phases, screen -> next screen
  and action targets, story -> scenes/endings/screens, duplicate ids, orphan
  files, event order, texture references, localized text and the game screen
  layout (presets, playfield/sidebar rects, sidebar HUD overlay references).
A Designer project folder (one containing project.vstg.json) is validated too:
the project manifest plus the content root it points at.
A single .json file gets schema checks only.

Exit code is 0 when valid and 1 when any error (or warning with --strict) is
reported.
)";

    constexpr const char *kReplayUsage =
            "usage: vstg replay <inspect|verify|create-fixture> ...";

    constexpr const char *kReplayHelp = R"(vstg replay - work with .vstgreplay files

Usage:
  vstg replay inspect <file.vstgreplay> [--json]
  vstg replay verify <file.vstgreplay> [--json]
  vstg replay create-fixture -o <file.vstgreplay> [options]

Commands:
  inspect          Print the decoded header, input statistics and validation.
  verify           Validate magic/version/sizes/reserved bytes/CRC.
  create-fixture   Create a deterministic synthetic replay for tests/tools.

Run 'vstg help replay inspect', '... verify' or '... create-fixture' for
details on a subcommand.
)";

    constexpr const char *kReplayInspectUsage =
            "usage: vstg replay inspect <file.vstgreplay> [--json]";

    constexpr const char *kReplayInspectHelp = R"(vstg replay inspect - decode and validate a replay

Usage:
  vstg replay inspect <file.vstgreplay> [options]

Options:
  --json      Print a machine-readable JSON document.
  -h, --help  Show this help.

Prints seed, content ids, difficulty, frame count, duration, flags and button
usage statistics, then validates the header and payload. Exit code 1 when the
replay is invalid; structurally unreadable files are reported as errors.
)";

    constexpr const char *kReplayVerifyUsage =
            "usage: vstg replay verify <file.vstgreplay> [--json]";

    constexpr const char *kReplayVerifyHelp = R"(vstg replay verify - validate a replay

Usage:
  vstg replay verify <file.vstgreplay> [options]

Options:
  --json      Print a machine-readable JSON report.
  -h, --help  Show this help.

Checks the 160-byte header, magic, version, headerSize, tick rate, frame count
vs file size, reserved header bytes, per-record reserved bytes, flags, ids and
the payload CRC-32. Exit code 0 when valid, 1 otherwise.
)";

    constexpr const char *kReplayFixtureUsage = "usage: vstg replay create-fixture -o <file> [options]";

    constexpr const char *kReplayFixtureHelp = R"(vstg replay create-fixture - create a synthetic replay

Usage:
  vstg replay create-fixture -o <file.vstgreplay> [options]

Options:
  -o, --output <file>        Output replay path (required).
  --frames <n>               Input records (default 600; max 1000000).
  --seed <n>                 PCG32 seed; decimal or 0x-prefixed (default 0x0123456789abcdef).
  --created <unix>           createdUnixSeconds (default 0, informational).
  --tick-rate <n>            Simulation rate (default 60).
  --difficulty <n>           0 Easy, 1 Normal, 2 Hard, 3 Lunatic (default 1).
  --stage-index <n>          Zero-based stage index (default 0).
  --initial-score <n>        Informational (default 0).
  --game-id <id>             Content game id (default vstg_demo).
  --stage-id <id>            Content stage id (default stage1).
  --character-id <id>        Content character id (default reimu).
  --scenario <name>          idle | mixed | cleared (default mixed).
  -h, --help                 Show this help.

Scenarios: idle emits no input, mixed emits deterministic button/axis input,
cleared is mixed plus the header "cleared" flag.
)";

    constexpr const char *kShaderUsage =
            "usage: vstg shader <file.vert|frag|comp> [-o <out.spv>] [--embed-header <out.hpp> [--name <id>]]";

    constexpr const char *kShaderHelp = R"(vstg shader - compile GLSL to SPIR-V

Usage:
  vstg shader <file.vert|file.frag|file.comp> [options]

Options:
  -o, --output <out.spv>       Write the SPIR-V module.
  --embed-header <out.hpp>     Also generate a C++ header with the bytes:
                               inline constexpr unsigned char <id>[] and
                               inline constexpr std::size_t <id>Size.
  --name <identifier>          C++ identifier for the embedded array (defaults
                               to the sanitized shader file stem).
  -h, --help                   Show this help.

At least one of -o/--embed-header is required. The compiler is discovered from
VSTG_SHADER_COMPILER, then glslc/glslangValidator on PATH, then $VULKAN_SDK/bin.
Compilation runs as a subprocess with an explicit argument vector, so paths with
spaces are safe.

Exit codes: 0 success, 2 usage, 4 no compiler found, 5 compilation failed.

Example:
  vstg shader shaders/triangle.vert -o build/triangle.vert.spv \
      --embed-header build/triangle_vert.hpp --name triangle_vert
)";

    constexpr const char *kInitUsage =
            "usage: vstg init <directory> --name <Name> [--engine <engineDir>] [options]";

    constexpr const char *kInitHelp = R"(vstg init - create a complete standalone game project

Usage:
  vstg init <directory> --name <Name> [options]

Options:
  --name <Name>            Project display name (required).
  --id <uuid>              Project id; a random UUID v4 is generated when omitted.
  --engine <dir>           VulkanSTG_Engine source tree to record.  When given,
                           the engine is copied into vendor/VulkanSTG_Engine by
                           default so the project builds on its own.
  --no-vendor              Do not copy the engine; only record its path.
  --vendor                 Force copying the engine into vendor/ (requires
                           --engine).
  --width <n>              Logical width (default 960).
  --height <n>             Logical height (default 720).
  --tick-rate <n>          Simulation rate in Hz (default 60).
  --locales <list>         Comma separated locales (default en,zh-CN,zh-TW,ja,ko).
  --default-locale <code>  Default locale (default en).
  --template <name>        Project template (default starter; the playable
                           vertical slice splash -> title -> story -> stage ->
                           clear -> ending).
  --layout <preset>        Game screen layout preset (default touhou_classic):
                           full_canvas, touhou_classic, touhou_wide,
                           pc98_classic or custom.  Writes the GameConfig
                           "layout" block the generated game renders with.
  --force                  Write into a non-empty directory.
  --json                   Print a machine-readable JSON summary.
  -h, --help               Show this help.

Creates a directly openable Designer project folder:
  project.vstg.json, Content/ (schema-v2 documents for every content type,
  starter PNG art and WAV music/SFX), Source/ (runnable C++17 game),
  CMakeLists.txt, CMakePresets.json, cmake/ProjectDefaults.cmake,
  scripts/build.sh|build.bat, scripts/run.sh|run.bat, README.md, .gitignore.

The generated project is self-building once an engine is available:
  scripts/build.sh                     # POSIX; Builds/debug
  scriptsuild.bat                    # Windows
  cmake -S . -B Builds/debug -G Ninja -DVSTG_ENGINE_DIR=<engine>

Examples:
  vstg init my_game --name "My Game" --engine ../VulkanSTG_Engine
  vstg init my_game --name "My Game"            # record no engine, vendor off
  vstg validate my_game                          # project folder (manifest + content)
  cd my_game && ./scripts/build.sh && ./scripts/run.sh
)";

    constexpr const char *kCrc32Usage = "usage: vstg crc32 <file>";

    constexpr const char *kCrc32Help = R"(vstg crc32 - print the CRC-32 (IEEE) of a file

Usage:
  vstg crc32 <file>

Prints a single lowercase 0x-prefixed 32-bit value, suitable for scripting.
Example:
  vstg crc32 content/game.json
)";

    // ---------------------------------------------------------------------------
    // Argument parsing
    // ---------------------------------------------------------------------------

    struct OptionSpec
    {
        std::string name; // canonical name, e.g. "--output"
        std::vector<std::string> aliases; // e.g. {"-o"}
        bool takesValue = false;
        bool repeatable = false;
    };

    struct ParsedArgs
    {
        std::vector<std::string> positional;
        std::map<std::string, std::vector<std::string> > values;
        std::set<std::string> present;

        [[nodiscard]] bool has(const std::string &name) const { return present.count(name) != 0; }

        [[nodiscard]] std::string value(const std::string &name) const
        {
            const auto it = values.find(name);
            if (it == values.end() || it->second.empty()) { return {}; }
            return it->second.back();
        }

        [[nodiscard]] std::vector<std::string> all(const std::string &name) const
        {
            const auto it = values.find(name);
            return it == values.end() ? std::vector<std::string>() : it->second;
        }
    };

    [[noreturn]] void usageError(const std::string &message) { throw Error(ErrorKind::Usage, message); }

    ParsedArgs parseArguments(const std::vector<std::string> &arguments,
                              const std::vector<OptionSpec> &specs,
                              const std::string &commandName)
    {
        std::map<std::string, const OptionSpec *> lookup;
        for (const OptionSpec &spec: specs)
        {
            lookup[spec.name] = &spec;
            for (const std::string &alias: spec.aliases) { lookup[alias] = &spec; }
        }
        ParsedArgs parsed;
        bool positionalOnly = false;
        for (std::size_t index = 0; index < arguments.size(); ++index)
        {
            const std::string &token = arguments[index];
            if (positionalOnly)
            {
                parsed.positional.push_back(token);
                continue;
            }
            if (token == "--")
            {
                positionalOnly = true;
                continue;
            }
            if (token.size() > 1 && token[0] == '-')
            {
                std::string optionName = token;
                std::string inlineValue;
                bool hasInlineValue = false;
                if (startsWith(token, "--"))
                {
                    const std::size_t equals = token.find('=');
                    if (equals != std::string::npos)
                    {
                        optionName = token.substr(0, equals);
                        inlineValue = token.substr(equals + 1);
                        hasInlineValue = true;
                    }
                }
                const auto found = lookup.find(optionName);
                if (found == lookup.end()) { usageError(commandName + ": unknown option \"" + optionName + "\""); }
                const OptionSpec &spec = *found->second;
                if (spec.takesValue)
                {
                    std::string value;
                    if (hasInlineValue) { value = inlineValue; } else
                    {
                        if (index + 1 >= arguments.size())
                        {
                            usageError(commandName + ": option " + spec.name + " requires a value");
                        }
                        value = arguments[++index];
                    }
                    if (!spec.repeatable && parsed.has(spec.name))
                    {
                        usageError(commandName + ": option " + spec.name + " specified more than once");
                    }
                    parsed.values[spec.name].push_back(std::move(value));
                } else if (hasInlineValue)
                {
                    usageError(commandName + ": option " + spec.name + " does not take a value");
                }
                parsed.present.insert(spec.name);
                continue;
            }
            parsed.positional.push_back(token);
        }
        return parsed;
    }

    // ---------------------------------------------------------------------------
    // Small utilities
    // ---------------------------------------------------------------------------

    std::string humanBytes(std::uint64_t bytes)
    {
        std::ostringstream out;
        if (bytes < 1024) { out << bytes << " B"; } else if (bytes < 1024ull * 1024ull)
        {
            out << std::fixed << std::setprecision(1) << (static_cast<double>(bytes) / 1024.0) << " KiB";
        } else if (bytes < 1024ull * 1024ull * 1024ull)
        {
            out << std::fixed << std::setprecision(2)
                    << (static_cast<double>(bytes) / (1024.0 * 1024.0)) << " MiB";
        } else
        {
            out << std::fixed << std::setprecision(2)
                    << (static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0)) << " GiB";
        }
        return out.str();
    }

    std::uint64_t parseUnsigned(const std::string &text, const std::string &optionName,
                                std::uint64_t maximum)
    {
        if (text.empty()) { usageError(optionName + " requires an unsigned integer"); }
        std::uint64_t value = 0;
        try
        {
            std::size_t consumed = 0;
            if (startsWith(text, "0x") || startsWith(text, "0X"))
            {
                const std::string digits = text.substr(2);
                value = std::stoull(digits, &consumed, 16);
                if (consumed != digits.size())
                {
                    usageError(optionName + " is not a valid hexadecimal integer: \"" + text + "\"");
                }
            } else
            {
                value = std::stoull(text, &consumed, 10);
                if (consumed != text.size())
                {
                    usageError(optionName + " is not a valid decimal integer: \"" + text + "\"");
                }
            }
        } catch (const std::exception &)
        {
            usageError(optionName + " is not a valid unsigned integer: \"" + text + "\"");
        }
        if (value > maximum)
        {
            usageError(optionName + " value " + std::to_string(value) + " is too large (maximum " +
                       std::to_string(maximum) + ")");
        }
        return value;
    }

    std::int64_t parseSigned(const std::string &text, const std::string &optionName,
                             std::int64_t minimum, std::int64_t maximum)
    {
        if (text.empty()) { usageError(optionName + " requires an integer"); }
        std::int64_t value = 0;
        try
        {
            std::size_t consumed = 0;
            if (startsWith(text, "0x") || startsWith(text, "0X"))
            {
                const std::string digits = text.substr(2);
                const unsigned long long raw = std::stoull(digits, &consumed, 16);
                if (consumed != digits.size()) { usageError(optionName + " is not a valid integer: \"" + text + "\""); }
                value = static_cast<std::int64_t>(raw);
            } else
            {
                value = std::stoll(text, &consumed, 10);
                if (consumed != text.size()) { usageError(optionName + " is not a valid integer: \"" + text + "\""); }
            }
        } catch (const std::exception &) { usageError(optionName + " is not a valid integer: \"" + text + "\""); }
        if (value < minimum || value > maximum)
        {
            usageError(optionName + " is out of range [" + std::to_string(minimum) + ", " +
                       std::to_string(maximum) + "]");
        }
        return value;
    }

    std::string jsonEscape(const std::string &text)
    {
        std::string out;
        out.reserve(text.size() + 8);
        for (const char c: text)
        {
            switch (c)
            {
                case '"':
                    out += "\\\"";
                    break;
                case '\\':
                    out += "\\\\";
                    break;
                case '\n':
                    out += "\\n";
                    break;
                case '\r':
                    out += "\\r";
                    break;
                case '\t':
                    out += "\\t";
                    break;
                default:
                    if (static_cast<unsigned char>(c) < 0x20u)
                    {
                        char buffer[8] = {};
                        std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(c));
                        out += buffer;
                    } else { out.push_back(c); }
                    break;
            }
        }
        return out;
    }

    std::string describeFlags(std::uint32_t flags)
    {
        std::string description;
        const auto append = [&description](const std::string &name)
        {
            if (!description.empty()) { description += " | "; }
            description += name;
        };
        if ((flags & kReplayFlagPractice) != 0u) { append("practice"); }
        if ((flags & kReplayFlagCleared) != 0u) { append("cleared"); }
        const std::uint32_t unknown = flags & ~kReplayKnownFlags;
        if (unknown != 0u) { append("unknown 0x" + hex32(unknown)); }
        return description.empty() ? "none" : description;
    }

    // ---------------------------------------------------------------------------
    // vstg version
    // ---------------------------------------------------------------------------

    int commandVersion()
    {
        std::cout << "vstg " << vstg::toolchains::versionString << "\n";
        std::cout << "vstg_toolchains library " << vstg::toolchains::versionString << " (C++17)\n";
        std::cout << "formats: vstgpack v" << PackFile::kVersion << ", vstgreplay v" << kReplayVersion
                << ", content schema v2 (reads v1)\n";
        return 0;
    }

    // ---------------------------------------------------------------------------
    // vstg pack / unpack / list / verify
    // ---------------------------------------------------------------------------

    int commandPack(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed = parseArguments(
            arguments,
            {{"--output", {"-o"}, true, false}, {"--exclude", {}, true, true}, {"--help", {"-h"}, false, false}},
            "pack");
        if (parsed.has("--help"))
        {
            std::cout << kPackHelp;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("pack: expected exactly one <contentDir> argument\n") + kPackUsage);
        }
        if (!parsed.has("--output")) { usageError(std::string("pack: missing required -o/--output\n") + kPackUsage); }
        const fs::path contentDirectory = parsed.positional[0];
        const fs::path outputPath = parsed.value("--output");
        PackFile::BuildOptions options;
        options.excludePatterns = parsed.all("--exclude");
        const PackFile pack = PackFile::buildFromDirectory(contentDirectory, options);
        pack.save(outputPath);
        std::uint64_t totalSize = 0;
        for (const PackFile::Entry &entry: pack.entries()) { totalSize += entry.size; }
        std::cout << "packed " << pack.size() << " file(s) (" << humanBytes(totalSize) << " payload) into "
                << toGenericString(outputPath) << "\n";
        return 0;
    }

    int commandUnpack(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed =
                parseArguments(arguments, {{"--output", {"-o"}, true, false}, {"--help", {"-h"}, false, false}},
                               "unpack");
        if (parsed.has("--help"))
        {
            std::cout << kUnpackHelp;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("unpack: expected exactly one <pack> argument\n") + kUnpackUsage);
        }
        if (!parsed.has("--output"))
        {
            usageError(std::string("unpack: missing required -o/--output\n") + kUnpackUsage);
        }
        const PackFile pack = PackFile::load(parsed.positional[0]);
        const std::size_t written = pack.unpackTo(parsed.value("--output"));
        std::cout << "unpacked " << written << " file(s) into " << toGenericString(parsed.value("--output")) << "\n";
        return 0;
    }

    int commandList(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed =
                parseArguments(arguments, {{"--json", {}, false, false}, {"--help", {"-h"}, false, false}}, "list");
        if (parsed.has("--help"))
        {
            std::cout << kListHelp;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("list: expected exactly one <pack> argument\n") + kListUsage);
        }
        const fs::path path = parsed.positional[0];
        const PackFile pack = PackFile::load(path);
        if (parsed.has("--json"))
        {
            std::cout << pack.toJson();
            return 0;
        }
        std::uint64_t totalSize = 0;
        for (const PackFile::Entry &entry: pack.entries()) { totalSize += entry.size; }
        std::cout << "Archive: " << toGenericString(path) << "\n";
        std::cout << "Entries: " << pack.size() << " (" << humanBytes(totalSize) << " payload)\n\n";
        std::cout << std::setw(10) << std::right << "SIZE" << "  CRC32       PATH\n";
        for (const PackFile::Entry &entry: pack.entries())
        {
            std::cout << std::setw(10) << std::right << entry.size << "  0x" << hex32(entry.crc32) << "  "
                    << entry.path << "\n";
        }
        return 0;
    }

    int commandVerify(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed =
                parseArguments(arguments, {{"--json", {}, false, false}, {"--help", {"-h"}, false, false}}, "verify");
        if (parsed.has("--help"))
        {
            std::cout << kVerifyHelp;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("verify: expected exactly one <pack> argument\n") + kVerifyUsage);
        }
        const fs::path path = parsed.positional[0];
        const DiagnosticReport report = PackFile::verifyFile(path);
        if (parsed.has("--json"))
        {
            std::cout << report.toJson();
            return report.ok(false) ? 0 : 1;
        }
        std::cout << "Verifying " << toGenericString(path) << "\n";
        std::cout << report.toText();
        if (!report.ok(false))
        {
            std::cout << "FAILED: " << report.errorCount() << " error(s), " << report.warningCount()
                    << " warning(s)\n";
            return 1;
        }
        try
        {
            const PackFile pack = PackFile::load(path);
            std::cout << "OK: " << pack.size() << " entries, all CRC-32 values verified\n";
        } catch (const Error &) { std::cout << "OK\n"; }
        if (report.warningCount() > 0) { std::cout << "(" << report.warningCount() << " warning(s))\n"; }
        return 0;
    }

    // ---------------------------------------------------------------------------
    // vstg validate
    // ---------------------------------------------------------------------------

    int commandValidate(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed = parseArguments(
            arguments,
            {{"--json", {}, false, false}, {"--strict", {}, false, false}, {"--help", {"-h"}, false, false}},
            "validate");
        if (parsed.has("--help"))
        {
            std::cout << kValidateHelp;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("validate: expected exactly one <contentDirOrFile> argument\n") + kValidateUsage);
        }
        ContentValidationOptions options;
        options.strictWarnings = parsed.has("--strict");
        const ContentValidator validator(options);
        const ValidationReport report = validator.validate(parsed.positional[0]);
        if (parsed.has("--json")) { std::cout << report.toJson(); } else { std::cout << report.toText(); }
        return report.valid() ? 0 : 1;
    }

    // ---------------------------------------------------------------------------
    // vstg replay
    // ---------------------------------------------------------------------------

    void printReplayInspect(const ReplayFile &replay, const DiagnosticReport &report)
    {
        const ReplayHeader &header = replay.header();
        const ReplayInputStats stats = replay.inputStats();
        std::ostringstream out;
        out << "Replay: " << replay.sourceName() << "\n";
        out << "  magic:          VSTGRPLY\n";
        out << "  version:        " << header.version << "\n";
        out << "  headerSize:     " << kReplayHeaderSize << "\n";
        out << "  flags:          0x" << hex32(header.flags) << " (" << describeFlags(header.flags) << ")\n";
        const std::string created = formatUtcTimestamp(header.createdUnixSeconds);
        out << "  created:        " << (created.empty() ? std::string("<invalid>") : created) << " ("
                << header.createdUnixSeconds << ")\n";
        out << "  seed:           0x" << hex64(header.seed) << "\n";
        out << "  tickRate:       " << header.tickRate << "\n";
        out << "  frameCount:     " << replay.inputs().size() << "\n";
        out << "  duration:       " << std::fixed << std::setprecision(3) << replay.durationSeconds() << " s\n";
        out << "  difficulty:     " << header.difficulty << " (" << difficultyName(header.difficulty) << ")\n";
        out << "  stageIndex:     " << header.stageIndex << "\n";
        out << "  gameId:         " << header.gameId << "\n";
        out << "  stageId:        " << header.stageId << "\n";
        out << "  characterId:    " << header.characterId << "\n";
        out << "  initialScore:   " << header.initialScore << "\n";
        out << "  payloadCrc32:   0x" << hex32(header.payloadCrc32) << " ("
                << (replay.payloadCrcMatches() ? "OK" : "MISMATCH") << ")\n";
        out << "  payloadBytes:   " << (static_cast<std::uint64_t>(replay.inputs().size()) * kReplayInputSize)
                << "\n";
        out << "  input stats:\n";
        out << "    frames with input:    " << stats.framesWithInput << " / " << replay.inputs().size() << "\n";
        out << "    frames with buttons:  " << stats.framesWithButtons << "\n";
        out << "    frames with axis:     " << stats.framesWithAxis << "\n";
        out << "    max buttons held:     " << stats.maxSimultaneousButtons << "\n";
        bool anyButton = false;
        for (std::size_t bit = 0; bit < kReplayButtonCount; ++bit)
        {
            if (stats.buttonFrameCounts[bit] != 0)
            {
                out << "    " << buttonName(kAllButtons[bit]) << ": " << stats.buttonFrameCounts[bit] << " frame(s)\n";
                anyButton = true;
            }
        }
        if (!anyButton) { out << "    (no button input)\n"; }
        out << "Validation: " << (report.ok(false) ? "OK" : "FAILED") << " (" << report.errorCount()
                << " error(s), " << report.warningCount() << " warning(s))\n";
        if (!report.empty()) { out << report.toText(); }
        std::cout << out.str();
    }

    int replayInspect(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed =
                parseArguments(arguments, {{"--json", {}, false, false}, {"--help", {"-h"}, false, false}},
                               "replay inspect");
        if (parsed.has("--help"))
        {
            std::cout << kReplayInspectHelp;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("replay inspect: expected exactly one <file> argument\n") + kReplayInspectUsage);
        }
        try
        {
            const ReplayFile replay = ReplayFile::load(parsed.positional[0]);
            const DiagnosticReport report = replay.verify();
            if (parsed.has("--json")) { std::cout << replay.toJson(); } else { printReplayInspect(replay, report); }
            return report.ok(false) ? 0 : 1;
        } catch (const Error &error)
        {
            if (parsed.has("--json"))
            {
                std::cout << "{\n  \"valid\": false,\n  \"error\": \"" << jsonEscape(error.what()) << "\"\n}\n";
                return 1;
            }
            throw;
        }
    }

    int replayVerify(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed =
                parseArguments(arguments, {{"--json", {}, false, false}, {"--help", {"-h"}, false, false}},
                               "replay verify");
        if (parsed.has("--help"))
        {
            std::cout << kReplayVerifyHelp;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("replay verify: expected exactly one <file> argument\n") + kReplayVerifyUsage);
        }
        const fs::path path = parsed.positional[0];
        const DiagnosticReport report = ReplayFile::verifyFile(path);
        if (parsed.has("--json"))
        {
            std::cout << report.toJson();
            return report.ok(false) ? 0 : 1;
        }
        std::cout << "Verifying " << toGenericString(path) << "\n";
        std::cout << report.toText();
        if (!report.ok(false))
        {
            std::cout << "FAILED: " << report.errorCount() << " error(s), " << report.warningCount()
                    << " warning(s)\n";
            return 1;
        }
        const ReplayFile replay = ReplayFile::load(path);
        std::cout << "OK: " << replay.inputs().size() << " frames, " << std::fixed << std::setprecision(3)
                << replay.durationSeconds() << " s at " << replay.header().tickRate << " Hz, payload CRC 0x"
                << hex32(replay.computedPayloadCrc32()) << "\n";
        return 0;
    }

    std::vector<ReplayInput> makeFixtureInputs(std::uint64_t frames, const std::string &scenario)
    {
        std::vector<ReplayInput> inputs;
        inputs.reserve(static_cast<std::size_t>(frames));
        const bool idle = scenario == "idle";
        for (std::uint64_t frame = 0; frame < frames; ++frame)
        {
            ReplayInput input;
            if (!idle)
            {
                if (frame % 30 < 4) { input.buttons |= static_cast<std::uint32_t>(Button::Shot); }
                if (frame % 180 == 100) { input.buttons |= static_cast<std::uint32_t>(Button::Bomb); }
                if (frame % 60 < 20) { input.buttons |= static_cast<std::uint32_t>(Button::Slow); }
                const std::uint64_t direction = (frame / 40) % 3;
                input.axisX = static_cast<std::int8_t>(direction == 0 ? -96 : (direction == 1 ? 0 : 96));
                const auto vertical = static_cast<int>((frame / 50) % 3) - 1;
                input.axisY = static_cast<std::int8_t>(vertical * 60);
            }
            inputs.push_back(input);
        }
        return inputs;
    }

    int replayCreateFixture(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed = parseArguments(
            arguments,
            {
                {"--output", {"-o"}, true, false},
                {"--frames", {}, true, false},
                {"--seed", {}, true, false},
                {"--created", {}, true, false},
                {"--tick-rate", {}, true, false},
                {"--difficulty", {}, true, false},
                {"--stage-index", {}, true, false},
                {"--initial-score", {}, true, false},
                {"--game-id", {}, true, false},
                {"--stage-id", {}, true, false},
                {"--character-id", {}, true, false},
                {"--scenario", {}, true, false},
                {"--help", {"-h"}, false, false}
            },
            "replay create-fixture");
        if (parsed.has("--help"))
        {
            std::cout << kReplayFixtureHelp;
            return 0;
        }
        if (parsed.positional.size() != 0)
        {
            usageError(std::string("replay create-fixture: unexpected positional argument\n") +
                       kReplayFixtureUsage);
        }
        if (!parsed.has("--output"))
        {
            usageError(std::string("replay create-fixture: missing required -o/--output\n") + kReplayFixtureUsage);
        }
        const std::string scenario = parsed.has("--scenario") ? parsed.value("--scenario") : "mixed";
        if (scenario != "idle" && scenario != "mixed" && scenario != "cleared")
        {
            usageError("replay create-fixture: --scenario must be idle, mixed or cleared");
        }
        const std::uint64_t frames = parsed.has("--frames")
                                         ? parseUnsigned(parsed.value("--frames"), "--frames", 1000000)
                                         : 600;
        const std::uint64_t seed =
                parsed.has("--seed")
                    ? parseUnsigned(parsed.value("--seed"), "--seed", UINT64_MAX)
                    : 0x0123456789abcdefull;
        const std::int64_t created =
                parsed.has("--created") ? parseSigned(parsed.value("--created"), "--created", INT64_MIN, INT64_MAX) : 0;
        const std::uint64_t tickRate = parsed.has("--tick-rate")
                                           ? parseUnsigned(parsed.value("--tick-rate"), "--tick-rate", 1000)
                                           : 60;
        const std::uint64_t difficulty = parsed.has("--difficulty")
                                             ? parseUnsigned(parsed.value("--difficulty"), "--difficulty", 3)
                                             : 1;
        const std::uint64_t stageIndex = parsed.has("--stage-index")
                                             ? parseUnsigned(parsed.value("--stage-index"), "--stage-index", 1000000)
                                             : 0;
        const std::uint64_t initialScore =
                parsed.has("--initial-score")
                    ? parseUnsigned(parsed.value("--initial-score"), "--initial-score", UINT32_MAX)
                    : 0;
        if (tickRate == 0) { usageError("replay create-fixture: --tick-rate must be greater than zero"); }

        ReplayHeader header;
        header.flags = scenario == "cleared" ? kReplayFlagCleared : 0u;
        header.createdUnixSeconds = created;
        header.seed = seed;
        header.tickRate = static_cast<std::uint32_t>(tickRate);
        header.difficulty = static_cast<std::uint32_t>(difficulty);
        header.stageIndex = static_cast<std::uint32_t>(stageIndex);
        header.gameId = parsed.has("--game-id") ? parsed.value("--game-id") : "vstg_demo";
        header.stageId = parsed.has("--stage-id") ? parsed.value("--stage-id") : "stage1";
        header.characterId = parsed.has("--character-id") ? parsed.value("--character-id") : "reimu";
        header.initialScore = static_cast<std::uint32_t>(initialScore);
        const ReplayFile replay(std::move(header), makeFixtureInputs(frames, scenario));
        replay.save(parsed.value("--output"));
        std::cout << "created replay fixture " << toGenericString(parsed.value("--output")) << " ("
                << replay.inputs().size() << " frames, " << std::fixed << std::setprecision(3)
                << replay.durationSeconds() << " s, scenario " << scenario << ")\n";
        return 0;
    }

    int commandReplay(const std::vector<std::string> &arguments)
    {
        if (arguments.empty()) { usageError(std::string("replay: missing subcommand\n") + kReplayUsage); }
        const std::string &subcommand = arguments[0];
        if (subcommand == "--help" || subcommand == "-h" || subcommand == "help")
        {
            std::cout << kReplayHelp;
            return 0;
        }
        const std::vector<std::string> rest(arguments.begin() + 1, arguments.end());
        if (subcommand == "inspect") { return replayInspect(rest); }
        if (subcommand == "verify") { return replayVerify(rest); }
        if (subcommand == "create-fixture") { return replayCreateFixture(rest); }
        usageError(std::string("replay: unknown subcommand \"") + subcommand + "\"\n" + kReplayUsage);
    }

    // ---------------------------------------------------------------------------
    // vstg shader
    // ---------------------------------------------------------------------------

    int commandShader(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed = parseArguments(
            arguments,
            {
                {"--output", {"-o"}, true, false},
                {"--embed-header", {}, true, false},
                {"--name", {}, true, false},
                {"--help", {"-h"}, false, false}
            },
            "shader");
        if (parsed.has("--help"))
        {
            std::cout << kShaderHelp;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("shader: expected exactly one shader source argument\n") + kShaderUsage);
        }
        if (!parsed.has("--output") && !parsed.has("--embed-header"))
        {
            usageError(std::string("shader: at least one of -o/--output or --embed-header is required\n") +
                       kShaderUsage);
        }
        if (parsed.has("--name") && !parsed.has("--embed-header"))
        {
            usageError("shader: --name is only meaningful with --embed-header");
        }
        const fs::path source = parsed.positional[0];
        ShaderCompileOptions options;
        options.outputPath = parsed.value("--output");
        options.embedHeaderPath = parsed.value("--embed-header");
        options.embedName = parsed.value("--name");
        const ShaderCompiler compiler = ShaderCompiler::detect();
        const ShaderCompileResult result = compiler.compile(source, options);
        std::cout << "compiled " << toGenericString(source) << " with " << result.compilerName << " ("
                << toGenericString(result.compilerExecutable) << ")\n";
        std::cout << "  SPIR-V: " << result.spirv.size() << " bytes";
        if (!result.spirvPath.empty()) { std::cout << " -> " << toGenericString(result.spirvPath); }
        std::cout << "\n";
        if (!result.headerPath.empty())
        {
            std::cout << "  header: " << toGenericString(result.headerPath) << " (array "
                    << result.embeddedIdentifier << "[])\n";
        }
        return 0;
    }

    // ---------------------------------------------------------------------------
    // vstg init
    // ---------------------------------------------------------------------------

    int commandInit(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed = parseArguments(
            arguments,
            {
                {"--name", {}, true, false},
                {"--id", {}, true, false},
                {"--engine", {}, true, false},
                {"--vendor", {}, false, false},
                {"--no-vendor", {}, false, false},
                {"--width", {}, true, false},
                {"--height", {}, true, false},
                {"--tick-rate", {}, true, false},
                {"--locales", {}, true, false},
                {"--default-locale", {}, true, false},
                {"--template", {}, true, false},
                {"--layout", {}, true, false},
                {"--force", {}, false, false},
                {"--json", {}, false, false},
                {"--help", {"-h"}, false, false}
            },
            "init");
        if (parsed.has("--help"))
        {
            std::cout << kInitHelp;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("init: expected exactly one <directory> argument\n") + kInitUsage);
        }
        if (!parsed.has("--name")) { usageError(std::string("init: missing required --name\n") + kInitUsage); }
        if (parsed.has("--vendor") && parsed.has("--no-vendor"))
        {
            usageError("init: --vendor and --no-vendor are mutually exclusive");
        }

        ProjectGenerationOptions options;
        options.directory = parsed.positional[0];
        options.name = parsed.value("--name");
        options.projectId = parsed.value("--id");
        options.overwrite = parsed.has("--force");
        options.templateName = parsed.has("--template") ? parsed.value("--template") : "starter";
        if (parsed.has("--layout"))
        {
            const std::string layout = trimAscii(parsed.value("--layout"));
            if (!ProjectGenerator::isKnownLayoutPreset(layout))
            {
                usageError("init: unknown --layout preset \"" + layout +
                           "\" (supported: full_canvas, touhou_classic, touhou_wide, pc98_classic, "
                           "custom)");
            }
            options.layoutPreset = layout;
        }
        if (parsed.has("--engine")) { options.engineSourceDir = parsed.value("--engine"); } else if (const char *
                    fromEnvironment = std::getenv("VSTG_ENGINE_DIR");
            fromEnvironment != nullptr && *fromEnvironment != '\0') { options.engineSourceDir = fromEnvironment; }
        options.vendorEngine = parsed.has("--vendor") ||
                               (!parsed.has("--no-vendor") && !options.engineSourceDir.empty());
        if (parsed.has("--width"))
        {
            options.logicalWidth = static_cast<int>(
                parseUnsigned(parsed.value("--width"), "--width", 16384));
        }
        if (parsed.has("--height"))
        {
            options.logicalHeight = static_cast<int>(
                parseUnsigned(parsed.value("--height"), "--height", 16384));
        }
        if (parsed.has("--tick-rate"))
        {
            options.tickRate = static_cast<int>(parseUnsigned(parsed.value("--tick-rate"), "--tick-rate", 1000));
        }
        if (parsed.has("--default-locale")) { options.defaultLocale = parsed.value("--default-locale"); }
        if (parsed.has("--locales"))
        {
            options.locales.clear();
            std::string list = parsed.value("--locales");
            std::size_t start = 0;
            while (start <= list.size())
            {
                const std::size_t comma = list.find(',', start);
                const std::string locale =
                        trimAscii(list.substr(start, comma == std::string::npos
                                                         ? std::string::npos
                                                         : comma - start));
                if (!locale.empty()) { options.locales.push_back(locale); }
                if (comma == std::string::npos) { break; }
                start = comma + 1;
            }
        }

        const ProjectGenerationResult result = generateProject(options);
        if (!result.ok) { throw Error(ErrorKind::Usage, "init: " + result.error); }
        if (parsed.has("--json"))
        {
            std::cout << "{\n";
            std::cout << "  \"ok\": true,\n";
            std::cout << "  \"directory\": \"" << jsonEscape(toGenericString(options.directory)) << "\",\n";
            std::cout << "  \"fileCount\": " << result.createdFiles.size() << ",\n";
            std::cout << "  \"files\": [";
            for (std::size_t index = 0; index < result.createdFiles.size(); ++index)
            {
                const std::filesystem::path &file = result.createdFiles[index];
                const std::filesystem::path relative = file.lexically_relative(options.directory);
                std::cout << (index == 0 ? "\n    \"" : ",\n    \"")
                        << jsonEscape(toGenericString(relative)) << "\"";
            }
            std::cout << "\n  ]\n}\n";
            return 0;
        }

        std::cout << "created " << result.createdFiles.size() << " file(s) in "
                << toGenericString(options.directory) << "\n";
        for (const std::filesystem::path &file: result.createdFiles)
        {
            std::cout << "  + " << toGenericString(file.lexically_relative(options.directory)) << "\n";
        }
        std::cout << "\nnext steps:\n";
        std::cout << "  vstg validate " << toGenericString(options.directory) << "\n";
        if (options.vendorEngine)
        {
            std::cout << "  cd " << toGenericString(options.directory) <<
                    " && ./scripts/build.sh && ./scripts/run.sh\n";
        } else if (options.engineSourceDir.empty())
        {
            std::cout << "  cd " << toGenericString(options.directory)
                    << " && cmake -S . -B Builds/debug -DVSTG_ENGINE_DIR=<VulkanSTG_Engine>\n";
        } else { std::cout << "  cd " << toGenericString(options.directory) << " && ./scripts/build.sh\n"; }
        return 0;
    }

    // ---------------------------------------------------------------------------
    // vstg crc32
    // ---------------------------------------------------------------------------

    int commandCrc32(const std::vector<std::string> &arguments)
    {
        const ParsedArgs parsed = parseArguments(arguments, {{"--help", {"-h"}, false, false}}, "crc32");
        if (parsed.has("--help"))
        {
            std::cout << kCrc32Help;
            return 0;
        }
        if (parsed.positional.size() != 1)
        {
            usageError(std::string("crc32: expected exactly one <file> argument\n") + kCrc32Usage);
        }
        const std::vector<std::uint8_t> bytes = readFileBytes(parsed.positional[0]);
        std::cout << "0x" << hex32(crc32(bytes.data(), bytes.size())) << "\n";
        return 0;
    }

    // ---------------------------------------------------------------------------
    // vstg help
    // ---------------------------------------------------------------------------

    int commandHelp(const std::vector<std::string> &arguments)
    {
        if (arguments.empty())
        {
            std::cout << kGlobalHelp;
            return 0;
        }
        const std::string &name = arguments[0];
        if (name == "pack") { std::cout << kPackHelp; } else if (name == "unpack") { std::cout << kUnpackHelp; } else if
        (name == "list") { std::cout << kListHelp; } else if (name == "verify") { std::cout << kVerifyHelp; } else if (
            name == "validate") { std::cout << kValidateHelp; } else if (
            name == "replay") { std::cout << kReplayHelp; } else if (
            name == "shader") { std::cout << kShaderHelp; } else if (name == "init") { std::cout << kInitHelp; } else if
        (name == "crc32") { std::cout << kCrc32Help; } else if (name == "version")
        {
            std::cout << "usage: vstg version\n\nPrints the vstg and vstg_toolchains library versions.\n";
        } else
        {
            std::cerr << "vstg: error: unknown command \"" << name << "\"\n\n" << kGlobalHelp;
            return 2;
        }
        return 0;
    }
} // namespace

int main(int argc, char **argv)
{
    std::vector<std::string> arguments;
    arguments.reserve(static_cast<std::size_t>(argc > 0 ? argc - 1 : 0));
    for (int index = 1; index < argc; ++index) { arguments.emplace_back(argv[index]); }
    try
    {
        if (arguments.empty())
        {
            std::cout << kGlobalHelp;
            return 0;
        }
        const std::string &command = arguments[0];
        if (command == "--help" || command == "-h" || command == "help")
        {
            return commandHelp(std::vector<std::string>(arguments.begin() + 1, arguments.end()));
        }
        if (command == "--version" || command == "version") { return commandVersion(); }
        if (!arguments.empty() && command.size() > 1 && command[0] == '-')
        {
            usageError("unknown global option \"" + command + "\"");
        }
        const std::vector<std::string> rest(arguments.begin() + 1, arguments.end());
        if (command == "pack") { return commandPack(rest); }
        if (command == "unpack") { return commandUnpack(rest); }
        if (command == "list") { return commandList(rest); }
        if (command == "verify") { return commandVerify(rest); }
        if (command == "validate") { return commandValidate(rest); }
        if (command == "replay") { return commandReplay(rest); }
        if (command == "shader") { return commandShader(rest); }
        if (command == "init") { return commandInit(rest); }
        if (command == "crc32") { return commandCrc32(rest); }
        std::cerr << "vstg: error: unknown command \"" << command << "\"\n\n" << kGlobalHelp;
        return 2;
    } catch (const Error &error)
    {
        std::cerr << "vstg: error: " << error.what() << "\n";
        if (error.kind() == ErrorKind::Usage)
        {
            std::cerr << "Run 'vstg --help' or 'vstg help <command>' for usage.\n";
        }
        return exitCodeFor(error.kind());
    } catch (const std::exception &error)
    {
        std::cerr << "vstg: internal error: " << error.what() << "\n";
        return 1;
    }
}

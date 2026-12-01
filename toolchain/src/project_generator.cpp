// ProjectGenerator - orchestration, validation, engine vendoring and file IO.
//
// The actual file contents are produced by the focused builders in this
// directory (project_generator_content/source/build/assets.cpp); this file
// validates the spec, decides the project identity, stages every file, copies
// the engine when vendoring is requested, and writes the tree atomically per
// file using the toolchain's file helpers.

#include "vstg/toolchains/project_generator.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <random>
#include <system_error>
#include <utility>
#include <vector>

#include "detail/project_generator_detail.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/path_util.hpp"
#include "vstg/toolchains/string_util.hpp"

namespace vstg::toolchains
{
    namespace
    {
        namespace fs = std::filesystem;

        constexpr std::uint64_t kMaxGeneratedBytes = 64ull * 1024ull * 1024ull;

        bool isPlainIdCharacter(char c)
        {
            const auto byte = static_cast<unsigned char>(c);
            return std::isalnum(byte) != 0 || c == '_' || c == '.' || c == '-';
        }

        bool isValidIdText(const std::string &id)
        {
            if (id.empty() || id.size() > 128) { return false; }
            for (const char c: id) { if (!isPlainIdCharacter(c)) { return false; } }
            return id != "." && id != "..";
        }

        std::string deriveGameId(const std::string &name)
        {
            std::string id = slugify(name);
            if (id.empty()) { id = "vstg_game"; }
            if (id.size() > 64)
            {
                id.resize(64);
                while (!id.empty() && (id.back() == '_' || id.back() == '.' || id.back() == '-')) { id.pop_back(); }
            }
            if (id.empty()) { id = "vstg_game"; }
            return id;
        }

        std::string normalizeEnginePath(const fs::path &path)
        {
            if (path.empty()) { return {}; }
            std::error_code error;
            fs::path absolute = fs::absolute(path, error);
            if (error) { absolute = path; }
            error.clear();
            const fs::path canonical = fs::weakly_canonical(absolute, error);
            if (!error && !canonical.empty()) { absolute = canonical; }
            return toGenericString(absolute);
        }

        std::string randomHex(std::mt19937_64 &rng, int digits)
        {
            static constexpr char kHex[] = "0123456789abcdef";
            std::string text;
            text.reserve(static_cast<std::size_t>(digits));
            for (int index = 0; index < digits; ++index) { text.push_back(kHex[rng() & 0x0Fu]); }
            return text;
        }

        void validateSpec(const ProjectSpec &spec)
        {
            if (trimAscii(spec.name).empty()) { fail(ErrorKind::Usage, "project name must not be empty"); }
            if (spec.directory.empty()) { fail(ErrorKind::Usage, "project directory must not be empty"); }
            if (spec.logicalWidth <= 0 || spec.logicalWidth > 16384)
            {
                fail(ErrorKind::Usage, "logicalWidth must be in [1, 16384]");
            }
            if (spec.logicalHeight <= 0 || spec.logicalHeight > 16384)
            {
                fail(ErrorKind::Usage, "logicalHeight must be in [1, 16384]");
            }
            if (spec.tickRate <= 0 || spec.tickRate > 1000) { fail(ErrorKind::Usage, "tickRate must be in [1, 1000]"); }
            if (spec.locales.empty()) { fail(ErrorKind::Usage, "at least one locale is required"); }
            bool defaultFound = false;
            for (const std::string &locale: spec.locales)
            {
                if (!detail::isKnownLocale(locale))
                {
                    fail(ErrorKind::Usage, "unsupported locale \"" + locale +
                                           "\" (supported: en, zh-CN, zh-TW, ja, ko)");
                }
                if (locale == spec.defaultLocale) { defaultFound = true; }
            }
            if (!defaultFound)
            {
                fail(ErrorKind::Usage, "defaultLocale \"" + spec.defaultLocale +
                                       "\" is not listed in locales");
            }
            if (!spec.id.empty() && !isValidIdText(trimAscii(spec.id)))
            {
                fail(ErrorKind::Usage, "project id \"" + spec.id +
                                       "\" must be 1-128 characters of ASCII letters, digits, '_', '.' or '-'");
            }
            ProjectTemplate ignored{};
            if (!parseProjectTemplate(spec.templateName, ignored))
            {
                fail(ErrorKind::Usage, "unknown template \"" + spec.templateName +
                                       "\" (supported: starter, empty)");
            }
            if (!ProjectGenerator::isKnownLayoutPreset(spec.layoutPreset))
            {
                fail(ErrorKind::Usage, "unknown layout preset \"" + spec.layoutPreset +
                                       "\" (supported: full_canvas, touhou_classic, touhou_wide, "
                                       "pc98_classic, custom)");
            }
        }

        void prepareDirectory(const fs::path &directory, bool force)
        {
            std::error_code error;
            const bool exists = fs::exists(directory, error);
            if (error)
            {
                fail(ErrorKind::Io, "cannot inspect \"" + toGenericString(directory) + "\": " + error.message());
            }
            if (!exists)
            {
                fs::create_directories(directory, error);
                if (error)
                {
                    fail(ErrorKind::Io, "cannot create \"" + toGenericString(directory) + "\": " + error.message());
                }
                return;
            }
            if (!fs::is_directory(directory, error))
            {
                fail(ErrorKind::Io, "target exists and is not a directory: " + toGenericString(directory));
            }
            fs::directory_iterator iterator(directory, error);
            if (error)
            {
                fail(ErrorKind::Io, "cannot read \"" + toGenericString(directory) + "\": " + error.message());
            }
            if (iterator != fs::directory_iterator{} && !force)
            {
                fail(ErrorKind::Usage, "target directory \"" + toGenericString(directory) +
                                       "\" is not empty; pass overwrite/--force to generate into it");
            }
        }

        // Directory names never copied when vendoring the engine.
        bool isIgnoredEngineEntry(const std::string &name)
        {
            static const char *kIgnored[] = {
                ".git", ".svn", ".hg", "build",
                "Builds", "CMakeFiles", "CMakeCache.txt", "cmake-build-debug",
                "cmake-build-release", "cmake-build-relwithdebinfo", "out",
                ".cache", ".vs", ".idea", ".vscode",
                "__pycache__"
            };
            for (const char *ignored: kIgnored) { if (name == ignored) { return true; } }
            return false;
        }

        std::size_t copyEngineTree(const fs::path &source, const fs::path &destination)
        {
            std::error_code error;
            if (!fs::is_directory(source, error) || error)
            {
                fail(ErrorKind::Io, "vendor engine source is not a directory: " + toGenericString(source));
            }
            std::size_t copied = 0;
            fs::recursive_directory_iterator iterator(source, fs::directory_options::skip_permission_denied, error);
            if (error)
            {
                fail(ErrorKind::Io,
                     "cannot read engine source \"" + toGenericString(source) + "\": " + error.message());
            }
            const fs::recursive_directory_iterator end;
            for (; iterator != end; iterator.increment(error))
            {
                if (error)
                {
                    fail(ErrorKind::Io, "cannot walk engine source \"" + toGenericString(source) + "\": " +
                                        error.message());
                }
                const fs::path &entryPath = iterator->path();
                if (isIgnoredEngineEntry(entryPath.filename().string()))
                {
                    if (iterator->is_directory()) { iterator.disable_recursion_pending(); }
                    continue;
                }
                const fs::path relative = entryPath.lexically_relative(source);
                if (relative.empty()) { continue; }
                const fs::path target = destination / relative;
                std::error_code entryError;
                if (iterator->is_directory(entryError))
                {
                    fs::create_directories(target, entryError);
                    if (entryError)
                    {
                        fail(ErrorKind::Io, "cannot create \"" + toGenericString(target) + "\": " +
                                            entryError.message());
                    }
                    continue;
                }
                if (!iterator->is_regular_file(entryError))
                {
                    continue; // symlinks and special files are not vendored
                }
                fs::create_directories(target.parent_path(), entryError);
                if (entryError)
                {
                    fail(ErrorKind::Io, "cannot create \"" + toGenericString(target.parent_path()) + "\": " +
                                        entryError.message());
                }
                fs::copy_file(entryPath, target, fs::copy_options::overwrite_existing, entryError);
                if (entryError)
                {
                    fail(ErrorKind::Io, "cannot copy \"" + toGenericString(entryPath) + "\" to \"" +
                                        toGenericString(target) + "\": " + entryError.message());
                }
                ++copied;
            }
            return copied;
        }

        void makeExecutable(const fs::path &path)
        {
#if !defined(_WIN32)
            std::error_code error;
            fs::permissions(path,
                            fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec,
                            fs::perm_options::add, error);
            (void) error; // best effort: the script still runs through `bash script.sh`
#else
            (void) path;
#endif
        }

        ProjectOutput runGenerator(const ProjectSpec &spec)
        {
            validateSpec(spec);

            ProjectOutput output;
            output.directory = spec.directory;
            output.projectId = trimAscii(spec.id);
            if (output.projectId.empty()) { output.projectId = ProjectGenerator::makeProjectId(); }
            output.gameId = deriveGameId(spec.name);
            output.executableName = ProjectGenerator::executableNameFor(output.gameId);

            // Engine resolution -----------------------------------------------------
            if (spec.vendorEngine)
            {
                if (spec.engineSourceDir.empty())
                {
                    fail(ErrorKind::Usage,
                         "vendorEngine requires engineSourceDir (the VulkanSTG_Engine source tree to copy)");
                }
                std::error_code error;
                if (!fs::is_directory(spec.engineSourceDir, error) || error)
                {
                    fail(ErrorKind::Io, "engine source directory does not exist: " +
                                        toGenericString(spec.engineSourceDir));
                }
                if (!fs::is_regular_file(spec.engineSourceDir / "CMakeLists.txt", error) || error)
                {
                    fail(ErrorKind::Usage, "\"" + toGenericString(spec.engineSourceDir) +
                                           "\" is not a VulkanSTG_Engine source tree (CMakeLists.txt missing)");
                }
                if (!fs::is_directory(spec.engineSourceDir / "include" / "vstg", error) || error)
                {
                    fail(ErrorKind::Usage, "\"" + toGenericString(spec.engineSourceDir) +
                                           "\" is not a VulkanSTG_Engine source tree (include/vstg missing)");
                }
            } else if (!spec.engineSourceDir.empty())
            {
                std::error_code error;
                if (!fs::is_directory(spec.engineSourceDir, error) || error)
                {
                    fail(ErrorKind::Io, "engine source directory does not exist: " +
                                        toGenericString(spec.engineSourceDir) +
                                        " (pass an empty engineSourceDir to generate without one)");
                }
                if (!fs::is_regular_file(spec.engineSourceDir / "CMakeLists.txt", error) || error)
                {
                    fail(ErrorKind::Usage, "\"" + toGenericString(spec.engineSourceDir) +
                                           "\" is not a VulkanSTG_Engine source tree (CMakeLists.txt missing)");
                }
            }

            const std::string enginePathForManifest = ProjectGenerator::recordedEnginePath(spec);
            prepareDirectory(spec.directory, spec.force);

            // Stage every file ------------------------------------------------------
            std::vector<detail::GeneratedFile> staged;
            detail::buildContentDocuments(spec, output.projectId, output.gameId, enginePathForManifest,
                                          staged);
            detail::buildSourceFiles(spec, output.gameId, output.executableName, staged);
            detail::buildBuildSystemFiles(spec, output.projectId, output.gameId, output.executableName,
                                          enginePathForManifest, staged);
            detail::buildAssetFiles(spec, output.gameId, staged);

            std::sort(staged.begin(), staged.end(),
                      [](const detail::GeneratedFile &left, const detail::GeneratedFile &right)
                      {
                          return left.relativePath.generic_string() < right.relativePath.generic_string();
                      });

            std::uint64_t totalBytes = 0;
            for (const detail::GeneratedFile &file: staged) { totalBytes += file.contents.size(); }
            if (totalBytes > kMaxGeneratedBytes)
            {
                fail(ErrorKind::Internal, "generated project exceeds the " +
                                          std::to_string(kMaxGeneratedBytes) + "-byte safety limit");
            }

            output.files.reserve(staged.size());
            for (const detail::GeneratedFile &file: staged)
            {
                const fs::path target = spec.directory / file.relativePath;
                writeTextFile(target, file.contents);
                if (endsWith(file.relativePath.generic_string(), ".sh")) { makeExecutable(target); }
                output.files.push_back(GeneratedProjectFile{target, file.relativePath.generic_string()});
            }

            // Optional engine vendoring --------------------------------------------
            if (spec.vendorEngine)
            {
                output.vendoredEnginePath = spec.directory / "vendor" / "VulkanSTG_Engine";
                std::error_code error;
                fs::remove_all(output.vendoredEnginePath, error); // refresh stale copies
                error.clear();
                copyEngineTree(spec.engineSourceDir, output.vendoredEnginePath);
            }

            output.projectManifest = spec.directory / "project.vstg.json";
            output.contentRoot = spec.directory / "Content";
            output.sourceRoot = spec.directory / "Source";
            return output;
        }
    } // namespace

    // ---------------------------------------------------------------------------
    // Templates
    // ---------------------------------------------------------------------------

    bool parseProjectTemplate(std::string_view name, ProjectTemplate &out) noexcept
    {
        const std::string lower = toLowerAscii(trimAscii(name));
        if (lower.empty() || lower == "starter" || lower == "default")
        {
            out = ProjectTemplate::Starter;
            return true;
        }
        if (lower == "empty" || lower == "minimal" || lower == "blank")
        {
            out = ProjectTemplate::Empty;
            return true;
        }
        return false;
    }

    std::string_view projectTemplateName(ProjectTemplate value) noexcept
    {
        switch (value)
        {
            case ProjectTemplate::Empty:
                return "empty";
            case ProjectTemplate::Starter:
                break;
        }
        return "starter";
    }

    // ---------------------------------------------------------------------------
    // Identity helpers
    // ---------------------------------------------------------------------------

    std::string ProjectGenerator::makeProjectId()
    {
        std::random_device device;
        std::mt19937_64 rng((static_cast<std::uint64_t>(device()) << 32) ^ device());
        // RFC 4122 version 4 / variant 1 UUID formatting.
        std::string uuid = randomHex(rng, 8);
        uuid += "-";
        uuid += randomHex(rng, 4);
        uuid += "-4";
        uuid += randomHex(rng, 3);
        uuid += "-";
        const char variantDigits[] = "89ab";
        uuid.push_back(variantDigits[rng() & 0x03u]);
        uuid += randomHex(rng, 3);
        uuid += "-";
        uuid += randomHex(rng, 12);
        return uuid;
    }

    bool ProjectGenerator::isValidProjectId(std::string_view id) noexcept
    {
        if (id.size() != 36) { return false; }
        for (std::size_t index = 0; index < id.size(); ++index)
        {
            const char c = id[index];
            const bool separator = index == 8 || index == 13 || index == 18 || index == 23;
            if (separator)
            {
                if (c != '-') { return false; }
                continue;
            }
            const auto byte = static_cast<unsigned char>(c);
            if (std::isxdigit(byte) == 0) { return false; }
        }
        return id[14] == '4';
    }

    std::string ProjectGenerator::executableNameFor(std::string_view nameOrId)
    {
        std::string id = slugify(nameOrId);
        if (id.size() > 48)
        {
            id.resize(48);
            while (!id.empty() && (id.back() == '_' || id.back() == '.' || id.back() == '-')) { id.pop_back(); }
        }
        if (id.empty()) { return "vstg_game"; }
        if (!std::isalpha(static_cast<unsigned char>(id.front())))
        {
            id.insert(id.begin(), 'g');
            id.insert(id.begin() + 1, '_');
        }
        // CMake target names must not collide with a few reserved words.
        if (id == "test" || id == "install" || id == "package" || id == "all") { id = "game_" + id; }
        return id;
    }

    std::string ProjectGenerator::recordedEnginePath(const ProjectSpec &spec)
    {
        std::string path = normalizeEnginePath(spec.engineSourceDir);
        if (spec.vendorEngine) { return "vendor/VulkanSTG_Engine"; }
        return path;
    }

    std::vector<std::string> ProjectGenerator::layoutPresetIds()
    {
        return {"full_canvas", "touhou_classic", "touhou_wide", "pc98_classic", "custom"};
    }

    bool ProjectGenerator::isKnownLayoutPreset(std::string_view presetId) noexcept
    {
        const std::string value(presetId);
        return value == "full_canvas" || value == "touhou_classic" || value == "touhou_wide" ||
               value == "pc98_classic" || value == "custom";
    }

    ProjectGenerator::LayoutPresetGeometry ProjectGenerator::layoutPresetGeometry(
        std::string_view presetId)
    {
        // Mirrors the engine's vstg::data preset table (UPGRADE_SPEC §2).  Kept in
        // the toolchain so generated content is complete without loading the engine.
        LayoutPresetGeometry geometry;
        const std::string preset(presetId);
        if (preset == "touhou_classic")
        {
            geometry = LayoutPresetGeometry{1280, 720, 0, 0, 960, 720, true, 960, 0, 320, 720};
        } else if (preset == "touhou_wide")
        {
            geometry = LayoutPresetGeometry{1440, 720, 0, 0, 960, 720, true, 960, 0, 480, 720};
        } else if (preset == "pc98_classic")
        {
            geometry = LayoutPresetGeometry{960, 860, 0, 0, 960, 720, true, 0, 720, 960, 140};
        } else if (preset == "custom")
        {
            geometry = LayoutPresetGeometry{960, 720, 0, 0, 960, 720, false, 960, 0, 320, 720};
        } else
        {
            // full_canvas (also the fallback for unknown ids before validation)
            geometry = LayoutPresetGeometry{960, 720, 0, 0, 960, 720, false, 960, 0, 320, 720};
        }
        geometry.canvasWidth = std::max(
            geometry.playfieldX + geometry.playfieldWidth,
            geometry.sidebarVisible ? geometry.sidebarX + geometry.sidebarWidth : 0);
        geometry.canvasHeight = std::max(
            geometry.playfieldY + geometry.playfieldHeight,
            geometry.sidebarVisible ? geometry.sidebarY + geometry.sidebarHeight : 0);
        geometry.canvasWidth = std::max(320, geometry.canvasWidth);
        geometry.canvasHeight = std::max(240, geometry.canvasHeight);
        return geometry;
    }

    // ---------------------------------------------------------------------------
    // Public entry points
    // ---------------------------------------------------------------------------

    ProjectOutput ProjectGenerator::generate(const ProjectSpec &spec) { return runGenerator(spec); }

    ProjectGenerationResult generateProject(const ProjectGenerationOptions &options)
    {
        ProjectGenerationResult result;
        try
        {
            ProjectSpec spec;
            spec.name = options.name;
            spec.id = options.projectId;
            spec.directory = options.directory;
            spec.locales = options.locales;
            spec.defaultLocale = options.defaultLocale;
            spec.logicalWidth = options.logicalWidth;
            spec.logicalHeight = options.logicalHeight;
            spec.tickRate = options.tickRate;
            spec.engineSourceDir = options.engineSourceDir;
            spec.vendorEngine = options.vendorEngine;
            spec.templateName = options.templateName;
            spec.layoutPreset = options.layoutPreset;
            spec.force = options.overwrite;
            const ProjectOutput output = ProjectGenerator::generate(spec);
            result.ok = true;
            result.createdFiles.reserve(output.files.size());
            for (const GeneratedProjectFile &file: output.files) { result.createdFiles.push_back(file.path); }
        } catch (const Error &error)
        {
            result.ok = false;
            result.error = error.what();
            result.createdFiles.clear();
        } catch (const std::exception &error)
        {
            result.ok = false;
            result.error = std::string("internal error while generating the project: ") + error.what();
            result.createdFiles.clear();
        }
        return result;
    }

    // ---------------------------------------------------------------------------
    // Shared escaping helpers (declared in detail/project_generator_detail.hpp)
    // ---------------------------------------------------------------------------

    namespace detail
    {
        bool isKnownLocale(std::string_view value) noexcept
        {
            return value == "en" || value == "zh-CN" || value == "zh-TW" || value == "ja" || value == "ko";
        }

        std::string escapeCppString(std::string_view text)
        {
            std::string out;
            out.reserve(text.size());
            for (const char c: text)
            {
                const auto byte = static_cast<unsigned char>(c);
                switch (c)
                {
                    case '\\':
                        out += "\\\\";
                        break;
                    case '"':
                        out += "\\\"";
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
                        if (byte < 0x20u)
                        {
                            char buffer[8] = {};
                            std::snprintf(buffer, sizeof(buffer), "\\%03o", static_cast<unsigned>(byte));
                            out += buffer;
                        } else if (byte >= 0x7Fu)
                        {
                            // Octal escapes keep the generated bytes valid UTF-8 in the
                            // string while staying portable across MSVC/GCC/Clang.
                            char buffer[8] = {};
                            std::snprintf(buffer, sizeof(buffer), "\\%03o", static_cast<unsigned>(byte));
                            out += buffer;
                        } else { out.push_back(c); }
                        break;
                }
            }
            return out;
        }

        std::string escapeCMakeString(std::string_view text)
        {
            std::string out;
            out.reserve(text.size());
            for (const char c: text)
            {
                if (c == '\\') { out.push_back('/'); } else if (c == '"') { out += "\\\""; } else { out.push_back(c); }
            }
            return out;
        }

        std::string escapeJsonString(std::string_view text)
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
                        out.push_back(c);
                        break;
                }
            }
            return out;
        }
    } // namespace detail
} // namespace vstg::toolchains

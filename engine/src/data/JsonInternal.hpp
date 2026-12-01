#pragma once

// Internal JSON helpers for the content layer. nlohmann/json is an
// implementation detail: it is never exposed through public headers.

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "vstg/core/Math.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::data::detail
{
    using Json = nlohmann::ordered_json;
    using JsonException = nlohmann::json::exception;

    // ---------------------------------------------------------------------------
    // Value writers
    // ---------------------------------------------------------------------------

    // Floats are written with 6 significant digits (the authored precision of the
    // content model) so output is compact and deterministic. Non-finite values are
    // clamped to 0 because JSON cannot represent them.
    inline Json floatJson(float value)
    {
        if (!std::isfinite(value)) { return Json(0.0); }
        char buffer[40]{};
        std::snprintf(buffer, sizeof(buffer), "%.6g", static_cast<double>(value));
        return Json(std::strtod(buffer, nullptr));
    }

    inline Json colorJson(const Color &color)
    {
        return Json::array(
            {floatJson(color.r), floatJson(color.g), floatJson(color.b), floatJson(color.a)});
    }

    inline Json vec2Json(const Vec2f &value) { return Json::array({floatJson(value.x), floatJson(value.y)}); }

    inline Json rectJson(const Rect &value)
    {
        return Json::array({
            floatJson(value.x), floatJson(value.y), floatJson(value.w),
            floatJson(value.h)
        });
    }

    inline Json stringArrayJson(const std::vector<std::string> &values)
    {
        Json array = Json::array();
        for (const std::string &value: values) { array.push_back(value); }
        return array;
    }

    // Writes a LocalizedText as a plain locale-keyed object: {"en": "..."}.
    inline void writeLocalizedText(Json &out, const char *key, const LocalizedText &text)
    {
        Json object = Json::object();
        for (const auto &entry: text.byLocale) { object[entry.first] = entry.second; }
        out[key] = std::move(object);
    }

    // ---------------------------------------------------------------------------
    // Scalar readers (throw std::runtime_error with the field name on type errors)
    // ---------------------------------------------------------------------------

    inline const Json *field(const Json &parent, const char *key)
    {
        if (!parent.is_object()) { return nullptr; }
        const auto it = parent.find(key);
        return it == parent.end() ? nullptr : &(*it);
    }

    inline float jsonFloat(const Json &node, const char *what)
    {
        if (!node.is_number()) { throw std::runtime_error(std::string("expected number for ") + what); }
        return node.get<float>();
    }

    inline int jsonInt(const Json &node, const char *what)
    {
        if (node.is_number_unsigned() || node.is_number_integer()) { return node.get<int>(); }
        if (node.is_number_float()) { return static_cast<int>(node.get<double>()); }
        if (node.is_boolean()) { return node.get<bool>() ? 1 : 0; }
        throw std::runtime_error(std::string("expected integer for ") + what);
    }

    inline bool jsonBool(const Json &node, const char *what)
    {
        if (node.is_boolean()) { return node.get<bool>(); }
        if (node.is_number()) { return node.get<double>() != 0.0; }
        throw std::runtime_error(std::string("expected boolean for ") + what);
    }

    inline std::string jsonString(const Json &node, const char *what)
    {
        if (!node.is_string()) { throw std::runtime_error(std::string("expected string for ") + what); }
        return node.get<std::string>();
    }

    inline float readFloat(const Json &parent, const char *key, float fallback)
    {
        const Json *node = field(parent, key);
        return node == nullptr ? fallback : jsonFloat(*node, key);
    }

    inline int readInt(const Json &parent, const char *key, int fallback)
    {
        const Json *node = field(parent, key);
        return node == nullptr ? fallback : jsonInt(*node, key);
    }

    inline bool readBool(const Json &parent, const char *key, bool fallback)
    {
        const Json *node = field(parent, key);
        return node == nullptr ? fallback : jsonBool(*node, key);
    }

    inline std::string readString(const Json &parent, const char *key, std::string fallback = {})
    {
        const Json *node = field(parent, key);
        return node == nullptr ? fallback : jsonString(*node, key);
    }

    inline std::vector<std::string> readStringArray(const Json &parent, const char *key)
    {
        std::vector<std::string> result;
        const Json *node = field(parent, key);
        if (node == nullptr) { return result; }
        if (!node->is_array()) { throw std::runtime_error(std::string("expected array for ") + key); }
        result.reserve(node->size());
        for (const Json &entry: *node) { result.push_back(jsonString(entry, key)); }
        return result;
    }

    inline Color readColor(const Json &parent, const char *key, const Color &fallback)
    {
        const Json *node = field(parent, key);
        if (node == nullptr) { return fallback; }
        Color result = fallback;
        if (node->is_array())
        {
            if (node->size() < 3) { throw std::runtime_error(std::string("expected [r, g, b] array for ") + key); }
            result.r = jsonFloat((*node)[0], key);
            result.g = jsonFloat((*node)[1], key);
            result.b = jsonFloat((*node)[2], key);
            if (node->size() >= 4) { result.a = jsonFloat((*node)[3], key); }
            return result;
        }
        if (node->is_object())
        {
            result.r = readFloat(*node, "r", result.r);
            result.g = readFloat(*node, "g", result.g);
            result.b = readFloat(*node, "b", result.b);
            result.a = readFloat(*node, "a", result.a);
            return result;
        }
        throw std::runtime_error(std::string("expected color array for ") + key);
    }

    inline Vec2f readVec2(const Json &parent, const char *key, const Vec2f &fallback)
    {
        const Json *node = field(parent, key);
        if (node == nullptr) { return fallback; }
        if (node->is_array())
        {
            if (node->size() < 2) { throw std::runtime_error(std::string("expected [x, y] array for ") + key); }
            return Vec2f{jsonFloat((*node)[0], key), jsonFloat((*node)[1], key)};
        }
        if (node->is_object()) { return Vec2f{readFloat(*node, "x", fallback.x), readFloat(*node, "y", fallback.y)}; }
        throw std::runtime_error(std::string("expected [x, y] array for ") + key);
    }

    inline Rect readRect(const Json &parent, const char *key, const Rect &fallback)
    {
        const Json *node = field(parent, key);
        if (node == nullptr) { return fallback; }
        if (node->is_array())
        {
            if (node->size() < 4) { throw std::runtime_error(std::string("expected [x, y, w, h] array for ") + key); }
            return Rect{
                jsonFloat((*node)[0], key), jsonFloat((*node)[1], key),
                jsonFloat((*node)[2], key), jsonFloat((*node)[3], key)
            };
        }
        if (node->is_object())
        {
            return Rect{
                readFloat(*node, "x", fallback.x), readFloat(*node, "y", fallback.y),
                readFloat(*node, "w", readFloat(*node, "width", fallback.w)),
                readFloat(*node, "h", readFloat(*node, "height", fallback.h))
            };
        }
        throw std::runtime_error(std::string("expected [x, y, w, h] array for ") + key);
    }

    // GameScreenLayout rectangles are canonical `{x, y, width, height}` objects (the
    // textual editor/designer contract); they are deliberately distinct from the
    // compact Rect arrays used by UiElement.
    inline ScreenLayoutRect readScreenLayoutRect(const Json &parent, const char *key,
                                                 const ScreenLayoutRect &fallback)
    {
        const Json *node = field(parent, key);
        if (node == nullptr) { return fallback; }
        if (!node->is_object())
        {
            throw std::runtime_error(std::string("expected {x, y, width, height} object for ") + key);
        }
        ScreenLayoutRect result = fallback;
        result.x = readInt(*node, "x", result.x);
        result.y = readInt(*node, "y", result.y);
        result.width = readInt(*node, "width", result.width);
        result.height = readInt(*node, "height", result.height);
        return result;
    }

    // Accepts both the canonical locale-keyed object and a plain string (v1 files
    // and quick hand edits) which is interpreted as English.
    inline LocalizedText localizedTextFromJson(const Json &node, const char *what)
    {
        LocalizedText text;
        if (node.is_null()) { return text; }
        if (node.is_string())
        {
            text.set(kDefaultLocale, node.get<std::string>());
            return text;
        }
        if (!node.is_object())
        {
            throw std::runtime_error(std::string("expected localized text object or string for ") + what);
        }
        for (auto it = node.begin(); it != node.end(); ++it)
        {
            if (!it.value().is_string())
            {
                throw std::runtime_error(std::string("expected string locale value in ") + what);
            }
            text.byLocale[it.key()] = it.value().get<std::string>();
        }
        return text;
    }

    inline LocalizedText readLocalizedText(const Json &parent, const char *key)
    {
        const Json *node = field(parent, key);
        return node == nullptr ? LocalizedText{} : localizedTextFromJson(*node, key);
    }

    // Reads an array of JSON objects through a `fromJson` callable.
    template<typename T, typename FromJson>
    std::vector<T> readObjectArray(const Json &parent, const char *key, const char *elementWhat,
                                   FromJson &&fromJson)
    {
        std::vector<T> result;
        const Json *node = field(parent, key);
        if (node == nullptr) { return result; }
        if (!node->is_array()) { throw std::runtime_error(std::string("expected array for ") + key); }
        result.reserve(node->size());
        for (const Json &entry: *node)
        {
            if (!entry.is_object())
            {
                throw std::runtime_error(std::string("each entry of ") + key + " must be an object (" +
                                         elementWhat + ")");
            }
            result.push_back(fromJson(entry));
        }
        return result;
    }

    // Writes an array of documents through a `toJson` callable.
    template<typename T, typename ToJson>
    Json objectArrayJson(const std::vector<T> &documents, ToJson &&toJson)
    {
        Json array = Json::array();
        for (const T &document: documents) { array.push_back(toJson(document)); }
        return array;
    }

    inline int versionFromJson(const Json &document)
    {
        const Json *node = field(document, "formatVersion");
        if (node == nullptr)
        {
            // Documents without a version predate the versioning scheme (v1).
            return kMinSupportedFormatVersion;
        }
        const int version = jsonInt(*node, "formatVersion");
        if (version < kMinSupportedFormatVersion || version > kFormatVersion)
        {
            throw std::runtime_error("unsupported formatVersion " + std::to_string(version) +
                                     " (this build reads versions " +
                                     std::to_string(kMinSupportedFormatVersion) + " to " +
                                     std::to_string(kFormatVersion) + ")");
        }
        return version;
    }

    // ---------------------------------------------------------------------------
    // File IO
    // ---------------------------------------------------------------------------

    // Computes a 1-based line/column for a byte offset in UTF-8 text.
    inline std::pair<int, int> lineColumnForOffset(std::string_view text, std::size_t offset)
    {
        int line = 1;
        int column = 1;
        const std::size_t limit = std::min(offset, text.size());
        for (std::size_t i = 0; i < limit; ++i)
        {
            if (text[i] == '\n')
            {
                ++line;
                column = 1;
            } else { ++column; }
        }
        return {line, column};
    }

    inline bool readFileText(const std::filesystem::path &path, std::string &out, std::string *error)
    {
        std::ifstream stream(path, std::ios::binary);
        if (!stream)
        {
            if (error != nullptr) { *error = path.string() + ": cannot open file"; }
            return false;
        }
        std::ostringstream buffer;
        buffer << stream.rdbuf();
        out = buffer.str();
        if (!stream.good() && !stream.eof())
        {
            if (error != nullptr) { *error = path.string() + ": failed to read file"; }
            return false;
        }
        // Strip a UTF-8 byte order mark if present.
        if (out.size() >= 3 && static_cast<unsigned char>(out[0]) == 0xEF &&
            static_cast<unsigned char>(out[1]) == 0xBB && static_cast<unsigned char>(out[2]) == 0xBF)
        {
            out.erase(0, 3);
        }
        return true;
    }

    inline bool parseTextJson(const std::filesystem::path &path, const std::string &text, Json &out,
                              std::string *error)
    {
        try { out = Json::parse(text); } catch (const JsonException &exception)
        {
            if (error != nullptr)
            {
                std::string message = path.string() + ": ";
                if (auto *parseError = dynamic_cast<const nlohmann::json::parse_error *>(&exception))
                {
                    const auto [line, column] = lineColumnForOffset(text, parseError->byte);
                    message += "line " + std::to_string(line) + ", column " + std::to_string(column) +
                            ": ";
                }
                message += exception.what();
                *error = std::move(message);
            }
            return false;
        }
        if (!out.is_object())
        {
            if (error != nullptr) { *error = path.string() + ": root JSON value must be an object"; }
            return false;
        }
        return true;
    }

    inline bool parseFileJson(const std::filesystem::path &path, Json &out, std::string *error)
    {
        std::string text;
        if (!readFileText(path, text, error)) { return false; }
        return parseTextJson(path, text, out, error);
    }

    // Writes UTF-8 text atomically (temporary file + rename) and creates parent
    // directories. The caller is responsible for the trailing newline convention.
    inline bool writeFileText(const std::filesystem::path &path, const std::string &text,
                              std::string *error)
    {
        try
        {
            const std::filesystem::path parent = path.parent_path();
            if (!parent.empty()) { std::filesystem::create_directories(parent); }
        } catch (const std::filesystem::filesystem_error &exception)
        {
            if (error != nullptr) { *error = path.string() + ": cannot create directory: " + exception.what(); }
            return false;
        }

        const std::filesystem::path temporary = path.string() + ".tmp";
        {
            std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
            if (!stream)
            {
                if (error != nullptr) { *error = path.string() + ": cannot open temporary file for writing"; }
                return false;
            }
            stream.write(text.data(), static_cast<std::streamsize>(text.size()));
            stream.flush();
            if (!stream.good())
            {
                if (error != nullptr) { *error = path.string() + ": failed to write file"; }
                stream.close();
                std::error_code ignored;
                std::filesystem::remove(temporary, ignored);
                return false;
            }
        }

        std::error_code renameError;
        std::filesystem::rename(temporary, path, renameError);
        if (renameError)
        {
            // Windows does not replace an existing destination with rename().
            std::error_code removeError;
            std::filesystem::remove(path, removeError);
            renameError.clear();
            std::filesystem::rename(temporary, path, renameError);
        }
        if (renameError)
        {
            if (error != nullptr) { *error = path.string() + ": cannot replace file: " + renameError.message(); }
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
        return true;
    }

    // Serializes pretty JSON with two-space indentation and a trailing newline.
    inline bool writeFileJson(const std::filesystem::path &path, const Json &document,
                              std::string *error)
    {
        std::string text;
        try { text = document.dump(2); } catch (const JsonException &exception)
        {
            if (error != nullptr) { *error = path.string() + ": cannot serialize JSON: " + exception.what(); }
            return false;
        }
        text.push_back('\n');
        return writeFileText(path, text, error);
    }

    inline bool isSafeDocumentId(std::string_view id)
    {
        if (id.empty() || id.size() > 96) { return false; }
        for (char c: id)
        {
            const unsigned char uc = static_cast<unsigned char>(c);
            const bool valid = (uc >= 'a' && uc <= 'z') || (uc >= 'A' && uc <= 'Z') ||
                               (uc >= '0' && uc <= '9') || c == '_' || c == '-' || c == '.';
            if (!valid) { return false; }
        }
        return id != "." && id != "..";
    }

    inline void appendError(std::string *error, const std::string &message)
    {
        if (error == nullptr) { return; }
        if (!error->empty()) { error->append("\n"); }
        error->append(message);
    }

    // ---------------------------------------------------------------------------
    // Serde declarations (implemented in ContentDatabase.cpp)
    // ---------------------------------------------------------------------------

    Json toJson(const GameManifest &document);

    Json toJson(const ProjectManifest &document);

    Json toJson(const Character &document);

    Json toJson(const PortraitExpression &document);

    Json toJson(const DanmakuPattern &document);

    Json toJson(const EmitterSpec &document);

    Json toJson(const BulletSpec &document);

    Json toJson(const Stage &document);

    Json toJson(const StageEvent &document);

    Json toJson(const WaveSpec &document);

    Json toJson(const BossSpec &document);

    Json toJson(const BossPhaseSpec &document);

    Json toJson(const Dialogue &document);

    Json toJson(const DialogueLine &document);

    Json toJson(const Background &document);

    Json toJson(const BgLayer &document);

    Json toJson(const AudioAsset &document);

    Json toJson(const ScreenSpec &document);

    Json toJson(const UiElement &document);

    Json toJson(const Story &document);

    Json toJson(const StoryScene &document);

    Json toJson(const StoryNode &document);

    Json toJson(const StoryChoice &document);

    Json toJson(const EndingSpec &document);

    Json toJson(const FontSpec &document);

    Json toJson(const BulletShape &document);

    Json toJson(const BulletMotion &document);

    Json toJson(const LaserSpec &document);

    Json toJson(const AdvancedBulletSpec &document);

    Json toJson(const SpellCard &document);

    Json toJson(const GameConfig &document);

    Json toJson(const ScreenLayoutRect &document);

    Json toJson(const GameScreenLayout &document);

    Json toJson(const KeyBinding &document);

    Json toJson(const BgmStyleRule &document);

    Json toJson(const ResolutionPreset &document);

    GameManifest gameManifestFromJson(const Json &document);

    ProjectManifest projectManifestFromJson(const Json &document);

    Character characterFromJson(const Json &document);

    PortraitExpression portraitExpressionFromJson(const Json &document);

    DanmakuPattern danmakuPatternFromJson(const Json &document);

    EmitterSpec emitterSpecFromJson(const Json &document);

    BulletSpec bulletSpecFromJson(const Json &document);

    Stage stageFromJson(const Json &document);

    StageEvent stageEventFromJson(const Json &document);

    WaveSpec waveSpecFromJson(const Json &document);

    BossSpec bossSpecFromJson(const Json &document);

    BossPhaseSpec bossPhaseSpecFromJson(const Json &document);

    Dialogue dialogueFromJson(const Json &document);

    DialogueLine dialogueLineFromJson(const Json &document);

    Background backgroundFromJson(const Json &document);

    BgLayer bgLayerFromJson(const Json &document);

    AudioAsset audioAssetFromJson(const Json &document);

    ScreenSpec screenSpecFromJson(const Json &document);

    UiElement uiElementFromJson(const Json &document);

    Story storyFromJson(const Json &document);

    StoryScene storySceneFromJson(const Json &document);

    StoryNode storyNodeFromJson(const Json &document);

    StoryChoice storyChoiceFromJson(const Json &document);

    EndingSpec endingSpecFromJson(const Json &document);

    FontSpec fontSpecFromJson(const Json &document);

    BulletShape bulletShapeFromJson(const Json &document);

    BulletMotion bulletMotionFromJson(const Json &document);

    LaserSpec laserSpecFromJson(const Json &document);

    AdvancedBulletSpec advancedBulletSpecFromJson(const Json &document);

    SpellCard spellCardFromJson(const Json &document);

    GameConfig gameConfigFromJson(const Json &document);

    ScreenLayoutRect screenLayoutRectFromJson(const Json &document);

    GameScreenLayout gameScreenLayoutFromJson(const Json &document);

    KeyBinding keyBindingFromJson(const Json &document);

    BgmStyleRule bgmStyleRuleFromJson(const Json &document);

    ResolutionPreset resolutionPresetFromJson(const Json &document);
} // namespace vstg::data::detail

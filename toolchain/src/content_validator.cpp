#include "vstg/toolchains/content_validator.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include <nlohmann/json.hpp>

#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/path_util.hpp"
#include "vstg/toolchains/string_util.hpp"

namespace vstg::toolchains
{
    namespace
    {
        using json = nlohmann::json;

        // ---------------------------------------------------------------------------
        // Document kinds
        // ---------------------------------------------------------------------------

        enum class Kind
        {
            Unknown,
            Game,
            Character,
            Background,
            Dialogue,
            Danmaku,
            Stage,
            // Schema v2 document kinds.
            Screen,
            Story,
            Font,
            Audio,
            BulletShape,
            BulletMotion,
            Laser,
            AdvancedBullet,
            SpellCard,
            GameConfig,
            Project,
        };

        const char *kindNoun(Kind kind)
        {
            switch (kind)
            {
                case Kind::Game:
                    return "game";
                case Kind::Character:
                    return "character";
                case Kind::Background:
                    return "background";
                case Kind::Dialogue:
                    return "dialogue";
                case Kind::Danmaku:
                    return "danmaku pattern";
                case Kind::Stage:
                    return "stage";
                case Kind::Screen:
                    return "screen";
                case Kind::Story:
                    return "story";
                case Kind::Font:
                    return "font";
                case Kind::Audio:
                    return "audio asset";
                case Kind::BulletShape:
                    return "bullet shape";
                case Kind::BulletMotion:
                    return "bullet motion";
                case Kind::Laser:
                    return "laser";
                case Kind::AdvancedBullet:
                    return "advanced bullet";
                case Kind::SpellCard:
                    return "spell card";
                case Kind::GameConfig:
                    return "game configuration";
                case Kind::Project:
                    return "project";
                case Kind::Unknown:
                    break;
            }
            return "document";
        }

        const char *categoryDirectory(Kind kind)
        {
            switch (kind)
            {
                case Kind::Character:
                    return "characters";
                case Kind::Background:
                    return "backgrounds";
                case Kind::Dialogue:
                    return "dialogue";
                case Kind::Danmaku:
                    return "danmaku";
                case Kind::Stage:
                    return "stages";
                case Kind::Screen:
                    return "screens";
                case Kind::Story:
                    return "stories";
                case Kind::Font:
                    return "fonts";
                case Kind::Audio:
                    return "audio";
                case Kind::BulletShape:
                    return "bullets/shapes";
                case Kind::BulletMotion:
                    return "bullets/motions";
                case Kind::Laser:
                    return "bullets/lasers";
                case Kind::AdvancedBullet:
                    return "bullets/advanced";
                case Kind::SpellCard:
                    return "spellcards";
                case Kind::GameConfig:
                    return "config";
                case Kind::Game:
                case Kind::Project:
                case Kind::Unknown:
                    break;
            }
            return "";
        }

        Kind kindFromDirectoryName(std::string_view name)
        {
            const std::string lower = toLowerAscii(name);
            if (lower == "characters") { return Kind::Character; }
            if (lower == "backgrounds") { return Kind::Background; }
            if (lower == "dialogue") { return Kind::Dialogue; }
            if (lower == "danmaku") { return Kind::Danmaku; }
            if (lower == "stages") { return Kind::Stage; }
            if (lower == "screens") { return Kind::Screen; }
            if (lower == "stories") { return Kind::Story; }
            if (lower == "fonts") { return Kind::Font; }
            if (lower == "audio") { return Kind::Audio; }
            if (lower == "spellcards") { return Kind::SpellCard; }
            if (lower == "config") { return Kind::GameConfig; }
            if (lower == "shapes") { return Kind::BulletShape; }
            if (lower == "motions") { return Kind::BulletMotion; }
            if (lower == "lasers") { return Kind::Laser; }
            if (lower == "advanced") { return Kind::AdvancedBullet; }
            return Kind::Unknown;
        }

        Kind inferKindFromJson(const json &root)
        {
            if (root.contains("projectId") || root.contains("vendoredEngine")) { return Kind::Project; }
            if (root.contains("bgmStyles") || root.contains("keyBindings") || root.contains("resolutionMode"))
            {
                return Kind::GameConfig;
            }
            if (root.contains("startScene") || root.contains("scenes") || root.contains("endings"))
            {
                return Kind::Story;
            }
            if (root.contains("elements") || root.contains("autoAdvanceTicks") ||
                root.contains("drawGameWorld")) { return Kind::Screen; }
            if (root.contains("warmupTicks") || root.contains("rotateSpeed")) { return Kind::Laser; }
            if (root.contains("splitAtTick") || root.contains("splitShapeId")) { return Kind::AdvancedBullet; }
            if (root.contains("speedExpression") || root.contains("latexSource")) { return Kind::BulletMotion; }
            if (root.contains("pixelSize") || root.contains("lineHeight") || root.contains("usages"))
            {
                return Kind::Font;
            }
            if (root.contains("styleTags") || root.contains("fadeInTicks") || root.contains("category"))
            {
                return Kind::Audio;
            }
            if (root.contains("emitters")) { return Kind::Danmaku; }
            if (root.contains("lines")) { return Kind::Dialogue; }
            if (root.contains("events") || root.contains("playerSpawn")) { return Kind::Stage; }
            if (root.contains("topColor") || root.contains("bottomColor") || root.contains("layers") ||
                root.contains("stars")) { return Kind::Background; }
            if (root.contains("logicalWidth") || root.contains("characters") || root.contains("stages"))
            {
                return Kind::Game;
            }
            if (root.contains("shot") || root.contains("lives") || root.contains("focusSpeed") ||
                root.contains("portraits")) { return Kind::Character; }
            if (root.contains("radius") || root.contains("innerRadius")) { return Kind::BulletShape; }
            if (root.contains("durationTicks") && root.contains("bonus")) { return Kind::SpellCard; }
            return Kind::Unknown;
        }

        Kind kindFromPath(const std::filesystem::path &path)
        {
            if (path.filename() == "game.json") { return Kind::Game; }
            if (path.filename() == "project.vstg.json") { return Kind::Project; }
            const std::string parent = path.parent_path().filename().string();
            const Kind nested = kindFromDirectoryName(parent);
            if (nested == Kind::BulletShape || nested == Kind::BulletMotion || nested == Kind::Laser ||
                nested == Kind::AdvancedBullet)
            {
                if (path.parent_path().parent_path().filename() == "bullets") { return nested; }
            }
            return kindFromDirectoryName(parent);
        }

        // ---------------------------------------------------------------------------
        // Validation state and JSON helpers
        // ---------------------------------------------------------------------------

        struct DocRecord
        {
            Kind kind = Kind::Unknown;
            std::string id;
            std::string file;
            std::string stem;
        };

        struct PendingReference
        {
            // A reference may accept more than one document kind (e.g. UiElement
            // actionTarget is a screen or a story id).  At least one kind must contain
            // the id.
            std::vector<Kind> targets;
            std::string id;
            std::string file;
            std::string pointer;
            std::string context;
        };

        struct TextureReference
        {
            std::string name;
            std::string file;
            std::string pointer;
        };

        struct ValidationState
        {
            const ContentValidationOptions *options = nullptr;
            ValidationReport *report = nullptr;
            std::vector<DocRecord> docs;
            std::map<Kind, std::set<std::string> > ids;
            std::map<Kind, std::map<std::string, std::string> > firstFileForId;
            std::map<Kind, std::set<std::string> > referenced;
            std::vector<PendingReference> references;
            std::vector<TextureReference> textureReferences;
            bool gameLoaded = false;

            void add(Severity severity,
                     const char *code,
                     const std::string &file,
                     const std::string &pointer,
                     const std::string &message) { report->diagnostics.add(severity, code, file, pointer, message); }

            void addReference(Kind target,
                              std::string id,
                              const std::string &file,
                              std::string pointer,
                              std::string context)
            {
                if (!id.empty())
                {
                    references.push_back(PendingReference{
                        {target}, std::move(id), file, std::move(pointer),
                        std::move(context)
                    });
                }
            }

            void addAnyReference(std::vector<Kind> targets,
                                 std::string id,
                                 const std::string &file,
                                 std::string pointer,
                                 std::string context)
            {
                if (!id.empty())
                {
                    references.push_back(PendingReference{
                        std::move(targets), std::move(id), file,
                        std::move(pointer), std::move(context)
                    });
                }
            }

            void addTextureReference(std::string name, const std::string &file, std::string pointer)
            {
                if (!name.empty())
                {
                    textureReferences.push_back(TextureReference{std::move(name), file, std::move(pointer)});
                }
            }
        };

        std::string escapePointerToken(std::string_view token)
        {
            std::string out;
            out.reserve(token.size());
            for (const char c: token)
            {
                if (c == '~') { out += "~0"; } else if (c == '/') { out += "~1"; } else { out.push_back(c); }
            }
            return out;
        }

        struct Context
        {
            ValidationState *state = nullptr;
            std::string file;
            std::string pointer;

            [[nodiscard]] Context child(const std::string &key) const
            {
                return Context{state, file, pointer + "/" + escapePointerToken(key)};
            }

            [[nodiscard]] Context index(std::size_t index) const { return child(std::to_string(index)); }

            [[nodiscard]] std::string field(const char *key) const { return pointer + "/" + escapePointerToken(key); }

            void error(const char *code, const std::string &at, const std::string &message) const
            {
                state->add(Severity::Error, code, file, at, message);
            }

            void warning(const char *code, const std::string &at, const std::string &message) const
            {
                state->add(Severity::Warning, code, file, at, message);
            }

            void info(const char *code, const std::string &at, const std::string &message) const
            {
                state->add(Severity::Info, code, file, at, message);
            }
        };

        const char *jsonTypeName(const json &value)
        {
            if (value.is_null()) { return "null"; }
            if (value.is_boolean()) { return "boolean"; }
            if (value.is_string()) { return "string"; }
            if (value.is_array()) { return "array"; }
            if (value.is_object()) { return "object"; }
            if (value.is_number_float()) { return "number"; }
            if (value.is_number_integer()) { return "integer"; }
            return "unknown";
        }

        std::string formatNumber(double value)
        {
            if (std::isfinite(value) && value == std::floor(value) && std::abs(value) < 1.0e15)
            {
                return std::to_string(static_cast<long long>(value));
            }
            std::ostringstream stream;
            stream << value;
            return stream.str();
        }

        std::string rangeText(double minimum, double maximum)
        {
            constexpr double lowest = std::numeric_limits<double>::lowest();
            constexpr double highest = std::numeric_limits<double>::max();
            if (minimum <= lowest && maximum >= highest) { return {}; }
            if (minimum <= lowest) { return "must be <= " + formatNumber(maximum); }
            if (maximum >= highest) { return "must be >= " + formatNumber(minimum); }
            return "must be in [" + formatNumber(minimum) + ", " + formatNumber(maximum) + "]";
        }

        const json *member(const Context &context, const json &object, const char *key, bool required)
        {
            const auto it = object.find(key);
            if (it == object.end())
            {
                if (required)
                {
                    context.error("schema.missingField", context.pointer,
                                  std::string("required field \"") + key + "\" is missing");
                }
                return nullptr;
            }
            return &(*it);
        }

        bool readString(const Context &context,
                        const json &object,
                        const char *key,
                        std::string &out,
                        bool required = true,
                        bool allowEmpty = false)
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return false; }
            if (!value->is_string())
            {
                context.error("schema.invalidType", context.field(key),
                              "expected a string, found " + std::string(jsonTypeName(*value)));
                return false;
            }
            out = value->get<std::string>();
            if (!allowEmpty && out.empty())
            {
                context.error("schema.invalidValue", context.field(key), "must not be empty");
                return false;
            }
            return true;
        }

        bool readInteger(const Context &context,
                         const json &object,
                         const char *key,
                         std::int64_t &out,
                         bool required = true,
                         std::int64_t minimum = std::numeric_limits<std::int64_t>::min(),
                         std::int64_t maximum = std::numeric_limits<std::int64_t>::max())
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return false; }
            const std::string at = context.field(key);
            if (!value->is_number_integer())
            {
                context.error("schema.invalidType", at,
                              "expected an integer, found " + std::string(jsonTypeName(*value)));
                return false;
            }
            std::int64_t number = 0;
            try
            {
                if (value->is_number_unsigned())
                {
                    const std::uint64_t raw = value->get<std::uint64_t>();
                    if (raw > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
                    {
                        context.error("schema.invalidRange", at, "integer is outside the supported range");
                        return false;
                    }
                    number = static_cast<std::int64_t>(raw);
                } else { number = value->get<std::int64_t>(); }
            } catch (const json::exception &)
            {
                context.error("schema.invalidRange", at, "integer is outside the supported range");
                return false;
            }
            out = number;
            if (number < minimum || number > maximum)
            {
                context.error("schema.invalidRange", at,
                              "value " + std::to_string(number) + " " + rangeText(static_cast<double>(minimum),
                                  static_cast<double>(maximum)));
                return false;
            }
            return true;
        }

        bool readNumber(const Context &context,
                        const json &object,
                        const char *key,
                        double &out,
                        bool required = true,
                        double minimum = std::numeric_limits<double>::lowest(),
                        double maximum = std::numeric_limits<double>::max())
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return false; }
            const std::string at = context.field(key);
            if (!value->is_number())
            {
                context.error("schema.invalidType", at,
                              "expected a number, found " + std::string(jsonTypeName(*value)));
                return false;
            }
            const double number = value->get<double>();
            if (!std::isfinite(number) || number < minimum || number > maximum)
            {
                context.error("schema.invalidRange", at,
                              "value " + formatNumber(number) + " " + rangeText(minimum, maximum));
                return false;
            }
            out = number;
            return true;
        }

        bool readBool(const Context &context, const json &object, const char *key, bool &out, bool required = true)
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return false; }
            if (!value->is_boolean())
            {
                context.error("schema.invalidType", context.field(key),
                              "expected a boolean, found " + std::string(jsonTypeName(*value)));
                return false;
            }
            out = value->get<bool>();
            return true;
        }

        const json *readObject(const Context &context, const json &object, const char *key, bool required = true)
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return nullptr; }
            if (!value->is_object())
            {
                context.error("schema.invalidType", context.field(key),
                              "expected an object, found " + std::string(jsonTypeName(*value)));
                return nullptr;
            }
            return value;
        }

        const json *readArray(const Context &context,
                              const json &object,
                              const char *key,
                              bool required = true,
                              std::size_t minimumSize = 0)
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return nullptr; }
            if (!value->is_array())
            {
                context.error("schema.invalidType", context.field(key),
                              "expected an array, found " + std::string(jsonTypeName(*value)));
                return nullptr;
            }
            if (value->size() < minimumSize)
            {
                context.error("schema.invalidArraySize", context.field(key),
                              "expected at least " + std::to_string(minimumSize) + " element(s), found " +
                              std::to_string(value->size()));
            }
            return value;
        }

        bool readEnum(const Context &context,
                      const json &object,
                      const char *key,
                      std::initializer_list<const char *> allowed,
                      std::string &out,
                      bool required = true,
                      bool unknownIsWarning = false)
        {
            if (!readString(context, object, key, out, required, true)) { return false; }
            for (const char *candidate: allowed) { if (out == candidate) { return true; } }
            std::string allowedList;
            for (const char *candidate: allowed)
            {
                if (!allowedList.empty()) { allowedList += ", "; }
                allowedList += "\"";
                allowedList += candidate;
                allowedList += "\"";
            }
            if (unknownIsWarning)
            {
                context.warning("schema.unknownEnumValue", context.field(key),
                                "value \"" + out + "\" is not one of the documented values (" + allowedList +
                                "); implementations fall back to a default");
            } else
            {
                context.error("schema.invalidEnum", context.field(key),
                              "value \"" + out + "\" is not one of: " + allowedList);
            }
            return false;
        }

        bool readColor(const Context &context, const json &object, const char *key, bool required = true)
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return false; }
            const std::string at = context.field(key);
            if (!value->is_array())
            {
                context.error("schema.invalidType", at,
                              "expected a 4-element [r, g, b, a] array, found " + std::string(jsonTypeName(*value)));
                return false;
            }
            if (value->size() != 4)
            {
                context.error("schema.invalidColor", at,
                              "expected 4 color components [r, g, b, a], found " + std::to_string(value->size()));
                return false;
            }
            bool ok = true;
            for (std::size_t i = 0; i < 4; ++i)
            {
                const json &component = (*value)[i];
                const std::string componentAt = at + "/" + std::to_string(i);
                if (!component.is_number())
                {
                    context.error("schema.invalidColor", componentAt,
                                  "color component must be a number, found " + std::string(jsonTypeName(component)));
                    ok = false;
                    continue;
                }
                const double number = component.get<double>();
                if (!std::isfinite(number) || number < 0.0 || number > 1.0)
                {
                    context.error("schema.invalidColor", componentAt,
                                  "color component " + formatNumber(number) + " is outside [0, 1]");
                    ok = false;
                }
            }
            return ok;
        }

        bool readVec2(const Context &context, const json &object, const char *key, double &x, double &y)
        {
            const json *value = member(context, object, key, true);
            if (value == nullptr) { return false; }
            const std::string at = context.field(key);
            if (!value->is_array())
            {
                context.error("schema.invalidType", at,
                              "expected a 2-element [x, y] array, found " + std::string(jsonTypeName(*value)));
                return false;
            }
            if (value->size() != 2)
            {
                context.error("schema.invalidArraySize", at,
                              "expected a 2-element [x, y] array, found " + std::to_string(value->size()) +
                              " element(s)");
                return false;
            }
            bool ok = true;
            double components[2] = {0.0, 0.0};
            for (std::size_t i = 0; i < 2; ++i)
            {
                const json &component = (*value)[i];
                const std::string componentAt = at + "/" + std::to_string(i);
                if (!component.is_number())
                {
                    context.error("schema.invalidType", componentAt,
                                  "expected a number, found " + std::string(jsonTypeName(component)));
                    ok = false;
                    continue;
                }
                components[i] = component.get<double>();
            }
            x = components[0];
            y = components[1];
            return ok;
        }

        void reportNonObject(const Context &context, const json &value, const char *what)
        {
            context.error("schema.invalidType", context.pointer,
                          std::string("expected an object for ") + what + ", found " + jsonTypeName(value));
        }

        bool isKnownPathName(const std::string &value)
        {
            return value == "left_to_right" || value == "right_to_left" || value == "top_center" ||
                   value == "sine_left";
        }

        bool isKnownDropItem(const std::string &value)
        {
            return value == "none" || value == "point" || value == "power" || value == "bomb" || value == "life";
        }

        bool isImageExtension(const std::string &extension)
        {
            const std::string lower = toLowerAscii(extension);
            return lower == ".png" || lower == ".jpg" || lower == ".jpeg" || lower == ".bmp" || lower == ".tga" ||
                   lower == ".ktx" || lower == ".ktx2" || lower == ".webp" || lower == ".astc" ||
                   lower == ".dds";
        }

        bool isPlainIdCharacter(char c)
        {
            const auto byte = static_cast<unsigned char>(c);
            return std::isalnum(byte) != 0 || c == '_' || c == '.' || c == '-';
        }

        // ---------------------------------------------------------------------------
        // Shared document checks
        // ---------------------------------------------------------------------------

        std::string validateCommon(ValidationState &state, const std::string &file, const json &root,
                                   int *formatVersionOut = nullptr)
        {
            const Context context{&state, file, ""};
            std::int64_t formatVersion = 0;
            if (readInteger(context, root, "formatVersion", formatVersion, true))
            {
                if (formatVersion != 1 && formatVersion != 2)
                {
                    context.error("schema.formatVersion", "/formatVersion",
                                  "unsupported formatVersion " + std::to_string(formatVersion) +
                                  " (expected 1 or 2)");
                }
                if (formatVersionOut != nullptr) { *formatVersionOut = static_cast<int>(formatVersion); }
            }
            std::string id;
            if (readString(context, root, "id", id, true, false))
            {
                bool charactersOk = true;
                for (const char c: id)
                {
                    if (!isPlainIdCharacter(c))
                    {
                        charactersOk = false;
                        break;
                    }
                }
                if (!charactersOk)
                {
                    context.warning("schema.idCharacters", "/id",
                                    "id should use only ASCII letters, digits, '_', '.' or '-' so it can be used as a "
                                    "file name");
                }
                if (id.size() > 128) { context.warning("schema.idLength", "/id", "id is longer than 128 bytes"); }
            }
            return id;
        }

        void validateGame(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            std::string title;
            readString(context, root, "title", title, true);
            std::int64_t logicalWidth = 0;
            std::int64_t logicalHeight = 0;
            readInteger(context, root, "logicalWidth", logicalWidth, true, 1, 16384);
            readInteger(context, root, "logicalHeight", logicalHeight, true, 1, 16384);
            std::int64_t tickRate = 0;
            readInteger(context, root, "tickRate", tickRate, true, 1, 1000);

            const auto readReferenceList = [&](const char *key, Kind target, const char *label)
            {
                const json *array = readArray(context, root, key, true);
                if (array == nullptr) { return; }
                std::set<std::string> seen;
                for (std::size_t index = 0; index < array->size(); ++index)
                {
                    const json &element = (*array)[index];
                    const std::string at = context.field(key) + "/" + std::to_string(index);
                    if (!element.is_string())
                    {
                        context.error("schema.invalidType", at,
                                      "expected a " + std::string(label) + " id string, found " + jsonTypeName(
                                          element));
                        continue;
                    }
                    const std::string id = element.get<std::string>();
                    if (id.empty())
                    {
                        context.error("schema.invalidValue", at, std::string(label) + " id must not be empty");
                        continue;
                    }
                    if (!seen.insert(id).second)
                    {
                        context.warning("content.duplicateReference", at,
                                        "duplicate " + std::string(label) + " reference \"" + id + "\"");
                        continue;
                    }
                    state.addReference(target, id, file, at, std::string("game.") + key);
                }
                if (array->empty())
                {
                    context.warning("schema.emptyArray", context.field(key),
                                    "game.json should list at least one " + std::string(label));
                }
            };
            readReferenceList("characters", Kind::Character, "character");
            readReferenceList("stages", Kind::Stage, "stage");
        }

        void validateCharacter(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            std::string name;
            readString(context, root, "name", name, true);

            const auto readSprite = [&](const char *key, bool required)
            {
                std::string sprite;
                if (readString(context, root, key, sprite, required, false))
                {
                    state.addTextureReference(sprite, file, context.field(key));
                }
            };
            readSprite("sprite", true);
            readSprite("focusSprite", true);

            double speed = 0.0;
            readNumber(context, root, "speed", speed, true, 0.0, 10000.0);
            double focusSpeed = 0.0;
            readNumber(context, root, "focusSpeed", focusSpeed, true, 0.0, 10000.0);
            double hitbox = 0.0;
            readNumber(context, root, "hitbox", hitbox, true, 0.0, 1000.0);
            std::int64_t lives = 0;
            readInteger(context, root, "lives", lives, true, 0, 99);
            std::int64_t bombs = 0;
            readInteger(context, root, "bombs", bombs, true, 0, 99);

            if (const json *shot = readObject(context, root, "shot", true))
            {
                const Context shotContext = context.child("shot");
                std::string sprite;
                if (readString(shotContext, *shot, "sprite", sprite, true, false))
                {
                    state.addTextureReference(sprite, file, shotContext.field("sprite"));
                }
                double damage = 0.0;
                readNumber(shotContext, *shot, "damage", damage, true, 0.0, 1000000.0);
                std::int64_t cooldown = 0;
                readInteger(shotContext, *shot, "cooldown", cooldown, true, 0, 100000);
                std::int64_t streams = 0;
                readInteger(shotContext, *shot, "streams", streams, true, 1, 1000);
                double spread = 0.0;
                readNumber(shotContext, *shot, "spread", spread, true, 0.0, 3600.0);
                double scale = 0.0;
                readNumber(shotContext, *shot, "speed", scale, true, 0.0, 10000.0);
                readColor(shotContext, *shot, "color", true);
            }
            if (const json *bomb = readObject(context, root, "bomb", true))
            {
                const Context bombContext = context.child("bomb");
                std::int64_t duration = 0;
                readInteger(bombContext, *bomb, "duration", duration, true, 1, 100000);
                double radius = 0.0;
                readNumber(bombContext, *bomb, "radius", radius, true, 0.0, 100000.0);
            }
        }

        void validateBackground(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            std::string name;
            readString(context, root, "name", name, true);
            readColor(context, root, "topColor", true);
            readColor(context, root, "bottomColor", true);

            if (const json *stars = readObject(context, root, "stars", false))
            {
                const Context starsContext = context.child("stars");
                std::int64_t count = 0;
                readInteger(starsContext, *stars, "count", count, false, 0, 1000000);
                double speed = 0.0;
                readNumber(starsContext, *stars, "speed", speed, false, 0.0, 10000.0);
                readColor(starsContext, *stars, "color", false);
            }

            if (const json *layers = readArray(context, root, "layers", true))
            {
                for (std::size_t index = 0; index < layers->size(); ++index)
                {
                    const json &layer = (*layers)[index];
                    const Context layerContext = context.child("layers").index(index);
                    if (!layer.is_object())
                    {
                        reportNonObject(layerContext, layer, "a background layer");
                        continue;
                    }
                    std::string texture;
                    if (readString(layerContext, layer, "texture", texture, true, false))
                    {
                        state.addTextureReference(texture, file, layerContext.field("texture"));
                    }
                    double scrollX = 0.0;
                    double scrollY = 0.0;
                    readVec2(layerContext, layer, "scroll", scrollX, scrollY);
                    bool repeat = true;
                    readBool(layerContext, layer, "repeat", repeat, false);
                    double alpha = 1.0;
                    readNumber(layerContext, layer, "alpha", alpha, false, 0.0, 1.0);
                    readColor(layerContext, layer, "tint", false);
                }
            }
        }

        void validateDialogue(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            if (const json *lines = readArray(context, root, "lines", true, 1))
            {
                for (std::size_t index = 0; index < lines->size(); ++index)
                {
                    const json &line = (*lines)[index];
                    const Context lineContext = context.child("lines").index(index);
                    if (!line.is_object())
                    {
                        reportNonObject(lineContext, line, "a dialogue line");
                        continue;
                    }
                    std::string speaker;
                    readString(lineContext, line, "speaker", speaker, true);
                    std::string portrait;
                    if (readString(lineContext, line, "portrait", portrait, true, false))
                    {
                        state.addTextureReference(portrait, file, lineContext.field("portrait"));
                    }
                    std::string side;
                    readEnum(lineContext, line, "side", {"left", "right"}, side, true);
                    std::string text;
                    readString(lineContext, line, "text", text, true, false);
                    std::int64_t duration = 0;
                    readInteger(lineContext, line, "duration", duration, true, 0, 100000);
                }
            }
        }

        void validateDanmaku(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            std::string name;
            readString(context, root, "name", name, true);
            bool loop = false;
            readBool(context, root, "loop", loop, true);

            if (const json *emitters = readArray(context, root, "emitters", true, 1))
            {
                std::set<std::string> emitterIds;
                for (std::size_t index = 0; index < emitters->size(); ++index)
                {
                    const json &emitter = (*emitters)[index];
                    const Context emitterContext = context.child("emitters").index(index);
                    if (!emitter.is_object())
                    {
                        reportNonObject(emitterContext, emitter, "a danmaku emitter");
                        continue;
                    }
                    std::string emitterId;
                    if (readString(emitterContext, emitter, "id", emitterId, true, false))
                    {
                        if (!emitterIds.insert(emitterId).second)
                        {
                            emitterContext.error("schema.duplicateId", emitterContext.field("id"),
                                                 "duplicate emitter id \"" + emitterId + "\" in this pattern");
                        }
                    }
                    std::string type;
                    readEnum(emitterContext, emitter, "type", {"ring", "fan", "aimed", "random"}, type, true);
                    std::int64_t startTick = 0;
                    readInteger(emitterContext, emitter, "startTick", startTick, true, 0, 100000000);
                    std::int64_t duration = 0;
                    readInteger(emitterContext, emitter, "duration", duration, true, 0, 100000000);
                    std::int64_t interval = 0;
                    readInteger(emitterContext, emitter, "interval", interval, true, 1, 100000);
                    std::int64_t count = 0;
                    readInteger(emitterContext, emitter, "count", count, true, 1, 1000000);

                    double angle = 0.0;
                    readNumber(emitterContext, emitter, "angle", angle, false);
                    double spread = 0.0;
                    readNumber(emitterContext, emitter, "spread", spread, false, 0.0, 36000.0);
                    double speed = 0.0;
                    readNumber(emitterContext, emitter, "speed", speed, false, 0.0, 10000.0);
                    double speedJitter = 0.0;
                    readNumber(emitterContext, emitter, "speedJitter", speedJitter, false, 0.0, 10000.0);
                    double angleJitter = 0.0;
                    readNumber(emitterContext, emitter, "angleJitter", angleJitter, false, 0.0, 36000.0);
                    double accel = 0.0;
                    readNumber(emitterContext, emitter, "accel", accel, false);
                    double maxSpeed = 0.0;
                    readNumber(emitterContext, emitter, "maxSpeed", maxSpeed, false, 0.0, 10000.0);
                    double angularVelocity = 0.0;
                    readNumber(emitterContext, emitter, "angularVelocity", angularVelocity, false);
                    double spinPerWave = 0.0;
                    readNumber(emitterContext, emitter, "spinPerWave", spinPerWave, false);

                    std::string aim;
                    const bool aimValid = readEnum(emitterContext, emitter, "aim", {"none", "player"}, aim, false);
                    if (type == "aimed" && aimValid && aim != "player")
                    {
                        emitterContext.error("schema.inconsistentAim", emitterContext.field("aim"),
                                             "type \"aimed\" requires aim \"player\" (aimed implies player)");
                    }
                    if (type == "aimed" && emitter.find("aim") == emitter.end())
                    {
                        emitterContext.error("schema.missingField", emitterContext.pointer,
                                             "field \"aim\" is required for type \"aimed\"");
                    }

                    double originX = 0.0;
                    double originY = 0.0;
                    readVec2(emitterContext, emitter, "origin", originX, originY);

                    if (const json *bullet = readObject(emitterContext, emitter, "bullet", true))
                    {
                        const Context bulletContext = emitterContext.child("bullet");
                        std::string sprite;
                        if (readString(bulletContext, *bullet, "sprite", sprite, true, false))
                        {
                            state.addTextureReference(sprite, file, bulletContext.field("sprite"));
                        }
                        readColor(bulletContext, *bullet, "color", true);
                        double size = 0.0;
                        readNumber(bulletContext, *bullet, "size", size, true, 0.0, 10000.0);
                        double hitbox = 0.0;
                        readNumber(bulletContext, *bullet, "hitbox", hitbox, true, 0.0, 10000.0);
                        double grazeRadius = 0.0;
                        readNumber(bulletContext, *bullet, "grazeRadius", grazeRadius, true, 0.0, 10000.0);
                        std::int64_t lifetime = 0;
                        readInteger(bulletContext, *bullet, "lifetime", lifetime, true, 1, 100000000);
                    }
                }
            }
        }

        void validateWave(ValidationState &state,
                          const std::string &file,
                          const Context &eventContext,
                          const json &wave)
        {
            const Context waveContext = eventContext.child("wave");
            if (!wave.is_object())
            {
                reportNonObject(waveContext, wave, "a wave event's \"wave\" value");
                return;
            }
            std::string sprite;
            if (readString(waveContext, wave, "sprite", sprite, true, false))
            {
                state.addTextureReference(sprite, file, waveContext.field("sprite"));
            }
            std::string pattern;
            if (readString(waveContext, wave, "pattern", pattern, true, false))
            {
                state.addReference(Kind::Danmaku, pattern, file, waveContext.field("pattern"), "wave event");
            }
            std::int64_t count = 0;
            readInteger(waveContext, wave, "count", count, true, 1, 1000000);
            std::int64_t spawnInterval = 0;
            readInteger(waveContext, wave, "spawnInterval", spawnInterval, true, 1, 100000);
            std::int64_t hp = 0;
            readInteger(waveContext, wave, "hp", hp, true, 1, 100000000);
            std::string path;
            if (readString(waveContext, wave, "path", path, true, true))
            {
                if (!isKnownPathName(path))
                {
                    waveContext.warning("content.unknownPath", waveContext.field("path"),
                                        "path \"" + path + "\" is not a documented path; implementations fall back to "
                                        "top_center");
                }
            }
            double startX = 0.0;
            double startY = 0.0;
            readVec2(waveContext, wave, "start", startX, startY);
            std::string dropItem;
            if (readString(waveContext, wave, "dropItem", dropItem, false, true))
            {
                if (!isKnownDropItem(dropItem))
                {
                    waveContext.warning("content.unknownDropItem", waveContext.field("dropItem"),
                                        "dropItem \"" + dropItem + "\" is not a documented item type");
                }
            }
        }

        void validateBoss(ValidationState &state,
                          const std::string &file,
                          const Context &eventContext,
                          const json &boss)
        {
            const Context bossContext = eventContext.child("boss");
            if (!boss.is_object())
            {
                reportNonObject(bossContext, boss, "a boss event's \"boss\" value");
                return;
            }
            std::string sprite;
            if (readString(bossContext, boss, "sprite", sprite, true, false))
            {
                state.addTextureReference(sprite, file, bossContext.field("sprite"));
            }
            std::string name;
            readString(bossContext, boss, "name", name, true);
            std::int64_t hp = 0;
            readInteger(bossContext, boss, "hp", hp, true, 1, 100000000);
            std::string dialogue;
            if (readString(bossContext, boss, "dialogue", dialogue, false, false))
            {
                state.addReference(Kind::Dialogue, dialogue, file, bossContext.field("dialogue"), "boss encounter");
            }
            double enterX = 0.0;
            double enterY = 0.0;
            readVec2(bossContext, boss, "enter", enterX, enterY);

            if (const json *phases = readArray(bossContext, boss, "phases", true, 1))
            {
                for (std::size_t index = 0; index < phases->size(); ++index)
                {
                    const json &phase = (*phases)[index];
                    const Context phaseContext = bossContext.child("phases").index(index);
                    if (!phase.is_object())
                    {
                        reportNonObject(phaseContext, phase, "a boss phase");
                        continue;
                    }
                    std::int64_t phaseHp = 0;
                    readInteger(phaseContext, phase, "hp", phaseHp, true, 1, 100000000);
                    std::string pattern;
                    if (readString(phaseContext, phase, "pattern", pattern, true, false))
                    {
                        state.addReference(Kind::Danmaku, pattern, file, phaseContext.field("pattern"), "boss phase");
                    }
                    std::int64_t duration = 0;
                    readInteger(phaseContext, phase, "duration", duration, true, 1, 100000000);
                }
            }
        }

        void validateStage(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            std::string name;
            readString(context, root, "name", name, true);
            std::string background;
            if (readString(context, root, "background", background, true, false))
            {
                state.addReference(Kind::Background, background, file, context.field("background"), "stage background");
            }
            std::int64_t length = 0;
            readInteger(context, root, "length", length, true, 1, 100000000);
            double spawnX = 0.0;
            double spawnY = 0.0;
            readVec2(context, root, "playerSpawn", spawnX, spawnY);

            if (const json *events = readArray(context, root, "events", true))
            {
                if (events->empty())
                {
                    context.warning("schema.emptyArray", context.field("events"), "stage has no events");
                }
                std::int64_t previousTick = 0;
                bool hasClearEvent = false;
                for (std::size_t index = 0; index < events->size(); ++index)
                {
                    const json &event = (*events)[index];
                    const Context eventContext = context.child("events").index(index);
                    if (!event.is_object())
                    {
                        reportNonObject(eventContext, event, "a stage event");
                        continue;
                    }
                    std::int64_t tick = 0;
                    if (readInteger(eventContext, event, "tick", tick, true, 0, 100000000))
                    {
                        if (tick < previousTick)
                        {
                            eventContext.warning("content.eventOrder", eventContext.field("tick"),
                                                 "event tick " + std::to_string(tick) +
                                                 " is earlier than the previous event tick " +
                                                 std::to_string(previousTick));
                        }
                        if (length > 0 && tick > length)
                        {
                            eventContext.warning("content.eventBeyondLength", eventContext.field("tick"),
                                                 "event tick " + std::to_string(tick) + " is beyond the stage length " +
                                                 std::to_string(length));
                        }
                        previousTick = tick;
                    }
                    std::string type;
                    if (!readEnum(eventContext, event, "type", {"wave", "dialogue", "boss", "clear"}, type, true))
                    {
                        continue;
                    }
                    if (type == "wave")
                    {
                        if (const json *wave = readObject(eventContext, event, "wave", true))
                        {
                            validateWave(state, file, eventContext, *wave);
                        }
                    } else if (type == "dialogue")
                    {
                        std::string dialogue;
                        if (readString(eventContext, event, "dialogue", dialogue, true, false))
                        {
                            state.addReference(Kind::Dialogue, dialogue, file, eventContext.field("dialogue"),
                                               "dialogue event");
                        }
                    } else if (type == "boss")
                    {
                        if (const json *boss = readObject(eventContext, event, "boss", true))
                        {
                            validateBoss(state, file, eventContext, *boss);
                        }
                    } else if (type == "clear") { hasClearEvent = true; }
                }
                if (!hasClearEvent)
                {
                    context.warning("content.missingClearEvent", context.field("events"),
                                    "stage has no \"clear\" event; nothing ends the stage");
                }
            }
        }

        // ===========================================================================
        // Schema v2 validation
        //
        // v2 documents are validated by the functions below; v1 documents keep using
        // the original validators above (historical fixtures stay valid).  Checks are
        // intentionally lenient about optional fields: every v2 struct has defaults,
        // so only fields required to interpret a document are mandatory.
        // ===========================================================================

        bool readLocalizedField(const Context &context, const json &object, const char *key,
                                bool required = false)
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return false; }
            if (value->is_string())
            {
                return true; // legacy shorthand: plain string == English text
            }
            if (!value->is_object())
            {
                context.error("schema.invalidType", context.field(key),
                              "expected a localized text object or string, found " +
                              std::string(jsonTypeName(*value)));
                return false;
            }
            bool ok = true;
            for (auto it = value->begin(); it != value->end(); ++it)
            {
                if (!it.value().is_string())
                {
                    context.error("schema.invalidType", context.field(key) + "/" + escapePointerToken(it.key()),
                                  "expected a string locale value, found " + std::string(jsonTypeName(it.value())));
                    ok = false;
                }
            }
            return ok;
        }

        bool readOptionalVec2(const Context &context, const json &object, const char *key,
                              bool required = false)
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return false; }
            const std::string at = context.field(key);
            if (!value->is_array() || value->size() != 2)
            {
                context.error("schema.invalidType", at, "expected a 2-element [x, y] array");
                return false;
            }
            bool ok = true;
            for (std::size_t index = 0; index < 2; ++index)
            {
                if (!(*value)[index].is_number())
                {
                    context.error("schema.invalidType", at + "/" + std::to_string(index),
                                  "expected a number, found " + std::string(jsonTypeName((*value)[index])));
                    ok = false;
                }
            }
            return ok;
        }

        bool readRectField(const Context &context, const json &object, const char *key,
                           bool required = false)
        {
            const json *value = member(context, object, key, required);
            if (value == nullptr) { return false; }
            const std::string at = context.field(key);
            if (value->is_object())
            {
                // Tolerated alternative shape: {"x":..,"y":..,"w":..,"h":..}.
                for (const char *component: {"x", "y", "w", "h"})
                {
                    const auto found = value->find(component);
                    if (found == value->end() || !found->is_number())
                    {
                        context.error("schema.invalidType", at + "/" + component,
                                      "expected a number for the rect component \"" + std::string(component) + "\"");
                        return false;
                    }
                }
                return true;
            }
            if (!value->is_array() || value->size() != 4)
            {
                context.error("schema.invalidType", at, "expected a 4-element [x, y, w, h] array");
                return false;
            }
            bool ok = true;
            for (std::size_t index = 0; index < 4; ++index)
            {
                if (!(*value)[index].is_number())
                {
                    context.error("schema.invalidType", at + "/" + std::to_string(index),
                                  "expected a number, found " + std::string(jsonTypeName((*value)[index])));
                    ok = false;
                }
            }
            return ok;
        }

        bool readStringArrayField(const Context &context, const json &object, const char *key,
                                  bool required = false)
        {
            const json *value = readArray(context, object, key, required);
            if (value == nullptr) { return false; }
            bool ok = true;
            for (std::size_t index = 0; index < value->size(); ++index)
            {
                if (!(*value)[index].is_string())
                {
                    context.error("schema.invalidType", context.field(key) + "/" + std::to_string(index),
                                  "expected a string, found " + std::string(jsonTypeName((*value)[index])));
                    ok = false;
                    continue;
                }
                if ((*value)[index].get<std::string>().empty())
                {
                    context.warning("schema.invalidValue", context.field(key) + "/" + std::to_string(index),
                                    "empty string entries are ignored");
                }
            }
            return ok;
        }


        bool readOptionalString(const Context &context, const json &object, const char *key,
                                bool allowEmpty = true)
        {
            std::string value;
            return readString(context, object, key, value, false, allowEmpty);
        }

        bool readOptionalBool(const Context &context, const json &object, const char *key)
        {
            bool value = false;
            return readBool(context, object, key, value, false);
        }

        bool checkContentRelativePath(const Context &context, const json &object, const char *key)
        {
            std::string value;
            if (!readString(context, object, key, value, false, true)) { return false; }
            if (value.empty()) { return true; }
            const std::string reason = validateSafeRelativePath(value);
            if (!reason.empty())
            {
                context.error("schema.invalidValue", context.field(key),
                              "\"" + value + "\" is not a safe content-relative path: " + reason);
                return false;
            }
            return true;
        }

        void readReferenceField(ValidationState &state, const Context &context, const json &object,
                                const char *key, Kind target, const std::string &file,
                                bool required = false)
        {
            std::string id;
            if (readString(context, object, key, id, required, !required))
            {
                state.addReference(target, id, file, context.field(key), std::string("field \"") + key + "\"");
            }
        }

        void readAnyReferenceField(ValidationState &state, const Context &context, const json &object,
                                   const char *key, std::vector<Kind> targets, const std::string &file)
        {
            std::string id;
            if (readString(context, object, key, id, false, true))
            {
                state.addAnyReference(std::move(targets), id, file, context.field(key),
                                      std::string("field \"") + key + "\"");
            }
        }

        void readTextureField(ValidationState &state, const Context &context, const json &object,
                              const char *key, const std::string &file)
        {
            std::string texture;
            if (readString(context, object, key, texture, false, true))
            {
                state.addTextureReference(texture, file, context.field(key));
            }
        }

        void validateBulletSpecV2(ValidationState &state, const std::string &file, const Context &context,
                                  const json &bullet)
        {
            if (!bullet.is_object())
            {
                reportNonObject(context, bullet, "a bullet spec");
                return;
            }
            readTextureField(state, context, bullet, "sprite", file);
            readColor(context, bullet, "color", false);
            double size = 0.0;
            readNumber(context, bullet, "size", size, false, 0.0, 10000.0);
            double hitbox = 0.0;
            readNumber(context, bullet, "hitbox", hitbox, false, 0.0, 10000.0);
            double grazeRadius = 0.0;
            readNumber(context, bullet, "grazeRadius", grazeRadius, false, 0.0, 10000.0);
            std::int64_t lifetime = 0;
            readInteger(context, bullet, "lifetime", lifetime, false, 0, 100000000);
            readReferenceField(state, context, bullet, "shapeId", Kind::BulletShape, file);
        }

        void validatePortraitV2(ValidationState &state, const std::string &file, const Context &context,
                                const json &portrait)
        {
            if (!portrait.is_object())
            {
                reportNonObject(context, portrait, "a portrait expression");
                return;
            }
            readOptionalString(context, portrait, "id");
            readLocalizedField(context, portrait, "label", false);
            readTextureField(state, context, portrait, "texture", file);
            if (const json *frames = readArray(context, portrait, "frames", false))
            {
                for (std::size_t index = 0; index < frames->size(); ++index)
                {
                    const json &frame = (*frames)[index];
                    const Context frameContext = context.child("frames").index(index);
                    if (!frame.is_object())
                    {
                        reportNonObject(frameContext, frame, "a portrait frame");
                        continue;
                    }
                    readTextureField(state, frameContext, frame, "texture", file);
                    std::int64_t duration = 0;
                    readInteger(frameContext, frame, "durationTicks", duration, false, 1, 100000);
                }
            }
            readOptionalBool(context, portrait, "loop");
            double scale = 0.0;
            readNumber(context, portrait, "scale", scale, false, 0.0, 1000.0);
            readOptionalVec2(context, portrait, "offset");
            double anchorX = 0.0;
            readNumber(context, portrait, "anchorX", anchorX, false);
            double anchorY = 0.0;
            readNumber(context, portrait, "anchorY", anchorY, false);
        }

        void validateBgLayerV2(ValidationState &state, const std::string &file, const Context &context,
                               const json &layer)
        {
            if (!layer.is_object())
            {
                reportNonObject(context, layer, "a background layer");
                return;
            }
            readTextureField(state, context, layer, "texture", file);
            readOptionalVec2(context, layer, "scroll");
            readOptionalBool(context, layer, "repeat");
            double alpha = 1.0;
            readNumber(context, layer, "alpha", alpha, false, 0.0, 1.0);
            readColor(context, layer, "tint", false);
            double scale = 0.0;
            readNumber(context, layer, "scale", scale, false, 0.0, 1000.0);
            readOptionalVec2(context, layer, "offset");
        }

        void validateCharacterV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            std::string role;
            readEnum(context, root, "role", {"player", "boss", "midboss", "enemy", "narrator", "extra"}, role,
                     false);
            readTextureField(state, context, root, "sprite", file);
            readTextureField(state, context, root, "focusSprite", file);
            double speed = 0.0;
            readNumber(context, root, "speed", speed, false, 0.0, 10000.0);
            double focusSpeed = 0.0;
            readNumber(context, root, "focusSpeed", focusSpeed, false, 0.0, 10000.0);
            double hitbox = 0.0;
            readNumber(context, root, "hitbox", hitbox, false, 0.0, 1000.0);
            std::int64_t lives = 0;
            readInteger(context, root, "lives", lives, false, 0, 99);
            std::int64_t bombs = 0;
            readInteger(context, root, "bombs", bombs, false, 0, 99);
            readReferenceField(state, context, root, "defaultFont", Kind::Font, file);
            readColor(context, root, "nameColor", false);
            if (const json *portraits = readArray(context, root, "portraits", false))
            {
                for (std::size_t index = 0; index < portraits->size(); ++index)
                {
                    validatePortraitV2(state, file, context.child("portraits").index(index),
                                       (*portraits)[index]);
                }
            }
        }

        void validateBackgroundV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            readColor(context, root, "topColor", false);
            readColor(context, root, "bottomColor", false);
            std::int64_t starCount = 0;
            readInteger(context, root, "starCount", starCount, false, 0, 1000000);
            double starSpeed = 0.0;
            readNumber(context, root, "starSpeed", starSpeed, false, 0.0, 10000.0);
            readColor(context, root, "starColor", false);
            if (const json *layers = readArray(context, root, "layers", false))
            {
                for (std::size_t index = 0; index < layers->size(); ++index)
                {
                    validateBgLayerV2(state, file, context.child("layers").index(index), (*layers)[index]);
                }
            }
        }

        void validateDialogueV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            if (const json *lines = readArray(context, root, "lines", true, 1))
            {
                for (std::size_t index = 0; index < lines->size(); ++index)
                {
                    const json &line = (*lines)[index];
                    const Context lineContext = context.child("lines").index(index);
                    if (!line.is_object())
                    {
                        reportNonObject(lineContext, line, "a dialogue line");
                        continue;
                    }
                    readOptionalString(lineContext, line, "speaker");
                    readTextureField(state, lineContext, line, "portrait", file);
                    std::string side;
                    readEnum(lineContext, line, "side", {"left", "right", "center"}, side, false);
                    readLocalizedField(lineContext, line, "text", false);
                    std::int64_t duration = 0;
                    readInteger(lineContext, line, "duration", duration, false, 0, 100000);
                    readReferenceField(state, lineContext, line, "fontId", Kind::Font, file);
                    readReferenceField(state, lineContext, line, "voiceId", Kind::Audio, file);
                    readOptionalString(lineContext, line, "expression");
                }
            }
        }

        void validateAudioV2(ValidationState &state, const std::string &file, const json &root)
        {
            (void) state;
            (void) file;
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "title", false);
            checkContentRelativePath(context, root, "path");
            std::string category;
            readEnum(context, root, "category", {"music", "sfx", "ambience", "voice"}, category, false);
            double volume = 1.0;
            readNumber(context, root, "volume", volume, false, 0.0, 1.0);
            readOptionalBool(context, root, "loop");
            double fadeIn = 0.0;
            readNumber(context, root, "fadeInTicks", fadeIn, false, 0.0, 100000.0);
            double fadeOut = 0.0;
            readNumber(context, root, "fadeOutTicks", fadeOut, false, 0.0, 100000.0);
            readStringArrayField(context, root, "styleTags", false);
            std::int64_t loopStartTick = 0;
            readInteger(context, root, "loopStartTick", loopStartTick, false, 0, 100000000);
            std::int64_t durationTicks = 0;
            readInteger(context, root, "durationTicks", durationTicks, false, 0, 100000000);
        }

        void validateFontV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            readOptionalString(context, root, "family");
            checkContentRelativePath(context, root, "file");
            double pixelSize = 0.0;
            readNumber(context, root, "pixelSize", pixelSize, false, 1.0, 4096.0);
            std::int64_t weight = 0;
            readInteger(context, root, "weight", weight, false, 1, 1000);
            readOptionalBool(context, root, "italic");
            readOptionalBool(context, root, "pixelArt");
            double lineHeight = 0.0;
            readNumber(context, root, "lineHeight", lineHeight, false, 0.0, 100.0);
            double letterSpacing = 0.0;
            readNumber(context, root, "letterSpacing", letterSpacing, false, -1000.0, 1000.0);
            readStringArrayField(context, root, "locales", false);
            readStringArrayField(context, root, "usages", false);
            readReferenceField(state, context, root, "fallbackId", Kind::Font, file);
        }

        void validateBulletShapeV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            std::string kind;
            readEnum(context, root, "kind",
                     {"texture", "circle", "ellipse", "polygon", "ring", "star", "capsule"}, kind, false);
            readTextureField(state, context, root, "texture", file);
            readColor(context, root, "color", false);
            double radius = 0.0;
            readNumber(context, root, "radius", radius, false, 0.0, 10000.0);
            double outline = 0.0;
            readNumber(context, root, "outline", outline, false, 0.0, 10000.0);
            readOptionalBool(context, root, "additive");
            std::int64_t sides = 0;
            readInteger(context, root, "sides", sides, false, 3, 1024);
            double innerRadius = 0.0;
            readNumber(context, root, "innerRadius", innerRadius, false, 0.0, 10000.0);
            if (const json *points = readArray(context, root, "points", false))
            {
                for (std::size_t index = 0; index < points->size(); ++index)
                {
                    if (!(*points)[index].is_array() || (*points)[index].size() != 2)
                    {
                        context.error("schema.invalidType", context.field("points") + "/" + std::to_string(index),
                                      "expected a 2-element [x, y] point");
                    }
                }
            }
            readOptionalString(context, root, "generatorExpression");
        }

        void validateBulletMotionV2(ValidationState &state, const std::string &file, const json &root)
        {
            (void) state;
            (void) file;
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            std::string kind;
            readEnum(context, root, "kind",
                     {"linear", "accelerate", "curve", "sinusoidal", "homing", "parametric"}, kind, false);
            for (const char *key: {
                     "speedExpression", "angleExpression", "accelExpression", "xExpression",
                     "yExpression", "sizeExpression", "latexSource"
                 }) { readOptionalString(context, root, key); }
            readStringArrayField(context, root, "variables", false);
        }

        void validateLaserV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            std::string kind;
            readEnum(context, root, "kind", {"straight", "rotating", "sweeping", "homing", "bent"}, kind,
                     false);
            double width = 0.0;
            readNumber(context, root, "width", width, false, 0.0, 100000.0);
            double length = 0.0;
            readNumber(context, root, "length", length, false, 0.0, 1000000.0);
            std::int64_t warmup = 0;
            readInteger(context, root, "warmupTicks", warmup, false, 0, 1000000);
            std::int64_t active = 0;
            readInteger(context, root, "activeTicks", active, false, 0, 1000000);
            std::int64_t cooldown = 0;
            readInteger(context, root, "cooldownTicks", cooldown, false, 0, 1000000);
            double rotateSpeed = 0.0;
            readNumber(context, root, "rotateSpeed", rotateSpeed, false, -1000.0, 1000.0);
            double lengthSpeed = 0.0;
            readNumber(context, root, "lengthSpeed", lengthSpeed, false, -100000.0, 100000.0);
            readOptionalBool(context, root, "hitboxEnabled");
            readOptionalBool(context, root, "grazeEnabled");
            readTextureField(state, context, root, "texture", file);
            readColor(context, root, "color", false);
            double warmupAlpha = 0.0;
            readNumber(context, root, "warmupAlpha", warmupAlpha, false, 0.0, 1.0);
            readReferenceField(state, context, root, "motionId", Kind::BulletMotion, file);
        }

        void validateAdvancedBulletV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            readReferenceField(state, context, root, "shapeId", Kind::BulletShape, file);
            readReferenceField(state, context, root, "motionId", Kind::BulletMotion, file);
            std::string aim;
            readEnum(context, root, "aim", {"none", "player", "player_lead", "fixed", "random"}, aim, false);
            double aimSpread = 0.0;
            readNumber(context, root, "aimSpread", aimSpread, false, 0.0, 36000.0);
            std::int64_t aimLeadTicks = 0;
            readInteger(context, root, "aimLeadTicks", aimLeadTicks, false, 0, 100000);
            std::int64_t count = 0;
            readInteger(context, root, "count", count, false, 1, 1000000);
            double spread = 0.0;
            readNumber(context, root, "spread", spread, false, 0.0, 36000.0);
            double speed = 0.0;
            readNumber(context, root, "speed", speed, false, 0.0, 10000.0);
            double accel = 0.0;
            readNumber(context, root, "accel", accel, false);
            double maxSpeed = 0.0;
            readNumber(context, root, "maxSpeed", maxSpeed, false, 0.0, 10000.0);
            double angularVelocity = 0.0;
            readNumber(context, root, "angularVelocity", angularVelocity, false);
            std::int64_t lifetime = 0;
            readInteger(context, root, "lifetime", lifetime, false, 0, 100000000);
            double hitbox = 0.0;
            readNumber(context, root, "hitbox", hitbox, false, 0.0, 10000.0);
            double grazeRadius = 0.0;
            readNumber(context, root, "grazeRadius", grazeRadius, false, 0.0, 10000.0);
            readReferenceField(state, context, root, "splitShapeId", Kind::BulletShape, file);
            std::int64_t splitAtTick = 0;
            readInteger(context, root, "splitAtTick", splitAtTick, false, 0, 100000000);
            std::int64_t splitCount = 0;
            readInteger(context, root, "splitCount", splitCount, false, 0, 1000000);
            double splitSpeed = 0.0;
            readNumber(context, root, "splitSpeed", splitSpeed, false, 0.0, 10000.0);
            double splitSpread = 0.0;
            readNumber(context, root, "splitSpread", splitSpread, false, 0.0, 36000.0);
        }

        void validateEmitterV2(ValidationState &state, const std::string &file, const Context &context,
                               const json &emitter, std::set<std::string> &emitterIds)
        {
            if (!emitter.is_object())
            {
                reportNonObject(context, emitter, "a danmaku emitter");
                return;
            }
            std::string emitterId;
            if (readString(context, emitter, "id", emitterId, false, false))
            {
                if (!emitterIds.insert(emitterId).second)
                {
                    context.error("schema.duplicateId", context.field("id"),
                                  "duplicate emitter id \"" + emitterId + "\" in this pattern");
                }
            }
            std::string type;
            readEnum(context, emitter, "type",
                     {"ring", "fan", "aimed", "random", "spiral", "burst", "laser"}, type, false);
            std::int64_t startTick = 0;
            readInteger(context, emitter, "startTick", startTick, false, 0, 100000000);
            std::int64_t duration = 0;
            readInteger(context, emitter, "duration", duration, false, 0, 100000000);
            std::int64_t interval = 0;
            readInteger(context, emitter, "interval", interval, false, 1, 100000);
            std::int64_t count = 0;
            readInteger(context, emitter, "count", count, false, 1, 1000000);
            double angle = 0.0;
            readNumber(context, emitter, "angle", angle, false);
            double spread = 0.0;
            readNumber(context, emitter, "spread", spread, false, 0.0, 36000.0);
            double speed = 0.0;
            readNumber(context, emitter, "speed", speed, false, 0.0, 10000.0);
            double speedJitter = 0.0;
            readNumber(context, emitter, "speedJitter", speedJitter, false, 0.0, 10000.0);
            double angleJitter = 0.0;
            readNumber(context, emitter, "angleJitter", angleJitter, false, 0.0, 36000.0);
            double accel = 0.0;
            readNumber(context, emitter, "accel", accel, false);
            double maxSpeed = 0.0;
            readNumber(context, emitter, "maxSpeed", maxSpeed, false, 0.0, 10000.0);
            double angularVelocity = 0.0;
            readNumber(context, emitter, "angularVelocity", angularVelocity, false);
            std::string aim;
            readEnum(context, emitter, "aim", {"none", "player", "player_lead", "fixed", "random"}, aim,
                     false);
            if (type == "aimed" && !aim.empty() && aim != "player" && aim != "player_lead")
            {
                context.error("schema.inconsistentAim", context.field("aim"),
                              "type \"aimed\" requires aim \"player\" or \"player_lead\"");
            }
            double spinPerWave = 0.0;
            readNumber(context, emitter, "spinPerWave", spinPerWave, false);
            double aimSpread = 0.0;
            readNumber(context, emitter, "aimSpread", aimSpread, false, 0.0, 36000.0);
            std::int64_t aimLeadTicks = 0;
            readInteger(context, emitter, "aimLeadTicks", aimLeadTicks, false, 0, 100000);
            readOptionalVec2(context, emitter, "origin");
            if (const json *bullet = readObject(context, emitter, "bullet", false))
            {
                validateBulletSpecV2(state, file, context.child("bullet"), *bullet);
            }
            readReferenceField(state, context, emitter, "shapeId", Kind::BulletShape, file);
            readReferenceField(state, context, emitter, "motionId", Kind::BulletMotion, file);
            readReferenceField(state, context, emitter, "laserId", Kind::Laser, file);
            readReferenceField(state, context, emitter, "advancedId", Kind::AdvancedBullet, file);
        }

        void validateDanmakuV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            readOptionalBool(context, root, "loop");
            if (const json *emitters = readArray(context, root, "emitters", true, 1))
            {
                std::set<std::string> emitterIds;
                for (std::size_t index = 0; index < emitters->size(); ++index)
                {
                    validateEmitterV2(state, file, context.child("emitters").index(index),
                                      (*emitters)[index], emitterIds);
                }
            }
        }

        void validateWaveV2(ValidationState &state, const std::string &file, const Context &eventContext,
                            const json &wave)
        {
            const Context context = eventContext.child("wave");
            if (!wave.is_object())
            {
                reportNonObject(context, wave, "a wave event's \"wave\" value");
                return;
            }
            readTextureField(state, context, wave, "sprite", file);
            readReferenceField(state, context, wave, "pattern", Kind::Danmaku, file);
            std::int64_t count = 0;
            readInteger(context, wave, "count", count, false, 1, 1000000);
            std::int64_t spawnInterval = 0;
            readInteger(context, wave, "spawnInterval", spawnInterval, false, 1, 100000);
            std::int64_t hp = 0;
            readInteger(context, wave, "hp", hp, false, 1, 100000000);
            std::string path;
            if (readEnum(context, wave, "path",
                         {"left_to_right", "right_to_left", "top_center", "sine_left", "sine_right", "custom"},
                         path, false)) { (void) path; }
            readOptionalVec2(context, wave, "start");
            readOptionalVec2(context, wave, "end");
            double speed = 0.0;
            readNumber(context, wave, "speed", speed, false, 0.0, 10000.0);
            readOptionalString(context, wave, "dropItem");
            readReferenceField(state, context, wave, "music", Kind::Audio, file);
            readReferenceField(state, context, wave, "sfx", Kind::Audio, file);
        }

        void validateBossV2(ValidationState &state, const std::string &file, const Context &eventContext,
                            const json &boss)
        {
            const Context context = eventContext.child("boss");
            if (!boss.is_object())
            {
                reportNonObject(context, boss, "a boss event's \"boss\" value");
                return;
            }
            readReferenceField(state, context, boss, "characterId", Kind::Character, file);
            readTextureField(state, context, boss, "sprite", file);
            readLocalizedField(context, boss, "name", false);
            std::int64_t hp = 0;
            readInteger(context, boss, "hp", hp, false, 1, 100000000);
            readReferenceField(state, context, boss, "dialogue", Kind::Dialogue, file);
            readOptionalVec2(context, boss, "enter");
            readReferenceField(state, context, boss, "music", Kind::Audio, file);
            readOptionalString(context, boss, "bgmStyle");
            if (const json *phases = readArray(context, boss, "phases", false))
            {
                for (std::size_t index = 0; index < phases->size(); ++index)
                {
                    const json &phase = (*phases)[index];
                    const Context phaseContext = context.child("phases").index(index);
                    if (!phase.is_object())
                    {
                        reportNonObject(phaseContext, phase, "a boss phase");
                        continue;
                    }
                    std::int64_t phaseHp = 0;
                    readInteger(phaseContext, phase, "hp", phaseHp, false, 1, 100000000);
                    std::int64_t duration = 0;
                    readInteger(phaseContext, phase, "duration", duration, false, 1, 100000000);
                    readReferenceField(state, phaseContext, phase, "pattern", Kind::Danmaku, file);
                    readReferenceField(state, phaseContext, phase, "spellCard", Kind::SpellCard, file);
                    readLocalizedField(phaseContext, phase, "label", false);
                }
            }
        }

        void validateStageV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            readReferenceField(state, context, root, "background", Kind::Background, file);
            readReferenceField(state, context, root, "music", Kind::Audio, file);
            readReferenceField(state, context, root, "bossMusic", Kind::Audio, file);
            readOptionalString(context, root, "bgmStyle");
            std::int64_t length = 0;
            readInteger(context, root, "length", length, false, 1, 100000000);
            readOptionalVec2(context, root, "playerSpawn");
            readOptionalString(context, root, "storyScene");
            readOptionalString(context, root, "endingId");

            if (const json *events = readArray(context, root, "events", true))
            {
                if (events->empty())
                {
                    context.warning("schema.emptyArray", context.field("events"), "stage has no events");
                }
                std::int64_t previousTick = 0;
                bool hasClearEvent = false;
                for (std::size_t index = 0; index < events->size(); ++index)
                {
                    const json &event = (*events)[index];
                    const Context eventContext = context.child("events").index(index);
                    if (!event.is_object())
                    {
                        reportNonObject(eventContext, event, "a stage event");
                        continue;
                    }
                    std::int64_t tick = 0;
                    if (readInteger(eventContext, event, "tick", tick, true, 0, 100000000))
                    {
                        if (tick < previousTick)
                        {
                            eventContext.warning("content.eventOrder", eventContext.field("tick"),
                                                 "event tick " + std::to_string(tick) +
                                                 " is earlier than the previous event tick " +
                                                 std::to_string(previousTick));
                        }
                        if (length > 0 && tick > length)
                        {
                            eventContext.warning("content.eventBeyondLength", eventContext.field("tick"),
                                                 "event tick " + std::to_string(tick) +
                                                 " is beyond the stage length " + std::to_string(length));
                        }
                        previousTick = tick;
                    }
                    std::string type;
                    if (!readEnum(eventContext, event, "type",
                                  {"wave", "dialogue", "boss", "clear", "music", "effect", "spellcard", "wait"},
                                  type, true)) { continue; }
                    if (type == "wave")
                    {
                        if (const json *wave =
                                readObject(eventContext, event, "wave", true))
                        {
                            validateWaveV2(state, file, eventContext, *wave);
                        }
                    } else if (type == "dialogue")
                    {
                        readReferenceField(state, eventContext, event, "dialogue", Kind::Dialogue, file, true);
                    } else if (type == "boss")
                    {
                        if (const json *boss =
                                readObject(eventContext, event, "boss", true))
                        {
                            validateBossV2(state, file, eventContext, *boss);
                        }
                    } else if (type == "music")
                    {
                        readReferenceField(state, eventContext, event, "music", Kind::Audio, file, true);
                    } else if (type == "spellcard")
                    {
                        readReferenceField(state, eventContext, event, "spellCard", Kind::SpellCard, file,
                                           true);
                    } else if (type == "wait")
                    {
                        std::int64_t duration = 0;
                        readInteger(eventContext, event, "duration", duration, false, 0, 100000000);
                    } else
                    {
                        readOptionalString(eventContext, event, "effect");
                        if (type == "clear") { hasClearEvent = true; }
                    }
                }
                if (!hasClearEvent)
                {
                    context.warning("content.missingClearEvent", context.field("events"),
                                    "stage has no \"clear\" event; nothing ends the stage");
                }
            }
        }

        void validateUiElementV2(ValidationState &state, const std::string &file, const Context &context,
                                 const json &element)
        {
            if (!element.is_object())
            {
                reportNonObject(context, element, "a UI element");
                return;
            }
            readOptionalString(context, element, "id");
            readOptionalString(context, element, "name");
            std::string kind;
            readEnum(context, element, "kind",
                     {"label", "button", "image", "bar", "panel", "spacer"}, kind, false);
            readLocalizedField(context, element, "text", false);
            readTextureField(state, context, element, "texture", file);
            readRectField(context, element, "rect", false);
            double rotation = 0.0;
            readNumber(context, element, "rotation", rotation, false, -100000.0, 100000.0);
            readColor(context, element, "color", false);
            readColor(context, element, "textColor", false);
            readReferenceField(state, context, element, "fontId", Kind::Font, file);
            double fontSize = 0.0;
            readNumber(context, element, "fontSize", fontSize, false, 0.0, 4096.0);
            std::int64_t zOrder = 0;
            readInteger(context, element, "zOrder", zOrder, false, -100000, 100000);
            readOptionalBool(context, element, "visible");
            std::string action;
            readEnum(context, element, "action",
                     {
                         "none", "start_game", "continue", "resume", "restart", "quit", "goto_screen",
                         "show_story", "open_settings", "back"
                     },
                     action, false);
            readAnyReferenceField(state, context, element, "actionTarget", {Kind::Screen, Kind::Story}, file);
            readOptionalString(context, element, "visibleFlag");
            double value = 0.0;
            readNumber(context, element, "value", value, false, 0.0, 1.0);
            readColor(context, element, "barColor", false);
        }

        void validateScreenV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "title", false);
            std::string kind;
            readEnum(context, root, "kind",
                     {
                         "splash", "title", "main_menu", "stage_select", "hud", "pause", "game_over", "story",
                         "ending", "custom"
                     },
                     kind, false);
            readReferenceField(state, context, root, "background", Kind::Background, file);
            readReferenceField(state, context, root, "music", Kind::Audio, file);
            readReferenceField(state, context, root, "ambience", Kind::Audio, file);
            if (const json *elements = readArray(context, root, "elements", false))
            {
                for (std::size_t index = 0; index < elements->size(); ++index)
                {
                    validateUiElementV2(state, file, context.child("elements").index(index),
                                        (*elements)[index]);
                }
            }
            std::int64_t autoAdvanceTicks = 0;
            readInteger(context, root, "autoAdvanceTicks", autoAdvanceTicks, false, 0, 100000000);
            readReferenceField(state, context, root, "nextScreen", Kind::Screen, file);
            readOptionalString(context, root, "skipAction");
            double fadeIn = 0.0;
            readNumber(context, root, "fadeInTicks", fadeIn, false, 0.0, 100000.0);
            double fadeOut = 0.0;
            readNumber(context, root, "fadeOutTicks", fadeOut, false, 0.0, 100000.0);
            readOptionalBool(context, root, "drawGameWorld");
        }

        void validateStoryV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "title", false);
            readOptionalString(context, root, "startScene");

            std::set<std::string> sceneIds;
            if (const json *scenes = readArray(context, root, "scenes", true, 1))
            {
                for (std::size_t index = 0; index < scenes->size(); ++index)
                {
                    const json &scene = (*scenes)[index];
                    const Context sceneContext = context.child("scenes").index(index);
                    if (!scene.is_object())
                    {
                        reportNonObject(sceneContext, scene, "a story scene");
                        continue;
                    }
                    std::string sceneId;
                    if (readString(sceneContext, scene, "id", sceneId, false, false)) { sceneIds.insert(sceneId); }
                }
                for (std::size_t index = 0; index < scenes->size(); ++index)
                {
                    const json &scene = (*scenes)[index];
                    const Context sceneContext = context.child("scenes").index(index);
                    if (!scene.is_object()) { continue; }
                    std::string sceneId;
                    readString(sceneContext, scene, "id", sceneId, false, false);
                    readLocalizedField(sceneContext, scene, "name", false);
                    readReferenceField(state, sceneContext, scene, "backgroundId", Kind::Background, file);
                    readReferenceField(state, sceneContext, scene, "musicId", Kind::Audio, file);
                    const json *nodes = readArray(sceneContext, scene, "nodes", false);
                    if (nodes == nullptr) { continue; }
                    for (std::size_t nodeIndex = 0; nodeIndex < nodes->size(); ++nodeIndex)
                    {
                        const json &node = (*nodes)[nodeIndex];
                        const Context nodeContext = sceneContext.child("nodes").index(nodeIndex);
                        if (!node.is_object())
                        {
                            reportNonObject(nodeContext, node, "a story node");
                            continue;
                        }
                        std::string nodeKind;
                        readEnum(nodeContext, node, "kind",
                                 {
                                     "line", "choice", "jump", "end", "ending", "music_change",
                                     "background_change", "effect", "wait"
                                 },
                                 nodeKind, false);
                        readReferenceField(state, nodeContext, node, "speakerId", Kind::Character, file);
                        readOptionalString(nodeContext, node, "expression");
                        readLocalizedField(nodeContext, node, "text", false);
                        readReferenceField(state, nodeContext, node, "fontId", Kind::Font, file);
                        std::int64_t autoAdvance = 0;
                        readInteger(nodeContext, node, "autoAdvanceTicks", autoAdvance, false, 0, 100000000);
                        readReferenceField(state, nodeContext, node, "voiceId", Kind::Audio, file);
                        readReferenceField(state, nodeContext, node, "backgroundId", Kind::Background, file);
                        readReferenceField(state, nodeContext, node, "musicId", Kind::Audio, file);
                        readOptionalString(nodeContext, node, "effectId");
                        std::string targetScene;
                        if (readString(nodeContext, node, "targetScene", targetScene, false, true) &&
                            !targetScene.empty() && sceneIds.count(targetScene) == 0)
                        {
                            nodeContext.error("content.missingReference", nodeContext.field("targetScene"),
                                              "targetScene \"" + targetScene +
                                              "\" does not name a scene in this story");
                        }
                        readOptionalString(nodeContext, node, "endingId");
                        std::int64_t waitTicks = 0;
                        readInteger(nodeContext, node, "waitTicks", waitTicks, false, 0, 100000000);
                        if (const json *choices = readArray(nodeContext, node, "choices", false))
                        {
                            for (std::size_t choiceIndex = 0; choiceIndex < choices->size(); ++choiceIndex)
                            {
                                const json &choice = (*choices)[choiceIndex];
                                const Context choiceContext = nodeContext.child("choices").index(choiceIndex);
                                if (!choice.is_object())
                                {
                                    reportNonObject(choiceContext, choice, "a story choice");
                                    continue;
                                }
                                readLocalizedField(choiceContext, choice, "text", false);
                                std::string choiceTarget;
                                if (readString(choiceContext, choice, "targetScene", choiceTarget, false, true) &&
                                    !choiceTarget.empty() && sceneIds.count(choiceTarget) == 0)
                                {
                                    choiceContext.error("content.missingReference",
                                                        choiceContext.field("targetScene"),
                                                        "targetScene \"" + choiceTarget +
                                                        "\" does not name a scene in this story");
                                }
                                readOptionalString(choiceContext, choice, "setFlag");
                                readOptionalString(choiceContext, choice, "requireFlag");
                            }
                        }
                    }
                }
            }

            if (const json *endings = readArray(context, root, "endings", false))
            {
                for (std::size_t index = 0; index < endings->size(); ++index)
                {
                    const json &ending = (*endings)[index];
                    const Context endingContext = context.child("endings").index(index);
                    if (!ending.is_object())
                    {
                        reportNonObject(endingContext, ending, "a story ending");
                        continue;
                    }
                    readOptionalString(endingContext, ending, "id");
                }
                for (std::size_t index = 0; index < endings->size(); ++index)
                {
                    const json &ending = (*endings)[index];
                    const Context endingContext = context.child("endings").index(index);
                    if (!ending.is_object()) { continue; }
                    readLocalizedField(endingContext, ending, "title", false);
                    readLocalizedField(endingContext, ending, "description", false);
                    readOptionalString(endingContext, ending, "condition");
                    std::string sceneId;
                    if (readString(endingContext, ending, "sceneId", sceneId, false, true) && !sceneId.empty() &&
                        sceneIds.count(sceneId) == 0)
                    {
                        endingContext.error("content.missingReference", endingContext.field("sceneId"),
                                            "sceneId \"" + sceneId + "\" does not name a scene in this story");
                    }
                    readReferenceField(state, endingContext, ending, "screenId", Kind::Screen, file);
                    readReferenceField(state, endingContext, ending, "musicId", Kind::Audio, file);
                    readReferenceField(state, endingContext, ending, "backgroundId", Kind::Background, file);
                    readTextureField(state, endingContext, ending, "imageTexture", file);
                    readOptionalBool(endingContext, ending, "trueEnding");
                    std::int64_t sortOrder = 0;
                    readInteger(endingContext, ending, "sortOrder", sortOrder, false, -1000000, 1000000);
                }
            }
        }

        void validateSpellCardV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "name", false);
            readLocalizedField(context, root, "owner", false);
            readReferenceField(state, context, root, "characterId", Kind::Character, file);
            readReferenceField(state, context, root, "patternId", Kind::Danmaku, file);
            std::int64_t durationTicks = 0;
            readInteger(context, root, "durationTicks", durationTicks, false, 1, 100000000);
            std::int64_t hp = 0;
            readInteger(context, root, "hp", hp, false, 1, 100000000);
            std::int64_t bonus = 0;
            readInteger(context, root, "bonus", bonus, false, 0, 100000000);
            readOptionalBool(context, root, "timeOut");
            readTextureField(state, context, root, "backgroundTexture", file);
            readColor(context, root, "backgroundTint", false);
            readOptionalString(context, root, "portraitExpression");
            std::string effectKind;
            readEnum(context, root, "effectKind",
                     {"none", "flash", "shake", "tint", "slowdown", "overlay", "combined"}, effectKind,
                     false);
            double flashStrength = 0.0;
            readNumber(context, root, "flashStrength", flashStrength, false, 0.0, 100.0);
            std::int64_t flashTicks = 0;
            readInteger(context, root, "flashTicks", flashTicks, false, 0, 100000);
            double shakeStrength = 0.0;
            readNumber(context, root, "shakeStrength", shakeStrength, false, 0.0, 10000.0);
            std::int64_t shakeTicks = 0;
            readInteger(context, root, "shakeTicks", shakeTicks, false, 0, 100000);
            readColor(context, root, "tint", false);
            double tintAlpha = 0.0;
            readNumber(context, root, "tintAlpha", tintAlpha, false, 0.0, 1.0);
            std::int64_t slowdownTicks = 0;
            readInteger(context, root, "slowdownTicks", slowdownTicks, false, 0, 100000);
            readTextureField(state, context, root, "overlayTexture", file);
            readReferenceField(state, context, root, "startSfx", Kind::Audio, file);
            readReferenceField(state, context, root, "declareVoice", Kind::Audio, file);
            readOptionalString(context, root, "bgmStyle");
        }

        bool isKnownLayoutPresetId(const std::string &preset)
        {
            return preset == "full_canvas" || preset == "touhou_classic" || preset == "touhou_wide" ||
                   preset == "pc98_classic" || preset == "custom";
        }

        // One {x, y, width, height} object of a GameScreenLayout.  The engine clamps
        // negative sizes, but authored values are validated so editors catch mistakes.
        void validateScreenLayoutRectV2(const Context &context, const json &layout, const char *key)
        {
            const json *value = readObject(context, layout, key, false);
            if (value == nullptr) { return; }
            const Context rectContext = context.child(key);
            std::int64_t number = 0;
            readInteger(rectContext, *value, "x", number, false, -8192, 8192);
            readInteger(rectContext, *value, "y", number, false, -8192, 8192);
            readInteger(rectContext, *value, "width", number, false, 0, 8192);
            readInteger(rectContext, *value, "height", number, false, 0, 8192);
        }

        // GameConfig "layout" (UPGRADE_SPEC §2).  Missing layout is accepted: legacy
        // documents fall back to the engine's full_canvas defaults.  Unknown presets
        // are warnings so content authored for newer builds keeps validating.
        void validateScreenLayoutV2(ValidationState &state, const std::string &file, const Context &parent,
                                    const json &layout)
        {
            const Context context = parent.child("layout");
            if (!layout.is_object())
            {
                reportNonObject(context, layout, "the game screen layout");
                return;
            }
            std::string preset;
            if (readString(context, layout, "preset", preset, false, true) && !preset.empty() &&
                !isKnownLayoutPresetId(preset))
            {
                context.warning("schema.unknownEnumValue", context.field("preset"),
                                "layout preset \"" + preset +
                                "\" is not one of full_canvas, touhou_classic, touhou_wide, "
                                "pc98_classic, custom; the runtime treats it as a custom layout");
            }
            validateScreenLayoutRectV2(context, layout, "playfield");
            validateScreenLayoutRectV2(context, layout, "sidebar");
            readOptionalBool(context, layout, "sidebarVisible");
            readColor(context, layout, "sidebarColor", false);
            readTextureField(state, context, layout, "sidebarTexture", file);
            readLocalizedField(context, layout, "sidebarTitle", false);
            readReferenceField(state, context, layout, "hudOverlayScreen", Kind::Screen, file);
            readOptionalBool(context, layout, "drawSidebarHud");
            readOptionalBool(context, layout, "showFrameBorder");
        }

        void validateGameConfigV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "title", false);
            std::int64_t logicalWidth = 0;
            readInteger(context, root, "logicalWidth", logicalWidth, false, 1, 16384);
            std::int64_t logicalHeight = 0;
            readInteger(context, root, "logicalHeight", logicalHeight, false, 1, 16384);
            std::string resolutionMode;
            readEnum(context, root, "resolutionMode", {"letterbox", "stretch", "integer_scale"},
                     resolutionMode, false);
            if (const json *presets = readArray(context, root, "resolutionPresets", false))
            {
                for (std::size_t index = 0; index < presets->size(); ++index)
                {
                    const json &preset = (*presets)[index];
                    const Context presetContext = context.child("resolutionPresets").index(index);
                    if (!preset.is_object())
                    {
                        reportNonObject(presetContext, preset, "a resolution preset");
                        continue;
                    }
                    readLocalizedField(presetContext, preset, "label", false);
                    std::int64_t width = 0;
                    readInteger(presetContext, preset, "width", width, false, 1, 16384);
                    std::int64_t height = 0;
                    readInteger(presetContext, preset, "height", height, false, 1, 16384);
                    readOptionalBool(presetContext, preset, "simulateHighDpi");
                }
            }
            readOptionalBool(context, root, "vsync");
            std::int64_t frameRateLimit = 0;
            readInteger(context, root, "frameRateLimit", frameRateLimit, false, 0, 10000);
            readOptionalBool(context, root, "integerScaling");
            for (const char *key: {"masterVolume", "musicVolume", "sfxVolume", "voiceVolume"})
            {
                double value = 1.0;
                readNumber(context, root, key, value, false, 0.0, 1.0);
            }
            readOptionalBool(context, root, "bgmCrossFade");
            std::int64_t bgmFadeTicks = 0;
            readInteger(context, root, "bgmFadeTicks", bgmFadeTicks, false, 0, 100000);
            if (const json *rules = readArray(context, root, "bgmStyles", false))
            {
                for (std::size_t index = 0; index < rules->size(); ++index)
                {
                    const json &rule = (*rules)[index];
                    const Context ruleContext = context.child("bgmStyles").index(index);
                    if (!rule.is_object())
                    {
                        reportNonObject(ruleContext, rule, "a BGM style rule");
                        continue;
                    }
                    readOptionalString(ruleContext, rule, "style");
                    readReferenceField(state, ruleContext, rule, "trackId", Kind::Audio, file);
                    std::int64_t fadeTicks = 0;
                    readInteger(ruleContext, rule, "fadeTicks", fadeTicks, false, 0, 100000);
                    std::int64_t priority = 0;
                    readInteger(ruleContext, rule, "priority", priority, false, -100000, 100000);
                    readOptionalString(ruleContext, rule, "requireFlag");
                }
            }
            if (const json *bindings = readArray(context, root, "keyBindings", false))
            {
                for (std::size_t index = 0; index < bindings->size(); ++index)
                {
                    const json &binding = (*bindings)[index];
                    const Context bindingContext = context.child("keyBindings").index(index);
                    if (!binding.is_object())
                    {
                        reportNonObject(bindingContext, binding, "a key binding");
                        continue;
                    }
                    readOptionalString(bindingContext, binding, "action");
                    std::int64_t primary = 0;
                    readInteger(bindingContext, binding, "primary", primary, false, 0, 1000000);
                    std::int64_t secondary = 0;
                    readInteger(bindingContext, binding, "secondary", secondary, false, 0, 1000000);
                }
            }
            readOptionalBool(context, root, "allowPlayerRebinding");
            std::int64_t arrowKeyMode = 0;
            readInteger(context, root, "arrowKeyMode", arrowKeyMode, false, 0, 10);
            std::int64_t startingLives = 0;
            readInteger(context, root, "startingLives", startingLives, false, 0, 99);
            std::int64_t startingBombs = 0;
            readInteger(context, root, "startingBombs", startingBombs, false, 0, 99);
            std::string difficulty;
            readEnum(context, root, "defaultDifficulty", {"Easy", "Normal", "Hard", "Lunatic"}, difficulty,
                     false);
            readOptionalBool(context, root, "showHitbox");
            double hitboxVisualScale = 0.0;
            readNumber(context, root, "hitboxVisualScale", hitboxVisualScale, false, 0.0, 100.0);
            std::int64_t continueCount = 0;
            readInteger(context, root, "continueCount", continueCount, false, 0, 1000);
            readReferenceField(state, context, root, "splashScreen", Kind::Screen, file);
            readReferenceField(state, context, root, "titleScreen", Kind::Screen, file);
            readReferenceField(state, context, root, "story", Kind::Story, file);
            readReferenceField(state, context, root, "startupStage", Kind::Stage, file);
            readReferenceField(state, context, root, "endingScreen", Kind::Screen, file);
            readReferenceField(state, context, root, "defaultFont", Kind::Font, file);
            if (const json *layout = readObject(context, root, "layout", false))
            {
                validateScreenLayoutV2(state, file, context, *layout);
            }
        }

        void validateGameV2(ValidationState &state, const std::string &file, const json &root)
        {
            const Context context{&state, file, ""};
            readLocalizedField(context, root, "title", false);
            std::int64_t logicalWidth = 0;
            readInteger(context, root, "logicalWidth", logicalWidth, false, 1, 16384);
            std::int64_t logicalHeight = 0;
            readInteger(context, root, "logicalHeight", logicalHeight, false, 1, 16384);
            std::int64_t tickRate = 0;
            readInteger(context, root, "tickRate", tickRate, false, 1, 1000);
            readOptionalString(context, root, "defaultLocale");
            readStringArrayField(context, root, "locales", false);
            readReferenceField(state, context, root, "splashScreen", Kind::Screen, file);
            readReferenceField(state, context, root, "titleScreen", Kind::Screen, file);
            readReferenceField(state, context, root, "story", Kind::Story, file);
            readReferenceField(state, context, root, "startupStage", Kind::Stage, file);
            readReferenceField(state, context, root, "gameConfig", Kind::GameConfig, file);

            const auto readReferenceList = [&](const char *key, Kind target, const char *label)
            {
                const json *array = readArray(context, root, key, false);
                if (array == nullptr) { return; }
                std::set<std::string> seen;
                for (std::size_t index = 0; index < array->size(); ++index)
                {
                    const json &element = (*array)[index];
                    const std::string at = context.field(key) + "/" + std::to_string(index);
                    if (!element.is_string())
                    {
                        context.error("schema.invalidType", at,
                                      std::string("expected a ") + label + " id string, found " +
                                      jsonTypeName(element));
                        continue;
                    }
                    const std::string id = element.get<std::string>();
                    if (id.empty())
                    {
                        context.error("schema.invalidValue", at, std::string(label) + " id must not be empty");
                        continue;
                    }
                    if (!seen.insert(id).second)
                    {
                        context.warning("content.duplicateReference", at,
                                        "duplicate " + std::string(label) + " reference \"" + id + "\"");
                        continue;
                    }
                    state.addReference(target, id, file, at, std::string("game.") + key);
                }
            };
            readReferenceList("characters", Kind::Character, "character");
            readReferenceList("stages", Kind::Stage, "stage");
        }

        void validateProjectManifestV2(ValidationState &state, const std::string &file, const json &root)
        {
            (void) state;
            const Context context{&state, file, ""};
            std::int64_t formatVersion = 0;
            if (readInteger(context, root, "formatVersion", formatVersion, true) && formatVersion != 1)
            {
                context.error("schema.formatVersion", "/formatVersion",
                              "unsupported project manifest formatVersion " + std::to_string(formatVersion) +
                              " (expected 1)");
            }
            std::string projectId;
            if (readString(context, root, "projectId", projectId, true, false))
            {
                if (projectId.size() > 128)
                {
                    context.warning("schema.idLength", "/projectId", "projectId is longer than 128 bytes");
                }
            }
            readLocalizedField(context, root, "name", false);
            readOptionalString(context, root, "engineVersion");
            for (const char *key: {
                     "contentRoot", "sourceRoot", "buildRoot", "cacheRoot", "enginePath",
                     "defaultLocale", "gameManifest", "buildPreset"
                 }) { readOptionalString(context, root, key); }
            readOptionalBool(context, root, "vendoredEngine");
            readStringArrayField(context, root, "locales", false);
        }

        // ---------------------------------------------------------------------------
        // Reference resolution
        // ---------------------------------------------------------------------------

        void resolveReferences(ValidationState &state)
        {
            for (const PendingReference &reference: state.references)
            {
                bool found = false;
                std::string searched;
                for (const Kind target: reference.targets)
                {
                    const auto kindIt = state.ids.find(target);
                    if (kindIt != state.ids.end() && kindIt->second.count(reference.id) != 0)
                    {
                        found = true;
                        state.referenced[target].insert(reference.id);
                    }
                    if (!searched.empty()) { searched += " or "; }
                    searched += categoryDirectory(target);
                }
                if (!found)
                {
                    const Kind primary = reference.targets.empty() ? Kind::Unknown : reference.targets.front();
                    state.add(Severity::Error, "content.missingReference", reference.file, reference.pointer,
                              reference.context + " references " + kindNoun(primary) + " \"" + reference.id +
                              "\" which does not exist in " + searched + "/");
                }
            }
        }

        void resolveOrphans(ValidationState &state)
        {
            if (!state.options->checkOrphanFiles) { return; }
            for (const DocRecord &doc: state.docs)
            {
                if (doc.kind == Kind::Game || doc.kind == Kind::Screen || doc.kind == Kind::Project ||
                    doc.id.empty()) { continue; }
                if (state.referenced[doc.kind].count(doc.id) == 0)
                {
                    state.add(Severity::Warning, "content.unreferencedFile", doc.file, "/id",
                              std::string("nothing references ") + kindNoun(doc.kind) + " \"" + doc.id +
                              "\"; it may be dead content");
                }
            }
        }

        void resolveTextureReferences(ValidationState &state, const std::filesystem::path &contentRoot)
        {
            if (!state.options->checkTextureReferences || state.textureReferences.empty()) { return; }
            const std::filesystem::path texturesDirectory = contentRoot / "textures";
            std::error_code error;
            if (!std::filesystem::is_directory(texturesDirectory, error)) { return; }
            std::set<std::string> available;
            std::filesystem::directory_iterator iterator(texturesDirectory, error);
            if (error) { return; }
            const std::filesystem::directory_iterator end;
            while (iterator != end)
            {
                std::error_code entryError;
                if (iterator->is_regular_file(entryError) &&
                    isImageExtension(iterator->path().extension().string()))
                {
                    available.insert(toGenericString(iterator->path().stem()));
                }
                iterator.increment(error);
                if (error) { return; }
            }
            if (available.empty())
            {
                return; // Art has not been authored yet; do not penalize content-only projects.
            }
            for (const TextureReference &reference: state.textureReferences)
            {
                if (available.count(reference.name) == 0)
                {
                    state.add(Severity::Warning, "content.missingTexture", reference.file, reference.pointer,
                              "texture \"" + reference.name + "\" is not present in textures/");
                }
            }
        }

        // ---------------------------------------------------------------------------
        // Loading documents
        // ---------------------------------------------------------------------------

        bool loadAndValidateDocument(ValidationState &state,
                                     const std::filesystem::path &path,
                                     const std::string &display,
                                     Kind expectedKind,
                                     const std::string &stem,
                                     bool fromContentRoot)
        {
            ++state.report->filesChecked;
            std::vector<std::uint8_t> bytes;
            try { bytes = readFileBytes(path); } catch (const Error &error)
            {
                state.add(Severity::Error, "io.readFailed", display, "", error.what());
                return false;
            }

            std::size_t contentOffset = 0;
            if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
            {
                contentOffset = 3; // Tolerate a UTF-8 BOM.
            }
            std::string text;
            if (bytes.size() > contentOffset)
            {
                text.assign(reinterpret_cast<const char *>(bytes.data() + contentOffset), bytes.size() - contentOffset);
            }
            if (!isValidUtf8(text))
            {
                state.add(Severity::Error, "content.invalidUtf8", display, "", "document is not valid UTF-8");
                return false;
            }

            json root;
            try { root = json::parse(text); } catch (const json::parse_error &error)
            {
                state.add(Severity::Error, "json.parseError", display, "",
                          std::string("invalid JSON: ") + error.what());
                return false;
            }
            if (!root.is_object())
            {
                state.add(Severity::Error, "json.rootNotObject", display, "",
                          "top-level JSON value must be an object, found " + std::string(jsonTypeName(root)));
                return false;
            }

            Kind kind = expectedKind == Kind::Unknown ? inferKindFromJson(root) : expectedKind;
            if (kind == Kind::Unknown)
            {
                state.add(Severity::Error, "content.unknownFileKind", display, "",
                          "cannot determine the document kind from its path or contents");
                return false;
            }

            if (kind == Kind::Project)
            {
                validateProjectManifestV2(state, display, root);
                state.docs.push_back(DocRecord{kind, std::string(), display, stem});
                return true;
            }

            int formatVersion = 1;
            const std::string id = validateCommon(state, display, root, &formatVersion);
            const bool v2 = formatVersion >= 2;
            const auto requireV2 = [&](Kind documentKind)
            {
                if (v2) { return true; }
                state.add(Severity::Error, "schema.formatVersion", display, "/formatVersion",
                          std::string(kindNoun(documentKind)) +
                          " documents require \"formatVersion\": 2 (this file uses " +
                          std::to_string(formatVersion) + ")");
                return false;
            };
            switch (kind)
            {
                case Kind::Game:
                    if (v2) { validateGameV2(state, display, root); } else { validateGame(state, display, root); }
                    state.gameLoaded = state.gameLoaded || fromContentRoot;
                    break;
                case Kind::Character:
                    if (v2) { validateCharacterV2(state, display, root); } else
                    {
                        validateCharacter(state, display, root);
                    }
                    break;
                case Kind::Background:
                    if (v2) { validateBackgroundV2(state, display, root); } else
                    {
                        validateBackground(state, display, root);
                    }
                    break;
                case Kind::Dialogue:
                    if (v2) { validateDialogueV2(state, display, root); } else
                    {
                        validateDialogue(state, display, root);
                    }
                    break;
                case Kind::Danmaku:
                    if (v2) { validateDanmakuV2(state, display, root); } else { validateDanmaku(state, display, root); }
                    break;
                case Kind::Stage:
                    if (v2) { validateStageV2(state, display, root); } else { validateStage(state, display, root); }
                    break;
                case Kind::Screen:
                    if (requireV2(Kind::Screen)) { validateScreenV2(state, display, root); }
                    break;
                case Kind::Story:
                    if (requireV2(Kind::Story)) { validateStoryV2(state, display, root); }
                    break;
                case Kind::Font:
                    if (requireV2(Kind::Font)) { validateFontV2(state, display, root); }
                    break;
                case Kind::Audio:
                    if (requireV2(Kind::Audio)) { validateAudioV2(state, display, root); }
                    break;
                case Kind::BulletShape:
                    if (requireV2(Kind::BulletShape)) { validateBulletShapeV2(state, display, root); }
                    break;
                case Kind::BulletMotion:
                    if (requireV2(Kind::BulletMotion)) { validateBulletMotionV2(state, display, root); }
                    break;
                case Kind::Laser:
                    if (requireV2(Kind::Laser)) { validateLaserV2(state, display, root); }
                    break;
                case Kind::AdvancedBullet:
                    if (requireV2(Kind::AdvancedBullet)) { validateAdvancedBulletV2(state, display, root); }
                    break;
                case Kind::SpellCard:
                    if (requireV2(Kind::SpellCard)) { validateSpellCardV2(state, display, root); }
                    break;
                case Kind::GameConfig:
                    if (requireV2(Kind::GameConfig)) { validateGameConfigV2(state, display, root); }
                    break;
                case Kind::Project:
                case Kind::Unknown:
                    break;
            }

            if (!id.empty())
            {
                auto &firstFileByKind = state.firstFileForId[kind];
                const auto first = firstFileByKind.find(id);
                if (first != firstFileByKind.end())
                {
                    if (fromContentRoot)
                    {
                        state.add(Severity::Error, "content.duplicateId", display, "/id",
                                  "duplicate " + std::string(kindNoun(kind)) + " id \"" + id + "\"; first defined in " +
                                  first->second);
                    }
                } else { firstFileByKind.emplace(id, display); }
                state.ids[kind].insert(id);
            }
            state.docs.push_back(DocRecord{kind, id, display, stem});

            if (fromContentRoot && kind != Kind::Game && !stem.empty() && !id.empty() && stem != id)
            {
                state.add(Severity::Warning, "content.filenameMismatch", display, "/id",
                          "id \"" + id + "\" does not match the file name stem \"" + stem + "\"");
            }
            return true;
        }

        std::vector<std::filesystem::path> listJsonFiles(const std::filesystem::path &directory,
                                                         const std::string &description)
        {
            std::vector<std::filesystem::path> files;
            std::error_code error;
            std::filesystem::directory_iterator iterator(directory, error);
            if (error)
            {
                fail(ErrorKind::Io, "cannot read " + description + " \"" + toGenericString(directory) + "\": " +
                                    error.message());
            }
            const std::filesystem::directory_iterator end;
            while (iterator != end)
            {
                std::error_code entryError;
                if (iterator->is_regular_file(entryError))
                {
                    const std::string extension = toLowerAscii(iterator->path().extension().string());
                    if (extension == ".json") { files.push_back(iterator->path()); }
                }
                iterator.increment(error);
                if (error)
                {
                    fail(ErrorKind::Io, "cannot read " + description + " \"" + toGenericString(directory) + "\": " +
                                        error.message());
                }
            }
            std::sort(files.begin(), files.end(),
                      [](const std::filesystem::path &left, const std::filesystem::path &right)
                      {
                          return toGenericString(left) < toGenericString(right);
                      });
            return files;
        }

        void loadCategory(ValidationState &state, const std::filesystem::path &contentRoot,
                          const std::filesystem::path &displayRoot, const std::string &directory,
                          Kind kind)
        {
            std::error_code error;
            const std::filesystem::path categoryPath = contentRoot / directory;
            if (!std::filesystem::is_directory(categoryPath, error) || error) { return; }
            for (const std::filesystem::path &file: listJsonFiles(categoryPath, directory))
            {
                const std::string display = toGenericString(file.lexically_relative(displayRoot));
                loadAndValidateDocument(state, file, display, kind, file.stem().string(), true);
            }
        }

        // Resolves the content root of a project folder: when `directory` contains a
        // project.vstg.json but no game.json, the project manifest is validated as well
        // and the content lives in its contentRoot subdirectory.
        std::filesystem::path resolveProjectContentRoot(ValidationState &state,
                                                        const std::filesystem::path &directory,
                                                        const std::filesystem::path &projectPath)
        {
            loadAndValidateDocument(state, projectPath, "project.vstg.json", Kind::Project, std::string(),
                                    false);
            std::filesystem::path contentRoot = directory / "Content";
            std::string relative;
            try
            {
                const json project = json::parse(readTextFile(projectPath));
                if (project.contains("contentRoot") && project["contentRoot"].is_string())
                {
                    relative = project["contentRoot"].get<std::string>();
                }
            } catch (const std::exception &)
            {
                // The document validator already reported parse errors.
            }
            if (!relative.empty())
            {
                const std::string reason = validateSafeRelativePath(relative);
                if (!reason.empty())
                {
                    state.add(Severity::Error, "content.invalidContentRoot", "project.vstg.json",
                              "/contentRoot", "contentRoot \"" + relative +
                                              "\" is not a traversal-safe relative path: " + reason);
                } else { contentRoot = directory / std::filesystem::path(relative); }
            }
            return contentRoot;
        }

        ValidationReport validateContentRoot(const std::filesystem::path &requestedRoot,
                                             const ContentValidationOptions &options)
        {
            ValidationReport report;
            report.strict = options.strictWarnings;
            ValidationState state;
            state.options = &options;
            state.report = &report;

            std::error_code error;
            if (!std::filesystem::is_directory(requestedRoot, error))
            {
                fail(ErrorKind::Io, "content root is not a directory: " + toGenericString(requestedRoot));
            }

            // A Designer project folder has project.vstg.json at its root and the
            // content in <contentRoot>/; a plain content root has game.json directly.
            std::filesystem::path contentRoot = requestedRoot;
            bool projectFolder = false;
            const std::filesystem::path gameProbe = requestedRoot / "game.json";
            const std::filesystem::path projectProbe = requestedRoot / "project.vstg.json";
            if (!std::filesystem::is_regular_file(gameProbe, error) &&
                std::filesystem::is_regular_file(projectProbe, error))
            {
                projectFolder = true;
                contentRoot = resolveProjectContentRoot(state, requestedRoot, projectProbe);
            }

            const std::filesystem::path gamePath = contentRoot / "game.json";
            if (!std::filesystem::is_regular_file(gamePath, error))
            {
                state.add(Severity::Error, "content.missingGameJson", "", "",
                          "content root \"" + toGenericString(contentRoot) + "\" does not contain game.json" +
                          (projectFolder ? " (resolved from project.vstg.json)" : ""));
            } else
            {
                const std::string display = projectFolder
                                                ? toGenericString(gamePath.lexically_relative(requestedRoot))
                                                : std::string("game.json");
                loadAndValidateDocument(state, gamePath, display, Kind::Game, std::string(), true);
            }

            static constexpr struct
            {
                const char *directory;
                Kind kind;
            } kCategories[] = {
                {"characters", Kind::Character},
                {"backgrounds", Kind::Background},
                {"dialogue", Kind::Dialogue},
                {"danmaku", Kind::Danmaku},
                {"stages", Kind::Stage},
                {"screens", Kind::Screen},
                {"stories", Kind::Story},
                {"fonts", Kind::Font},
                {"audio", Kind::Audio},
                {"spellcards", Kind::SpellCard},
                {"config", Kind::GameConfig},
                {"bullets/shapes", Kind::BulletShape},
                {"bullets/motions", Kind::BulletMotion},
                {"bullets/lasers", Kind::Laser},
                {"bullets/advanced", Kind::AdvancedBullet},
            };
            for (const auto &category: kCategories)
            {
                loadCategory(state, contentRoot, requestedRoot, category.directory, category.kind);
            }

            // Surface stray JSON in the content root (other than game.json) as info only.
            std::filesystem::directory_iterator rootIterator(contentRoot, error);
            if (!error)
            {
                const std::filesystem::directory_iterator end;
                while (rootIterator != end)
                {
                    std::error_code entryError;
                    if (rootIterator->is_regular_file(entryError) &&
                        toLowerAscii(rootIterator->path().extension().string()) == ".json" &&
                        rootIterator->path().filename() != "game.json")
                    {
                        state.add(Severity::Info, "content.unknownRootFile",
                                  toGenericString(rootIterator->path().lexically_relative(requestedRoot)), "",
                                  "JSON file in the content root is not part of the documented layout and was ignored");
                    }
                    rootIterator.increment(error);
                    if (error) { break; }
                }
            }

            resolveReferences(state);
            if (state.gameLoaded) { resolveOrphans(state); }
            resolveTextureReferences(state, contentRoot);
            return report;
        }

        ValidationReport validateSingleFile(const std::filesystem::path &file,
                                            const ContentValidationOptions &options)
        {
            ValidationReport report;
            report.strict = options.strictWarnings;
            ValidationState state;
            state.options = &options;
            state.report = &report;

            const std::string display = toGenericString(file);
            loadAndValidateDocument(state, file, display, kindFromPath(file), std::string(), false);
            state.add(Severity::Info, "content.crossFileChecksSkipped", display, "",
                      "single-file validation checks only this document's schema; cross-file references and orphan "
                      "checks require validating the content root directory");
            return report;
        }
    } // namespace

    std::string ValidationReport::toJson() const
    {
        nlohmann::ordered_json root;
        root["valid"] = valid();
        root["strict"] = strict;
        root["filesChecked"] = filesChecked;
        root["errorCount"] = errorCount();
        root["warningCount"] = warningCount();
        root["infoCount"] = diagnostics.infoCount();
        nlohmann::ordered_json issues = nlohmann::ordered_json::array();
        for (const Diagnostic &diagnostic: diagnostics.diagnostics())
        {
            nlohmann::ordered_json item;
            item["severity"] = severityName(diagnostic.severity);
            item["code"] = diagnostic.code;
            item["file"] = diagnostic.file;
            item["pointer"] = diagnostic.pointer;
            item["message"] = diagnostic.message;
            issues.push_back(std::move(item));
        }
        root["issues"] = std::move(issues);
        return root.dump(2) + "\n";
    }

    std::string ValidationReport::toText() const
    {
        std::string out = diagnostics.toText();
        out += "summary: ";
        out += valid() ? "valid" : "invalid";
        out += " (" + std::to_string(errorCount()) + " error(s), " + std::to_string(warningCount()) + " warning(s), " +
                std::to_string(filesChecked) + " file(s) checked)";
        if (strict) { out += " [strict]"; }
        out += '\n';
        return out;
    }

    ContentValidator::ContentValidator(ContentValidationOptions options) : options_(options) {}

    ValidationReport ContentValidator::validate(const std::filesystem::path &contentRootOrFile) const
    {
        std::error_code error;
        const bool exists = std::filesystem::exists(contentRootOrFile, error);
        if (error || !exists)
        {
            fail(ErrorKind::Io, "input path does not exist: " + toGenericString(contentRootOrFile));
        }
        if (std::filesystem::is_regular_file(contentRootOrFile, error))
        {
            return validateSingleFile(contentRootOrFile, options_);
        }
        if (std::filesystem::is_directory(contentRootOrFile, error))
        {
            return validateContentRoot(contentRootOrFile, options_);
        }
        fail(ErrorKind::Io, "input path is neither a regular file nor a directory: " +
                            toGenericString(contentRootOrFile));
    }
} // namespace vstg::toolchains

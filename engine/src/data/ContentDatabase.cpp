#include "vstg/data/ContentDatabase.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>

#include "JsonInternal.hpp"
#include "vstg/core/Log.hpp"

namespace vstg::data
{
    namespace
    {
        using detail::Json;

        std::string stemId(const std::filesystem::path &path) { return path.stem().string(); }

        template<typename Enum>
        Enum enumFromJson(const Json &document, const char *key, Enum fallback,
                          bool (*parser)(std::string_view, Enum &) noexcept)
        {
            const Json *node = detail::field(document, key);
            if (node == nullptr) { return fallback; }
            Enum value = fallback;
            const std::string text = detail::jsonString(*node, key);
            if (!parser(text, value)) { throw std::runtime_error("unknown value '" + text + "' for " + key); }
            return value;
        }

        LocalizedText readLocalizedTextOr(const Json &document, const char *key, const LocalizedText &fallback)
        {
            const Json *node = detail::field(document, key);
            if (node == nullptr) { return fallback; }
            return detail::localizedTextFromJson(*node, key);
        }

        std::vector<Vec2f> readVec2Array(const Json &parent, const char *key)
        {
            std::vector<Vec2f> result;
            const Json *node = detail::field(parent, key);
            if (node == nullptr) { return result; }
            if (!node->is_array()) { throw std::runtime_error(std::string("expected array for ") + key); }
            result.reserve(node->size());
            for (const Json &entry: *node)
            {
                if (!entry.is_array() || entry.size() < 2)
                {
                    throw std::runtime_error(std::string("expected [x, y] entries in ") + key);
                }
                result.push_back(Vec2f{detail::jsonFloat(entry[0], key), detail::jsonFloat(entry[1], key)});
            }
            return result;
        }

        Json vec2ArrayJson(const std::vector<Vec2f> &points)
        {
            Json array = Json::array();
            for (const Vec2f &point: points) { array.push_back(detail::vec2Json(point)); }
            return array;
        }
    } // namespace

    // ===========================================================================
    // JSON serialization
    // ===========================================================================

    namespace detail
    {
        // ---- GameManifest ---------------------------------------------------------

        Json toJson(const GameManifest &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "title", d.title);
            j["logicalWidth"] = d.logicalWidth;
            j["logicalHeight"] = d.logicalHeight;
            j["tickRate"] = d.tickRate;
            j["defaultLocale"] = d.defaultLocale;
            j["locales"] = stringArrayJson(d.locales);
            j["splashScreen"] = d.splashScreen;
            j["titleScreen"] = d.titleScreen;
            j["story"] = d.story;
            j["startupStage"] = d.startupStage;
            j["gameConfig"] = d.gameConfig;
            j["characters"] = stringArrayJson(d.characters);
            j["stages"] = stringArrayJson(d.stages);
            return j;
        }

        // ---- ProjectManifest ------------------------------------------------------

        Json toJson(const ProjectManifest &d)
        {
            Json j = Json::object();
            j["formatVersion"] = 1;
            j["projectId"] = d.projectId;
            writeLocalizedText(j, "name", d.name);
            j["engineVersion"] = d.engineVersion;
            j["contentRoot"] = d.contentRoot;
            j["sourceRoot"] = d.sourceRoot;
            j["buildRoot"] = d.buildRoot;
            j["cacheRoot"] = d.cacheRoot;
            j["enginePath"] = d.enginePath;
            j["vendoredEngine"] = d.vendoredEngine;
            j["defaultLocale"] = d.defaultLocale;
            j["locales"] = stringArrayJson(d.locales);
            j["gameManifest"] = d.gameManifest;
            j["buildPreset"] = d.buildPreset;
            return j;
        }

        // ---- Characters -----------------------------------------------------------

        Json toJson(const Character &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["role"] = std::string(toString(d.role));
            j["sprite"] = d.sprite;
            j["focusSprite"] = d.focusSprite;
            j["speed"] = floatJson(d.speed);
            j["focusSpeed"] = floatJson(d.focusSpeed);
            j["hitbox"] = floatJson(d.hitbox);
            j["lives"] = d.lives;
            j["bombs"] = d.bombs;
            j["defaultFont"] = d.defaultFont;
            j["nameColor"] = colorJson(d.nameColor);
            j["portraits"] = objectArrayJson(d.portraits, [](const PortraitExpression &p) { return toJson(p); });
            return j;
        }

        Json toJson(const PortraitExpression &d)
        {
            Json j = Json::object();
            j["id"] = d.id;
            writeLocalizedText(j, "label", d.label);
            j["texture"] = d.texture;
            Json frames = Json::array();
            for (const PortraitFrame &frame: d.frames)
            {
                Json frameJson = Json::object();
                frameJson["texture"] = frame.texture;
                frameJson["durationTicks"] = frame.durationTicks;
                frames.push_back(std::move(frameJson));
            }
            j["frames"] = std::move(frames);
            j["loop"] = d.loop;
            j["scale"] = floatJson(d.scale);
            j["offset"] = vec2Json(d.offset);
            j["anchorX"] = floatJson(d.anchorX);
            j["anchorY"] = floatJson(d.anchorY);
            return j;
        }

        // ---- Danmaku --------------------------------------------------------------

        Json toJson(const BulletSpec &d)
        {
            Json j = Json::object();
            j["sprite"] = d.sprite;
            j["color"] = colorJson(d.color);
            j["size"] = floatJson(d.size);
            j["hitbox"] = floatJson(d.hitbox);
            j["grazeRadius"] = floatJson(d.grazeRadius);
            j["lifetime"] = d.lifetime;
            j["shapeId"] = d.shapeId;
            return j;
        }

        Json toJson(const EmitterSpec &d)
        {
            Json j = Json::object();
            j["id"] = d.id;
            j["type"] = std::string(toString(d.type));
            j["startTick"] = d.startTick;
            j["duration"] = d.duration;
            j["interval"] = d.interval;
            j["count"] = d.count;
            j["angle"] = floatJson(d.angle);
            j["spread"] = floatJson(d.spread);
            j["speed"] = floatJson(d.speed);
            j["speedJitter"] = floatJson(d.speedJitter);
            j["angleJitter"] = floatJson(d.angleJitter);
            j["accel"] = floatJson(d.accel);
            j["maxSpeed"] = floatJson(d.maxSpeed);
            j["angularVelocity"] = floatJson(d.angularVelocity);
            j["aim"] = std::string(toString(d.aim));
            j["spinPerWave"] = floatJson(d.spinPerWave);
            j["aimSpread"] = floatJson(d.aimSpread);
            j["aimLeadTicks"] = d.aimLeadTicks;
            j["origin"] = vec2Json(d.origin);
            j["bullet"] = toJson(d.bullet);
            j["shapeId"] = d.shapeId;
            j["motionId"] = d.motionId;
            j["laserId"] = d.laserId;
            j["advancedId"] = d.advancedId;
            return j;
        }

        Json toJson(const DanmakuPattern &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["loop"] = d.loop;
            j["emitters"] = objectArrayJson(d.emitters, [](const EmitterSpec &e) { return toJson(e); });
            return j;
        }

        // ---- Stages ---------------------------------------------------------------

        Json toJson(const WaveSpec &d)
        {
            Json j = Json::object();
            j["sprite"] = d.sprite;
            j["pattern"] = d.pattern;
            j["count"] = d.count;
            j["spawnInterval"] = d.spawnInterval;
            j["hp"] = d.hp;
            j["path"] = std::string(toString(d.path));
            j["start"] = vec2Json(d.start);
            j["end"] = vec2Json(d.end);
            j["speed"] = floatJson(d.speed);
            j["dropItem"] = d.dropItem;
            j["music"] = d.music;
            j["sfx"] = d.sfx;
            return j;
        }

        Json toJson(const BossPhaseSpec &d)
        {
            Json j = Json::object();
            j["hp"] = d.hp;
            j["duration"] = d.duration;
            j["pattern"] = d.pattern;
            j["spellCard"] = d.spellCard;
            writeLocalizedText(j, "label", d.label);
            return j;
        }

        Json toJson(const BossSpec &d)
        {
            Json j = Json::object();
            j["characterId"] = d.characterId;
            j["sprite"] = d.sprite;
            writeLocalizedText(j, "name", d.name);
            j["hp"] = d.hp;
            j["dialogue"] = d.dialogue;
            j["enter"] = vec2Json(d.enter);
            j["music"] = d.music;
            j["bgmStyle"] = d.bgmStyle;
            j["phases"] = objectArrayJson(d.phases, [](const BossPhaseSpec &p) { return toJson(p); });
            return j;
        }

        Json toJson(const StageEvent &d)
        {
            Json j = Json::object();
            j["tick"] = d.tick;
            j["type"] = std::string(toString(d.type));
            // Only the payload that belongs to the event type is written; the reader
            // accepts every payload member so hand-written files stay unambiguous.
            switch (d.type)
            {
                case StageEventType::Dialogue:
                    j["dialogue"] = d.dialogue;
                    break;
                case StageEventType::Music:
                    j["music"] = d.music;
                    break;
                case StageEventType::Effect:
                    j["effect"] = d.effect;
                    break;
                case StageEventType::Wave:
                    j["wave"] = toJson(d.wave);
                    break;
                case StageEventType::Boss:
                    j["boss"] = toJson(d.boss);
                    break;
                case StageEventType::SpellCard:
                    j["spellCard"] = d.spellCard;
                    break;
                case StageEventType::Wait:
                    j["duration"] = d.duration;
                    break;
                case StageEventType::Clear:
                    break;
            }
            return j;
        }

        Json toJson(const Stage &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["background"] = d.background;
            j["music"] = d.music;
            j["bossMusic"] = d.bossMusic;
            j["bgmStyle"] = d.bgmStyle;
            j["length"] = d.length;
            j["playerSpawn"] = vec2Json(d.playerSpawn);
            j["storyScene"] = d.storyScene;
            j["endingId"] = d.endingId;
            j["events"] = objectArrayJson(d.events, [](const StageEvent &e) { return toJson(e); });
            return j;
        }

        // ---- Dialogue / backgrounds ----------------------------------------------

        Json toJson(const DialogueLine &d)
        {
            Json j = Json::object();
            j["speaker"] = d.speaker;
            j["portrait"] = d.portrait;
            j["side"] = std::string(toString(d.side));
            writeLocalizedText(j, "text", d.text);
            j["duration"] = d.duration;
            j["fontId"] = d.fontId;
            j["voiceId"] = d.voiceId;
            j["expression"] = d.expression;
            return j;
        }

        Json toJson(const Dialogue &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["lines"] = objectArrayJson(d.lines, [](const DialogueLine &line) { return toJson(line); });
            return j;
        }

        Json toJson(const BgLayer &d)
        {
            Json j = Json::object();
            j["texture"] = d.texture;
            j["scroll"] = vec2Json(d.scroll);
            j["repeat"] = d.repeat;
            j["alpha"] = floatJson(d.alpha);
            j["tint"] = colorJson(d.tint);
            j["scale"] = floatJson(d.scale);
            j["offset"] = vec2Json(d.offset);
            return j;
        }

        Json toJson(const Background &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["topColor"] = colorJson(d.topColor);
            j["bottomColor"] = colorJson(d.bottomColor);
            j["starCount"] = d.starCount;
            j["starSpeed"] = floatJson(d.starSpeed);
            j["starColor"] = colorJson(d.starColor);
            j["layers"] = objectArrayJson(d.layers, [](const BgLayer &layer) { return toJson(layer); });
            return j;
        }

        // ---- Audio ----------------------------------------------------------------

        Json toJson(const AudioAsset &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "title", d.title);
            j["path"] = d.path;
            j["category"] = std::string(toString(d.category));
            j["volume"] = floatJson(d.volume);
            j["loop"] = d.loop;
            j["fadeInTicks"] = floatJson(d.fadeInTicks);
            j["fadeOutTicks"] = floatJson(d.fadeOutTicks);
            j["styleTags"] = stringArrayJson(d.styleTags);
            j["loopStartTick"] = d.loopStartTick;
            j["durationTicks"] = d.durationTicks;
            return j;
        }

        // ---- Screens / UI ---------------------------------------------------------

        Json toJson(const UiElement &d)
        {
            Json j = Json::object();
            j["id"] = d.id;
            j["name"] = d.name;
            j["kind"] = std::string(toString(d.kind));
            writeLocalizedText(j, "text", d.text);
            j["texture"] = d.texture;
            j["rect"] = rectJson(d.rect);
            j["rotation"] = floatJson(d.rotation);
            j["color"] = colorJson(d.color);
            j["textColor"] = colorJson(d.textColor);
            j["fontId"] = d.fontId;
            j["fontSize"] = floatJson(d.fontSize);
            j["zOrder"] = d.zOrder;
            j["visible"] = d.visible;
            j["action"] = std::string(toString(d.action));
            j["actionTarget"] = d.actionTarget;
            j["visibleFlag"] = d.visibleFlag;
            j["value"] = floatJson(d.value);
            j["barColor"] = colorJson(d.barColor);
            return j;
        }

        Json toJson(const ScreenSpec &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "title", d.title);
            j["kind"] = std::string(toString(d.kind));
            j["background"] = d.background;
            j["music"] = d.music;
            j["ambience"] = d.ambience;
            j["elements"] = objectArrayJson(d.elements, [](const UiElement &e) { return toJson(e); });
            j["autoAdvanceTicks"] = d.autoAdvanceTicks;
            j["nextScreen"] = d.nextScreen;
            j["skipAction"] = d.skipAction;
            j["fadeInTicks"] = floatJson(d.fadeInTicks);
            j["fadeOutTicks"] = floatJson(d.fadeOutTicks);
            j["drawGameWorld"] = d.drawGameWorld;
            return j;
        }

        // ---- Stories --------------------------------------------------------------

        Json toJson(const StoryChoice &d)
        {
            Json j = Json::object();
            writeLocalizedText(j, "text", d.text);
            j["targetScene"] = d.targetScene;
            j["setFlag"] = d.setFlag;
            j["requireFlag"] = d.requireFlag;
            return j;
        }

        Json toJson(const StoryNode &d)
        {
            Json j = Json::object();
            j["kind"] = std::string(toString(d.kind));
            j["speakerId"] = d.speakerId;
            j["expression"] = d.expression;
            j["side"] = std::string(toString(d.side));
            writeLocalizedText(j, "text", d.text);
            j["fontId"] = d.fontId;
            j["autoAdvanceTicks"] = d.autoAdvanceTicks;
            j["voiceId"] = d.voiceId;
            j["backgroundId"] = d.backgroundId;
            j["musicId"] = d.musicId;
            j["effectId"] = d.effectId;
            j["choices"] = objectArrayJson(d.choices, [](const StoryChoice &c) { return toJson(c); });
            j["targetScene"] = d.targetScene;
            j["setFlag"] = d.setFlag;
            j["requireFlag"] = d.requireFlag;
            j["endingId"] = d.endingId;
            j["waitTicks"] = d.waitTicks;
            return j;
        }

        Json toJson(const StoryScene &d)
        {
            Json j = Json::object();
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["backgroundId"] = d.backgroundId;
            j["musicId"] = d.musicId;
            j["nodes"] = objectArrayJson(d.nodes, [](const StoryNode &n) { return toJson(n); });
            return j;
        }

        Json toJson(const EndingSpec &d)
        {
            Json j = Json::object();
            j["id"] = d.id;
            writeLocalizedText(j, "title", d.title);
            writeLocalizedText(j, "description", d.description);
            j["condition"] = d.condition;
            j["sceneId"] = d.sceneId;
            j["screenId"] = d.screenId;
            j["musicId"] = d.musicId;
            j["backgroundId"] = d.backgroundId;
            j["imageTexture"] = d.imageTexture;
            j["trueEnding"] = d.trueEnding;
            j["sortOrder"] = d.sortOrder;
            return j;
        }

        Json toJson(const Story &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "title", d.title);
            j["startScene"] = d.startScene;
            j["scenes"] = objectArrayJson(d.scenes, [](const StoryScene &s) { return toJson(s); });
            j["endings"] = objectArrayJson(d.endings, [](const EndingSpec &e) { return toJson(e); });
            return j;
        }

        // ---- Fonts, bullet authoring, spell cards --------------------------------

        Json toJson(const FontSpec &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["family"] = d.family;
            j["file"] = d.file;
            j["pixelSize"] = floatJson(d.pixelSize);
            j["weight"] = d.weight;
            j["italic"] = d.italic;
            j["pixelArt"] = d.pixelArt;
            j["lineHeight"] = floatJson(d.lineHeight);
            j["letterSpacing"] = floatJson(d.letterSpacing);
            j["locales"] = stringArrayJson(d.locales);
            j["usages"] = stringArrayJson(d.usages);
            j["fallbackId"] = d.fallbackId;
            return j;
        }

        Json toJson(const BulletShape &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["kind"] = std::string(toString(d.kind));
            j["texture"] = d.texture;
            j["color"] = colorJson(d.color);
            j["radius"] = floatJson(d.radius);
            j["outline"] = floatJson(d.outline);
            j["additive"] = d.additive;
            j["sides"] = d.sides;
            j["innerRadius"] = floatJson(d.innerRadius);
            j["points"] = vec2ArrayJson(d.points);
            j["generatorExpression"] = d.generatorExpression;
            return j;
        }

        Json toJson(const BulletMotion &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["kind"] = std::string(toString(d.kind));
            j["speedExpression"] = d.speedExpression;
            j["angleExpression"] = d.angleExpression;
            j["accelExpression"] = d.accelExpression;
            j["xExpression"] = d.xExpression;
            j["yExpression"] = d.yExpression;
            j["sizeExpression"] = d.sizeExpression;
            j["latexSource"] = d.latexSource;
            j["variables"] = stringArrayJson(d.variables);
            return j;
        }

        Json toJson(const LaserSpec &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["kind"] = std::string(toString(d.kind));
            j["width"] = floatJson(d.width);
            j["length"] = floatJson(d.length);
            j["warmupTicks"] = d.warmupTicks;
            j["activeTicks"] = d.activeTicks;
            j["cooldownTicks"] = d.cooldownTicks;
            j["rotateSpeed"] = floatJson(d.rotateSpeed);
            j["lengthSpeed"] = floatJson(d.lengthSpeed);
            j["hitboxEnabled"] = d.hitboxEnabled;
            j["grazeEnabled"] = d.grazeEnabled;
            j["texture"] = d.texture;
            j["color"] = colorJson(d.color);
            j["warmupAlpha"] = floatJson(d.warmupAlpha);
            j["motionId"] = d.motionId;
            return j;
        }

        Json toJson(const AdvancedBulletSpec &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            j["shapeId"] = d.shapeId;
            j["motionId"] = d.motionId;
            j["aim"] = std::string(toString(d.aim));
            j["aimSpread"] = floatJson(d.aimSpread);
            j["aimLeadTicks"] = d.aimLeadTicks;
            j["count"] = d.count;
            j["spread"] = floatJson(d.spread);
            j["speed"] = floatJson(d.speed);
            j["accel"] = floatJson(d.accel);
            j["maxSpeed"] = floatJson(d.maxSpeed);
            j["angularVelocity"] = floatJson(d.angularVelocity);
            j["lifetime"] = d.lifetime;
            j["hitbox"] = floatJson(d.hitbox);
            j["grazeRadius"] = floatJson(d.grazeRadius);
            j["splitShapeId"] = d.splitShapeId;
            j["splitAtTick"] = d.splitAtTick;
            j["splitCount"] = d.splitCount;
            j["splitSpeed"] = floatJson(d.splitSpeed);
            j["splitSpread"] = floatJson(d.splitSpread);
            return j;
        }

        Json toJson(const SpellCard &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "name", d.name);
            writeLocalizedText(j, "owner", d.owner);
            j["characterId"] = d.characterId;
            j["patternId"] = d.patternId;
            j["durationTicks"] = d.durationTicks;
            j["hp"] = d.hp;
            j["bonus"] = d.bonus;
            j["timeOut"] = d.timeOut;
            j["backgroundTexture"] = d.backgroundTexture;
            j["backgroundTint"] = colorJson(d.backgroundTint);
            j["portraitExpression"] = d.portraitExpression;
            j["effectKind"] = std::string(toString(d.effectKind));
            j["flashStrength"] = floatJson(d.flashStrength);
            j["flashTicks"] = d.flashTicks;
            j["shakeStrength"] = floatJson(d.shakeStrength);
            j["shakeTicks"] = d.shakeTicks;
            j["tint"] = colorJson(d.tint);
            j["tintAlpha"] = floatJson(d.tintAlpha);
            j["slowdownTicks"] = d.slowdownTicks;
            j["overlayTexture"] = d.overlayTexture;
            j["startSfx"] = d.startSfx;
            j["declareVoice"] = d.declareVoice;
            j["bgmStyle"] = d.bgmStyle;
            return j;
        }

        // ---- Game configuration ---------------------------------------------------

        Json toJson(const KeyBinding &d)
        {
            Json j = Json::object();
            j["action"] = d.action;
            j["primary"] = d.primary;
            j["secondary"] = d.secondary;
            return j;
        }

        Json toJson(const BgmStyleRule &d)
        {
            Json j = Json::object();
            j["style"] = d.style;
            j["trackId"] = d.trackId;
            j["fadeTicks"] = d.fadeTicks;
            j["priority"] = d.priority;
            j["requireFlag"] = d.requireFlag;
            return j;
        }

        Json toJson(const ResolutionPreset &d)
        {
            Json j = Json::object();
            writeLocalizedText(j, "label", d.label);
            j["width"] = d.width;
            j["height"] = d.height;
            j["simulateHighDpi"] = d.simulateHighDpi;
            return j;
        }

        Json toJson(const ScreenLayoutRect &d)
        {
            Json j = Json::object();
            j["x"] = d.x;
            j["y"] = d.y;
            j["width"] = d.width;
            j["height"] = d.height;
            return j;
        }

        Json toJson(const GameScreenLayout &d)
        {
            Json j = Json::object();
            j["preset"] = d.preset;
            j["playfield"] = toJson(d.playfield);
            j["sidebarVisible"] = d.sidebarVisible;
            j["sidebar"] = toJson(d.sidebar);
            j["sidebarColor"] = colorJson(d.sidebarColor);
            j["sidebarTexture"] = d.sidebarTexture;
            writeLocalizedText(j, "sidebarTitle", d.sidebarTitle);
            j["hudOverlayScreen"] = d.hudOverlayScreen;
            j["drawSidebarHud"] = d.drawSidebarHud;
            j["showFrameBorder"] = d.showFrameBorder;
            return j;
        }

        Json toJson(const GameConfig &d)
        {
            Json j = Json::object();
            j["formatVersion"] = kFormatVersion;
            j["id"] = d.id;
            writeLocalizedText(j, "title", d.title);
            j["logicalWidth"] = d.logicalWidth;
            j["logicalHeight"] = d.logicalHeight;
            j["resolutionMode"] = std::string(toString(d.resolutionMode));
            j["resolutionPresets"] =
                    objectArrayJson(d.resolutionPresets, [](const ResolutionPreset &p) { return toJson(p); });
            j["vsync"] = d.vsync;
            j["frameRateLimit"] = d.frameRateLimit;
            j["integerScaling"] = d.integerScaling;
            j["masterVolume"] = floatJson(d.masterVolume);
            j["musicVolume"] = floatJson(d.musicVolume);
            j["sfxVolume"] = floatJson(d.sfxVolume);
            j["voiceVolume"] = floatJson(d.voiceVolume);
            j["bgmCrossFade"] = d.bgmCrossFade;
            j["bgmFadeTicks"] = d.bgmFadeTicks;
            j["bgmStyles"] = objectArrayJson(d.bgmStyles, [](const BgmStyleRule &r) { return toJson(r); });
            j["keyBindings"] = objectArrayJson(d.keyBindings, [](const KeyBinding &b) { return toJson(b); });
            j["allowPlayerRebinding"] = d.allowPlayerRebinding;
            j["arrowKeyMode"] = d.arrowKeyMode;
            j["startingLives"] = d.startingLives;
            j["startingBombs"] = d.startingBombs;
            j["defaultDifficulty"] = std::string(toString(d.defaultDifficulty));
            j["showHitbox"] = d.showHitbox;
            j["hitboxVisualScale"] = floatJson(d.hitboxVisualScale);
            j["continueCount"] = d.continueCount;
            j["splashScreen"] = d.splashScreen;
            j["titleScreen"] = d.titleScreen;
            j["story"] = d.story;
            j["startupStage"] = d.startupStage;
            j["endingScreen"] = d.endingScreen;
            j["defaultFont"] = d.defaultFont;
            j["layout"] = toJson(d.layout);
            return j;
        }
    } // namespace detail

    // ===========================================================================
    // JSON deserialization
    //
    // Version 1 files are migrated transparently: plain strings are accepted for
    // every LocalizedText field, legacy field names/shapes are honoured, and every
    // field that only exists in schema v2 falls back to its struct default.
    // ===========================================================================

    namespace detail
    {
        // ---- GameManifest ---------------------------------------------------------

        GameManifest gameManifestFromJson(const Json &j)
        {
            versionFromJson(j);
            GameManifest d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.title = readLocalizedTextOr(j, "title", d.title);
            d.logicalWidth = readInt(j, "logicalWidth", d.logicalWidth);
            d.logicalHeight = readInt(j, "logicalHeight", d.logicalHeight);
            d.tickRate = readInt(j, "tickRate", d.tickRate);
            d.defaultLocale = readString(j, "defaultLocale", d.defaultLocale);
            if (field(j, "locales") != nullptr) { d.locales = readStringArray(j, "locales"); }
            d.splashScreen = readString(j, "splashScreen", d.splashScreen);
            d.titleScreen = readString(j, "titleScreen", d.titleScreen);
            d.story = readString(j, "story", d.story);
            d.startupStage = readString(j, "startupStage", d.startupStage);
            d.gameConfig = readString(j, "gameConfig", d.gameConfig);
            if (field(j, "characters") != nullptr) { d.characters = readStringArray(j, "characters"); }
            if (field(j, "stages") != nullptr) { d.stages = readStringArray(j, "stages"); }
            if (d.id.empty()) { throw std::runtime_error("game manifest requires a non-empty id"); }
            if (d.tickRate <= 0) { throw std::runtime_error("tickRate must be positive"); }
            if (d.logicalWidth <= 0 || d.logicalHeight <= 0)
            {
                throw std::runtime_error("logicalWidth/logicalHeight must be positive");
            }
            if (d.defaultLocale.empty()) { d.defaultLocale = std::string(kDefaultLocale); }
            if (d.locales.empty()) { d.locales = GameManifest{}.locales; }
            return d;
        }

        // ---- ProjectManifest ------------------------------------------------------

        ProjectManifest projectManifestFromJson(const Json &j)
        {
            versionFromJson(j);
            ProjectManifest d;
            d.formatVersion = 1;
            d.projectId = readString(j, "projectId", std::string{});
            if (d.projectId.empty())
            {
                // Legacy files used "id" for the project identifier.
                d.projectId = readString(j, "id", std::string{});
            }
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.engineVersion = readString(j, "engineVersion", d.engineVersion);
            d.contentRoot = readString(j, "contentRoot", d.contentRoot);
            d.sourceRoot = readString(j, "sourceRoot", d.sourceRoot);
            d.buildRoot = readString(j, "buildRoot", d.buildRoot);
            d.cacheRoot = readString(j, "cacheRoot", d.cacheRoot);
            d.enginePath = readString(j, "enginePath", d.enginePath);
            d.vendoredEngine = readBool(j, "vendoredEngine", d.vendoredEngine);
            d.defaultLocale = readString(j, "defaultLocale", d.defaultLocale);
            if (field(j, "locales") != nullptr) { d.locales = readStringArray(j, "locales"); }
            d.gameManifest = readString(j, "gameManifest", d.gameManifest);
            d.buildPreset = readString(j, "buildPreset", d.buildPreset);
            if (d.defaultLocale.empty()) { d.defaultLocale = std::string(kDefaultLocale); }
            return d;
        }

        // ---- Characters -----------------------------------------------------------

        PortraitExpression portraitExpressionFromJson(const Json &j)
        {
            PortraitExpression d;
            d.id = readString(j, "id", d.id);
            d.label = readLocalizedTextOr(j, "label", d.label);
            d.texture = readString(j, "texture", d.texture);
            if (const Json *frames = field(j, "frames"))
            {
                if (!frames->is_array()) { throw std::runtime_error("expected array for frames"); }
                for (const Json &frameJson: *frames)
                {
                    if (!frameJson.is_object()) { throw std::runtime_error("each portrait frame must be an object"); }
                    PortraitFrame frame;
                    frame.texture = readString(frameJson, "texture", frame.texture);
                    frame.durationTicks = readInt(frameJson, "durationTicks", frame.durationTicks);
                    d.frames.push_back(std::move(frame));
                }
            }
            d.loop = readBool(j, "loop", d.loop);
            d.scale = readFloat(j, "scale", d.scale);
            d.offset = readVec2(j, "offset", d.offset);
            d.anchorX = readFloat(j, "anchorX", d.anchorX);
            d.anchorY = readFloat(j, "anchorY", d.anchorY);
            return d;
        }

        Character characterFromJson(const Json &j)
        {
            versionFromJson(j);
            Character d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.role = enumFromJson(j, "role", d.role, &parseCharacterRole);
            // v1 authors described a player character by its shot/bomb block. Those two
            // blocks no longer live on Character, but the defaults below remain the
            // playable behaviour for migrated characters.
            if (field(j, "role") == nullptr && (j.contains("shot") || j.contains("bomb")))
            {
                d.role = CharacterRole::Player;
            }
            d.sprite = readString(j, "sprite", d.sprite);
            d.focusSprite = readString(j, "focusSprite", d.focusSprite);
            d.speed = readFloat(j, "speed", d.speed);
            d.focusSpeed = readFloat(j, "focusSpeed", d.focusSpeed);
            d.hitbox = readFloat(j, "hitbox", d.hitbox);
            d.lives = readInt(j, "lives", d.lives);
            d.bombs = readInt(j, "bombs", d.bombs);
            d.defaultFont = readString(j, "defaultFont", d.defaultFont);
            d.nameColor = readColor(j, "nameColor", d.nameColor);
            d.portraits = readObjectArray<PortraitExpression>(
                j, "portraits", "portrait expression",
                [](const Json &node) { return portraitExpressionFromJson(node); });
            return d;
        }

        // ---- Danmaku --------------------------------------------------------------

        BulletSpec bulletSpecFromJson(const Json &j)
        {
            BulletSpec d;
            d.sprite = readString(j, "sprite", d.sprite);
            d.color = readColor(j, "color", d.color);
            d.size = readFloat(j, "size", d.size);
            d.hitbox = readFloat(j, "hitbox", d.hitbox);
            d.grazeRadius = readFloat(j, "grazeRadius", d.grazeRadius);
            d.lifetime = readInt(j, "lifetime", d.lifetime);
            d.shapeId = readString(j, "shapeId", d.shapeId);
            return d;
        }

        EmitterSpec emitterSpecFromJson(const Json &j)
        {
            EmitterSpec d;
            d.id = readString(j, "id", d.id);
            d.type = enumFromJson(j, "type", d.type, &parseEmitterType);
            d.startTick = readInt(j, "startTick", d.startTick);
            d.duration = readInt(j, "duration", d.duration);
            d.interval = readInt(j, "interval", d.interval);
            d.count = readInt(j, "count", d.count);
            d.angle = readFloat(j, "angle", d.angle);
            d.spread = readFloat(j, "spread", d.spread);
            d.speed = readFloat(j, "speed", d.speed);
            d.speedJitter = readFloat(j, "speedJitter", d.speedJitter);
            d.angleJitter = readFloat(j, "angleJitter", d.angleJitter);
            d.accel = readFloat(j, "accel", d.accel);
            d.maxSpeed = readFloat(j, "maxSpeed", d.maxSpeed);
            d.angularVelocity = readFloat(j, "angularVelocity", d.angularVelocity);
            d.aim = enumFromJson(j, "aim", d.aim, &parseAimMode);
            d.spinPerWave = readFloat(j, "spinPerWave", d.spinPerWave);
            d.aimSpread = readFloat(j, "aimSpread", d.aimSpread);
            d.aimLeadTicks = readInt(j, "aimLeadTicks", d.aimLeadTicks);
            d.origin = readVec2(j, "origin", d.origin);
            if (const Json *bullet = field(j, "bullet"))
            {
                if (!bullet->is_object()) { throw std::runtime_error("bullet must be an object"); }
                d.bullet = bulletSpecFromJson(*bullet);
            }
            d.shapeId = readString(j, "shapeId", d.shapeId);
            d.motionId = readString(j, "motionId", d.motionId);
            d.laserId = readString(j, "laserId", d.laserId);
            d.advancedId = readString(j, "advancedId", d.advancedId);
            return d;
        }

        DanmakuPattern danmakuPatternFromJson(const Json &j)
        {
            versionFromJson(j);
            DanmakuPattern d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.loop = readBool(j, "loop", d.loop);
            d.emitters = readObjectArray<EmitterSpec>(
                j, "emitters", "emitter", [](const Json &node) { return emitterSpecFromJson(node); });
            return d;
        }

        // ---- Stages ---------------------------------------------------------------

        WaveSpec waveSpecFromJson(const Json &j)
        {
            WaveSpec d;
            d.sprite = readString(j, "sprite", d.sprite);
            d.pattern = readString(j, "pattern", d.pattern);
            d.count = readInt(j, "count", d.count);
            d.spawnInterval = readInt(j, "spawnInterval", d.spawnInterval);
            d.hp = readInt(j, "hp", d.hp);
            d.path = enumFromJson(j, "path", d.path, &parseEnemyPath);
            d.start = readVec2(j, "start", d.start);
            d.end = readVec2(j, "end", d.end);
            d.speed = readFloat(j, "speed", d.speed);
            d.dropItem = readString(j, "dropItem", d.dropItem);
            d.music = readString(j, "music", d.music);
            d.sfx = readString(j, "sfx", d.sfx);
            return d;
        }

        BossPhaseSpec bossPhaseSpecFromJson(const Json &j)
        {
            BossPhaseSpec d;
            d.hp = readInt(j, "hp", d.hp);
            d.duration = readInt(j, "duration", d.duration);
            d.pattern = readString(j, "pattern", d.pattern);
            d.spellCard = readString(j, "spellCard", d.spellCard);
            d.label = readLocalizedTextOr(j, "label", d.label);
            return d;
        }

        BossSpec bossSpecFromJson(const Json &j)
        {
            BossSpec d;
            d.characterId = readString(j, "characterId", d.characterId);
            d.sprite = readString(j, "sprite", d.sprite);
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.hp = readInt(j, "hp", d.hp);
            d.dialogue = readString(j, "dialogue", d.dialogue);
            d.enter = readVec2(j, "enter", d.enter);
            d.music = readString(j, "music", d.music);
            d.bgmStyle = readString(j, "bgmStyle", d.bgmStyle);
            d.phases = readObjectArray<BossPhaseSpec>(
                j, "phases", "boss phase", [](const Json &node) { return bossPhaseSpecFromJson(node); });
            return d;
        }

        StageEvent stageEventFromJson(const Json &j)
        {
            StageEvent d;
            d.tick = readInt(j, "tick", d.tick);
            if (field(j, "type") != nullptr) { d.type = enumFromJson(j, "type", d.type, &parseStageEventType); } else if
            (j.contains("wave")) { d.type = StageEventType::Wave; } else if (j.
                contains("boss")) { d.type = StageEventType::Boss; } else if (j.
                contains("dialogue")) { d.type = StageEventType::Dialogue; } else if (j.
                contains("music")) { d.type = StageEventType::Music; } else if (j.
                contains("effect")) { d.type = StageEventType::Effect; } else if (j.contains("spellCard"))
            {
                d.type = StageEventType::SpellCard;
            } else if (j.contains("duration")) { d.type = StageEventType::Wait; } else
            {
                d.type = StageEventType::Clear;
            }
            d.dialogue = readString(j, "dialogue", d.dialogue);
            d.music = readString(j, "music", d.music);
            d.effect = readString(j, "effect", d.effect);
            d.spellCard = readString(j, "spellCard", d.spellCard);
            d.duration = readInt(j, "duration", d.duration);
            if (const Json *wave = field(j, "wave"))
            {
                if (!wave->is_object()) { throw std::runtime_error("wave must be an object"); }
                d.wave = waveSpecFromJson(*wave);
            }
            if (const Json *boss = field(j, "boss"))
            {
                if (!boss->is_object()) { throw std::runtime_error("boss must be an object"); }
                d.boss = bossSpecFromJson(*boss);
            }
            return d;
        }

        Stage stageFromJson(const Json &j)
        {
            versionFromJson(j);
            Stage d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.background = readString(j, "background", d.background);
            d.music = readString(j, "music", d.music);
            d.bossMusic = readString(j, "bossMusic", d.bossMusic);
            d.bgmStyle = readString(j, "bgmStyle", d.bgmStyle);
            d.length = readInt(j, "length", d.length);
            d.playerSpawn = readVec2(j, "playerSpawn", d.playerSpawn);
            d.storyScene = readString(j, "storyScene", d.storyScene);
            d.endingId = readString(j, "endingId", d.endingId);
            d.events = readObjectArray<StageEvent>(
                j, "events", "stage event", [](const Json &node) { return stageEventFromJson(node); });
            std::stable_sort(d.events.begin(), d.events.end(),
                             [](const StageEvent &a, const StageEvent &b) { return a.tick < b.tick; });
            return d;
        }

        // ---- Dialogue / backgrounds ----------------------------------------------

        DialogueLine dialogueLineFromJson(const Json &j)
        {
            DialogueLine d;
            d.speaker = readString(j, "speaker", d.speaker);
            d.portrait = readString(j, "portrait", d.portrait);
            d.side = enumFromJson(j, "side", d.side, &parseSide);
            d.text = readLocalizedTextOr(j, "text", d.text);
            d.duration = readInt(j, "duration", d.duration);
            d.fontId = readString(j, "fontId", d.fontId);
            d.voiceId = readString(j, "voiceId", d.voiceId);
            d.expression = readString(j, "expression", d.expression);
            return d;
        }

        Dialogue dialogueFromJson(const Json &j)
        {
            versionFromJson(j);
            Dialogue d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.lines = readObjectArray<DialogueLine>(
                j, "lines", "dialogue line", [](const Json &node) { return dialogueLineFromJson(node); });
            return d;
        }

        BgLayer bgLayerFromJson(const Json &j)
        {
            BgLayer d;
            d.texture = readString(j, "texture", d.texture);
            d.scroll = readVec2(j, "scroll", d.scroll);
            d.repeat = readBool(j, "repeat", d.repeat);
            d.alpha = readFloat(j, "alpha", d.alpha);
            d.tint = readColor(j, "tint", d.tint);
            d.scale = readFloat(j, "scale", d.scale);
            d.offset = readVec2(j, "offset", d.offset);
            return d;
        }

        Background backgroundFromJson(const Json &j)
        {
            versionFromJson(j);
            Background d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.topColor = readColor(j, "topColor", d.topColor);
            d.bottomColor = readColor(j, "bottomColor", d.bottomColor);
            // v1 nested the star field in a "stars" object; v2 uses flat fields.
            if (const Json *stars = field(j, "stars"))
            {
                if (!stars->is_object()) { throw std::runtime_error("stars must be an object"); }
                d.starCount = readInt(*stars, "count", d.starCount);
                d.starSpeed = readFloat(*stars, "speed", d.starSpeed);
                d.starColor = readColor(*stars, "color", d.starColor);
            } else
            {
                d.starCount = readInt(j, "starCount", d.starCount);
                d.starSpeed = readFloat(j, "starSpeed", d.starSpeed);
                d.starColor = readColor(j, "starColor", d.starColor);
            }
            d.layers = readObjectArray<BgLayer>(
                j, "layers", "background layer", [](const Json &node) { return bgLayerFromJson(node); });
            return d;
        }

        // ---- Audio ----------------------------------------------------------------

        AudioAsset audioAssetFromJson(const Json &j)
        {
            versionFromJson(j);
            AudioAsset d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.title = readLocalizedTextOr(j, "title", d.title);
            d.path = readString(j, "path", d.path);
            d.category = enumFromJson(j, "category", d.category, &parseAudioCategory);
            d.volume = readFloat(j, "volume", d.volume);
            d.loop = readBool(j, "loop", d.loop);
            d.fadeInTicks = readFloat(j, "fadeInTicks", d.fadeInTicks);
            d.fadeOutTicks = readFloat(j, "fadeOutTicks", d.fadeOutTicks);
            if (field(j, "styleTags") != nullptr) { d.styleTags = readStringArray(j, "styleTags"); }
            d.loopStartTick = readInt(j, "loopStartTick", d.loopStartTick);
            d.durationTicks = readInt(j, "durationTicks", d.durationTicks);
            return d;
        }

        // ---- Screens / UI ---------------------------------------------------------

        UiElement uiElementFromJson(const Json &j)
        {
            UiElement d;
            d.id = readString(j, "id", d.id);
            d.name = readString(j, "name", d.name);
            d.kind = enumFromJson(j, "kind", d.kind, &parseUiElementKind);
            d.text = readLocalizedTextOr(j, "text", d.text);
            d.texture = readString(j, "texture", d.texture);
            d.rect = readRect(j, "rect", d.rect);
            d.rotation = readFloat(j, "rotation", d.rotation);
            d.color = readColor(j, "color", d.color);
            d.textColor = readColor(j, "textColor", d.textColor);
            d.fontId = readString(j, "fontId", d.fontId);
            d.fontSize = readFloat(j, "fontSize", d.fontSize);
            d.zOrder = readInt(j, "zOrder", d.zOrder);
            d.visible = readBool(j, "visible", d.visible);
            d.action = enumFromJson(j, "action", d.action, &parseUiAction);
            d.actionTarget = readString(j, "actionTarget", d.actionTarget);
            d.visibleFlag = readString(j, "visibleFlag", d.visibleFlag);
            d.value = readFloat(j, "value", d.value);
            d.barColor = readColor(j, "barColor", d.barColor);
            return d;
        }

        ScreenSpec screenSpecFromJson(const Json &j)
        {
            versionFromJson(j);
            ScreenSpec d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.title = readLocalizedTextOr(j, "title", d.title);
            d.kind = enumFromJson(j, "kind", d.kind, &parseScreenKind);
            d.background = readString(j, "background", d.background);
            d.music = readString(j, "music", d.music);
            d.ambience = readString(j, "ambience", d.ambience);
            d.elements = readObjectArray<UiElement>(
                j, "elements", "ui element", [](const Json &node) { return uiElementFromJson(node); });
            d.autoAdvanceTicks = readInt(j, "autoAdvanceTicks", d.autoAdvanceTicks);
            d.nextScreen = readString(j, "nextScreen", d.nextScreen);
            d.skipAction = readString(j, "skipAction", d.skipAction);
            d.fadeInTicks = readFloat(j, "fadeInTicks", d.fadeInTicks);
            d.fadeOutTicks = readFloat(j, "fadeOutTicks", d.fadeOutTicks);
            d.drawGameWorld = readBool(j, "drawGameWorld", d.drawGameWorld);
            return d;
        }

        // ---- Stories --------------------------------------------------------------

        StoryChoice storyChoiceFromJson(const Json &j)
        {
            StoryChoice d;
            d.text = readLocalizedTextOr(j, "text", d.text);
            d.targetScene = readString(j, "targetScene", d.targetScene);
            d.setFlag = readString(j, "setFlag", d.setFlag);
            d.requireFlag = readString(j, "requireFlag", d.requireFlag);
            return d;
        }

        StoryNode storyNodeFromJson(const Json &j)
        {
            StoryNode d;
            d.kind = enumFromJson(j, "kind", d.kind, &parseStoryNodeKind);
            d.speakerId = readString(j, "speakerId", d.speakerId);
            d.expression = readString(j, "expression", d.expression);
            d.side = enumFromJson(j, "side", d.side, &parseSide);
            d.text = readLocalizedTextOr(j, "text", d.text);
            d.fontId = readString(j, "fontId", d.fontId);
            d.autoAdvanceTicks = readInt(j, "autoAdvanceTicks", d.autoAdvanceTicks);
            d.voiceId = readString(j, "voiceId", d.voiceId);
            d.backgroundId = readString(j, "backgroundId", d.backgroundId);
            d.musicId = readString(j, "musicId", d.musicId);
            d.effectId = readString(j, "effectId", d.effectId);
            d.choices = readObjectArray<StoryChoice>(
                j, "choices", "story choice", [](const Json &node) { return storyChoiceFromJson(node); });
            d.targetScene = readString(j, "targetScene", d.targetScene);
            d.setFlag = readString(j, "setFlag", d.setFlag);
            d.requireFlag = readString(j, "requireFlag", d.requireFlag);
            d.endingId = readString(j, "endingId", d.endingId);
            d.waitTicks = readInt(j, "waitTicks", d.waitTicks);
            return d;
        }

        StoryScene storySceneFromJson(const Json &j)
        {
            StoryScene d;
            d.id = readString(j, "id", d.id);
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.backgroundId = readString(j, "backgroundId", d.backgroundId);
            d.musicId = readString(j, "musicId", d.musicId);
            d.nodes = readObjectArray<StoryNode>(
                j, "nodes", "story node", [](const Json &node) { return storyNodeFromJson(node); });
            return d;
        }

        EndingSpec endingSpecFromJson(const Json &j)
        {
            EndingSpec d;
            d.id = readString(j, "id", d.id);
            d.title = readLocalizedTextOr(j, "title", d.title);
            d.description = readLocalizedTextOr(j, "description", d.description);
            d.condition = readString(j, "condition", d.condition);
            d.sceneId = readString(j, "sceneId", d.sceneId);
            d.screenId = readString(j, "screenId", d.screenId);
            d.musicId = readString(j, "musicId", d.musicId);
            d.backgroundId = readString(j, "backgroundId", d.backgroundId);
            d.imageTexture = readString(j, "imageTexture", d.imageTexture);
            d.trueEnding = readBool(j, "trueEnding", d.trueEnding);
            d.sortOrder = readInt(j, "sortOrder", d.sortOrder);
            return d;
        }

        Story storyFromJson(const Json &j)
        {
            versionFromJson(j);
            Story d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.title = readLocalizedTextOr(j, "title", d.title);
            d.startScene = readString(j, "startScene", d.startScene);
            d.scenes = readObjectArray<StoryScene>(
                j, "scenes", "story scene", [](const Json &node) { return storySceneFromJson(node); });
            d.endings = readObjectArray<EndingSpec>(
                j, "endings", "ending", [](const Json &node) { return endingSpecFromJson(node); });
            return d;
        }

        // ---- Fonts, bullet authoring, spell cards --------------------------------

        FontSpec fontSpecFromJson(const Json &j)
        {
            versionFromJson(j);
            FontSpec d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.family = readString(j, "family", d.family);
            d.file = readString(j, "file", d.file);
            d.pixelSize = readFloat(j, "pixelSize", d.pixelSize);
            d.weight = readInt(j, "weight", d.weight);
            d.italic = readBool(j, "italic", d.italic);
            d.pixelArt = readBool(j, "pixelArt", d.pixelArt);
            d.lineHeight = readFloat(j, "lineHeight", d.lineHeight);
            d.letterSpacing = readFloat(j, "letterSpacing", d.letterSpacing);
            if (field(j, "locales") != nullptr) { d.locales = readStringArray(j, "locales"); }
            if (field(j, "usages") != nullptr) { d.usages = readStringArray(j, "usages"); }
            d.fallbackId = readString(j, "fallbackId", d.fallbackId);
            return d;
        }

        BulletShape bulletShapeFromJson(const Json &j)
        {
            versionFromJson(j);
            BulletShape d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.kind = enumFromJson(j, "kind", d.kind, &parseShapeKind);
            d.texture = readString(j, "texture", d.texture);
            d.color = readColor(j, "color", d.color);
            d.radius = readFloat(j, "radius", d.radius);
            d.outline = readFloat(j, "outline", d.outline);
            d.additive = readBool(j, "additive", d.additive);
            d.sides = readInt(j, "sides", d.sides);
            d.innerRadius = readFloat(j, "innerRadius", d.innerRadius);
            d.points = readVec2Array(j, "points");
            d.generatorExpression = readString(j, "generatorExpression", d.generatorExpression);
            return d;
        }

        BulletMotion bulletMotionFromJson(const Json &j)
        {
            versionFromJson(j);
            BulletMotion d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.kind = enumFromJson(j, "kind", d.kind, &parseMotionKind);
            d.speedExpression = readString(j, "speedExpression", d.speedExpression);
            d.angleExpression = readString(j, "angleExpression", d.angleExpression);
            d.accelExpression = readString(j, "accelExpression", d.accelExpression);
            d.xExpression = readString(j, "xExpression", d.xExpression);
            d.yExpression = readString(j, "yExpression", d.yExpression);
            d.sizeExpression = readString(j, "sizeExpression", d.sizeExpression);
            d.latexSource = readString(j, "latexSource", d.latexSource);
            if (field(j, "variables") != nullptr) { d.variables = readStringArray(j, "variables"); }
            return d;
        }

        LaserSpec laserSpecFromJson(const Json &j)
        {
            versionFromJson(j);
            LaserSpec d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.kind = enumFromJson(j, "kind", d.kind, &parseLaserKind);
            d.width = readFloat(j, "width", d.width);
            d.length = readFloat(j, "length", d.length);
            d.warmupTicks = readInt(j, "warmupTicks", d.warmupTicks);
            d.activeTicks = readInt(j, "activeTicks", d.activeTicks);
            d.cooldownTicks = readInt(j, "cooldownTicks", d.cooldownTicks);
            d.rotateSpeed = readFloat(j, "rotateSpeed", d.rotateSpeed);
            d.lengthSpeed = readFloat(j, "lengthSpeed", d.lengthSpeed);
            d.hitboxEnabled = readBool(j, "hitboxEnabled", d.hitboxEnabled);
            d.grazeEnabled = readBool(j, "grazeEnabled", d.grazeEnabled);
            d.texture = readString(j, "texture", d.texture);
            d.color = readColor(j, "color", d.color);
            d.warmupAlpha = readFloat(j, "warmupAlpha", d.warmupAlpha);
            d.motionId = readString(j, "motionId", d.motionId);
            return d;
        }

        AdvancedBulletSpec advancedBulletSpecFromJson(const Json &j)
        {
            versionFromJson(j);
            AdvancedBulletSpec d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.shapeId = readString(j, "shapeId", d.shapeId);
            d.motionId = readString(j, "motionId", d.motionId);
            d.aim = enumFromJson(j, "aim", d.aim, &parseAimMode);
            d.aimSpread = readFloat(j, "aimSpread", d.aimSpread);
            d.aimLeadTicks = readInt(j, "aimLeadTicks", d.aimLeadTicks);
            d.count = readInt(j, "count", d.count);
            d.spread = readFloat(j, "spread", d.spread);
            d.speed = readFloat(j, "speed", d.speed);
            d.accel = readFloat(j, "accel", d.accel);
            d.maxSpeed = readFloat(j, "maxSpeed", d.maxSpeed);
            d.angularVelocity = readFloat(j, "angularVelocity", d.angularVelocity);
            d.lifetime = readInt(j, "lifetime", d.lifetime);
            d.hitbox = readFloat(j, "hitbox", d.hitbox);
            d.grazeRadius = readFloat(j, "grazeRadius", d.grazeRadius);
            d.splitShapeId = readString(j, "splitShapeId", d.splitShapeId);
            d.splitAtTick = readInt(j, "splitAtTick", d.splitAtTick);
            d.splitCount = readInt(j, "splitCount", d.splitCount);
            d.splitSpeed = readFloat(j, "splitSpeed", d.splitSpeed);
            d.splitSpread = readFloat(j, "splitSpread", d.splitSpread);
            return d;
        }

        SpellCard spellCardFromJson(const Json &j)
        {
            versionFromJson(j);
            SpellCard d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.name = readLocalizedTextOr(j, "name", d.name);
            d.owner = readLocalizedTextOr(j, "owner", d.owner);
            d.characterId = readString(j, "characterId", d.characterId);
            d.patternId = readString(j, "patternId", d.patternId);
            d.durationTicks = readInt(j, "durationTicks", d.durationTicks);
            d.hp = readInt(j, "hp", d.hp);
            d.bonus = readInt(j, "bonus", d.bonus);
            d.timeOut = readBool(j, "timeOut", d.timeOut);
            d.backgroundTexture = readString(j, "backgroundTexture", d.backgroundTexture);
            d.backgroundTint = readColor(j, "backgroundTint", d.backgroundTint);
            d.portraitExpression = readString(j, "portraitExpression", d.portraitExpression);
            d.effectKind = enumFromJson(j, "effectKind", d.effectKind, &parseSpellEffectKind);
            d.flashStrength = readFloat(j, "flashStrength", d.flashStrength);
            d.flashTicks = readInt(j, "flashTicks", d.flashTicks);
            d.shakeStrength = readFloat(j, "shakeStrength", d.shakeStrength);
            d.shakeTicks = readInt(j, "shakeTicks", d.shakeTicks);
            d.tint = readColor(j, "tint", d.tint);
            d.tintAlpha = readFloat(j, "tintAlpha", d.tintAlpha);
            d.slowdownTicks = readInt(j, "slowdownTicks", d.slowdownTicks);
            d.overlayTexture = readString(j, "overlayTexture", d.overlayTexture);
            d.startSfx = readString(j, "startSfx", d.startSfx);
            d.declareVoice = readString(j, "declareVoice", d.declareVoice);
            d.bgmStyle = readString(j, "bgmStyle", d.bgmStyle);
            return d;
        }

        // ---- Game configuration ---------------------------------------------------

        KeyBinding keyBindingFromJson(const Json &j)
        {
            KeyBinding d;
            d.action = readString(j, "action", d.action);
            d.primary = readInt(j, "primary", d.primary);
            d.secondary = readInt(j, "secondary", d.secondary);
            return d;
        }

        BgmStyleRule bgmStyleRuleFromJson(const Json &j)
        {
            BgmStyleRule d;
            d.style = readString(j, "style", d.style);
            d.trackId = readString(j, "trackId", d.trackId);
            d.fadeTicks = readInt(j, "fadeTicks", d.fadeTicks);
            d.priority = readInt(j, "priority", d.priority);
            d.requireFlag = readString(j, "requireFlag", d.requireFlag);
            return d;
        }

        ResolutionPreset resolutionPresetFromJson(const Json &j)
        {
            ResolutionPreset d;
            d.label = readLocalizedTextOr(j, "label", d.label);
            d.width = readInt(j, "width", d.width);
            d.height = readInt(j, "height", d.height);
            d.simulateHighDpi = readBool(j, "simulateHighDpi", d.simulateHighDpi);
            return d;
        }

        ScreenLayoutRect screenLayoutRectFromJson(const Json &j)
        {
            if (!j.is_object())
            {
                throw std::runtime_error("expected {x, y, width, height} object for screen layout rect");
            }
            ScreenLayoutRect d;
            d.x = readInt(j, "x", d.x);
            d.y = readInt(j, "y", d.y);
            d.width = readInt(j, "width", d.width);
            d.height = readInt(j, "height", d.height);
            return d;
        }

        GameScreenLayout gameScreenLayoutFromJson(const Json &j)
        {
            // Default-constructed GameScreenLayout is the full_canvas preset, which is
            // also the back-compat fallback for documents without a layout object.
            GameScreenLayout d;
            d.preset = readString(j, "preset", d.preset);
            d.playfield = readScreenLayoutRect(j, "playfield", d.playfield);
            d.sidebarVisible = readBool(j, "sidebarVisible", d.sidebarVisible);
            d.sidebar = readScreenLayoutRect(j, "sidebar", d.sidebar);
            d.sidebarColor = readColor(j, "sidebarColor", d.sidebarColor);
            d.sidebarTexture = readString(j, "sidebarTexture", d.sidebarTexture);
            d.sidebarTitle = readLocalizedTextOr(j, "sidebarTitle", d.sidebarTitle);
            d.hudOverlayScreen = readString(j, "hudOverlayScreen", d.hudOverlayScreen);
            d.drawSidebarHud = readBool(j, "drawSidebarHud", d.drawSidebarHud);
            d.showFrameBorder = readBool(j, "showFrameBorder", d.showFrameBorder);
            return d;
        }

        GameConfig gameConfigFromJson(const Json &j)
        {
            versionFromJson(j);
            GameConfig d;
            d.formatVersion = kFormatVersion;
            d.id = readString(j, "id", std::string{});
            d.title = readLocalizedTextOr(j, "title", d.title);
            d.logicalWidth = readInt(j, "logicalWidth", d.logicalWidth);
            d.logicalHeight = readInt(j, "logicalHeight", d.logicalHeight);
            d.resolutionMode = enumFromJson(j, "resolutionMode", d.resolutionMode, &parseResolutionMode);
            d.resolutionPresets = readObjectArray<ResolutionPreset>(
                j, "resolutionPresets", "resolution preset",
                [](const Json &node) { return resolutionPresetFromJson(node); });
            d.vsync = readBool(j, "vsync", d.vsync);
            d.frameRateLimit = readInt(j, "frameRateLimit", d.frameRateLimit);
            d.integerScaling = readBool(j, "integerScaling", d.integerScaling);
            d.masterVolume = readFloat(j, "masterVolume", d.masterVolume);
            d.musicVolume = readFloat(j, "musicVolume", d.musicVolume);
            d.sfxVolume = readFloat(j, "sfxVolume", d.sfxVolume);
            d.voiceVolume = readFloat(j, "voiceVolume", d.voiceVolume);
            d.bgmCrossFade = readBool(j, "bgmCrossFade", d.bgmCrossFade);
            d.bgmFadeTicks = readInt(j, "bgmFadeTicks", d.bgmFadeTicks);
            d.bgmStyles = readObjectArray<BgmStyleRule>(
                j, "bgmStyles", "bgm style rule", [](const Json &node) { return bgmStyleRuleFromJson(node); });
            d.keyBindings = readObjectArray<KeyBinding>(
                j, "keyBindings", "key binding", [](const Json &node) { return keyBindingFromJson(node); });
            d.allowPlayerRebinding = readBool(j, "allowPlayerRebinding", d.allowPlayerRebinding);
            d.arrowKeyMode = readInt(j, "arrowKeyMode", d.arrowKeyMode);
            d.startingLives = readInt(j, "startingLives", d.startingLives);
            d.startingBombs = readInt(j, "startingBombs", d.startingBombs);
            d.defaultDifficulty = enumFromJson(j, "defaultDifficulty", d.defaultDifficulty, &parseDifficulty);
            d.showHitbox = readBool(j, "showHitbox", d.showHitbox);
            d.hitboxVisualScale = readFloat(j, "hitboxVisualScale", d.hitboxVisualScale);
            d.continueCount = readInt(j, "continueCount", d.continueCount);
            d.splashScreen = readString(j, "splashScreen", d.splashScreen);
            d.titleScreen = readString(j, "titleScreen", d.titleScreen);
            d.story = readString(j, "story", d.story);
            d.startupStage = readString(j, "startupStage", d.startupStage);
            d.endingScreen = readString(j, "endingScreen", d.endingScreen);
            d.defaultFont = readString(j, "defaultFont", d.defaultFont);
            // v1/v2 documents written before the layout model simply omit `layout`;
            // the struct default (full_canvas) is the back-compat layout.
            if (const Json *layout = field(j, "layout"))
            {
                if (!layout->is_object()) { throw std::runtime_error("layout must be an object"); }
                d.layout = gameScreenLayoutFromJson(*layout);
            }
            return d;
        }
    } // namespace detail

    // ===========================================================================
    // ContentDatabase
    // ===========================================================================

    namespace
    {
        template<typename Map>
        typename Map::mapped_type *findMutable(Map &map, std::string_view id)
        {
            const auto it = map.find(std::string(id));
            return it == map.end() ? nullptr : &it->second;
        }

        template<typename Map>
        const typename Map::mapped_type *findConst(const Map &map, std::string_view id)
        {
            const auto it = map.find(std::string(id));
            return it == map.end() ? nullptr : &it->second;
        }

        template<typename Map>
        void collectSortedIds(const Map &map, std::vector<std::string> &ids)
        {
            ids.clear();
            ids.reserve(map.size());
            for (const auto &entry: map) { ids.push_back(entry.first); }
            std::sort(ids.begin(), ids.end());
        }

        template<typename Document, typename FromJson>
        std::size_t scanDocumentDirectory(const std::filesystem::path &directory,
                                          std::unordered_map<std::string, Document> &documents,
                                          DocumentType type, std::string *error, bool &ok, FromJson &&fromJson)
        {
            std::error_code iteratorError;
            if (!std::filesystem::is_directory(directory, iteratorError)) { return 0; }
            std::vector<std::filesystem::path> files;
            for (std::filesystem::directory_iterator it(directory, iteratorError), end; it != end;
                 it.increment(iteratorError))
            {
                if (iteratorError) { break; }
                if (!it->is_regular_file()) { continue; }
                if (it->path().extension() == ".json") { files.push_back(it->path()); }
            }
            if (iteratorError)
            {
                detail::appendError(error, directory.string() + ": cannot enumerate directory: " +
                                           iteratorError.message());
                ok = false;
                return 0;
            }
            std::sort(files.begin(), files.end());
            std::size_t loaded = 0;
            for (const auto &file: files)
            {
                detail::Json json;
                std::string parseError;
                if (!detail::parseFileJson(file, json, &parseError))
                {
                    detail::appendError(error, parseError);
                    ok = false;
                    continue;
                }
                try
                {
                    Document document = fromJson(json);
                    if (document.id.empty()) { document.id = stemId(file); }
                    if (!detail::isSafeDocumentId(document.id))
                    {
                        detail::appendError(error, file.string() + ": invalid id '" + document.id + "'");
                        ok = false;
                        continue;
                    }
                    const auto existing = documents.find(document.id);
                    if (existing != documents.end())
                    {
                        VSTG_LOG_WARN("content: duplicate %s id '%s' (file %s overrides earlier document)",
                                      std::string(documentTypeName(type)).c_str(), document.id.c_str(),
                                      file.string().c_str());
                    }
                    documents[document.id] = std::move(document);
                    ++loaded;
                } catch (const std::exception &exception)
                {
                    detail::appendError(error, file.string() + ": " + exception.what());
                    ok = false;
                }
            }
            return loaded;
        }

        template<typename Document, typename FromJson>
        bool loadSingleFile(const std::filesystem::path &path, Document &out, std::string *error,
                            FromJson &&fromJson)
        {
            detail::Json json;
            if (!detail::parseFileJson(path, json, error)) { return false; }
            try { out = fromJson(json); } catch (const std::exception &exception)
            {
                if (error != nullptr) { *error = path.string() + ": " + exception.what(); }
                return false;
            }
            if (out.id.empty()) { out.id = stemId(path); }
            return true;
        }

        template<typename Document>
        bool serializeDocument(const Document &document, std::string &out, std::string *error)
        {
            try { out = detail::toJson(document).dump(2); } catch (const std::exception &exception)
            {
                if (error != nullptr) { *error = std::string("cannot serialize document: ") + exception.what(); }
                return false;
            }
            out.push_back('\n');
            return true;
        }

        template<typename Document>
        bool saveSingleFile(const std::filesystem::path &path, const Document &document,
                            std::string *error)
        {
            std::string serialized;
            if (!serializeDocument(document, serialized, error)) { return false; }
            return detail::writeFileText(path, serialized, error);
        }

        bool requireRoot(const std::filesystem::path &root, std::string *error)
        {
            if (root.empty())
            {
                if (error != nullptr) { *error = "content root is not set"; }
                return false;
            }
            return true;
        }

        // Detects the document type of a legacy JSON file kept directly in the content
        // root (schema v1 projects). Returns false when the file is not content.
        bool detectLegacyDocumentType(const detail::Json &json, DocumentType &out)
        {
            const auto has = [&json](const char *key) { return json.contains(key); };
            if (has("emitters")) { out = DocumentType::Pattern; } else if (
                has("events")) { out = DocumentType::Stage; } else if (
                has("lines")) { out = DocumentType::Dialogue; } else if (
                has("scenes") || has("endings")) { out = DocumentType::Story; } else if (has("elements"))
            {
                out = DocumentType::Screen;
            } else if (has("topColor") || has("bottomColor") || has("starCount") || has("stars") ||
                       has("layers")) { out = DocumentType::Background; } else if (
                has("lives") || has("focusSpeed") || has("portraits") ||
                has("role")) { out = DocumentType::Character; } else if (has("styleTags") || has("category"))
            {
                out = DocumentType::Audio;
            } else if (has("resolutionPresets") || has("keyBindings") || has("bgmStyles") ||
                       has("masterVolume") || has("startingLives")) { out = DocumentType::GameConfig; } else if (
                has("warmupTicks")) { out = DocumentType::Laser; } else if (
                has("splitAtTick")) { out = DocumentType::AdvancedBullet; } else if (
                has("generatorExpression") || has("sides") ||
                has("innerRadius")) { out = DocumentType::BulletShape; } else if (
                has("speedExpression") || has("latexSource") || has("variables") ||
                has("angleExpression")) { out = DocumentType::BulletMotion; } else if (
                has("bonus") || has("timeOut") || has("portraitExpression")) { out = DocumentType::SpellCard; } else if
            (has("pixelSize") || has("lineHeight") || has("usages")) { out = DocumentType::Font; } else if (
                has("texture") && has("kind") && has("radius")) { out = DocumentType::BulletShape; } else
            {
                return false;
            }
            return true;
        }
    } // namespace

    ContentDatabase::ContentDatabase(ContentDatabase &&) noexcept = default;

    ContentDatabase &ContentDatabase::operator=(ContentDatabase &&) noexcept = default;

    void ContentDatabase::clear()
    {
        loaded_ = false;
        manifest_ = GameManifest{};
        characters_.clear();
        patterns_.clear();
        stages_.clear();
        dialogues_.clear();
        backgrounds_.clear();
        audio_.clear();
        screens_.clear();
        stories_.clear();
        fonts_.clear();
        shapes_.clear();
        motions_.clear();
        lasers_.clear();
        advanced_.clear();
        spellCards_.clear();
        gameConfigs_.clear();
        characterIds_.clear();
        patternIds_.clear();
        stageIds_.clear();
        dialogueIds_.clear();
        backgroundIds_.clear();
        audioIds_.clear();
        screenIds_.clear();
        storyIds_.clear();
        fontIds_.clear();
        shapeIds_.clear();
        motionIds_.clear();
        laserIds_.clear();
        advancedIds_.clear();
        spellCardIds_.clear();
        gameConfigIds_.clear();
    }

    void ContentDatabase::rebuildIdLists()
    {
        collectSortedIds(characters_, characterIds_);
        collectSortedIds(patterns_, patternIds_);
        collectSortedIds(stages_, stageIds_);
        collectSortedIds(dialogues_, dialogueIds_);
        collectSortedIds(backgrounds_, backgroundIds_);
        collectSortedIds(audio_, audioIds_);
        collectSortedIds(screens_, screenIds_);
        collectSortedIds(stories_, storyIds_);
        collectSortedIds(fonts_, fontIds_);
        collectSortedIds(shapes_, shapeIds_);
        collectSortedIds(motions_, motionIds_);
        collectSortedIds(lasers_, laserIds_);
        collectSortedIds(advanced_, advancedIds_);
        collectSortedIds(spellCards_, spellCardIds_);
        collectSortedIds(gameConfigs_, gameConfigIds_);
    }

    void ContentDatabase::refreshIdLists() { rebuildIdLists(); }

    bool ContentDatabase::load(const std::filesystem::path &contentRoot, std::string *error)
    {
        clear();
        root_ = contentRoot;
        if (error != nullptr) { error->clear(); }

        const std::filesystem::path manifestPath = root_ / "game.json";
        {
            detail::Json json;
            std::string parseError;
            if (!detail::parseFileJson(manifestPath, json, &parseError))
            {
                detail::appendError(error, parseError.empty()
                                               ? (manifestPath.string() + ": cannot load game.json")
                                               : parseError);
                loaded_ = false;
                return false;
            }
            try { manifest_ = detail::gameManifestFromJson(json); } catch (const std::exception &exception)
            {
                detail::appendError(error, manifestPath.string() + ": " + exception.what());
                loaded_ = false;
                return false;
            }
        }

        bool ok = true;
        scanDocumentDirectory<Background>(
            backgroundsDirectory(), backgrounds_, DocumentType::Background, error, ok,
            [](const detail::Json &j) { return detail::backgroundFromJson(j); });
        scanDocumentDirectory<Character>(
            charactersDirectory(), characters_, DocumentType::Character, error, ok,
            [](const detail::Json &j) { return detail::characterFromJson(j); });
        scanDocumentDirectory<Dialogue>(
            dialoguesDirectory(), dialogues_, DocumentType::Dialogue, error, ok,
            [](const detail::Json &j) { return detail::dialogueFromJson(j); });
        scanDocumentDirectory<DanmakuPattern>(
            patternsDirectory(), patterns_, DocumentType::Pattern, error, ok,
            [](const detail::Json &j) { return detail::danmakuPatternFromJson(j); });
        scanDocumentDirectory<Stage>(
            stagesDirectory(), stages_, DocumentType::Stage, error, ok,
            [](const detail::Json &j) { return detail::stageFromJson(j); });
        scanDocumentDirectory<AudioAsset>(
            audioDirectory(), audio_, DocumentType::Audio, error, ok,
            [](const detail::Json &j) { return detail::audioAssetFromJson(j); });
        scanDocumentDirectory<ScreenSpec>(
            screensDirectory(), screens_, DocumentType::Screen, error, ok,
            [](const detail::Json &j) { return detail::screenSpecFromJson(j); });
        scanDocumentDirectory<Story>(
            storiesDirectory(), stories_, DocumentType::Story, error, ok,
            [](const detail::Json &j) { return detail::storyFromJson(j); });
        scanDocumentDirectory<FontSpec>(
            fontsDirectory(), fonts_, DocumentType::Font, error, ok,
            [](const detail::Json &j) { return detail::fontSpecFromJson(j); });
        scanDocumentDirectory<BulletShape>(
            bulletShapesDirectory(), shapes_, DocumentType::BulletShape, error, ok,
            [](const detail::Json &j) { return detail::bulletShapeFromJson(j); });
        scanDocumentDirectory<BulletMotion>(
            bulletMotionsDirectory(), motions_, DocumentType::BulletMotion, error, ok,
            [](const detail::Json &j) { return detail::bulletMotionFromJson(j); });
        scanDocumentDirectory<LaserSpec>(
            bulletLasersDirectory(), lasers_, DocumentType::Laser, error, ok,
            [](const detail::Json &j) { return detail::laserSpecFromJson(j); });
        scanDocumentDirectory<AdvancedBulletSpec>(
            bulletAdvancedDirectory(), advanced_, DocumentType::AdvancedBullet, error, ok,
            [](const detail::Json &j) { return detail::advancedBulletSpecFromJson(j); });
        scanDocumentDirectory<SpellCard>(
            spellCardsDirectory(), spellCards_, DocumentType::SpellCard, error, ok,
            [](const detail::Json &j) { return detail::spellCardFromJson(j); });
        scanDocumentDirectory<GameConfig>(
            gameConfigDirectory(), gameConfigs_, DocumentType::GameConfig, error, ok,
            [](const detail::Json &j) { return detail::gameConfigFromJson(j); });

        // Legacy support: accept documents kept directly in the content root
        // (schema v1). Canonical subdirectories always win when an id is duplicated.
        std::error_code iteratorError;
        std::vector<std::filesystem::path> legacyFiles;
        for (std::filesystem::directory_iterator it(root_, iteratorError), end; it != end;
             it.increment(iteratorError))
        {
            if (iteratorError) { break; }
            if (!it->is_regular_file() || it->path().extension() != ".json") { continue; }
            if (it->path().filename() == "game.json" || it->path().filename() == "project.vstg.json") { continue; }
            legacyFiles.push_back(it->path());
        }
        if (iteratorError)
        {
            detail::appendError(error, root_.string() + ": cannot enumerate content root: " +
                                       iteratorError.message());
            ok = false;
        }
        std::sort(legacyFiles.begin(), legacyFiles.end());
        for (const auto &file: legacyFiles)
        {
            std::string documentError;
            if (!loadDocumentFile(file, &documentError) && !documentError.empty())
            {
                detail::appendError(error, documentError);
                ok = false;
            }
        }

        rebuildIdLists();

        // Manifest entry-point fallbacks: a project that never authored the v2
        // entry-point ids still launches into its first available documents.
        if (manifest_.startupStage.empty() && !stageIds_.empty()) { manifest_.startupStage = stageIds_.front(); }
        if (manifest_.gameConfig.empty() && !gameConfigIds_.empty()) { manifest_.gameConfig = gameConfigIds_.front(); }
        if (manifest_.story.empty() && !storyIds_.empty()) { manifest_.story = storyIds_.front(); }
        if (manifest_.splashScreen.empty())
        {
            for (const std::string &id: screenIds_)
            {
                if (screens_.at(id).kind == ScreenKind::Splash)
                {
                    manifest_.splashScreen = id;
                    break;
                }
            }
        }
        if (manifest_.titleScreen.empty())
        {
            for (const std::string &id: screenIds_)
            {
                if (screens_.at(id).kind == ScreenKind::Title)
                {
                    manifest_.titleScreen = id;
                    break;
                }
            }
        }

        loaded_ = true;
        return ok;
    }

    bool ContentDatabase::loadDocumentFile(const std::filesystem::path &file, std::string *error)
    {
        detail::Json json;
        if (!detail::parseFileJson(file, json, error)) { return false; }
        try
        {
            std::string id = detail::readString(json, "id", std::string{});
            if (id.empty()) { id = stemId(file); }
            if (!detail::isSafeDocumentId(id))
            {
                if (error != nullptr) { *error = file.string() + ": invalid document id '" + id + "'"; }
                return false;
            }
            DocumentType type = DocumentType::Manifest;
            if (!detectLegacyDocumentType(json, type))
            {
                // Arbitrary non-content JSON documents are ignored by design.
                return true;
            }
            switch (type)
            {
                case DocumentType::Character:
                {
                    if (characters_.count(id) == 0)
                    {
                        Character document = detail::characterFromJson(json);
                        document.id = id;
                        characters_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Pattern:
                {
                    if (patterns_.count(id) == 0)
                    {
                        DanmakuPattern document = detail::danmakuPatternFromJson(json);
                        document.id = id;
                        patterns_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Stage:
                {
                    if (stages_.count(id) == 0)
                    {
                        Stage document = detail::stageFromJson(json);
                        document.id = id;
                        stages_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Dialogue:
                {
                    if (dialogues_.count(id) == 0)
                    {
                        Dialogue document = detail::dialogueFromJson(json);
                        document.id = id;
                        dialogues_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Background:
                {
                    if (backgrounds_.count(id) == 0)
                    {
                        Background document = detail::backgroundFromJson(json);
                        document.id = id;
                        backgrounds_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Audio:
                {
                    if (audio_.count(id) == 0)
                    {
                        AudioAsset document = detail::audioAssetFromJson(json);
                        document.id = id;
                        audio_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Screen:
                {
                    if (screens_.count(id) == 0)
                    {
                        ScreenSpec document = detail::screenSpecFromJson(json);
                        document.id = id;
                        screens_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Story:
                {
                    if (stories_.count(id) == 0)
                    {
                        Story document = detail::storyFromJson(json);
                        document.id = id;
                        stories_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Font:
                {
                    if (fonts_.count(id) == 0)
                    {
                        FontSpec document = detail::fontSpecFromJson(json);
                        document.id = id;
                        fonts_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::BulletShape:
                {
                    if (shapes_.count(id) == 0)
                    {
                        BulletShape document = detail::bulletShapeFromJson(json);
                        document.id = id;
                        shapes_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::BulletMotion:
                {
                    if (motions_.count(id) == 0)
                    {
                        BulletMotion document = detail::bulletMotionFromJson(json);
                        document.id = id;
                        motions_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Laser:
                {
                    if (lasers_.count(id) == 0)
                    {
                        LaserSpec document = detail::laserSpecFromJson(json);
                        document.id = id;
                        lasers_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::AdvancedBullet:
                {
                    if (advanced_.count(id) == 0)
                    {
                        AdvancedBulletSpec document = detail::advancedBulletSpecFromJson(json);
                        document.id = id;
                        advanced_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::SpellCard:
                {
                    if (spellCards_.count(id) == 0)
                    {
                        SpellCard document = detail::spellCardFromJson(json);
                        document.id = id;
                        spellCards_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::GameConfig:
                {
                    if (gameConfigs_.count(id) == 0)
                    {
                        GameConfig document = detail::gameConfigFromJson(json);
                        document.id = id;
                        gameConfigs_[id] = std::move(document);
                    }
                    break;
                }
                case DocumentType::Manifest:
                case DocumentType::Project:
                    break;
            }
            return true;
        } catch (const std::exception &exception)
        {
            if (error != nullptr) { *error = file.string() + ": " + exception.what(); }
            return false;
        }
    }

    bool ContentDatabase::reload(std::string *error) { return load(root_, error); }

    // ---- typed lookup ---------------------------------------------------------

    const Character *ContentDatabase::findCharacter(std::string_view id) const { return findConst(characters_, id); }
    const DanmakuPattern *ContentDatabase::findPattern(std::string_view id) const { return findConst(patterns_, id); }
    const Stage *ContentDatabase::findStage(std::string_view id) const { return findConst(stages_, id); }
    const Dialogue *ContentDatabase::findDialogue(std::string_view id) const { return findConst(dialogues_, id); }
    const Background *ContentDatabase::findBackground(std::string_view id) const { return findConst(backgrounds_, id); }
    const AudioAsset *ContentDatabase::findAudio(std::string_view id) const { return findConst(audio_, id); }
    const ScreenSpec *ContentDatabase::findScreen(std::string_view id) const { return findConst(screens_, id); }
    const Story *ContentDatabase::findStory(std::string_view id) const { return findConst(stories_, id); }
    const FontSpec *ContentDatabase::findFont(std::string_view id) const { return findConst(fonts_, id); }
    const BulletShape *ContentDatabase::findShape(std::string_view id) const { return findConst(shapes_, id); }
    const BulletMotion *ContentDatabase::findMotion(std::string_view id) const { return findConst(motions_, id); }
    const LaserSpec *ContentDatabase::findLaser(std::string_view id) const { return findConst(lasers_, id); }

    const AdvancedBulletSpec *ContentDatabase::findAdvanced(std::string_view id) const
    {
        return findConst(advanced_, id);
    }

    const SpellCard *ContentDatabase::findSpellCard(std::string_view id) const { return findConst(spellCards_, id); }
    const GameConfig *ContentDatabase::findGameConfig(std::string_view id) const { return findConst(gameConfigs_, id); }

    Character *ContentDatabase::findCharacter(std::string_view id) { return findMutable(characters_, id); }
    DanmakuPattern *ContentDatabase::findPattern(std::string_view id) { return findMutable(patterns_, id); }
    Stage *ContentDatabase::findStage(std::string_view id) { return findMutable(stages_, id); }
    Dialogue *ContentDatabase::findDialogue(std::string_view id) { return findMutable(dialogues_, id); }
    Background *ContentDatabase::findBackground(std::string_view id) { return findMutable(backgrounds_, id); }
    AudioAsset *ContentDatabase::findAudio(std::string_view id) { return findMutable(audio_, id); }
    ScreenSpec *ContentDatabase::findScreen(std::string_view id) { return findMutable(screens_, id); }
    Story *ContentDatabase::findStory(std::string_view id) { return findMutable(stories_, id); }
    FontSpec *ContentDatabase::findFont(std::string_view id) { return findMutable(fonts_, id); }
    BulletShape *ContentDatabase::findShape(std::string_view id) { return findMutable(shapes_, id); }
    BulletMotion *ContentDatabase::findMotion(std::string_view id) { return findMutable(motions_, id); }
    LaserSpec *ContentDatabase::findLaser(std::string_view id) { return findMutable(lasers_, id); }
    AdvancedBulletSpec *ContentDatabase::findAdvanced(std::string_view id) { return findMutable(advanced_, id); }
    SpellCard *ContentDatabase::findSpellCard(std::string_view id) { return findMutable(spellCards_, id); }
    GameConfig *ContentDatabase::findGameConfig(std::string_view id) { return findMutable(gameConfigs_, id); }

    // ---- mutable storage ------------------------------------------------------

    bool ContentDatabase::insert(const Character &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        characters_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const DanmakuPattern &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        patterns_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const Stage &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        stages_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const Dialogue &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        dialogues_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const Background &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        backgrounds_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const AudioAsset &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        audio_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const ScreenSpec &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        screens_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const Story &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        stories_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const FontSpec &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        fonts_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const BulletShape &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        shapes_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const BulletMotion &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        motions_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const LaserSpec &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        lasers_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const AdvancedBulletSpec &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        advanced_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const SpellCard &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        spellCards_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::insert(const GameConfig &document)
    {
        if (!detail::isSafeDocumentId(document.id)) return false;
        gameConfigs_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::remove(DocumentType type, std::string_view id)
    {
        std::size_t removed = 0;
        const std::string key(id);
        switch (type)
        {
            case DocumentType::Character: removed = characters_.erase(key);
                break;
            case DocumentType::Pattern: removed = patterns_.erase(key);
                break;
            case DocumentType::Stage: removed = stages_.erase(key);
                break;
            case DocumentType::Dialogue: removed = dialogues_.erase(key);
                break;
            case DocumentType::Background: removed = backgrounds_.erase(key);
                break;
            case DocumentType::Audio: removed = audio_.erase(key);
                break;
            case DocumentType::Screen: removed = screens_.erase(key);
                break;
            case DocumentType::Story: removed = stories_.erase(key);
                break;
            case DocumentType::Font: removed = fonts_.erase(key);
                break;
            case DocumentType::BulletShape: removed = shapes_.erase(key);
                break;
            case DocumentType::BulletMotion: removed = motions_.erase(key);
                break;
            case DocumentType::Laser: removed = lasers_.erase(key);
                break;
            case DocumentType::AdvancedBullet: removed = advanced_.erase(key);
                break;
            case DocumentType::SpellCard: removed = spellCards_.erase(key);
                break;
            case DocumentType::GameConfig: removed = gameConfigs_.erase(key);
                break;
            case DocumentType::Manifest: return false;
            case DocumentType::Project: return false;
        }
        rebuildIdLists();
        return removed != 0;
    }

    // ---- persistence ----------------------------------------------------------

    namespace
    {
        bool requireSafeId(std::string_view kind, const std::string &id, std::string *error)
        {
            if (detail::isSafeDocumentId(id)) { return true; }
            if (error != nullptr) { *error = "invalid " + std::string(kind) + " id '" + id + "'"; }
            return false;
        }
    } // namespace

    bool ContentDatabase::writeDocument(DocumentType type, const std::string &id,
                                        const std::string &serialized, std::string *error)
    {
        if (type != DocumentType::Manifest && type != DocumentType::Project)
        {
            if (!detail::isSafeDocumentId(id))
            {
                if (error != nullptr) { *error = "invalid document id '" + id + "'"; }
                return false;
            }
        }
        return detail::writeFileText(fileFor(type, id), serialized, error);
    }

    std::filesystem::path ContentDatabase::fileFor(DocumentType type, std::string_view id) const
    {
        switch (type)
        {
            case DocumentType::Manifest:
                return root_ / "game.json";
            case DocumentType::Project:
            {
                const std::filesystem::path parent = root_.parent_path();
                return (parent.empty() ? root_ : parent) / "project.vstg.json";
            }
            default:
                break;
        }
        return root_ / documentDirectory(type) / (std::string(id) + ".json");
    }

    bool ContentDatabase::saveCharacter(const Character &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("character", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Character, document.id, serialized, error)) return false;
        characters_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::savePattern(const DanmakuPattern &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("pattern", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Pattern, document.id, serialized, error)) return false;
        patterns_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveStage(const Stage &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("stage", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Stage, document.id, serialized, error)) return false;
        stages_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveDialogue(const Dialogue &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("dialogue", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Dialogue, document.id, serialized, error)) return false;
        dialogues_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveBackground(const Background &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("background", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Background, document.id, serialized, error)) return false;
        backgrounds_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveAudio(const AudioAsset &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("audio", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Audio, document.id, serialized, error)) return false;
        audio_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveScreen(const ScreenSpec &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("screen", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Screen, document.id, serialized, error)) return false;
        screens_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveStory(const Story &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("story", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Story, document.id, serialized, error)) return false;
        stories_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveFont(const FontSpec &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("font", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Font, document.id, serialized, error)) return false;
        fonts_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveShape(const BulletShape &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("shape", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::BulletShape, document.id, serialized, error)) return false;
        shapes_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveMotion(const BulletMotion &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("motion", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::BulletMotion, document.id, serialized, error)) return false;
        motions_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveLaser(const LaserSpec &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("laser", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::Laser, document.id, serialized, error)) return false;
        lasers_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveAdvanced(const AdvancedBulletSpec &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("advanced bullet", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::AdvancedBullet, document.id, serialized, error)) return false;
        advanced_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveSpellCard(const SpellCard &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("spell card", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::SpellCard, document.id, serialized, error)) return false;
        spellCards_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveGameConfig(const GameConfig &document, std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("game config", document.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(document, serialized, error)) return false;
        if (!writeDocument(DocumentType::GameConfig, document.id, serialized, error)) return false;
        gameConfigs_[document.id] = document;
        rebuildIdLists();
        return true;
    }

    bool ContentDatabase::saveManifest(std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (!requireSafeId("game", manifest_.id, error)) return false;
        std::string serialized;
        if (!serializeDocument(manifest_, serialized, error)) return false;
        return writeDocument(DocumentType::Manifest, manifest_.id, serialized, error);
    }

    bool ContentDatabase::saveAll(std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        if (error != nullptr) { error->clear(); }
        bool ok = true;
        std::string manifestError;
        if (!saveManifest(&manifestError))
        {
            detail::appendError(error, manifestError);
            ok = false;
        }
        const auto saveCollection = [&](const auto &map, auto &&saveOne)
        {
            std::vector<std::string> ids;
            ids.reserve(map.size());
            for (const auto &entry: map) { ids.push_back(entry.first); }
            std::sort(ids.begin(), ids.end());
            for (const std::string &id: ids)
            {
                std::string documentError;
                if (!saveOne(map.at(id), &documentError))
                {
                    detail::appendError(error, documentError);
                    ok = false;
                }
            }
        };
        saveCollection(characters_,
                       [this](const Character &d, std::string *e) { return saveCharacter(d, e); });
        saveCollection(patterns_,
                       [this](const DanmakuPattern &d, std::string *e) { return savePattern(d, e); });
        saveCollection(stages_, [this](const Stage &d, std::string *e) { return saveStage(d, e); });
        saveCollection(dialogues_,
                       [this](const Dialogue &d, std::string *e) { return saveDialogue(d, e); });
        saveCollection(backgrounds_,
                       [this](const Background &d, std::string *e) { return saveBackground(d, e); });
        saveCollection(audio_, [this](const AudioAsset &d, std::string *e) { return saveAudio(d, e); });
        saveCollection(screens_, [this](const ScreenSpec &d, std::string *e) { return saveScreen(d, e); });
        saveCollection(stories_, [this](const Story &d, std::string *e) { return saveStory(d, e); });
        saveCollection(fonts_, [this](const FontSpec &d, std::string *e) { return saveFont(d, e); });
        saveCollection(shapes_, [this](const BulletShape &d, std::string *e) { return saveShape(d, e); });
        saveCollection(motions_, [this](const BulletMotion &d, std::string *e) { return saveMotion(d, e); });
        saveCollection(lasers_, [this](const LaserSpec &d, std::string *e) { return saveLaser(d, e); });
        saveCollection(advanced_,
                       [this](const AdvancedBulletSpec &d, std::string *e) { return saveAdvanced(d, e); });
        saveCollection(spellCards_,
                       [this](const SpellCard &d, std::string *e) { return saveSpellCard(d, e); });
        saveCollection(gameConfigs_,
                       [this](const GameConfig &d, std::string *e) { return saveGameConfig(d, e); });
        return ok;
    }

    bool ContentDatabase::deleteDocumentFile(DocumentType type, std::string_view id,
                                             std::string *error)
    {
        if (!requireRoot(root_, error)) return false;
        const std::filesystem::path path = fileFor(type, id);
        std::error_code fileError;
        const bool existed = std::filesystem::exists(path, fileError);
        if (fileError)
        {
            if (error != nullptr) { *error = path.string() + ": " + fileError.message(); }
            return false;
        }
        if (existed)
        {
            std::filesystem::remove(path, fileError);
            if (fileError)
            {
                if (error != nullptr) { *error = path.string() + ": " + fileError.message(); }
                return false;
            }
        }
        if (type != DocumentType::Manifest && type != DocumentType::Project) { remove(type, id); }
        return true;
    }

    // ---- static helpers -------------------------------------------------------

    bool ContentDatabase::ensureDirectoryLayout(const std::filesystem::path &root, std::string *error)
    {
        if (root.empty())
        {
            if (error != nullptr) { *error = "content root is not set"; }
            return false;
        }
        const std::array<const char *, 20> directories{
            "characters", "danmaku", "stages", "dialogue",
            "backgrounds", "audio", "audio/bgm", "audio/sfx",
            "audio/ambience", "audio/voice", "screens", "stories",
            "fonts", "bullets/shapes", "bullets/motions", "bullets/lasers",
            "bullets/advanced", "spellcards", "config", "textures"
        };
        for (const char *directory: directories)
        {
            std::error_code directoryError;
            std::filesystem::create_directories(root / directory, directoryError);
            if (directoryError)
            {
                if (error != nullptr) { *error = (root / directory).string() + ": " + directoryError.message(); }
                return false;
            }
        }
        return true;
    }

    bool ContentDatabase::loadCharacterFile(const std::filesystem::path &path, Character &out,
                                            std::string *error)
    {
        return loadSingleFile(path, out, error,
                              [](const detail::Json &j) { return detail::characterFromJson(j); });
    }

    bool ContentDatabase::saveCharacterFile(const std::filesystem::path &path, const Character &doc,
                                            std::string *error) { return saveSingleFile(path, doc, error); }

    bool ContentDatabase::loadPatternFile(const std::filesystem::path &path, DanmakuPattern &out,
                                          std::string *error)
    {
        return loadSingleFile(path, out, error,
                              [](const detail::Json &j) { return detail::danmakuPatternFromJson(j); });
    }

    bool ContentDatabase::savePatternFile(const std::filesystem::path &path, const DanmakuPattern &doc,
                                          std::string *error) { return saveSingleFile(path, doc, error); }

    bool ContentDatabase::loadStageFile(const std::filesystem::path &path, Stage &out,
                                        std::string *error)
    {
        return loadSingleFile(path, out, error,
                              [](const detail::Json &j) { return detail::stageFromJson(j); });
    }

    bool ContentDatabase::saveStageFile(const std::filesystem::path &path, const Stage &doc,
                                        std::string *error) { return saveSingleFile(path, doc, error); }

    bool ContentDatabase::loadDialogueFile(const std::filesystem::path &path, Dialogue &out,
                                           std::string *error)
    {
        return loadSingleFile(path, out, error,
                              [](const detail::Json &j) { return detail::dialogueFromJson(j); });
    }

    bool ContentDatabase::saveDialogueFile(const std::filesystem::path &path, const Dialogue &doc,
                                           std::string *error) { return saveSingleFile(path, doc, error); }

    bool ContentDatabase::loadGameConfigFile(const std::filesystem::path &path, GameConfig &out,
                                             std::string *error)
    {
        return loadSingleFile(path, out, error,
                              [](const detail::Json &j) { return detail::gameConfigFromJson(j); });
    }

    bool ContentDatabase::saveGameConfigFile(const std::filesystem::path &path, const GameConfig &doc,
                                             std::string *error) { return saveSingleFile(path, doc, error); }

    bool ContentDatabase::loadGameManifest(const std::filesystem::path &path, GameManifest &out,
                                           std::string *error)
    {
        detail::Json json;
        if (!detail::parseFileJson(path, json, error)) { return false; }
        try { out = detail::gameManifestFromJson(json); } catch (const std::exception &exception)
        {
            if (error != nullptr) { *error = path.string() + ": " + exception.what(); }
            return false;
        }
        return true;
    }

    bool ContentDatabase::saveGameManifestFile(const std::filesystem::path &path,
                                               const GameManifest &doc, std::string *error)
    {
        return saveSingleFile(path, doc, error);
    }

    bool ContentDatabase::loadProjectManifest(const std::filesystem::path &path, ProjectManifest &out,
                                              std::string *error)
    {
        detail::Json json;
        if (!detail::parseFileJson(path, json, error)) { return false; }
        try { out = detail::projectManifestFromJson(json); } catch (const std::exception &exception)
        {
            if (error != nullptr) { *error = path.string() + ": " + exception.what(); }
            return false;
        }
        if (out.projectId.empty()) { out.projectId = stemId(path); }
        return true;
    }

    bool ContentDatabase::saveProjectManifest(const std::filesystem::path &path,
                                              const ProjectManifest &doc, std::string *error)
    {
        return saveSingleFile(path, doc, error);
    }

    // ===========================================================================
    // Document type metadata
    // ===========================================================================

    std::string_view documentDirectory(DocumentType type) noexcept
    {
        switch (type)
        {
            case DocumentType::Manifest:
            case DocumentType::Project:
                return {};
            case DocumentType::Character:
                return "characters";
            case DocumentType::Pattern:
                return "danmaku";
            case DocumentType::Stage:
                return "stages";
            case DocumentType::Dialogue:
                return "dialogue";
            case DocumentType::Background:
                return "backgrounds";
            case DocumentType::Audio:
                return "audio";
            case DocumentType::Screen:
                return "screens";
            case DocumentType::Story:
                return "stories";
            case DocumentType::Font:
                return "fonts";
            case DocumentType::BulletShape:
                return "bullets/shapes";
            case DocumentType::BulletMotion:
                return "bullets/motions";
            case DocumentType::Laser:
                return "bullets/lasers";
            case DocumentType::AdvancedBullet:
                return "bullets/advanced";
            case DocumentType::SpellCard:
                return "spellcards";
            case DocumentType::GameConfig:
                return "config";
        }
        return {};
    }

    std::string_view documentTypeName(DocumentType type) noexcept
    {
        switch (type)
        {
            case DocumentType::Manifest:
                return "manifest";
            case DocumentType::Project:
                return "project";
            case DocumentType::Character:
                return "character";
            case DocumentType::Pattern:
                return "pattern";
            case DocumentType::Stage:
                return "stage";
            case DocumentType::Dialogue:
                return "dialogue";
            case DocumentType::Background:
                return "background";
            case DocumentType::Audio:
                return "audio";
            case DocumentType::Screen:
                return "screen";
            case DocumentType::Story:
                return "story";
            case DocumentType::Font:
                return "font";
            case DocumentType::BulletShape:
                return "bullet_shape";
            case DocumentType::BulletMotion:
                return "bullet_motion";
            case DocumentType::Laser:
                return "laser";
            case DocumentType::AdvancedBullet:
                return "advanced_bullet";
            case DocumentType::SpellCard:
                return "spell_card";
            case DocumentType::GameConfig:
                return "game_config";
        }
        return {};
    }

    namespace
    {
        std::string compactName(std::string_view text)
        {
            std::string result;
            result.reserve(text.size());
            for (char c: text)
            {
                const unsigned char uc = static_cast<unsigned char>(c);
                if (uc >= 'A' && uc <= 'Z') { result.push_back(static_cast<char>(uc - 'A' + 'a')); } else if (
                    (uc >= 'a' && uc <= 'z') || (uc >= '0' && uc <= '9')) { result.push_back(static_cast<char>(uc)); }
            }
            return result;
        }
    } // namespace

    bool parseDocumentType(std::string_view name, DocumentType &out) noexcept
    {
        const std::string compact = compactName(name);
        struct Entry
        {
            const char *name;
            DocumentType type;
        };
        static const Entry kEntries[] = {
            {"manifest", DocumentType::Manifest},
            {"game", DocumentType::Manifest},
            {"gameManifest", DocumentType::Manifest},
            {"project", DocumentType::Project},
            {"projectManifest", DocumentType::Project},
            {"character", DocumentType::Character},
            {"characters", DocumentType::Character},
            {"pattern", DocumentType::Pattern},
            {"patterns", DocumentType::Pattern},
            {"danmaku", DocumentType::Pattern},
            {"stage", DocumentType::Stage},
            {"stages", DocumentType::Stage},
            {"dialogue", DocumentType::Dialogue},
            {"dialogues", DocumentType::Dialogue},
            {"background", DocumentType::Background},
            {"backgrounds", DocumentType::Background},
            {"bg", DocumentType::Background},
            {"audio", DocumentType::Audio},
            {"audioAsset", DocumentType::Audio},
            {"audioAsset", DocumentType::Audio},
            {"screen", DocumentType::Screen},
            {"screens", DocumentType::Screen},
            {"story", DocumentType::Story},
            {"stories", DocumentType::Story},
            {"font", DocumentType::Font},
            {"fonts", DocumentType::Font},
            {"shape", DocumentType::BulletShape},
            {"shapes", DocumentType::BulletShape},
            {"bulletShape", DocumentType::BulletShape},
            {"bulletShapes", DocumentType::BulletShape},
            {"motion", DocumentType::BulletMotion},
            {"motions", DocumentType::BulletMotion},
            {"bulletMotion", DocumentType::BulletMotion},
            {"bulletMotions", DocumentType::BulletMotion},
            {"laser", DocumentType::Laser},
            {"lasers", DocumentType::Laser},
            {"advanced", DocumentType::AdvancedBullet},
            {"advancedBullet", DocumentType::AdvancedBullet},
            {"advancedBullets", DocumentType::AdvancedBullet},
            {"spellcard", DocumentType::SpellCard},
            {"spellcards", DocumentType::SpellCard},
            {"spellCard", DocumentType::SpellCard},
            {"spellCards", DocumentType::SpellCard},
            {"gameConfig", DocumentType::GameConfig},
            {"gameConfigs", DocumentType::GameConfig},
            {"config", DocumentType::GameConfig},
            {"configs", DocumentType::GameConfig},
        };
        for (const Entry &entry: kEntries)
        {
            if (compact == compactName(entry.name))
            {
                out = entry.type;
                return true;
            }
        }
        return false;
    }

    // ===========================================================================
    // Default documents
    //
    // The factories deliberately reference the conventional starter ids used by the
    // sample content (aimed_basic, spiral_orbs, bg_forest, bgm_stage1, font_ui,
    // story_main, ...) so that a project assembled from these defaults is a
    // coherent, playable starter project rather than a set of empty shells.
    // ===========================================================================

    namespace
    {
        LocalizedText localized(const char *english) { return LocalizedText{std::string(english)}; }

        KeyBinding binding(const char *action, int primary, int secondary = 0)
        {
            KeyBinding result;
            result.action = action;
            result.primary = primary;
            result.secondary = secondary;
            return result;
        }

        UiElement labelElement(const char *id, LocalizedText text, Rect rect, float fontSize = 20.0f,
                               Color textColor = Color{1.0f, 1.0f, 1.0f, 1.0f}, int zOrder = 10)
        {
            UiElement element;
            element.id = id;
            element.name = id;
            element.kind = UiElementKind::Label;
            element.text = std::move(text);
            element.rect = rect;
            element.textColor = textColor;
            element.fontId = "font_ui";
            element.fontSize = fontSize;
            element.zOrder = zOrder;
            return element;
        }

        UiElement buttonElement(const char *id, LocalizedText text, Rect rect, UiAction action,
                                std::string actionTarget = {}, int zOrder = 20)
        {
            UiElement element;
            element.id = id;
            element.name = id;
            element.kind = UiElementKind::Button;
            element.text = std::move(text);
            element.rect = rect;
            element.textColor = Color{1.0f, 0.95f, 0.8f, 1.0f};
            element.color = Color{0.22f, 0.16f, 0.32f, 0.9f};
            element.fontId = "font_ui";
            element.fontSize = 22.0f;
            element.zOrder = zOrder;
            element.action = action;
            element.actionTarget = std::move(actionTarget);
            return element;
        }

        UiElement panelElement(const char *id, Rect rect, int zOrder = 0)
        {
            UiElement element;
            element.id = id;
            element.name = id;
            element.kind = UiElementKind::Panel;
            element.rect = rect;
            element.color = Color{0.03f, 0.01f, 0.06f, 0.82f};
            element.zOrder = zOrder;
            return element;
        }
    } // namespace

    DanmakuPattern ContentDatabase::makeDefaultPattern(std::string id)
    {
        DanmakuPattern pattern;
        pattern.id = id.empty() ? "pattern" : std::move(id);
        pattern.name = LocalizedText{pattern.id};
        pattern.loop = false;

        EmitterSpec ring;
        ring.id = "ring";
        ring.type = EmitterType::Ring;
        ring.startTick = 0;
        ring.duration = 120;
        ring.interval = 8;
        ring.count = 12;
        ring.angle = 0.0f;
        ring.spread = 360.0f;
        ring.speed = 2.6f;
        ring.spinPerWave = 9.0f;
        ring.bullet.sprite = "bullet_orb_red";
        ring.bullet.color = Color{1.0f, 0.35f, 0.35f, 1.0f};
        ring.bullet.size = 12.0f;
        ring.bullet.hitbox = 2.6f;
        ring.bullet.grazeRadius = 10.0f;
        ring.bullet.lifetime = 420;
        pattern.emitters.push_back(ring);

        EmitterSpec aimedFan;
        aimedFan.id = "aimed-fan";
        aimedFan.type = EmitterType::Fan;
        aimedFan.startTick = 30;
        aimedFan.duration = 90;
        aimedFan.interval = 20;
        aimedFan.count = 5;
        aimedFan.angle = 0.0f;
        aimedFan.spread = 24.0f;
        aimedFan.speed = 3.2f;
        aimedFan.aim = AimMode::Player;
        aimedFan.aimLeadTicks = 8;
        aimedFan.aimSpread = 4.0f;
        aimedFan.spinPerWave = 0.0f;
        aimedFan.bullet.sprite = "bullet_orb_blue";
        aimedFan.bullet.color = Color{0.45f, 0.6f, 1.0f, 1.0f};
        aimedFan.bullet.size = 11.0f;
        aimedFan.bullet.hitbox = 2.4f;
        aimedFan.bullet.grazeRadius = 9.0f;
        aimedFan.bullet.lifetime = 360;
        pattern.emitters.push_back(aimedFan);
        return pattern;
    }

    Stage ContentDatabase::makeDefaultStage(std::string id)
    {
        Stage stage;
        stage.id = id.empty() ? "stage" : std::move(id);
        stage.name = LocalizedText{stage.id};
        stage.background = "bg_forest";
        stage.music = "bgm_stage1";
        stage.bossMusic = "bgm_boss";
        stage.bgmStyle = "calm";
        stage.length = 5400;
        stage.playerSpawn = Vec2f{480.0f, 640.0f};
        stage.storyScene = "stage1_intro";
        stage.endingId = "ending_good";

        StageEvent intro;
        intro.tick = 60;
        intro.type = StageEventType::Dialogue;
        intro.dialogue = "stage1_intro";
        stage.events.push_back(intro);

        StageEvent firstWave;
        firstWave.tick = 120;
        firstWave.type = StageEventType::Wave;
        firstWave.wave.sprite = "enemy_fairy";
        firstWave.wave.pattern = "aimed_basic";
        firstWave.wave.count = 5;
        firstWave.wave.spawnInterval = 24;
        firstWave.wave.hp = 30;
        firstWave.wave.path = EnemyPath::LeftToRight;
        firstWave.wave.start = Vec2f{80.0f, 160.0f};
        firstWave.wave.end = Vec2f{880.0f, 160.0f};
        firstWave.wave.speed = 1.6f;
        firstWave.wave.dropItem = "point";
        stage.events.push_back(firstWave);

        StageEvent secondWave;
        secondWave.tick = 420;
        secondWave.type = StageEventType::Wave;
        secondWave.wave.sprite = "enemy_fairy";
        secondWave.wave.pattern = "spiral_orbs";
        secondWave.wave.count = 4;
        secondWave.wave.spawnInterval = 30;
        secondWave.wave.hp = 60;
        secondWave.wave.path = EnemyPath::RightToLeft;
        secondWave.wave.start = Vec2f{880.0f, 220.0f};
        secondWave.wave.end = Vec2f{80.0f, 220.0f};
        secondWave.wave.speed = 1.5f;
        secondWave.wave.dropItem = "power";
        stage.events.push_back(secondWave);

        StageEvent bossEvent;
        bossEvent.tick = 2400;
        bossEvent.type = StageEventType::Boss;
        BossSpec &boss = bossEvent.boss;
        boss.characterId = "";
        boss.sprite = "boss_remilia";
        boss.name = localized("Remilia");
        boss.hp = 3000;
        boss.dialogue = "boss_intro";
        boss.enter = Vec2f{480.0f, 180.0f};
        boss.music = "bgm_boss";
        boss.bgmStyle = "boss";
        BossPhaseSpec firstPhase;
        firstPhase.hp = 1000;
        firstPhase.duration = 1200;
        firstPhase.pattern = "spiral_orbs";
        firstPhase.label = localized("Non-spell");
        boss.phases.push_back(firstPhase);
        BossPhaseSpec spellPhase;
        spellPhase.hp = 1200;
        spellPhase.duration = 1500;
        spellPhase.pattern = "arrow_storm";
        spellPhase.spellCard = "spell_starfall";
        spellPhase.label = localized("Scarlet Sign");
        boss.phases.push_back(spellPhase);
        BossPhaseSpec finalPhase;
        finalPhase.hp = 800;
        finalPhase.duration = 1800;
        finalPhase.pattern = "finale";
        finalPhase.label = localized("Finale");
        boss.phases.push_back(finalPhase);
        stage.events.push_back(bossEvent);

        StageEvent clear;
        clear.tick = 5200;
        clear.type = StageEventType::Clear;
        stage.events.push_back(clear);
        return stage;
    }

    Dialogue ContentDatabase::makeDefaultDialogue(std::string id)
    {
        Dialogue dialogue;
        dialogue.id = id.empty() ? "dialogue" : std::move(id);
        dialogue.name = LocalizedText{dialogue.id};

        DialogueLine first;
        first.speaker = "Reimu";
        first.portrait = "portrait_reimu";
        first.side = Side::Left;
        first.text = LocalizedText{std::string("The scarlet mist starts here...")};
        first.text.set("zh-CN", "绯红的雾气就是从这里开始的……");
        first.text.set("ja", "紅い霧はここから……");
        first.duration = 150;
        first.fontId = "font_ui";
        first.expression = "normal";
        dialogue.lines.push_back(first);

        DialogueLine second;
        second.speaker = "Remilia";
        second.portrait = "portrait_remilia";
        second.side = Side::Right;
        second.text = LocalizedText{std::string("You came all this way just for me?")};
        second.text.set("zh-CN", "你就为了我专门跑到这里来？");
        second.text.set("ja", "わざわざ私に会いに来たの？");
        second.duration = 0;
        second.fontId = "font_ui";
        second.expression = "smile";
        dialogue.lines.push_back(second);
        return dialogue;
    }

    ScreenSpec ContentDatabase::makeDefaultScreen(std::string id, ScreenKind kind)
    {
        ScreenSpec screen;
        screen.id = id.empty() ? "screen" : std::move(id);
        screen.kind = kind;
        screen.title = LocalizedText{screen.id};
        screen.fadeInTicks = 30.0f;
        screen.fadeOutTicks = 30.0f;

        switch (kind)
        {
            case ScreenKind::Splash:
                screen.background = "bg_forest";
                screen.music = "bgm_stage1";
                screen.autoAdvanceTicks = 180;
                screen.nextScreen = "title";
                screen.skipAction = "confirm";
                screen.elements.push_back(
                    labelElement("splash-title", localized("VULKAN STG"), Rect{130.0f, 260.0f, 700.0f, 90.0f},
                                 64.0f, Color{1.0f, 0.9f, 1.0f, 1.0f}));
                screen.elements.push_back(labelElement("splash-hint", localized("A Bullet Hell Engine"),
                                                       Rect{180.0f, 380.0f, 600.0f, 40.0f}, 22.0f,
                                                       Color{0.8f, 0.75f, 1.0f, 0.9f}));
                break;
            case ScreenKind::Title:
                screen.background = "bg_forest";
                screen.music = "bgm_stage1";
                screen.drawGameWorld = true;
                screen.elements.push_back(
                    labelElement("title", localized("VULKAN STG"), Rect{180.0f, 100.0f, 600.0f, 80.0f},
                                 60.0f, Color{1.0f, 0.9f, 1.0f, 1.0f}));
                screen.elements.push_back(
                    buttonElement("start", localized("Start Game"), Rect{380.0f, 380.0f, 200.0f, 48.0f},
                                  UiAction::StartGame));
                screen.elements.push_back(buttonElement("story", localized("Story"),
                                                        Rect{380.0f, 440.0f, 200.0f, 48.0f},
                                                        UiAction::ShowStory, "story_main"));
                screen.elements.push_back(buttonElement("settings", localized("Settings"),
                                                        Rect{380.0f, 500.0f, 200.0f, 48.0f},
                                                        UiAction::OpenSettings));
                screen.elements.push_back(buttonElement("quit", localized("Quit"),
                                                        Rect{380.0f, 560.0f, 200.0f, 48.0f}, UiAction::Quit));
                break;
            case ScreenKind::MainMenu:
            case ScreenKind::StageSelect:
                screen.background = "bg_forest";
                screen.music = "bgm_stage1";
                screen.elements.push_back(
                    labelElement("menu-title", localized("Select Stage"), Rect{180.0f, 80.0f, 600.0f, 60.0f},
                                 40.0f));
                screen.elements.push_back(buttonElement("stage-1", localized("Stage 1"),
                                                        Rect{380.0f, 380.0f, 200.0f, 48.0f},
                                                        UiAction::StartGame, "stage1"));
                screen.elements.push_back(buttonElement("back", localized("Back"),
                                                        Rect{380.0f, 560.0f, 200.0f, 48.0f}, UiAction::Back));
                break;
            case ScreenKind::Hud:
                screen.drawGameWorld = true;
                screen.elements.push_back(labelElement("score", localized("SCORE"),
                                                       Rect{18.0f, 12.0f, 200.0f, 32.0f}, 18.0f));
                screen.elements.push_back(labelElement("lives", localized("LIVES"),
                                                       Rect{640.0f, 14.0f, 160.0f, 28.0f}, 18.0f));
                screen.elements.push_back(labelElement("bombs", localized("BOMBS"),
                                                       Rect{640.0f, 32.0f, 160.0f, 28.0f}, 18.0f));
                break;
            case ScreenKind::Pause:
                screen.drawGameWorld = true;
                screen.elements.push_back(panelElement("pause-panel", Rect{280.0f, 200.0f, 400.0f, 320.0f}));
                screen.elements.push_back(
                    labelElement("pause-title", localized("PAUSED"), Rect{360.0f, 230.0f, 240.0f, 50.0f},
                                 36.0f, Color{1.0f, 0.9f, 1.0f, 1.0f}));
                screen.elements.push_back(buttonElement("resume", localized("Resume"),
                                                        Rect{380.0f, 320.0f, 200.0f, 48.0f},
                                                        UiAction::Resume));
                screen.elements.push_back(buttonElement("restart", localized("Restart"),
                                                        Rect{380.0f, 380.0f, 200.0f, 48.0f},
                                                        UiAction::Restart));
                screen.elements.push_back(buttonElement("back", localized("Back"),
                                                        Rect{380.0f, 440.0f, 200.0f, 48.0f}, UiAction::Back));
                break;
            case ScreenKind::GameOver:
                screen.drawGameWorld = true;
                screen.elements.push_back(panelElement("gameover-panel", Rect{240.0f, 240.0f, 480.0f, 240.0f}));
                screen.elements.push_back(
                    labelElement("gameover", localized("GAME OVER"), Rect{320.0f, 270.0f, 320.0f, 60.0f},
                                 44.0f, Color{1.0f, 0.45f, 0.55f, 1.0f}));
                screen.elements.push_back(buttonElement("continue", localized("Continue"),
                                                        Rect{380.0f, 370.0f, 200.0f, 48.0f},
                                                        UiAction::Continue));
                break;
            case ScreenKind::Story:
                screen.drawGameWorld = true;
                screen.elements.push_back(panelElement("story-panel", Rect{40.0f, 500.0f, 880.0f, 180.0f}));
                screen.elements.push_back(labelElement("story-text", localized("..."),
                                                       Rect{180.0f, 540.0f, 700.0f, 100.0f}, 22.0f));
                break;
            case ScreenKind::Ending:
                screen.background = "bg_forest";
                screen.music = "bgm_stage1";
                screen.elements.push_back(
                    labelElement("ending-title", localized("THE END"), Rect{300.0f, 240.0f, 360.0f, 60.0f},
                                 44.0f, Color{1.0f, 0.9f, 1.0f, 1.0f}));
                screen.elements.push_back(buttonElement("ending-back", localized("Back to Title"),
                                                        Rect{380.0f, 520.0f, 200.0f, 48.0f},
                                                        UiAction::Back));
                break;
            case ScreenKind::Custom:
            default:
                screen.elements.push_back(
                    labelElement("label", localized("Custom Screen"), Rect{180.0f, 100.0f, 600.0f, 60.0f},
                                 32.0f));
                break;
        }
        return screen;
    }

    Story ContentDatabase::makeDefaultStory(std::string id)
    {
        Story story;
        story.id = id.empty() ? "story" : std::move(id);
        story.title = localized("Story");
        story.startScene = "scene_intro";

        StoryScene scene;
        scene.id = "scene_intro";
        scene.name = localized("Prologue");
        scene.backgroundId = "bg_forest";
        scene.musicId = "bgm_stage1";

        StoryNode opening;
        opening.kind = StoryNodeKind::Line;
        opening.speakerId = "reimu";
        opening.expression = "normal";
        opening.side = Side::Left;
        opening.text = LocalizedText{std::string("The scarlet mist will not clear by itself.")};
        opening.text.set("zh-CN", "绯红的雾气不会自己散去的。");
        opening.fontId = "font_ui";
        opening.autoAdvanceTicks = 150;
        scene.nodes.push_back(opening);

        StoryNode reply;
        reply.kind = StoryNodeKind::Line;
        reply.speakerId = "remilia";
        reply.expression = "smile";
        reply.side = Side::Right;
        reply.text = LocalizedText{std::string("Then let us have a little game, shrine maiden.")};
        reply.text.set("zh-CN", "那就来玩个小游戏吧，巫女。");
        reply.fontId = "font_ui";
        reply.autoAdvanceTicks = 0;
        scene.nodes.push_back(reply);

        StoryNode choice;
        choice.kind = StoryNodeKind::Choice;
        choice.text = localized("What will you do?");
        StoryChoice fight;
        fight.text = localized("Accept the challenge");
        fight.targetScene = "scene_intro";
        fight.setFlag = "chose_fight";
        choice.choices.push_back(fight);
        StoryChoice retreat;
        retreat.text = localized("Walk away");
        retreat.targetScene = "scene_intro";
        retreat.setFlag = "chose_retreat";
        choice.choices.push_back(retreat);
        scene.nodes.push_back(choice);

        StoryNode ending;
        ending.kind = StoryNodeKind::Ending;
        ending.endingId = "ending_good";
        scene.nodes.push_back(ending);
        story.scenes.push_back(std::move(scene));

        EndingSpec good;
        good.id = "ending_good";
        good.title = localized("A Scarlet Dawn");
        good.description =
                LocalizedText{std::string("The mist fades and the forest breathes again.")};
        good.description.set("zh-CN", "雾气散去，森林重新呼吸。");
        good.condition = "";
        good.sceneId = "";
        good.screenId = "";
        good.musicId = "bgm_stage1";
        good.backgroundId = "bg_forest";
        good.trueEnding = false;
        good.sortOrder = 1;
        story.endings.push_back(std::move(good));
        return story;
    }

    Character ContentDatabase::makeDefaultCharacter(std::string id, CharacterRole role)
    {
        Character character;
        character.id = id.empty() ? "reimu" : std::move(id);
        character.name = LocalizedText{character.id};
        character.role = role;
        character.defaultFont = "font_ui";
        character.nameColor = Color{1.0f, 1.0f, 1.0f, 1.0f};

        const bool bossLike = role == CharacterRole::Boss || role == CharacterRole::Midboss;
        if (role == CharacterRole::Player)
        {
            character.sprite = "player_reimu";
            character.focusSprite = "player_reimu_focus";
            character.speed = 4.2f;
            character.focusSpeed = 2.2f;
            character.hitbox = 3.0f;
            character.lives = 3;
            character.bombs = 3;
        } else if (bossLike)
        {
            character.sprite = "boss_remilia";
            character.focusSprite = "";
            character.speed = 1.8f;
            character.focusSpeed = 1.0f;
            character.hitbox = 12.0f;
            character.lives = 1;
            character.bombs = 0;
        } else
        {
            character.sprite = "enemy_fairy";
            character.focusSprite = "";
            character.speed = 1.6f;
            character.focusSpeed = 1.0f;
            character.hitbox = 10.0f;
            character.lives = 1;
            character.bombs = 0;
        }

        const std::string portraitTexture =
                role == CharacterRole::Player
                    ? "portrait_reimu"
                    : (bossLike ? "portrait_remilia" : "portrait_" + character.id);
        PortraitExpression normal;
        normal.id = "normal";
        normal.label = localized("Normal");
        normal.texture = portraitTexture;
        normal.scale = 1.0f;
        normal.offset = Vec2f{0.0f, 0.0f};
        normal.anchorX = 0.5f;
        normal.anchorY = 1.0f;
        // A two-frame idle loop exercises the portrait animation path without
        // requiring a second texture.
        normal.frames.push_back(PortraitFrame{portraitTexture, 120});
        normal.frames.push_back(PortraitFrame{portraitTexture, 6});
        normal.loop = true;
        character.portraits.push_back(normal);

        PortraitExpression smile;
        smile.id = "smile";
        smile.label = localized("Smile");
        smile.texture = portraitTexture;
        smile.scale = 1.0f;
        smile.offset = Vec2f{0.0f, 0.0f};
        smile.anchorX = 0.5f;
        smile.anchorY = 1.0f;
        smile.loop = false;
        character.portraits.push_back(smile);
        return character;
    }

    BulletShape ContentDatabase::makeDefaultShape(std::string id)
    {
        BulletShape shape;
        shape.id = id.empty() ? "shape" : std::move(id);
        shape.name = LocalizedText{shape.id};
        shape.kind = ShapeKind::Star;
        shape.texture = "";
        shape.color = Color{1.0f, 0.55f, 0.3f, 1.0f};
        shape.radius = 8.0f;
        shape.outline = 1.0f;
        shape.additive = true;
        shape.sides = 5;
        shape.innerRadius = 0.45f;
        // Normalised five-point star hull.
        constexpr int kStarPoints = 10;
        for (int i = 0; i < kStarPoints; ++i)
        {
            const float angle = -kPi * 0.5f + static_cast<float>(i) * kTau / static_cast<float>(kStarPoints);
            const float radius = (i % 2 == 0) ? 1.0f : 0.45f;
            shape.points.push_back(Vec2f{std::cos(angle) * radius, std::sin(angle) * radius});
        }
        shape.generatorExpression = "";
        return shape;
    }

    BulletMotion ContentDatabase::makeDefaultMotion(std::string id)
    {
        BulletMotion motion;
        motion.id = id.empty() ? "motion" : std::move(id);
        motion.name = LocalizedText{motion.id};
        motion.kind = MotionKind::Sinusoidal;
        motion.speedExpression = "speed";
        motion.angleExpression = "angle + 12*sin(t*0.08)";
        motion.accelExpression = "";
        motion.xExpression = "";
        motion.yExpression = "";
        motion.sizeExpression = "";
        motion.latexSource = "\\theta(t) = \\theta_0 + 12\\sin(0.08t)";
        motion.variables = {"t", "speed", "angle", "x", "y", "playerX", "playerY"};
        return motion;
    }

    LaserSpec ContentDatabase::makeDefaultLaser(std::string id)
    {
        LaserSpec laser;
        laser.id = id.empty() ? "laser" : std::move(id);
        laser.name = LocalizedText{laser.id};
        laser.kind = LaserKind::Rotating;
        laser.width = 14.0f;
        laser.length = 520.0f;
        laser.warmupTicks = 30;
        laser.activeTicks = 150;
        laser.cooldownTicks = 60;
        laser.rotateSpeed = 1.5f;
        laser.lengthSpeed = 0.0f;
        laser.hitboxEnabled = true;
        laser.grazeEnabled = true;
        laser.texture = "";
        laser.color = Color{1.0f, 0.3f, 0.6f, 0.9f};
        laser.warmupAlpha = 0.25f;
        laser.motionId = "";
        return laser;
    }

    AdvancedBulletSpec ContentDatabase::makeDefaultAdvanced(std::string id)
    {
        AdvancedBulletSpec advanced;
        advanced.id = id.empty() ? "advanced" : std::move(id);
        advanced.name = LocalizedText{advanced.id};
        advanced.shapeId = "";
        advanced.motionId = "";
        advanced.aim = AimMode::Player;
        advanced.aimSpread = 12.0f;
        advanced.aimLeadTicks = 10;
        advanced.count = 3;
        advanced.spread = 20.0f;
        advanced.speed = 3.0f;
        advanced.accel = 0.0f;
        advanced.maxSpeed = 0.0f;
        advanced.angularVelocity = 0.0f;
        advanced.lifetime = 420;
        advanced.hitbox = 2.6f;
        advanced.grazeRadius = 10.0f;
        advanced.splitShapeId = "";
        advanced.splitAtTick = 60;
        advanced.splitCount = 4;
        advanced.splitSpeed = 1.8f;
        advanced.splitSpread = 360.0f;
        return advanced;
    }

    SpellCard ContentDatabase::makeDefaultSpellCard(std::string id)
    {
        SpellCard spell;
        spell.id = id.empty() ? "spell" : std::move(id);
        spell.name = LocalizedText{spell.id};
        spell.owner = localized("Remilia Scarlet");
        spell.characterId = "";
        spell.patternId = "finale";
        spell.durationTicks = 1800;
        spell.hp = 1000;
        spell.bonus = 1000000;
        spell.timeOut = false;
        spell.backgroundTexture = "";
        spell.backgroundTint = Color{0.4f, 0.2f, 0.7f, 0.55f};
        spell.portraitExpression = "smile";
        spell.effectKind = SpellEffectKind::Combined;
        spell.flashStrength = 0.8f;
        spell.flashTicks = 30;
        spell.shakeStrength = 6.0f;
        spell.shakeTicks = 40;
        spell.tint = Color{1.0f, 0.7f, 0.85f, 1.0f};
        spell.tintAlpha = 0.15f;
        spell.slowdownTicks = 40;
        spell.overlayTexture = "";
        spell.startSfx = "sfx_hit";
        spell.declareVoice = "";
        spell.bgmStyle = "spell";
        return spell;
    }

    FontSpec ContentDatabase::makeDefaultFont(std::string id)
    {
        FontSpec font;
        font.id = id.empty() ? "font" : std::move(id);
        font.name = localized("UI Font");
        font.family = "Noto Sans SC";
        font.file = "fonts/NotoSansSC-Regular.otf";
        font.pixelSize = 24.0f;
        font.weight = 400;
        font.italic = false;
        font.pixelArt = false;
        font.lineHeight = 1.25f;
        font.letterSpacing = 0.0f;
        font.locales = {"en", "zh-CN", "zh-TW", "ja", "ko"};
        font.usages = {"ui", "hud", "story", "ending", "splash"};
        font.fallbackId = "";
        return font;
    }

    AudioAsset ContentDatabase::makeDefaultAudio(std::string id, AudioCategory category)
    {
        AudioAsset audio;
        audio.id = id.empty() ? "audio" : std::move(id);
        audio.title = LocalizedText{audio.id};
        audio.category = category;
        switch (category)
        {
            case AudioCategory::Music:
                audio.path = "audio/bgm/" + audio.id + ".ogg";
                audio.volume = 0.8f;
                audio.loop = true;
                audio.fadeInTicks = 60.0f;
                audio.fadeOutTicks = 60.0f;
                audio.styleTags = {"calm"};
                audio.durationTicks = 7200;
                break;
            case AudioCategory::Sfx:
                audio.path = "audio/sfx/" + audio.id + ".ogg";
                audio.volume = 0.9f;
                audio.loop = false;
                audio.fadeInTicks = 0.0f;
                audio.fadeOutTicks = 0.0f;
                audio.styleTags = {"sfx"};
                audio.durationTicks = 0;
                break;
            case AudioCategory::Ambience:
                audio.path = "audio/ambience/" + audio.id + ".ogg";
                audio.volume = 0.6f;
                audio.loop = true;
                audio.fadeInTicks = 120.0f;
                audio.fadeOutTicks = 120.0f;
                audio.styleTags = {"ambient"};
                audio.durationTicks = 7200;
                break;
            case AudioCategory::Voice:
                audio.path = "audio/voice/" + audio.id + ".ogg";
                audio.volume = 1.0f;
                audio.loop = false;
                audio.fadeInTicks = 0.0f;
                audio.fadeOutTicks = 0.0f;
                audio.styleTags = {"voice"};
                audio.durationTicks = 0;
                break;
        }
        audio.loopStartTick = 0;
        return audio;
    }

    GameConfig ContentDatabase::makeDefaultGameConfig(std::string id)
    {
        GameConfig config;
        config.id = id.empty() ? "default" : std::move(id);
        config.title = localized("Vulkan STG");
        config.logicalWidth = 960;
        config.logicalHeight = 720;
        config.resolutionMode = ResolutionMode::Letterbox;
        ResolutionPreset windowed;
        windowed.label = localized("960 x 720");
        windowed.width = 960;
        windowed.height = 720;
        windowed.simulateHighDpi = false;
        config.resolutionPresets.push_back(windowed);
        ResolutionPreset large;
        large.label = localized("1280 x 960");
        large.width = 1280;
        large.height = 960;
        large.simulateHighDpi = false;
        config.resolutionPresets.push_back(large);
        ResolutionPreset full;
        full.label = localized("1920 x 1440");
        full.width = 1920;
        full.height = 1440;
        full.simulateHighDpi = true;
        config.resolutionPresets.push_back(full);
        config.vsync = true;
        config.frameRateLimit = 0;
        config.integerScaling = false;
        config.masterVolume = 0.9f;
        config.musicVolume = 0.8f;
        config.sfxVolume = 0.9f;
        config.voiceVolume = 1.0f;
        config.bgmCrossFade = true;
        config.bgmFadeTicks = 60;

        BgmStyleRule calmRule;
        calmRule.style = "calm";
        calmRule.trackId = "bgm_stage1";
        calmRule.fadeTicks = 90;
        calmRule.priority = 0;
        config.bgmStyles.push_back(calmRule);
        BgmStyleRule bossRule;
        bossRule.style = "boss";
        bossRule.trackId = "bgm_boss";
        bossRule.fadeTicks = 60;
        bossRule.priority = 10;
        config.bgmStyles.push_back(bossRule);
        BgmStyleRule spellRule;
        spellRule.style = "spell";
        spellRule.trackId = "bgm_boss";
        spellRule.fadeTicks = 20;
        spellRule.priority = 20;
        config.bgmStyles.push_back(spellRule);

        // Platform independent key codes shared with the project generator and the
        // Config editor: WASD move, Z/X shoot/bomb, Shift focus, Esc pause, Tab skip,
        // Enter confirm (Z secondary), Backspace cancel.
        config.keyBindings = {
            binding("up", 87),
            binding("down", 83),
            binding("left", 65),
            binding("right", 68),
            binding("shoot", 90),
            binding("bomb", 88),
            binding("focus", 16),
            binding("pause", 27),
            binding("confirm", 13, 90),
            binding("cancel", 8),
            binding("skip", 9),
        };
        config.allowPlayerRebinding = true;
        config.arrowKeyMode = 0;
        config.startingLives = 3;
        config.startingBombs = 3;
        config.defaultDifficulty = Difficulty::Normal;
        config.showHitbox = true;
        config.hitboxVisualScale = 1.0f;
        config.continueCount = 3;
        config.splashScreen = "splash";
        config.titleScreen = "title";
        config.story = "story_main";
        config.startupStage = "stage1";
        config.endingScreen = "";
        config.defaultFont = "font_ui";
        // Starter projects use the classic Touhou-style playfield + sidebar canvas.
        applyScreenLayoutPreset(config.layout, "touhou_classic");
        return config;
    }
} // namespace vstg::data

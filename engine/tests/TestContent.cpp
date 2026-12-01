#include "TestFramework.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "TestUtils.hpp"
#include "vstg/data/ContentDatabase.hpp"

using namespace vstg;
using namespace vstg::data;

namespace
{
    struct Fixture
    {
        std::filesystem::path root;
        ContentDatabase database;
        std::string error;
    };

    std::unique_ptr<Fixture> loadSample(std::string &failure)
    {
        auto fixture = std::make_unique<Fixture>();
        fixture->root = vstgtest::sampleContentDir();
        if (!fixture->database.load(fixture->root, &fixture->error))
        {
            failure = "failed to load sample content at " + fixture->root.string() + ": " + fixture->error;
            return nullptr;
        }
        return fixture;
    }

    void expectNear(float actual, float expected) { VSTG_CHECK_NEAR(actual, expected, 1.0e-4f); }

    std::string readFileText(const std::filesystem::path &path)
    {
        std::ifstream stream(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    }

    void collectJsonFiles(const std::filesystem::path &root, std::map<std::string, std::string> &out)
    {
        std::error_code ignored;
        for (const auto &entry: std::filesystem::recursive_directory_iterator(root, ignored))
        {
            if (!entry.is_regular_file() || entry.path().extension() != ".json") { continue; }
            const std::string relative = std::filesystem::relative(entry.path(), root, ignored).string();
            out[relative] = readFileText(entry.path());
        }
    }

    bool fileExists(const std::filesystem::path &path)
    {
        std::error_code ignored;
        return std::filesystem::is_regular_file(path, ignored);
    }

    // Collects every content-relative texture an authored document references.
    void collectTextures(const ContentDatabase &database, std::vector<std::string> &out)
    {
        for (const auto &entry: database.characters())
        {
            const Character &character = entry.second;
            if (!character.sprite.empty()) out.push_back(character.sprite);
            if (!character.focusSprite.empty()) out.push_back(character.focusSprite);
            for (const PortraitExpression &portrait: character.portraits)
            {
                if (!portrait.texture.empty()) out.push_back(portrait.texture);
                for (const PortraitFrame &frame: portrait.frames)
                {
                    if (!frame.texture.empty()) out.push_back(frame.texture);
                }
            }
        }
        for (const auto &entry: database.patterns())
        {
            for (const EmitterSpec &emitter: entry.second.emitters)
            {
                if (!emitter.bullet.sprite.empty()) out.push_back(emitter.bullet.sprite);
            }
        }
        for (const auto &entry: database.backgrounds())
        {
            for (const BgLayer &layer: entry.second.layers)
            {
                if (!layer.texture.empty()) out.push_back(layer.texture);
            }
        }
        for (const auto &entry: database.dialogues())
        {
            for (const DialogueLine &line: entry.second.lines)
            {
                if (!line.portrait.empty()) out.push_back(line.portrait);
            }
        }
        for (const auto &entry: database.stages())
        {
            for (const StageEvent &event: entry.second.events)
            {
                if (event.type == StageEventType::Wave && !event.wave.sprite.empty())
                {
                    out.push_back(event.wave.sprite);
                }
                if (event.type == StageEventType::Boss && !event.boss.sprite.empty())
                {
                    out.push_back(event.boss.sprite);
                }
            }
        }
        for (const auto &entry: database.shapes())
        {
            if (!entry.second.texture.empty()) out.push_back(entry.second.texture);
        }
        for (const auto &entry: database.lasers())
        {
            if (!entry.second.texture.empty()) out.push_back(entry.second.texture);
        }
        for (const auto &entry: database.spellCards())
        {
            if (!entry.second.backgroundTexture.empty()) out.push_back(entry.second.backgroundTexture);
            if (!entry.second.overlayTexture.empty()) out.push_back(entry.second.overlayTexture);
        }
        for (const auto &entry: database.screens())
        {
            for (const UiElement &element: entry.second.elements)
            {
                if (!element.texture.empty()) out.push_back(element.texture);
            }
        }
        for (const auto &entry: database.stories())
        {
            for (const EndingSpec &ending: entry.second.endings)
            {
                if (!ending.imageTexture.empty()) out.push_back(ending.imageTexture);
            }
        }
    }
} // namespace

// ===========================================================================
// Sample content loads with schema v2 and a complete document set
// ===========================================================================

VSTG_TEST (ContentSampleLoads)
{
    std::string failure;
    auto fixture = loadSample(failure);
    VSTG_REQUIRE(fixture != nullptr);
    VSTG_CHECK(fixture->error.empty());
    const ContentDatabase &database = fixture->database;
    VSTG_CHECK(database.loaded());
    VSTG_CHECK_EQ(database.root(), fixture->root);

    const GameManifest &manifest = database.manifest();
    VSTG_CHECK_EQ(manifest.formatVersion, kFormatVersion);
    VSTG_CHECK_EQ(manifest.id, std::string("vstg_demo"));
    VSTG_CHECK_EQ(manifest.title.resolve("en"), std::string("Vulkan STG Demo"));
    VSTG_CHECK_EQ(manifest.title.resolve("zh-CN"), std::string("Vulkan STG 演示"));
    VSTG_CHECK_EQ(manifest.logicalWidth, 960);
    VSTG_CHECK_EQ(manifest.logicalHeight, 720);
    VSTG_CHECK_EQ(manifest.tickRate, 60);
    VSTG_CHECK_EQ(manifest.defaultLocale, std::string("en"));
    VSTG_CHECK_EQ(manifest.locales.size(), static_cast<std::size_t>(5));
    VSTG_CHECK_EQ(manifest.splashScreen, std::string("splash"));
    VSTG_CHECK_EQ(manifest.titleScreen, std::string("title"));
    VSTG_CHECK_EQ(manifest.story, std::string("story_main"));
    VSTG_CHECK_EQ(manifest.startupStage, std::string("stage1"));
    VSTG_CHECK_EQ(manifest.gameConfig, std::string("default"));
    VSTG_CHECK_EQ(manifest.characters.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(manifest.stages.size(), static_cast<std::size_t>(1));

    // One document of every type is present.
    VSTG_CHECK_EQ(database.characterIds().size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(database.patternIds().size(), static_cast<std::size_t>(4));
    VSTG_CHECK_EQ(database.stageIds().size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(database.dialogueIds().size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(database.backgroundIds().size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(database.audioIds().size(), static_cast<std::size_t>(4));
    VSTG_CHECK_EQ(database.screenIds().size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(database.storyIds().size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(database.fontIds().size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(database.shapeIds().size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(database.motionIds().size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(database.laserIds().size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(database.advancedIds().size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(database.spellCardIds().size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(database.gameConfigIds().size(), static_cast<std::size_t>(1));

    // Characters and portraits.
    const Character *reimu = database.findCharacter("reimu");
    VSTG_REQUIRE(reimu != nullptr);
    VSTG_CHECK_EQ(reimu->name.resolve("en"), std::string("Reimu Hakurei"));
    VSTG_CHECK_EQ(reimu->role, CharacterRole::Player);
    VSTG_CHECK_EQ(reimu->sprite, std::string("player_reimu"));
    VSTG_CHECK_EQ(reimu->focusSprite, std::string("player_reimu_focus"));
    expectNear(reimu->speed, 4.2f);
    expectNear(reimu->focusSpeed, 2.2f);
    expectNear(reimu->hitbox, 3.0f);
    VSTG_CHECK_EQ(reimu->lives, 3);
    VSTG_CHECK_EQ(reimu->bombs, 3);
    VSTG_CHECK_EQ(reimu->defaultFont, std::string("font_ui"));
    VSTG_CHECK_EQ(reimu->portraits.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(reimu->portraits[0].id, std::string("normal"));
    VSTG_CHECK_EQ(reimu->portraits[0].texture, std::string("portrait_reimu"));
    VSTG_CHECK_EQ(reimu->portraits[0].frames.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(reimu->portraits[0].label.resolve("en"), std::string("Normal"));
    VSTG_CHECK_EQ(reimu->portraits[1].id, std::string("smile"));

    const Character *remilia = database.findCharacter("remilia");
    VSTG_REQUIRE(remilia != nullptr);
    VSTG_CHECK_EQ(remilia->role, CharacterRole::Boss);
    VSTG_CHECK_EQ(remilia->portraits.size(), static_cast<std::size_t>(2));
    VSTG_CHECK(database.findCharacter("does_not_exist") == nullptr);

    // Patterns: bullet shape references are v2 authored data.
    const DanmakuPattern *aimed = database.findPattern("aimed_basic");
    VSTG_REQUIRE(aimed != nullptr);
    VSTG_CHECK_EQ(aimed->name.resolve("en"), std::string("Aimed Basics"));
    VSTG_CHECK_EQ(aimed->emitters.size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(aimed->emitters[0].type, EmitterType::Aimed);
    VSTG_CHECK_EQ(aimed->emitters[0].aim, AimMode::Player);
    expectNear(aimed->emitters[0].spread, 24.0f);
    VSTG_CHECK_EQ(aimed->emitters[0].bullet.sprite, std::string("bullet_orb_red"));
    VSTG_CHECK_EQ(aimed->emitters[0].shapeId, std::string("orb_red"));
    VSTG_CHECK(aimed->emitters[0].aimLeadTicks > 0);

    const DanmakuPattern *spiral = database.findPattern("spiral_orbs");
    VSTG_REQUIRE(spiral != nullptr);
    VSTG_CHECK_EQ(spiral->emitters.size(), static_cast<std::size_t>(2));
    expectNear(spiral->emitters[0].speed, 2.6f);
    VSTG_CHECK_EQ(spiral->emitters[1].motionId, std::string("drift"));

    const DanmakuPattern *finale = database.findPattern("finale");
    VSTG_REQUIRE(finale != nullptr);
    VSTG_CHECK(finale->loop);
    VSTG_CHECK_EQ(finale->emitters.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(finale->emitters[0].laserId, std::string("laser_thin"));
    VSTG_CHECK_EQ(finale->emitters[1].advancedId, std::string("advanced_spread"));

    // Stage.
    const Stage *stage = database.findStage("stage1");
    VSTG_REQUIRE(stage != nullptr);
    VSTG_CHECK_EQ(stage->name.resolve("en"), std::string("Scarlet Forest"));
    VSTG_CHECK_EQ(stage->background, std::string("bg_forest"));
    VSTG_CHECK_EQ(stage->music, std::string("bgm_stage1"));
    VSTG_CHECK_EQ(stage->bossMusic, std::string("bgm_boss"));
    VSTG_CHECK_EQ(stage->bgmStyle, std::string("calm"));
    VSTG_CHECK_EQ(stage->length, 5400);
    VSTG_CHECK_EQ(stage->storyScene, std::string("stage1_intro"));
    VSTG_CHECK_EQ(stage->endingId, std::string("ending_good"));
    VSTG_CHECK_EQ(stage->events.size(), static_cast<std::size_t>(8));
    for (std::size_t i = 1; i < stage->events.size(); ++i)
    {
        VSTG_CHECK(stage->events[i - 1].tick <= stage->events[i].tick);
    }
    VSTG_CHECK_EQ(stage->events.front().tick, 60);
    VSTG_CHECK_EQ(stage->events.front().type, StageEventType::Dialogue);
    VSTG_CHECK_EQ(stage->events.back().type, StageEventType::Clear);
    bool foundWave = false;
    bool foundBoss = false;
    for (const StageEvent &event: stage->events)
    {
        if (event.type == StageEventType::Wave)
        {
            foundWave = true;
            VSTG_CHECK_EQ(event.wave.sprite, std::string("enemy_fairy"));
            VSTG_CHECK(!event.wave.pattern.empty());
        }
        if (event.type == StageEventType::Boss)
        {
            foundBoss = true;
            VSTG_CHECK_EQ(event.boss.name.resolve("en"), std::string("Remilia"));
            VSTG_CHECK_EQ(event.boss.characterId, std::string("remilia"));
            VSTG_CHECK_EQ(event.boss.phases.size(), static_cast<std::size_t>(3));
            VSTG_CHECK_EQ(event.boss.dialogue, std::string("boss_intro"));
            VSTG_CHECK_EQ(event.boss.phases[1].spellCard, std::string("spell_starfall"));
        }
    }
    VSTG_CHECK(foundWave);
    VSTG_CHECK(foundBoss);

    // Dialogues.
    const Dialogue *intro = database.findDialogue("stage1_intro");
    VSTG_REQUIRE(intro != nullptr);
    VSTG_CHECK_EQ(intro->name.resolve("en"), std::string("Stage 1 Intro"));
    VSTG_CHECK_EQ(intro->lines.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(intro->lines[0].speaker, std::string("Reimu"));
    VSTG_CHECK_EQ(intro->lines[0].side, Side::Left);
    VSTG_CHECK_EQ(intro->lines[0].duration, 150);
    VSTG_CHECK_EQ(intro->lines[0].fontId, std::string("font_ui"));
    VSTG_CHECK(intro->lines[0].text.resolve("en").find("gunpowder") != std::string::npos);
    const Dialogue *bossIntro = database.findDialogue("boss_intro");
    VSTG_REQUIRE(bossIntro != nullptr);
    VSTG_CHECK_EQ(bossIntro->lines.size(), static_cast<std::size_t>(3));
    VSTG_CHECK_EQ(bossIntro->lines[1].duration, 0);

    // Background uses the flat v2 star field.
    const Background *background = database.findBackground("bg_forest");
    VSTG_REQUIRE(background != nullptr);
    VSTG_CHECK_EQ(background->starCount, 90);
    expectNear(background->starSpeed, 18.0f);
    VSTG_CHECK_EQ(background->layers.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(background->layers[1].texture, std::string("bg_trees"));

    // Audio.
    const AudioAsset *bgm = database.findAudio("bgm_stage1");
    VSTG_REQUIRE(bgm != nullptr);
    VSTG_CHECK_EQ(bgm->category, AudioCategory::Music);
    VSTG_CHECK_EQ(bgm->path, std::string("audio/bgm/stage1.ogg"));
    VSTG_CHECK(bgm->loop);
    VSTG_CHECK(std::find(bgm->styleTags.begin(), bgm->styleTags.end(), "calm") !=
               bgm->styleTags.end());
    const AudioAsset *sfx = database.findAudio("sfx_hit");
    VSTG_REQUIRE(sfx != nullptr);
    VSTG_CHECK_EQ(sfx->category, AudioCategory::Sfx);
    VSTG_CHECK_FALSE(sfx->loop);

    // Screens.
    const ScreenSpec *splash = database.findScreen("splash");
    VSTG_REQUIRE(splash != nullptr);
    VSTG_CHECK_EQ(splash->kind, ScreenKind::Splash);
    VSTG_CHECK(splash->autoAdvanceTicks > 0);
    VSTG_CHECK_EQ(splash->nextScreen, std::string("title"));
    VSTG_CHECK(!splash->elements.empty());
    const ScreenSpec *title = database.findScreen("title");
    VSTG_REQUIRE(title != nullptr);
    VSTG_CHECK_EQ(title->kind, ScreenKind::Title);
    VSTG_CHECK_EQ(title->title.resolve("en"), std::string("Vulkan STG"));
    VSTG_CHECK(title->drawGameWorld);
    bool sawStart = false;
    for (const UiElement &element: title->elements)
    {
        if (element.action == UiAction::StartGame) sawStart = true;
        if (element.action == UiAction::ShowStory) { VSTG_CHECK_EQ(element.actionTarget, std::string("story_main")); }
        VSTG_CHECK_EQ(element.fontId, std::string("font_ui"));
    }
    VSTG_CHECK(sawStart);

    // Story with one scene and one ending.
    const Story *story = database.findStory("story_main");
    VSTG_REQUIRE(story != nullptr);
    VSTG_CHECK_EQ(story->title.resolve("en"), std::string("The Scarlet Mist"));
    VSTG_CHECK_EQ(story->startScene, std::string("scene_intro"));
    VSTG_CHECK_EQ(story->scenes.size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(story->endings.size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(story->endings[0].id, std::string("ending_good"));
    VSTG_CHECK_EQ(story->scenes[0].nodes.size(), static_cast<std::size_t>(4));
    VSTG_CHECK_EQ(story->scenes[0].nodes[2].kind, StoryNodeKind::Choice);
    VSTG_CHECK_EQ(story->scenes[0].nodes[2].choices.size(), static_cast<std::size_t>(2));

    // Fonts, bullet authoring types and spell cards.
    const FontSpec *font = database.findFont("font_ui");
    VSTG_REQUIRE(font != nullptr);
    VSTG_CHECK(!font->file.empty());
    VSTG_CHECK_EQ(font->locales.size(), static_cast<std::size_t>(5));
    VSTG_CHECK(!font->usages.empty());

    const BulletShape *orb = database.findShape("orb_red");
    VSTG_REQUIRE(orb != nullptr);
    VSTG_CHECK_EQ(orb->kind, ShapeKind::Circle);
    const BulletShape *star = database.findShape("star_gold");
    VSTG_REQUIRE(star != nullptr);
    VSTG_CHECK_EQ(star->kind, ShapeKind::Star);
    VSTG_CHECK(star->points.size() >= 10);

    const BulletMotion *motion = database.findMotion("drift");
    VSTG_REQUIRE(motion != nullptr);
    VSTG_CHECK_EQ(motion->kind, MotionKind::Sinusoidal);
    VSTG_CHECK(!motion->speedExpression.empty());

    const LaserSpec *laser = database.findLaser("laser_thin");
    VSTG_REQUIRE(laser != nullptr);
    VSTG_CHECK_EQ(laser->kind, LaserKind::Rotating);
    VSTG_CHECK(laser->activeTicks > 0);

    const AdvancedBulletSpec *advanced = database.findAdvanced("advanced_spread");
    VSTG_REQUIRE(advanced != nullptr);
    VSTG_CHECK_EQ(advanced->shapeId, std::string("star_gold"));
    VSTG_CHECK(advanced->splitCount > 0);

    const SpellCard *spell = database.findSpellCard("spell_starfall");
    VSTG_REQUIRE(spell != nullptr);
    VSTG_CHECK_EQ(spell->characterId, std::string("remilia"));
    VSTG_CHECK_EQ(spell->patternId, std::string("arrow_storm"));
    VSTG_CHECK_EQ(spell->effectKind, SpellEffectKind::Combined);
    VSTG_CHECK_EQ(spell->bgmStyle, std::string("spell"));

    // Game configuration.
    const GameConfig *config = database.findGameConfig("default");
    VSTG_REQUIRE(config != nullptr);
    VSTG_CHECK_EQ(config->logicalWidth, 960);
    VSTG_CHECK_EQ(config->logicalHeight, 720);
    VSTG_CHECK_EQ(config->resolutionMode, ResolutionMode::Letterbox);
    VSTG_CHECK_EQ(config->resolutionPresets.size(), static_cast<std::size_t>(3));
    VSTG_CHECK_EQ(config->bgmStyles.size(), static_cast<std::size_t>(3));
    VSTG_CHECK_EQ(config->keyBindings.size(), static_cast<std::size_t>(11));
    VSTG_CHECK_EQ(config->defaultDifficulty, Difficulty::Normal);
    // Sample content ships the platform independent key-code table shared with
    // the project generator and the Config editor.
    {
        struct ExpectedBinding
        {
            const char *action;
            int primary;
            int secondary;
        };
        const ExpectedBinding expected[11] = {
            {"up", 87, 0}, {"down", 83, 0}, {"left", 65, 0}, {"right", 68, 0},
            {"shoot", 90, 0}, {"bomb", 88, 0}, {"focus", 16, 0}, {"pause", 27, 0},
            {"confirm", 13, 90}, {"cancel", 8, 0}, {"skip", 9, 0},
        };
        for (std::size_t i = 0; i < config->keyBindings.size(); ++i)
        {
            VSTG_CHECK_EQ(config->keyBindings[i].action, std::string(expected[i].action));
            VSTG_CHECK_EQ(config->keyBindings[i].primary, expected[i].primary);
            VSTG_CHECK_EQ(config->keyBindings[i].secondary, expected[i].secondary);
        }
    }

    // Sample content uses the Touhou classic playfield + sidebar layout.
    VSTG_CHECK_EQ(config->layout.preset, std::string("touhou_classic"));
    VSTG_CHECK_EQ(config->layout.playfield.x, 0);
    VSTG_CHECK_EQ(config->layout.playfield.y, 0);
    VSTG_CHECK_EQ(config->layout.playfield.width, 960);
    VSTG_CHECK_EQ(config->layout.playfield.height, 720);
    VSTG_CHECK(config->layout.sidebarVisible);
    VSTG_CHECK_EQ(config->layout.sidebar.x, 960);
    VSTG_CHECK_EQ(config->layout.sidebar.y, 0);
    VSTG_CHECK_EQ(config->layout.sidebar.width, 320);
    VSTG_CHECK_EQ(config->layout.sidebar.height, 720);
    VSTG_CHECK_EQ(config->layout.sidebarTexture, std::string(""));
    VSTG_CHECK_EQ(config->layout.sidebarTitle.resolve("en"), std::string(""));
    VSTG_CHECK_EQ(config->layout.hudOverlayScreen, std::string(""));
    VSTG_CHECK(config->layout.drawSidebarHud);
    VSTG_CHECK_FALSE(config->layout.showFrameBorder);
    const ScreenLayoutMetrics sampleMetrics = layoutMetrics(config->layout);
    VSTG_CHECK_EQ(sampleMetrics.canvasWidth, 1280);
    VSTG_CHECK_EQ(sampleMetrics.canvasHeight, 720);
    expectNear(sampleMetrics.playfield.w, 960.0f);
    expectNear(sampleMetrics.playfield.h, 720.0f);
    expectNear(sampleMetrics.sidebar.x, 960.0f);
    expectNear(sampleMetrics.sidebar.w, 320.0f);
}

// ===========================================================================
// Cross references and asset references are complete
// ===========================================================================

VSTG_TEST (ContentCrossReferences)
{
    std::string failure;
    auto fixture = loadSample(failure);
    VSTG_REQUIRE(fixture != nullptr);
    const ContentDatabase &database = fixture->database;

    for (const std::string &id: database.manifest().characters) { VSTG_CHECK(database.findCharacter(id) != nullptr); }
    for (const std::string &id: database.manifest().stages) { VSTG_CHECK(database.findStage(id) != nullptr); }
    VSTG_CHECK(database.findScreen(database.manifest().splashScreen) != nullptr);
    VSTG_CHECK(database.findScreen(database.manifest().titleScreen) != nullptr);
    VSTG_CHECK(database.findStory(database.manifest().story) != nullptr);
    VSTG_CHECK(database.findStage(database.manifest().startupStage) != nullptr);
    VSTG_CHECK(database.findGameConfig(database.manifest().gameConfig) != nullptr);

    // Textures referenced by documents exist under textures/.
    std::vector<std::string> textures;
    collectTextures(database, textures);
    std::sort(textures.begin(), textures.end());
    textures.erase(std::unique(textures.begin(), textures.end()), textures.end());
    VSTG_CHECK(textures.size() >= 8);
    const std::filesystem::path textureDirectory = fixture->root / "textures";
    for (const std::string &texture: textures)
    {
        if (texture.empty()) { continue; }
        VSTG_CHECK(fileExists(textureDirectory / (texture + ".png")));
    }

    // Stage references.
    for (const auto &entry: database.stages())
    {
        const Stage &stage = entry.second;
        if (!stage.background.empty()) VSTG_CHECK(database.findBackground(stage.background) != nullptr);
        if (!stage.music.empty()) VSTG_CHECK(database.findAudio(stage.music) != nullptr);
        if (!stage.bossMusic.empty()) VSTG_CHECK(database.findAudio(stage.bossMusic) != nullptr);
        if (!stage.storyScene.empty()) VSTG_CHECK(database.findDialogue(stage.storyScene) != nullptr);
        if (!stage.endingId.empty())
        {
            bool foundEnding = false;
            for (const auto &storyEntry: database.stories())
            {
                for (const EndingSpec &ending: storyEntry.second.endings)
                {
                    if (ending.id == stage.endingId) foundEnding = true;
                }
            }
            VSTG_CHECK(foundEnding);
        }
        for (const StageEvent &event: stage.events)
        {
            switch (event.type)
            {
                case StageEventType::Wave:
                    if (!event.wave.pattern.empty())
                    {
                        VSTG_CHECK(database.findPattern(event.wave.pattern) != nullptr);
                    }
                    if (!event.wave.music.empty()) VSTG_CHECK(database.findAudio(event.wave.music) != nullptr);
                    if (!event.wave.sfx.empty()) VSTG_CHECK(database.findAudio(event.wave.sfx) != nullptr);
                    break;
                case StageEventType::Dialogue:
                    if (!event.dialogue.empty()) { VSTG_CHECK(database.findDialogue(event.dialogue) != nullptr); }
                    break;
                case StageEventType::Boss:
                    if (!event.boss.dialogue.empty())
                    {
                        VSTG_CHECK(database.findDialogue(event.boss.dialogue) != nullptr);
                    }
                    if (!event.boss.characterId.empty())
                    {
                        VSTG_CHECK(database.findCharacter(event.boss.characterId) != nullptr);
                    }
                    if (!event.boss.music.empty()) VSTG_CHECK(database.findAudio(event.boss.music) != nullptr);
                    for (const BossPhaseSpec &phase: event.boss.phases)
                    {
                        if (!phase.pattern.empty()) { VSTG_CHECK(database.findPattern(phase.pattern) != nullptr); }
                        if (!phase.spellCard.empty())
                        {
                            VSTG_CHECK(database.findSpellCard(phase.spellCard) != nullptr);
                        }
                    }
                    break;
                case StageEventType::Music:
                    if (!event.music.empty()) VSTG_CHECK(database.findAudio(event.music) != nullptr);
                    break;
                case StageEventType::SpellCard:
                    if (!event.spellCard.empty()) { VSTG_CHECK(database.findSpellCard(event.spellCard) != nullptr); }
                    break;
                case StageEventType::Clear:
                case StageEventType::Effect:
                case StageEventType::Wait:
                    break;
            }
        }
    }

    // Pattern emitters may reference authored bullet shapes/motions/lasers/advanced bullets.
    for (const auto &entry: database.patterns())
    {
        for (const EmitterSpec &emitter: entry.second.emitters)
        {
            if (!emitter.shapeId.empty()) VSTG_CHECK(database.findShape(emitter.shapeId) != nullptr);
            if (!emitter.motionId.empty()) VSTG_CHECK(database.findMotion(emitter.motionId) != nullptr);
            if (!emitter.laserId.empty()) VSTG_CHECK(database.findLaser(emitter.laserId) != nullptr);
            if (!emitter.advancedId.empty()) { VSTG_CHECK(database.findAdvanced(emitter.advancedId) != nullptr); }
            if (!emitter.bullet.shapeId.empty()) { VSTG_CHECK(database.findShape(emitter.bullet.shapeId) != nullptr); }
        }
    }

    // Story references.
    for (const auto &entry: database.stories())
    {
        const Story &story = entry.second;
        bool startSceneExists = false;
        for (const StoryScene &scene: story.scenes)
        {
            if (scene.id == story.startScene) startSceneExists = true;
            if (!scene.backgroundId.empty()) { VSTG_CHECK(database.findBackground(scene.backgroundId) != nullptr); }
            if (!scene.musicId.empty()) VSTG_CHECK(database.findAudio(scene.musicId) != nullptr);
            for (const StoryNode &node: scene.nodes)
            {
                if (!node.speakerId.empty()) { VSTG_CHECK(database.findCharacter(node.speakerId) != nullptr); }
                if (!node.backgroundId.empty()) { VSTG_CHECK(database.findBackground(node.backgroundId) != nullptr); }
                if (!node.musicId.empty()) VSTG_CHECK(database.findAudio(node.musicId) != nullptr);
                if (!node.fontId.empty()) VSTG_CHECK(database.findFont(node.fontId) != nullptr);
                for (const StoryChoice &choice: node.choices)
                {
                    if (!choice.targetScene.empty())
                    {
                        bool sceneExists = false;
                        for (const StoryScene &candidate: story.scenes)
                        {
                            if (candidate.id == choice.targetScene) sceneExists = true;
                        }
                        VSTG_CHECK(sceneExists);
                    }
                }
            }
        }
        VSTG_CHECK(startSceneExists);
        for (const EndingSpec &ending: story.endings)
        {
            if (!ending.backgroundId.empty()) { VSTG_CHECK(database.findBackground(ending.backgroundId) != nullptr); }
            if (!ending.musicId.empty()) VSTG_CHECK(database.findAudio(ending.musicId) != nullptr);
            if (!ending.screenId.empty()) VSTG_CHECK(database.findScreen(ending.screenId) != nullptr);
        }
    }

    // Spell card references.
    for (const auto &entry: database.spellCards())
    {
        const SpellCard &spell = entry.second;
        if (!spell.characterId.empty()) VSTG_CHECK(database.findCharacter(spell.characterId) != nullptr);
        if (!spell.patternId.empty()) VSTG_CHECK(database.findPattern(spell.patternId) != nullptr);
    }

    // Screen UI references.
    for (const auto &entry: database.screens())
    {
        for (const UiElement &element: entry.second.elements)
        {
            if (!element.fontId.empty()) VSTG_CHECK(database.findFont(element.fontId) != nullptr);
            switch (element.action)
            {
                case UiAction::ShowStory:
                    if (!element.actionTarget.empty())
                    {
                        VSTG_CHECK(database.findStory(element.actionTarget) != nullptr);
                    }
                    break;
                case UiAction::GotoScreen:
                    if (!element.actionTarget.empty())
                    {
                        VSTG_CHECK(database.findScreen(element.actionTarget) != nullptr);
                    }
                    break;
                default:
                    break;
            }
        }
    }

    // Configuration references.
    for (const auto &entry: database.gameConfigs())
    {
        const GameConfig &config = entry.second;
        if (!config.splashScreen.empty()) VSTG_CHECK(database.findScreen(config.splashScreen) != nullptr);
        if (!config.titleScreen.empty()) VSTG_CHECK(database.findScreen(config.titleScreen) != nullptr);
        if (!config.story.empty()) VSTG_CHECK(database.findStory(config.story) != nullptr);
        if (!config.startupStage.empty()) VSTG_CHECK(database.findStage(config.startupStage) != nullptr);
        if (!config.defaultFont.empty()) VSTG_CHECK(database.findFont(config.defaultFont) != nullptr);
        if (!config.endingScreen.empty()) VSTG_CHECK(database.findScreen(config.endingScreen) != nullptr);
        for (const BgmStyleRule &rule: config.bgmStyles)
        {
            if (!rule.trackId.empty()) VSTG_CHECK(database.findAudio(rule.trackId) != nullptr);
        }
        if (!config.layout.hudOverlayScreen.empty())
        {
            VSTG_CHECK(database.findScreen(config.layout.hudOverlayScreen) != nullptr);
        }
    }

    // Audio paths are content-relative (never absolute).
    for (const auto &entry: database.audio())
    {
        VSTG_CHECK(!entry.second.path.empty());
        VSTG_CHECK(entry.second.path.find("audio/") == 0);
        VSTG_CHECK(entry.second.path.find('\\') == std::string::npos);
    }
}

// ===========================================================================
// Whole-sample round trip through the ContentDatabase
// ===========================================================================

VSTG_TEST (ContentRoundTrip)
{
    std::string failure;
    auto fixture = loadSample(failure);
    VSTG_REQUIRE(fixture != nullptr);
    const ContentDatabase &source = fixture->database;

    const std::filesystem::path rootA = vstgtest::makeTempDir("vstg_content_roundtrip_a");
    const std::filesystem::path rootB = vstgtest::makeTempDir("vstg_content_roundtrip_b");
    std::string error;
    VSTG_REQUIRE(ContentDatabase::saveGameManifestFile(rootA / "game.json", source.manifest(), &error));

    ContentDatabase writer;
    VSTG_REQUIRE(writer.load(rootA, &error));
    for (const auto &entry: source.characters()) VSTG_REQUIRE(writer.saveCharacter(entry.second, &error));
    for (const auto &entry: source.patterns()) VSTG_REQUIRE(writer.savePattern(entry.second, &error));
    for (const auto &entry: source.stages()) VSTG_REQUIRE(writer.saveStage(entry.second, &error));
    for (const auto &entry: source.dialogues()) VSTG_REQUIRE(writer.saveDialogue(entry.second, &error));
    for (const auto &entry: source.backgrounds()) VSTG_REQUIRE(writer.saveBackground(entry.second, &error));
    for (const auto &entry: source.audio()) VSTG_REQUIRE(writer.saveAudio(entry.second, &error));
    for (const auto &entry: source.screens()) VSTG_REQUIRE(writer.saveScreen(entry.second, &error));
    for (const auto &entry: source.stories()) VSTG_REQUIRE(writer.saveStory(entry.second, &error));
    for (const auto &entry: source.fonts()) VSTG_REQUIRE(writer.saveFont(entry.second, &error));
    for (const auto &entry: source.shapes()) VSTG_REQUIRE(writer.saveShape(entry.second, &error));
    for (const auto &entry: source.motions()) VSTG_REQUIRE(writer.saveMotion(entry.second, &error));
    for (const auto &entry: source.lasers()) VSTG_REQUIRE(writer.saveLaser(entry.second, &error));
    for (const auto &entry: source.advanced()) VSTG_REQUIRE(writer.saveAdvanced(entry.second, &error));
    for (const auto &entry: source.spellCards()) VSTG_REQUIRE(writer.saveSpellCard(entry.second, &error));
    for (const auto &entry: source.gameConfigs()) VSTG_REQUIRE(writer.saveGameConfig(entry.second, &error));
    VSTG_REQUIRE(writer.saveAll(&error));
    VSTG_CHECK(error.empty());

    ContentDatabase reloaded;
    VSTG_REQUIRE(reloaded.load(rootA, &error));
    VSTG_CHECK(error.empty());
    VSTG_CHECK_EQ(reloaded.manifest().title.resolve("en"), source.manifest().title.resolve("en"));
    VSTG_CHECK_EQ(reloaded.characterIds(), source.characterIds());
    VSTG_CHECK_EQ(reloaded.patternIds(), source.patternIds());
    VSTG_CHECK_EQ(reloaded.stageIds(), source.stageIds());
    VSTG_CHECK_EQ(reloaded.dialogueIds(), source.dialogueIds());
    VSTG_CHECK_EQ(reloaded.backgroundIds(), source.backgroundIds());
    VSTG_CHECK_EQ(reloaded.audioIds(), source.audioIds());
    VSTG_CHECK_EQ(reloaded.screenIds(), source.screenIds());
    VSTG_CHECK_EQ(reloaded.storyIds(), source.storyIds());
    VSTG_CHECK_EQ(reloaded.fontIds(), source.fontIds());
    VSTG_CHECK_EQ(reloaded.shapeIds(), source.shapeIds());
    VSTG_CHECK_EQ(reloaded.motionIds(), source.motionIds());
    VSTG_CHECK_EQ(reloaded.laserIds(), source.laserIds());
    VSTG_CHECK_EQ(reloaded.advancedIds(), source.advancedIds());
    VSTG_CHECK_EQ(reloaded.spellCardIds(), source.spellCardIds());
    VSTG_CHECK_EQ(reloaded.gameConfigIds(), source.gameConfigIds());

    const DanmakuPattern *originalPattern = source.findPattern("spiral_orbs");
    const DanmakuPattern *loadedPattern = reloaded.findPattern("spiral_orbs");
    VSTG_REQUIRE(originalPattern != nullptr && loadedPattern != nullptr);
    VSTG_CHECK_EQ(loadedPattern->name.resolve("en"), originalPattern->name.resolve("en"));
    VSTG_CHECK_EQ(loadedPattern->emitters.size(), originalPattern->emitters.size());
    for (std::size_t i = 0; i < originalPattern->emitters.size(); ++i)
    {
        const EmitterSpec &a = originalPattern->emitters[i];
        const EmitterSpec &b = loadedPattern->emitters[i];
        VSTG_CHECK_EQ(b.type, a.type);
        VSTG_CHECK_EQ(b.startTick, a.startTick);
        VSTG_CHECK_EQ(b.count, a.count);
        expectNear(b.speed, a.speed);
        expectNear(b.spinPerWave, a.spinPerWave);
        expectNear(b.origin.x, a.origin.x);
        expectNear(b.origin.y, a.origin.y);
        expectNear(b.bullet.size, a.bullet.size);
        VSTG_CHECK_EQ(b.bullet.sprite, a.bullet.sprite);
        expectNear(b.bullet.color.r, a.bullet.color.r);
        VSTG_CHECK_EQ(b.bullet.lifetime, a.bullet.lifetime);
        VSTG_CHECK_EQ(b.shapeId, a.shapeId);
        VSTG_CHECK_EQ(b.motionId, a.motionId);
    }

    const Stage *originalStage = source.findStage("stage1");
    const Stage *loadedStage = reloaded.findStage("stage1");
    VSTG_REQUIRE(originalStage != nullptr && loadedStage != nullptr);
    VSTG_CHECK_EQ(loadedStage->events.size(), originalStage->events.size());
    for (std::size_t i = 0; i < originalStage->events.size(); ++i)
    {
        VSTG_CHECK_EQ(loadedStage->events[i].type, originalStage->events[i].type);
        VSTG_CHECK_EQ(loadedStage->events[i].tick, originalStage->events[i].tick);
    }
    const BossSpec &originalBoss = originalStage->events[6].boss;
    const BossSpec &loadedBoss = loadedStage->events[6].boss;
    VSTG_CHECK_EQ(loadedBoss.phases.size(), originalBoss.phases.size());
    VSTG_CHECK_EQ(loadedBoss.name.resolve("en"), originalBoss.name.resolve("en"));
    expectNear(loadedBoss.enter.x, originalBoss.enter.x);

    const GameConfig *originalConfig = source.findGameConfig("default");
    const GameConfig *loadedConfig = reloaded.findGameConfig("default");
    VSTG_REQUIRE(originalConfig != nullptr && loadedConfig != nullptr);
    VSTG_CHECK_EQ(loadedConfig->layout.preset, originalConfig->layout.preset);
    VSTG_CHECK_EQ(loadedConfig->layout.playfield.width, originalConfig->layout.playfield.width);
    VSTG_CHECK_EQ(loadedConfig->layout.sidebarVisible, originalConfig->layout.sidebarVisible);
    VSTG_CHECK_EQ(loadedConfig->layout.sidebar.width, originalConfig->layout.sidebar.width);
    const ScreenLayoutMetrics originalMetrics = layoutMetrics(originalConfig->layout);
    const ScreenLayoutMetrics loadedMetrics = layoutMetrics(loadedConfig->layout);
    VSTG_CHECK_EQ(loadedMetrics.canvasWidth, originalMetrics.canvasWidth);
    VSTG_CHECK_EQ(loadedMetrics.canvasHeight, originalMetrics.canvasHeight);

    // Re-serialize the reloaded documents and compare bytes with the first
    // serialization: field-for-field identical round trip.
    VSTG_REQUIRE(ContentDatabase::saveGameManifestFile(rootB / "game.json", reloaded.manifest(), &error));
    ContentDatabase second;
    VSTG_REQUIRE(second.load(rootB, &error));
    for (const auto &entry: reloaded.characters()) VSTG_REQUIRE(second.saveCharacter(entry.second, &error));
    for (const auto &entry: reloaded.patterns()) VSTG_REQUIRE(second.savePattern(entry.second, &error));
    for (const auto &entry: reloaded.stages()) VSTG_REQUIRE(second.saveStage(entry.second, &error));
    for (const auto &entry: reloaded.dialogues()) VSTG_REQUIRE(second.saveDialogue(entry.second, &error));
    for (const auto &entry: reloaded.backgrounds()) VSTG_REQUIRE(second.saveBackground(entry.second, &error));
    for (const auto &entry: reloaded.audio()) VSTG_REQUIRE(second.saveAudio(entry.second, &error));
    for (const auto &entry: reloaded.screens()) VSTG_REQUIRE(second.saveScreen(entry.second, &error));
    for (const auto &entry: reloaded.stories()) VSTG_REQUIRE(second.saveStory(entry.second, &error));
    for (const auto &entry: reloaded.fonts()) VSTG_REQUIRE(second.saveFont(entry.second, &error));
    for (const auto &entry: reloaded.shapes()) VSTG_REQUIRE(second.saveShape(entry.second, &error));
    for (const auto &entry: reloaded.motions()) VSTG_REQUIRE(second.saveMotion(entry.second, &error));
    for (const auto &entry: reloaded.lasers()) VSTG_REQUIRE(second.saveLaser(entry.second, &error));
    for (const auto &entry: reloaded.advanced()) VSTG_REQUIRE(second.saveAdvanced(entry.second, &error));
    for (const auto &entry: reloaded.spellCards()) VSTG_REQUIRE(second.saveSpellCard(entry.second, &error));
    for (const auto &entry: reloaded.gameConfigs()) { VSTG_REQUIRE(second.saveGameConfig(entry.second, &error)); }
    VSTG_REQUIRE(second.saveAll(&error));

    std::map<std::string, std::string> filesA;
    std::map<std::string, std::string> filesB;
    collectJsonFiles(rootA, filesA);
    collectJsonFiles(rootB, filesB);
    VSTG_CHECK_EQ(filesA.size(), filesB.size());
    for (const auto &entry: filesA)
    {
        const auto other = filesB.find(entry.first);
        VSTG_CHECK(other != filesB.end());
        if (other != filesB.end() && other->second != entry.second) { VSTG_CHECK_EQ(other->second, entry.second); }
    }

    // Standalone document save/load helpers round-trip a sample document.
    const std::filesystem::path standalonePath = rootB / "standalone.json";
    VSTG_REQUIRE(ContentDatabase::savePatternFile(standalonePath, *originalPattern, &failure));
    DanmakuPattern standalone;
    VSTG_REQUIRE(ContentDatabase::loadPatternFile(standalonePath, standalone, &failure));
    VSTG_CHECK_EQ(standalone.id, originalPattern->id);
    VSTG_CHECK_EQ(standalone.emitters.size(), originalPattern->emitters.size());

    vstgtest::removeTree(rootA);
    vstgtest::removeTree(rootB);
}

// ===========================================================================
// Malformed content reports file/line and keeps loading
// ===========================================================================

VSTG_TEST (ContentMalformedReportsFileAndLine)
{
    const std::filesystem::path directory = vstgtest::makeTempDir("vstg_malformed");
    vstgtest::writeTextFile(directory / "game.json",
                            R"({"formatVersion":2,"id":"bad","tickRate":60})");
    vstgtest::writeTextFile(directory / "danmaku" / "broken.json",
                            "{\n  \"id\": \"broken\",\n  bad json\n}\n");
    vstgtest::writeTextFile(directory / "stages" / "wrong_version.json",
                            R"({"formatVersion": 99, "id": "wrong_version", "events": []})");

    ContentDatabase database;
    std::string error;
    VSTG_CHECK_FALSE(database.load(directory, &error));
    VSTG_CHECK(error.find("broken.json") != std::string::npos);
    VSTG_CHECK(error.find("line") != std::string::npos);
    VSTG_CHECK(error.find("wrong_version.json") != std::string::npos);
    VSTG_CHECK(error.find("formatVersion") != std::string::npos);
    // Loading continues past broken documents and still exposes the manifest.
    VSTG_CHECK(database.loaded());
    VSTG_CHECK_EQ(database.manifest().id, std::string("bad"));
    VSTG_CHECK(database.findPattern("broken") == nullptr);
    VSTG_CHECK(database.findStage("wrong_version") == nullptr);
    vstgtest::removeTree(directory);
}

// ===========================================================================
// v1 documents kept directly in the content root are still discovered
// ===========================================================================

VSTG_TEST (ContentLegacyRootDocuments)
{
    const std::filesystem::path directory = vstgtest::makeTempDir("vstg_legacy");
    vstgtest::writeTextFile(directory / "game.json",
                            R"({"formatVersion":1,"id":"legacy","tickRate":60,
                                "unknownTopLevelField": {"nested": [1,2,3]}})");
    // Root-level v1 pattern (not in danmaku/).
    vstgtest::writeTextFile(directory / "old_pattern.json",
                            R"({"formatVersion":1,"id":"legacy_pattern","name":"Legacy",
                                "someFutureField": true,
                                "emitters":[{"type":"fan","count":3,"speed":1.5,
                                             "bullet":{"sprite":"bullet_orb_red","future":1}}]})");
    // Root-level v1 stage.
    vstgtest::writeTextFile(directory / "old_stage.json",
                            R"({"formatVersion":1,"id":"legacy_stage","events":[
                                  {"tick":10,"type":"wave","wave":{"pattern":"legacy_pattern"}}]})");
    // Root-level character/background/dialogue detection.
    vstgtest::writeTextFile(directory / "old_character.json",
                            R"({"formatVersion":1,"id":"legacy_character","name":"Old Hero",
                                "lives":2})");
    vstgtest::writeTextFile(directory / "old_bg.json",
                            R"({"formatVersion":1,"id":"legacy_bg","name":"Old BG",
                                "topColor":[0.0,0.0,0.0,1.0]})");
    vstgtest::writeTextFile(directory / "old_dialogue.json",
                            R"({"formatVersion":1,"id":"legacy_dialogue",
                                "lines":[{"speaker":"Old","text":"hello"}]})");
    // Non-content JSON in the root must be ignored.
    vstgtest::writeTextFile(directory / "notes.json", R"({"about": "not content"})");

    ContentDatabase database;
    std::string error;
    VSTG_REQUIRE(database.load(directory, &error));
    VSTG_CHECK(error.empty());
    const DanmakuPattern *pattern = database.findPattern("legacy_pattern");
    VSTG_REQUIRE(pattern != nullptr);
    VSTG_CHECK_EQ(pattern->emitters.size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(pattern->emitters[0].count, 3);
    VSTG_CHECK_EQ(pattern->name.resolve("en"), std::string("Legacy"));
    VSTG_CHECK(database.findStage("legacy_stage") != nullptr);
    VSTG_CHECK(database.findCharacter("legacy_character") != nullptr);
    VSTG_CHECK(database.findBackground("legacy_bg") != nullptr);
    VSTG_CHECK(database.findDialogue("legacy_dialogue") != nullptr);
    VSTG_CHECK_EQ(database.manifest().id, std::string("legacy"));
    vstgtest::removeTree(directory);
}

// ===========================================================================
// Manifest helpers and reload semantics
// ===========================================================================

VSTG_TEST (ContentSaveAndReloadManifest)
{
    const std::filesystem::path directory = vstgtest::makeTempDir("vstg_manifest");
    GameManifest manifest;
    manifest.id = "roundtrip";
    manifest.title = LocalizedText{std::string("Round Trip")};
    manifest.title.set("zh-TW", "往返");
    manifest.characters = {"reimu"};
    manifest.stages = {"stage1"};
    manifest.splashScreen = "splash";
    manifest.titleScreen = "title";
    manifest.story = "story_main";
    manifest.startupStage = "stage1";
    manifest.gameConfig = "default";

    std::string error;
    VSTG_REQUIRE(ContentDatabase::saveGameManifestFile(directory / "game.json", manifest, &error));
    GameManifest loaded;
    VSTG_REQUIRE(ContentDatabase::loadGameManifest(directory / "game.json", loaded, &error));
    VSTG_CHECK_EQ(loaded.id, manifest.id);
    VSTG_CHECK_EQ(loaded.title.resolve("en"), manifest.title.resolve("en"));
    VSTG_CHECK_EQ(loaded.title.resolve("zh-TW"), manifest.title.resolve("zh-TW"));
    VSTG_CHECK_EQ(loaded.characters.size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(loaded.tickRate, manifest.tickRate);
    VSTG_CHECK_EQ(loaded.formatVersion, kFormatVersion);

    // The written file is canonical schema v2 JSON.
    const std::string manifestText = readFileText(directory / "game.json");
    VSTG_CHECK(manifestText.find("\"formatVersion\": 2") != std::string::npos);
    VSTG_CHECK(manifestText.find("\"en\": \"Round Trip\"") != std::string::npos);

    // Project manifests are a separate v1 file format.
    ProjectManifest project;
    project.projectId = "my_project";
    project.name = LocalizedText{std::string("My Project")};
    VSTG_REQUIRE(ContentDatabase::saveProjectManifest(directory / "project.vstg.json", project, &error));
    ProjectManifest loadedProject;
    VSTG_REQUIRE(ContentDatabase::loadProjectManifest(directory / "project.vstg.json", loadedProject, &error));
    VSTG_CHECK_EQ(loadedProject.projectId, std::string("my_project"));
    VSTG_CHECK_EQ(loadedProject.name.resolve("en"), std::string("My Project"));
    VSTG_CHECK_EQ(loadedProject.contentRoot, std::string("Content"));
    VSTG_CHECK_EQ(loadedProject.formatVersion, 1);
    VSTG_CHECK(readFileText(directory / "project.vstg.json").find("\"formatVersion\": 1") !=
               std::string::npos);

    ContentDatabase database;
    VSTG_REQUIRE(database.load(directory, &error));
    VSTG_CHECK(database.loaded());
    VSTG_REQUIRE(database.reload(&error));
    VSTG_CHECK(database.loaded());
    vstgtest::removeTree(directory);
}

// ===========================================================================
// Editing API: insert / remove / refreshIdLists / deleteDocumentFile
// ===========================================================================

VSTG_TEST (ContentDatabaseEditing)
{
    const std::filesystem::path directory = vstgtest::makeTempDir("vstg_editing");
    vstgtest::writeTextFile(directory / "game.json",
                            R"({"formatVersion":2,"id":"edit","tickRate":60})");
    ContentDatabase database;
    std::string error;
    VSTG_REQUIRE(database.load(directory, &error));
    VSTG_CHECK(database.loaded());

    // Direct map mutation becomes visible after refreshIdLists().
    DanmakuPattern pattern = ContentDatabase::makeDefaultPattern("edited_pattern");
    database.patterns()[pattern.id] = pattern;
    VSTG_CHECK(std::find(database.patternIds().begin(), database.patternIds().end(),
                         "edited_pattern") == database.patternIds().end());
    database.refreshIdLists();
    VSTG_CHECK(std::find(database.patternIds().begin(), database.patternIds().end(),
                         "edited_pattern") != database.patternIds().end());
    VSTG_CHECK(database.findPattern("edited_pattern") != nullptr);

    // insert() overloads.
    VSTG_CHECK(database.insert(ContentDatabase::makeDefaultCharacter("edited_character",
                                                                     CharacterRole::Player)));
    VSTG_CHECK(database.insert(ContentDatabase::makeDefaultShape("edited_shape")));
    VSTG_CHECK(database.findCharacter("edited_character") != nullptr);
    VSTG_CHECK(database.findShape("edited_shape") != nullptr);
    VSTG_CHECK(database.findShape("edited_shape")->kind == ShapeKind::Star);
    // Invalid ids are rejected.
    Character invalidCharacter = ContentDatabase::makeDefaultCharacter("invalid", CharacterRole::Enemy);
    invalidCharacter.id = "../escape";
    VSTG_CHECK_FALSE(database.insert(invalidCharacter));

    // remove() updates storage and id lists.
    VSTG_CHECK(database.remove(DocumentType::Character, "edited_character"));
    VSTG_CHECK(database.findCharacter("edited_character") == nullptr);
    VSTG_CHECK(std::find(database.characterIds().begin(), database.characterIds().end(),
                         "edited_character") == database.characterIds().end());
    VSTG_CHECK_FALSE(database.remove(DocumentType::Character, "edited_character"));
    VSTG_CHECK_FALSE(database.remove(DocumentType::Manifest, "game"));

    // save* writes the conventional path and registers the document.
    VSTG_REQUIRE(database.saveStage(ContentDatabase::makeDefaultStage("edited_stage"), &error));
    VSTG_CHECK(fileExists(directory / "stages" / "edited_stage.json"));
    VSTG_CHECK(database.findStage("edited_stage") != nullptr);
    VSTG_REQUIRE(database.saveScreen(
        ContentDatabase::makeDefaultScreen("edited_screen", ScreenKind::GameOver), &error));
    VSTG_CHECK(fileExists(directory / "screens" / "edited_screen.json"));
    VSTG_REQUIRE(database.saveAudio(
        ContentDatabase::makeDefaultAudio("edited_audio", AudioCategory::Sfx), &error));
    VSTG_CHECK(fileExists(directory / "audio" / "edited_audio.json"));
    VSTG_REQUIRE(database.saveFont(ContentDatabase::makeDefaultFont("edited_font"), &error));
    VSTG_CHECK(fileExists(directory / "fonts" / "edited_font.json"));
    VSTG_REQUIRE(database.saveShape(ContentDatabase::makeDefaultShape("saved_shape"), &error));
    VSTG_CHECK(fileExists(directory / "bullets" / "shapes" / "saved_shape.json"));
    VSTG_REQUIRE(database.saveMotion(ContentDatabase::makeDefaultMotion("saved_motion"), &error));
    VSTG_CHECK(fileExists(directory / "bullets" / "motions" / "saved_motion.json"));
    VSTG_REQUIRE(database.saveLaser(ContentDatabase::makeDefaultLaser("saved_laser"), &error));
    VSTG_CHECK(fileExists(directory / "bullets" / "lasers" / "saved_laser.json"));
    VSTG_REQUIRE(database.saveAdvanced(
        ContentDatabase::makeDefaultAdvanced("saved_advanced"), &error));
    VSTG_CHECK(fileExists(directory / "bullets" / "advanced" / "saved_advanced.json"));
    VSTG_REQUIRE(database.saveSpellCard(
        ContentDatabase::makeDefaultSpellCard("saved_spell"), &error));
    VSTG_CHECK(fileExists(directory / "spellcards" / "saved_spell.json"));
    VSTG_REQUIRE(database.saveGameConfig(
        ContentDatabase::makeDefaultGameConfig("saved_config"), &error));
    VSTG_CHECK(fileExists(directory / "config" / "saved_config.json"));
    VSTG_REQUIRE(database.saveStory(ContentDatabase::makeDefaultStory("saved_story"), &error));
    VSTG_CHECK(fileExists(directory / "stories" / "saved_story.json"));
    VSTG_REQUIRE(database.saveBackground(Background{}, &error));
    VSTG_CHECK(fileExists(directory / "backgrounds" / "bg.json"));
    VSTG_REQUIRE(database.saveDialogue(ContentDatabase::makeDefaultDialogue("saved_dialogue"), &error));
    VSTG_CHECK(fileExists(directory / "dialogue" / "saved_dialogue.json"));

    // deleteDocumentFile removes the file and the in-memory document.
    VSTG_REQUIRE(database.deleteDocumentFile(DocumentType::Stage, "edited_stage", &error));
    VSTG_CHECK_FALSE(fileExists(directory / "stages" / "edited_stage.json"));
    VSTG_CHECK(database.findStage("edited_stage") == nullptr);
    // Deleting an absent document is a no-op success.
    VSTG_CHECK(database.deleteDocumentFile(DocumentType::Stage, "not_there", &error));

    // saveAll persists every loaded document and the manifest.
    VSTG_REQUIRE(database.saveAll(&error));
    ContentDatabase reloaded;
    VSTG_REQUIRE(reloaded.load(directory, &error));
    VSTG_CHECK(reloaded.findShape("saved_shape") != nullptr);
    VSTG_CHECK(reloaded.findGameConfig("saved_config") != nullptr);

    vstgtest::removeTree(directory);
}

// ===========================================================================
// Error paths: empty root, invalid ids, missing game.json, layout helper
// ===========================================================================

VSTG_TEST (ContentDatabaseErrorHandling){
    // Saving without a loaded root fails cleanly.
    {
        ContentDatabase database;
        std::string error;
        VSTG_CHECK_FALSE(database.saveManifest(&error));
        VSTG_CHECK(error.find("content root") != std::string::npos);
        Character character;
        VSTG_CHECK_FALSE(database.loadCharacterFile("nope.json", character, &error));
        VSTG_CHECK(!error.empty());

    }

    // A content root without game.json fails to load, but still reports loaded_=false.
    {
        const std::filesystem::path directory = vstgtest::makeTempDir("vstg_nogame");
        ContentDatabase database;
        std::string error;
        VSTG_CHECK_FALSE(database.load(directory, &error));
        VSTG_CHECK_FALSE(database.loaded());
        VSTG_CHECK(error.find("game.json") != std::string::npos);
        // Writing documents still works once the manifest exists.
        vstgtest::writeTextFile(directory / "game.json",
                                R"({"formatVersion":2,"id":"recovered","tickRate":60})");
        VSTG_REQUIRE(database.load(directory, &error));
        VSTG_REQUIRE(database.savePattern(ContentDatabase::makeDefaultPattern("p1"), &error));
        VSTG_REQUIRE(database.saveManifest(&error));
        vstgtest::removeTree(directory);

    }

    // Invalid ids never touch the filesystem.
    {
        const std::filesystem::path directory = vstgtest::makeTempDir("vstg_badids");
        vstgtest::writeTextFile(directory / "game.json",
                                R"({"formatVersion":2,"id":"ids","tickRate":60})");
        ContentDatabase database;
        std::string error;
        VSTG_REQUIRE(database.load(directory, &error));
        DanmakuPattern pattern = ContentDatabase::makeDefaultPattern("ok");
        pattern.id = "../escape";
        VSTG_CHECK_FALSE(database.savePattern(pattern, &error));
        VSTG_CHECK(error.find("invalid") != std::string::npos);
        DanmakuPattern emptyId = ContentDatabase::makeDefaultPattern("p1");
        emptyId.id.clear();
        VSTG_CHECK_FALSE(database.savePattern(emptyId, &error));
        vstgtest::removeTree(directory);

    }

    // ensureDirectoryLayout creates the complete content tree.
    {
        const std::filesystem::path directory = vstgtest::makeTempDir("vstg_layout");
        std::string error;
        VSTG_REQUIRE(ContentDatabase::ensureDirectoryLayout(directory, &error));
        const char*expected[] = {
                      "characters", "danmaku", "stages", "dialogue", "backgrounds",
                      "audio", "screens", "stories", "fonts", "bullets/shapes",
                      "spellcards", "config", "textures"
                  };
        for (const char *relative : expected) {
            VSTG_CHECK(std::filesystem::is_directory(directory / relative));

        }
        VSTG_CHECK(std::filesystem::is_directory(directory / "audio" / "bgm"));
        VSTG_CHECK(std::filesystem::is_directory(directory / "audio" / "sfx"));
        VSTG_CHECK(std::filesystem::is_directory(directory / "bullets" / "motions"));
        VSTG_CHECK(std::filesystem::is_directory(directory / "bullets" / "lasers"));
        VSTG_CHECK(std::filesystem::is_directory(directory / "bullets" / "advanced"));
        vstgtest::removeTree(directory);

    }

    // Unknown JSON fields are tolerated on load.
    {
        const std::filesystem::path directory = vstgtest::makeTempDir("vstg_unknown_fields");
        vstgtest::writeTextFile(directory / "game.json",
                                R"({"formatVersion":2,"id":"unknown","tickRate":60,
                                    "futureField":{"a":[1,2,3]}})");
        vstgtest::writeTextFile(directory / "danmaku" / "p.json",
                                R"({"formatVersion":2,"id":"p","name":"P",
                                    "emitters":[{"type":"ring","count":1,
                                                 "bullet":{"sprite":"s"}}],
                                    "futureField": 42})");
        ContentDatabase database;
        std::string error;
        VSTG_REQUIRE(database.load(directory, &error));
        VSTG_CHECK(error.empty());
        VSTG_CHECK(database.findPattern("p") != nullptr);
        vstgtest::removeTree(directory);

    }
}

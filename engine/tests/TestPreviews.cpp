#include "TestFramework.hpp"

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "vstg/core/Utf8.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/gfx/Font.hpp"
#include "vstg/gfx/Renderer.hpp"
#include "vstg/preview/Previews.hpp"
#include "vstg/render/GameRenderer.hpp"
#include "vstg/stg/Simulation.hpp"

// ExprEval is an internal header of engine/src/preview (not installed); the
// tests include it directly because its behavior is part of the bullet
// preview's contract (safe evaluation of authored BulletMotion expressions).
#include "../src/preview/ExprEval.hpp"

using namespace vstg;
using namespace vstg::data;

namespace
{
    // ---------------------------------------------------------------------------
    // Fixture: a small in-memory project with one document of every type the
    // previews need. No filesystem/Vulkan access is required for the state tests.
    // ---------------------------------------------------------------------------
    struct Fixture
    {
        ContentDatabase db;

        Fixture()
        {
            db.insert(ContentDatabase::makeDefaultCharacter("reimu", CharacterRole::Player));
            db.insert(ContentDatabase::makeDefaultCharacter("remilia", CharacterRole::Boss));

            Background background;
            background.id = "bg_test";
            background.name = LocalizedText{"Test Background"};
            background.starCount = 12;
            db.insert(background);

            db.insert(ContentDatabase::makeDefaultDialogue("dialogue_test"));

            DanmakuPattern pattern = ContentDatabase::makeDefaultPattern("pattern_test");
            pattern.loop = true;
            db.insert(pattern);

            Stage stage = ContentDatabase::makeDefaultStage("stage_test");
            stage.length = 600;
            stage.background = "bg_test";
            stage.events.clear();
            {
                StageEvent event;
                event.tick = 30;
                event.type = StageEventType::Dialogue;
                event.dialogue = "dialogue_test";
                stage.events.push_back(event);
            }
            {
                StageEvent event;
                event.tick = 60;
                event.type = StageEventType::Wave;
                event.wave.pattern = "pattern_test";
                event.wave.count = 3;
                event.wave.spawnInterval = 10;
                event.wave.hp = 20;
                event.wave.path = EnemyPath::LeftToRight;
                event.wave.start = Vec2f{80.0f, 160.0f};
                event.wave.end = Vec2f{880.0f, 160.0f};
                event.wave.speed = 1.5f;
                event.wave.dropItem = "point";
                stage.events.push_back(event);
            }
            {
                StageEvent event;
                event.tick = 240;
                event.type = StageEventType::Boss;
                event.boss.characterId = "remilia";
                event.boss.sprite = "boss_remilia";
                event.boss.hp = 1000;
                event.boss.enter = Vec2f{480.0f, 180.0f};
                BossPhaseSpec phase;
                phase.hp = 500;
                phase.duration = 120;
                phase.pattern = "pattern_test";
                phase.label = LocalizedText{"Phase"};
                event.boss.phases.push_back(phase);
                stage.events.push_back(event);
            }
            {
                StageEvent event;
                event.tick = 560;
                event.type = StageEventType::Clear;
                stage.events.push_back(event);
            }
            db.insert(stage);

            ScreenSpec splash;
            splash.id = "splash_test";
            splash.kind = ScreenKind::Splash;
            splash.background = "bg_test";
            splash.autoAdvanceTicks = 180;
            splash.fadeInTicks = 30.0f;
            splash.fadeOutTicks = 30.0f;
            splash.nextScreen = "title_test";
            {
                UiElement panel;
                panel.id = "el-panel";
                panel.kind = UiElementKind::Panel;
                panel.rect = Rect{60.0f, 60.0f, 840.0f, 600.0f};
                panel.color = Color{0.05f, 0.03f, 0.10f, 0.55f};
                panel.zOrder = -10;
                splash.elements.push_back(panel);
                UiElement label;
                label.id = "el-label";
                label.kind = UiElementKind::Label;
                label.text = LocalizedText{"VULKAN STG"};
                label.rect = Rect{180.0f, 220.0f, 600.0f, 80.0f};
                label.fontSize = 64.0f;
                label.textColor = Color{1.0f, 0.93f, 1.0f, 1.0f};
                label.fontId = "font_test";
                label.zOrder = 10;
                splash.elements.push_back(label);
                UiElement button;
                button.id = "el-button";
                button.kind = UiElementKind::Button;
                button.text = LocalizedText{"START"};
                button.rect = Rect{380.0f, 360.0f, 200.0f, 48.0f};
                button.zOrder = 20;
                splash.elements.push_back(button);
                UiElement image;
                image.id = "el-image";
                image.kind = UiElementKind::Image;
                image.texture = "missing_texture";
                image.rect = Rect{700.0f, 100.0f, 120.0f, 120.0f};
                image.zOrder = 5;
                splash.elements.push_back(image);
                UiElement bar;
                bar.id = "el-bar";
                bar.kind = UiElementKind::Bar;
                bar.rect = Rect{300.0f, 450.0f, 360.0f, 18.0f};
                bar.value = 0.5f;
                bar.zOrder = 30;
                splash.elements.push_back(bar);
            }
            db.insert(splash);

            ScreenSpec title;
            title.id = "title_test";
            title.kind = ScreenKind::Title;
            title.drawGameWorld = true;
            title.autoAdvanceTicks = 0;
            db.insert(title);

            FontSpec font = ContentDatabase::makeDefaultFont("font_test");
            font.file = "fonts/test-font-does-not-exist.ttf";
            db.insert(font);

            Story story;
            story.id = "story_test";
            story.title = LocalizedText{"Test Story"};
            story.startScene = "scene_a";
            StoryScene scene;
            scene.id = "scene_a";
            scene.backgroundId = "bg_test";
            {
                StoryNode line;
                line.kind = StoryNodeKind::Line;
                line.speakerId = "reimu";
                line.expression = "normal";
                line.side = Side::Left;
                line.text = LocalizedText{"Hello world!"};
                line.text.set("zh-CN", "你好，世界！");
                line.fontId = "font_test";
                line.autoAdvanceTicks = 0;
                scene.nodes.push_back(line);
                StoryNode second;
                second.kind = StoryNodeKind::Line;
                second.speakerId = "remilia";
                second.expression = "smile";
                second.side = Side::Right;
                second.text = LocalizedText{"Then let us begin."};
                second.fontId = "font_test";
                second.autoAdvanceTicks = 10;
                scene.nodes.push_back(second);
                StoryNode choice;
                choice.kind = StoryNodeKind::Choice;
                choice.text = LocalizedText{"What will you do?"};
                StoryChoice accept;
                accept.text = LocalizedText{"Accept the challenge"};
                accept.text.set("zh-CN", "接受挑战");
                choice.choices.push_back(accept);
                StoryChoice walk;
                walk.text = LocalizedText{"Walk away"};
                walk.text.set("zh-CN", "转身离开");
                choice.choices.push_back(walk);
                scene.nodes.push_back(choice);
                StoryNode endingNode;
                endingNode.kind = StoryNodeKind::Ending;
                endingNode.endingId = "ending_good";
                scene.nodes.push_back(endingNode);
            }
            story.scenes.push_back(scene);
            StoryScene after;
            after.id = "scene_b";
            after.backgroundId = "bg_test";
            {
                StoryNode line;
                line.kind = StoryNodeKind::Line;
                line.speakerId = "reimu";
                line.text = LocalizedText{"Afterwards..."};
                after.nodes.push_back(line);
            }
            story.scenes.push_back(after);
            EndingSpec ending;
            ending.id = "ending_good";
            ending.title = LocalizedText{"A Scarlet Dawn"};
            ending.description = LocalizedText{"The mist fades and the forest breathes again."};
            ending.backgroundId = "bg_test";
            ending.sceneId = "scene_b";
            ending.trueEnding = true;
            story.endings.push_back(ending);
            db.insert(story);

            BulletShape shape = ContentDatabase::makeDefaultShape("shape_test");
            db.insert(shape);
            BulletMotion motion = ContentDatabase::makeDefaultMotion("motion_test");
            db.insert(motion);
            LaserSpec laser = ContentDatabase::makeDefaultLaser("laser_test");
            laser.warmupTicks = 10;
            laser.activeTicks = 30;
            laser.cooldownTicks = 10;
            db.insert(laser);

            DanmakuPattern sim;
            sim.id = "pattern_sim";
            sim.name = LocalizedText{"Sim Pattern"};
            EmitterSpec ring;
            ring.id = "ring";
            ring.type = EmitterType::Ring;
            ring.startTick = 0;
            ring.duration = 6;
            ring.interval = 6;
            ring.count = 4;
            ring.spread = 360.0f;
            ring.speed = 2.0f;
            ring.bullet.sprite = "bullet_orb_red";
            ring.bullet.size = 10.0f;
            ring.bullet.lifetime = 300;
            sim.emitters.push_back(ring);
            db.insert(sim);

            SpellCard spell = ContentDatabase::makeDefaultSpellCard("spell_test");
            spell.patternId = "pattern_sim";
            spell.durationTicks = 300;
            db.insert(spell);
        }
    };

    [[nodiscard]] bool contains(const std::string &text, std::string_view needle)
    {
        return text.find(needle) != std::string::npos;
    }

    // First TTF/OTF that the font stack can actually load. Returns an empty path
    // when the machine has none, so font-dependent tests skip gracefully.
    [[nodiscard]] std::filesystem::path findSystemFont(gfx::FontLibrary &fonts, int pixelSize)
    {
        std::vector<std::filesystem::path> candidates;
        if (const char *environment = std::getenv("VSTG_TEST_FONT");
            environment != nullptr && *environment != '\0') { candidates.emplace_back(environment); }
#ifdef VSTG_TEST_ASSET_DIR
        {
            const std::filesystem::path assetFontDir =
                    std::filesystem::path(VSTG_TEST_ASSET_DIR) / "fonts";
            std::error_code error;
            if (std::filesystem::is_directory(assetFontDir, error))
            {
                for (const auto &entry: std::filesystem::directory_iterator(assetFontDir, error))
                {
                    const std::string extension = entry.path().extension().string();
                    if (extension == ".ttf" || extension == ".otf") { candidates.push_back(entry.path()); }
                }
            }
        }
#endif
        static const char *const known[] = {
            "/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
            "/System/Library/Fonts/Geneva.ttf",
            "/System/Library/Fonts/Monaco.ttf",
            "/System/Library/Fonts/Supplemental/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        };
        for (const char *path: known)
        {
            std::error_code error;
            if (std::filesystem::is_regular_file(path, error)) { candidates.emplace_back(path); }
        }
        for (const std::filesystem::path &candidate: candidates)
        {
            if (fonts.load(candidate, pixelSize) != nullptr) { return candidate; }
        }
        return {};
    }

    // Calls draw() the way the Designer Canvas does: between beginFrame/endFrame.
    // With an uninitialized Renderer2D both are safe no-ops, so the whole call is
    // headless while still honoring the engine's frame contract.
    template<typename Preview>
    void drawHeadless(Preview &preview, gfx::Renderer2D &renderer, gfx::AssetManager &assets,
                      gfx::FontLibrary &fonts, const preview::PreviewOptions &options)
    {
        renderer.beginFrame(Color{0.0f, 0.0f, 0.0f, 1.0f});
        preview.draw(renderer, assets, fonts, options);
        renderer.endFrame();
    }

    void checkExprError(const char *expression, const preview::ExprVariables &variables,
                        std::string_view expectedError)
    {
        const preview::ExprResult result = preview::evaluateExpression(expression, variables);
        VSTG_CHECK_FALSE(result.ok);
        VSTG_CHECK_NEAR(result.value, 0.0, 1.0e-6);
        VSTG_CHECK_FALSE(result.error.empty());
        VSTG_CHECK(contains(result.error, expectedError));
    }
} // namespace

// ===========================================================================
// ExprEval — safe expression evaluation (BulletMotion authoring)
// ===========================================================================

VSTG_TEST (PreviewExprEvalArithmetic)
{
    const preview::ExprVariables variables{};
    const struct
    {
        const char *expression;
        float expected;
    } cases[] = {
        {"1 + 2*3", 7.0f},
        {"(1 + 2)*3", 9.0f},
        {"10 % 4", 2.0f},
        {"2^3^2", 512.0f},
        {"-2^2", -4.0f},
        {"2^-1", 0.5f},
        {"-(3 - 5)", 2.0f},
        {"0.5 + .5", 1.0f},
        {"1e2", 100.0f},
        {"1.5e-1", 0.15f},
        {"  7  ", 7.0f},
    };
    for (const auto &item: cases)
    {
        const preview::ExprResult result =
                preview::evaluateExpression(item.expression, variables);
        VSTG_CHECK_TRUE(result.ok);
        if (!result.ok)
        {
            std::printf("expression '%s' failed: %s\n", item.expression, result.error.c_str());
            continue;
        }
        VSTG_CHECK_NEAR(result.value, item.expected, 1.0e-4);
    }
}

VSTG_TEST (PreviewExprEvalVariablesAndFunctions)
{
    preview::ExprVariables variables{};
    variables.t = 2.0f;
    variables.speed = 3.0f;
    variables.angle = 30.0f;
    variables.playerX = 100.0f;
    const auto evaluate = [&](std::string_view expression)
    {
        const preview::ExprResult result =
                preview::evaluateExpression(expression, variables);
        VSTG_CHECK_TRUE(result.ok);
        return result.value;
    };
    // sin/cos use radians, pi is available.
    VSTG_CHECK_NEAR(evaluate("t*speed + sin(pi/2)"), 7.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("cos(0)"), 1.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("max(t, speed)"), 3.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("min(t, speed)"), 2.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("clamp(5, 0, 2)"), 2.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("atan2(0, 1)"), 0.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("abs(-4)"), 4.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("sign(-2)"), -1.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("floor(2.9)"), 2.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("ceil(1.1)"), 2.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("round(2.5)"), 3.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("sqrt(4)"), 2.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("pow(2, 10)"), 1024.0, 1.0e-3);
    VSTG_CHECK_NEAR(evaluate("playerX"), 100.0, 1.0e-4);
    VSTG_CHECK_NEAR(evaluate("angle + 12*sin(t*0.08)"), 30.0 + 12.0 * std::sin(0.16f), 1.0e-3);
    VSTG_CHECK_NEAR(evaluate("pi"), 3.14159265, 1.0e-5);
}

VSTG_TEST (PreviewExprEvalErrors)
{
    preview::ExprVariables variables{};
    variables.t = 0.0f;
    checkExprError("", variables, "empty");
    checkExprError("1/0", variables, "division by zero");
    checkExprError("2 % (t - t)", variables, "division by zero");
    variables.t = 1.0f;
    checkExprError("1/(t-1)", variables, "division by zero");
    checkExprError("nope", variables, "unknown variable");
    checkExprError("foo(1)", variables, "unknown function");
    checkExprError("sin(1, 2)", variables, "expects 1 argument");
    checkExprError("1 +", variables, "unexpected end");
    checkExprError("(1 + 2", variables, "expected ')'");
    checkExprError("1 @ 2", variables, "unexpected character");
    checkExprError("sqrt(-1)", variables, "sqrt");
    checkExprError("log(0)", variables, "log");
    checkExprError("clamp(1, 5, 0)", variables, "clamp");
    variables.speed = 42.0f;
    const preview::ExprResult ok = preview::evaluateExpression("speed * 2", variables);
    VSTG_CHECK_TRUE(ok.ok);
    VSTG_CHECK_NEAR(ok.value, 84.0, 1.0e-4);
}

// ===========================================================================
// StagePreview — full stage simulation scenes
// ===========================================================================

VSTG_TEST (PreviewStageSetStageValidation)
{
    Fixture fixture;
    preview::StagePreview stage;
    std::string error;
    VSTG_CHECK_FALSE(stage.valid());
    VSTG_CHECK_FALSE(stage.setStage(fixture.db, "missing_stage", "", Difficulty::Normal, &error));
    VSTG_CHECK_FALSE(error.empty());
    VSTG_CHECK_FALSE(stage.valid());
    VSTG_CHECK_TRUE(stage.session() == nullptr);
    VSTG_CHECK_EQ(stage.timelineLength(), 0);

    error.clear();
    VSTG_CHECK_TRUE(stage.setStage(fixture.db, "stage_test", "", Difficulty::Hard, &error));
    VSTG_CHECK_TRUE(error.empty());
    VSTG_CHECK_TRUE(stage.valid());
    VSTG_CHECK_TRUE(stage.stage() != nullptr);
    VSTG_CHECK_TRUE(stage.session() != nullptr);
    VSTG_CHECK_TRUE(stage.content() == &fixture.db);
    VSTG_CHECK_EQ(stage.stage()->id, std::string("stage_test"));
    VSTG_CHECK_EQ(stage.tick(), 0);
    VSTG_CHECK_EQ(stage.timelineLength(), 600);
    VSTG_REQUIRE(stage.session() != nullptr);
    VSTG_CHECK_TRUE(stage.session()->config().difficulty == Difficulty::Hard);
    // Missing/empty character falls back to the first player character.
    VSTG_CHECK_EQ(stage.session()->config().characterId, std::string("reimu"));

    VSTG_CHECK_TRUE(
        stage.setStage(fixture.db, "stage_test", "deleted-character", Difficulty::Lunatic, &error));
    VSTG_REQUIRE(stage.session() != nullptr);
    VSTG_CHECK_EQ(stage.session()->config().characterId, std::string("reimu"));
    VSTG_CHECK_TRUE(stage.session()->config().difficulty == Difficulty::Lunatic);

    stage.clear();
    VSTG_CHECK_FALSE(stage.valid());
    VSTG_CHECK_TRUE(stage.stage() == nullptr);
    VSTG_CHECK_TRUE(stage.session() == nullptr);

    // A stage-only project still previews: the runtime supplies the default
    // character when no character document exists at all.
    ContentDatabase bare;
    bare.insert(ContentDatabase::makeDefaultStage("stage_bare"));
    VSTG_CHECK_TRUE(stage.setStage(bare, "stage_bare", "reimu", Difficulty::Easy, &error));
    VSTG_REQUIRE(stage.session() != nullptr);
    VSTG_CHECK_EQ(stage.session()->config().characterId, std::string("reimu"));
}

VSTG_TEST (PreviewStageSeekAdvanceDeterminism)
{
    Fixture fixture;
    preview::StagePreview seekPreview;
    preview::StagePreview advancePreview;
    std::string error;
    VSTG_REQUIRE(seekPreview.setStage(fixture.db, "stage_test", "reimu", Difficulty::Normal, &error));
    VSTG_REQUIRE(advancePreview.setStage(fixture.db, "stage_test", "reimu", Difficulty::Normal, &error));
    VSTG_REQUIRE(seekPreview.session() != nullptr && advancePreview.session() != nullptr);

    seekPreview.seek(150);
    VSTG_CHECK_EQ(seekPreview.tick(), 150);
    const std::uint32_t expected = seekPreview.session()->stateHash();

    // Seeking the same tick again must reproduce the exact same simulation.
    seekPreview.seek(150);
    VSTG_CHECK_EQ(seekPreview.session()->stateHash(), expected);

    // Advancing in two steps must match the seeked state.
    advancePreview.advance(90);
    advancePreview.advance(60);
    VSTG_CHECK_EQ(advancePreview.tick(), 150);
    VSTG_CHECK_EQ(advancePreview.session()->stateHash(), expected);

    // A seek back to an earlier tick and forward again must be deterministic,
    // never accumulating state across seeks.
    seekPreview.seek(30);
    VSTG_CHECK_EQ(seekPreview.tick(), 30);
    seekPreview.seek(150);
    VSTG_CHECK_EQ(seekPreview.session()->stateHash(), expected);

    // Clamping.
    seekPreview.seek(-25);
    VSTG_CHECK_EQ(seekPreview.tick(), 0);
    seekPreview.seek(999999);
    VSTG_CHECK_EQ(seekPreview.tick(), seekPreview.timelineLength());
    advancePreview.restart();
    VSTG_CHECK_EQ(advancePreview.tick(), 0);

    // Scripted preview input must be deterministic too (seek vs advance paths).
    seekPreview.setSimulateInput(true, true);
    seekPreview.seek(120);
    const std::uint32_t scripted = seekPreview.session()->stateHash();
    seekPreview.seek(40);
    seekPreview.seek(120);
    VSTG_CHECK_EQ(seekPreview.session()->stateHash(), scripted);
    advancePreview.setSimulateInput(true, true);
    advancePreview.seek(120);
    VSTG_CHECK_EQ(advancePreview.session()->stateHash(), scripted);
}

VSTG_TEST (PreviewStageStatusAndOverlays)
{
    Fixture fixture;
    preview::StagePreview stage;
    std::string error;
    VSTG_REQUIRE(stage.setStage(fixture.db, "stage_test", "reimu", Difficulty::Normal, &error));
    VSTG_CHECK(contains(stage.statusLine(), "tick 0 / 600"));
    VSTG_CHECK(contains(stage.statusLine(), "bullets 0"));
    VSTG_CHECK(contains(stage.statusLine(), "boss HP"));
    VSTG_CHECK(contains(stage.statusLine(), "no stage preview") == false);

    // Selection is bounds checked and never crashes for invalid indices.
    stage.setSelectedEvent(-5);
    stage.setSelectedEvent(0);
    stage.setSelectedEvent(static_cast<int>(stage.stage()->events.size()) + 10);
    stage.setSelectedEvent(-1);
    stage.setShowEventMarkers(false);
    stage.setShowPlayer(false);
    stage.setSimulateInput(true, false);

    // The boss event must eventually expose HP in the status line.
    stage.seek(300);
    VSTG_CHECK_EQ(stage.tick(), 300);
    VSTG_CHECK(contains(stage.statusLine(), "boss HP"));
    VSTG_CHECK(contains(stage.statusLine(), "%"));

    preview::StagePreview invalid;
    VSTG_CHECK_EQ(invalid.statusLine(), std::string("no stage preview"));
}

VSTG_TEST (PreviewStageDrawSmokeHeadless)
{
    Fixture fixture;
    preview::StagePreview stage;
    std::string error;
    VSTG_REQUIRE(stage.setStage(fixture.db, "stage_test", "reimu", Difficulty::Normal, &error));
    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    preview::PreviewOptions options;
    options.drawHelpers = true;
    options.drawSafeArea = true;

    // Renderer2D draw calls are no-ops outside beginFrame/endFrame, so this
    // exercises the preview's layout/state code without a Vulkan device.
    drawHeadless(stage, renderer, assets, fonts, options);
    stage.setShowPlayer(false);
    stage.seek(40); // dialogue active, no player pass
    drawHeadless(stage, renderer, assets, fonts, options);
    stage.setSelectedEvent(0);
    stage.seek(100);
    drawHeadless(stage, renderer, assets, fonts, options);

    preview::StagePreview invalid;
    drawHeadless(invalid, renderer, assets, fonts, options);
    VSTG_CHECK_TRUE(renderer.drawCalls() == 0); // nothing was actually submitted
}

// ===========================================================================
// ScreenPreview — splash / title / menu scenes
// ===========================================================================

VSTG_TEST (PreviewScreenSetScreenAndElementIndexing)
{
    Fixture fixture;
    preview::ScreenPreview screen;
    std::string error;
    VSTG_CHECK_FALSE(screen.valid());
    VSTG_CHECK_FALSE(screen.setScreen(fixture.db, "missing_screen", &error));
    VSTG_CHECK_FALSE(error.empty());
    VSTG_CHECK_FALSE(screen.valid());

    error.clear();
    VSTG_CHECK_TRUE(screen.setScreen(fixture.db, "splash_test", &error));
    VSTG_CHECK_TRUE(error.empty());
    VSTG_CHECK_TRUE(screen.valid());
    VSTG_REQUIRE(screen.screen() != nullptr);
    VSTG_CHECK_EQ(screen.screen()->id, std::string("splash_test"));
    VSTG_CHECK_TRUE(screen.content() == &fixture.db);
    VSTG_CHECK_EQ(screen.durationTicks(), 180);
    VSTG_CHECK_EQ(screen.tick(), 0);
    VSTG_CHECK(contains(screen.statusLine(), "elements 5"));

    screen.setSelectedElement(1);
    VSTG_CHECK(contains(screen.statusLine(), "selected 'el-label'"));
    screen.setSelectedElement(999);
    VSTG_CHECK(contains(screen.statusLine(), "selected") == false);
    screen.setSelectedElement(-1);
    screen.setHovertElement(2);
    VSTG_CHECK(contains(screen.statusLine(), "hover 'el-button'"));
    screen.setHovertElement(-4);
    VSTG_CHECK(contains(screen.statusLine(), "hover") == false);

    screen.clear();
    VSTG_CHECK_FALSE(screen.valid());
    VSTG_CHECK_TRUE(screen.screen() == nullptr);
    VSTG_CHECK_EQ(screen.statusLine(), std::string("no screen preview"));
}

VSTG_TEST (PreviewScreenTimers)
{
    Fixture fixture;
    preview::ScreenPreview screen;
    std::string error;
    VSTG_REQUIRE(screen.setScreen(fixture.db, "splash_test", &error));
    VSTG_CHECK_EQ(screen.durationTicks(), 180);
    screen.advance(30);
    VSTG_CHECK_EQ(screen.tick(), 30);
    screen.seek(999);
    VSTG_CHECK_EQ(screen.tick(), 180);
    screen.seek(-10);
    VSTG_CHECK_EQ(screen.tick(), 0);
    screen.advance(-5);
    VSTG_CHECK_EQ(screen.tick(), 0);
    screen.advance(200);
    VSTG_CHECK_EQ(screen.tick(), 180);
    screen.restart();
    VSTG_CHECK_EQ(screen.tick(), 0);

    // autoAdvanceTicks == 0 means "wait for input": there is no duration clamp,
    // so the editor playhead can scrub freely.
    VSTG_REQUIRE(screen.setScreen(fixture.db, "title_test", &error));
    VSTG_CHECK_EQ(screen.durationTicks(), 0);
    screen.seek(500);
    VSTG_CHECK_EQ(screen.tick(), 500);
    screen.advance(25);
    VSTG_CHECK_EQ(screen.tick(), 525);
}

VSTG_TEST (PreviewScreenDrawSmokeHeadless)
{
    Fixture fixture;
    preview::ScreenPreview screen;
    std::string error;
    VSTG_REQUIRE(screen.setScreen(fixture.db, "splash_test", &error));
    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    preview::PreviewOptions options;
    options.drawHelpers = true;
    options.drawSafeArea = true;
    options.locale = "zh-CN";
    screen.setSelectedElement(1);
    screen.setHovertElement(2);
    screen.advance(20);
    drawHeadless(screen, renderer, assets, fonts, options);
    // drawGameWorld backdrop path (no simulation, startup stage background).
    VSTG_REQUIRE(screen.setScreen(fixture.db, "title_test", &error));
    drawHeadless(screen, renderer, assets, fonts, options);
    preview::ScreenPreview invalid;
    drawHeadless(invalid, renderer, assets, fonts, options);
    VSTG_CHECK_TRUE(renderer.drawCalls() == 0);
}

// ===========================================================================
// StoryPreview — dialogue box, typewriter, choices, endings
// ===========================================================================

VSTG_TEST (PreviewStorySetStoryValidation)
{
    Fixture fixture;
    preview::StoryPreview story;
    std::string error;
    VSTG_CHECK_FALSE(story.valid());
    VSTG_CHECK_FALSE(story.setStory(fixture.db, "missing_story", "", &error));
    VSTG_CHECK_FALSE(error.empty());
    VSTG_CHECK_FALSE(story.valid());
    VSTG_CHECK_FALSE(story.setStory(fixture.db, "story_test", "missing_scene", &error));
    VSTG_CHECK_FALSE(error.empty());

    error.clear();
    VSTG_CHECK_TRUE(story.setStory(fixture.db, "story_test", "", &error));
    VSTG_CHECK_TRUE(error.empty());
    VSTG_CHECK_TRUE(story.valid());
    VSTG_REQUIRE(story.story() != nullptr && story.scene() != nullptr);
    VSTG_CHECK_EQ(story.story()->id, std::string("story_test"));
    VSTG_CHECK_EQ(story.scene()->id, std::string("scene_a")); // start scene fallback
    VSTG_CHECK_EQ(story.lineCount(), 4);
    VSTG_CHECK_EQ(story.lineIndex(), 0);
    VSTG_CHECK_EQ(story.tick(), 0);
    VSTG_CHECK(contains(story.statusLine(), "line 1/4"));

    story.setLineIndex(2);
    VSTG_CHECK_EQ(story.lineIndex(), 2);
    story.setLineIndex(-5);
    VSTG_CHECK_EQ(story.lineIndex(), 0);
    story.setLineIndex(999);
    VSTG_CHECK_EQ(story.lineIndex(), 3);
    story.restart();
    VSTG_CHECK_EQ(story.lineIndex(), 0);
    VSTG_CHECK_EQ(story.tick(), 0);

    VSTG_CHECK_FALSE(story.setEnding(fixture.db, "story_test", "missing_ending", &error));
    VSTG_CHECK_FALSE(error.empty());
    VSTG_CHECK_TRUE(story.setEnding(fixture.db, "story_test", "ending_good", &error));
    VSTG_CHECK_TRUE(story.valid());
    VSTG_CHECK(contains(story.statusLine(), "ending 'ending_good'"));
    VSTG_CHECK(contains(story.statusLine(), "true ending"));

    // Switching back to a scene leaves the ending card mode.
    VSTG_CHECK_TRUE(story.setStory(fixture.db, "story_test", "scene_b", &error));
    VSTG_CHECK(contains(story.statusLine(), "story 'story_test/scene_b'"));
    VSTG_CHECK_EQ(story.lineCount(), 1);
    story.clear();
    VSTG_CHECK_FALSE(story.valid());
    VSTG_CHECK_EQ(story.statusLine(), std::string("no story preview"));
}

VSTG_TEST (PreviewStoryTypewriterAndLineNavigation)
{
    Fixture fixture;
    preview::StoryPreview story;
    std::string error;
    VSTG_REQUIRE(story.setStory(fixture.db, "story_test", "scene_a", &error));
    // Line 0: "Hello world!" (12 code points), autoAdvanceTicks = 0.
    VSTG_CHECK(contains(story.statusLine(), "line 1/4"));
    VSTG_CHECK(contains(story.statusLine(), "reveal 0/12"));
    story.advance(3);
    VSTG_CHECK_EQ(story.tick(), 3);
    VSTG_CHECK(contains(story.statusLine(), "reveal 6/12"));
    story.advance(20);
    VSTG_CHECK(contains(story.statusLine(), "reveal 12/12"));
    VSTG_CHECK_EQ(story.lineIndex(), 0); // no auto advance for this node

    // Line 1: "Then let us begin." (18 code points), autoAdvanceTicks = 10.
    story.setLineIndex(1);
    VSTG_CHECK(contains(story.statusLine(), "line 2/4"));
    VSTG_CHECK(contains(story.statusLine(), "reveal 0/18"));
    story.advance(5);
    VSTG_CHECK_EQ(story.lineIndex(), 1);
    VSTG_CHECK(contains(story.statusLine(), "reveal 10/18"));
    story.advance(5);
    VSTG_CHECK_EQ(story.lineIndex(), 2); // typed long enough -> auto advance
    VSTG_CHECK(contains(story.statusLine(), "line 3/4"));

    story.setLineIndex(0);
    VSTG_CHECK_EQ(story.lineIndex(), 0);
    VSTG_CHECK(contains(story.statusLine(), "reveal 0/12"));
    // seek moves the typewriter clock without changing the selected line.
    const int lineStart = story.tick();
    story.seek(lineStart + 2);
    VSTG_CHECK(contains(story.statusLine(), "reveal 4/12"));
    story.seek(lineStart);
    VSTG_CHECK(contains(story.statusLine(), "reveal 0/12"));
    // Seeking before the selected line started only hides the text (no crash).
    story.seek(0);
    VSTG_CHECK(contains(story.statusLine(), "reveal 0/12"));
}

VSTG_TEST (PreviewStoryChoices)
{
    Fixture fixture;
    preview::StoryPreview story;
    std::string error;
    VSTG_REQUIRE(story.setStory(fixture.db, "story_test", "scene_a", &error));
    VSTG_CHECK_EQ(story.choiceCount(), 0); // line node
    VSTG_CHECK_EQ(story.choiceText(0, "en"), std::string{});
    story.setLineIndex(2);
    VSTG_CHECK_EQ(story.choiceCount(), 2);
    VSTG_CHECK_EQ(story.choiceText(0, "en"), std::string("Accept the challenge"));
    VSTG_CHECK_EQ(story.choiceText(1, "en"), std::string("Walk away"));
    VSTG_CHECK_EQ(story.choiceText(0, "zh-CN"), std::string("接受挑战"));
    VSTG_CHECK_EQ(story.choiceText(1, "zh-CN"), std::string("转身离开"));
    // Missing locales fall back to English in LocalizedText::resolve().
    VSTG_CHECK_EQ(story.choiceText(1, "ja"), std::string("Walk away"));
    VSTG_CHECK_EQ(story.choiceText(5, "en"), std::string{});
    VSTG_CHECK_EQ(story.choiceText(-1, "en"), std::string{});
    // UTF-8 helpers used by the typewriter agree on the CJK text length.
    const std::string cjk = story.choiceText(0, "zh-CN");
    VSTG_CHECK_EQ(core::codepointCount(cjk), static_cast<std::size_t>(4));
    VSTG_CHECK_TRUE(core::isValid(cjk));
}

VSTG_TEST (PreviewStoryDrawSmokeHeadless)
{
    Fixture fixture;
    preview::StoryPreview story;
    std::string error;
    VSTG_REQUIRE(story.setStory(fixture.db, "story_test", "scene_a", &error));
    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    preview::PreviewOptions options;
    options.drawHelpers = true;
    options.drawSafeArea = true;
    options.locale = "en";
    story.advance(8);
    drawHeadless(story, renderer, assets, fonts, options); // portrait + dialogue box
    options.locale = "zh-CN";
    story.advance(30);
    drawHeadless(story, renderer, assets, fonts, options); // CJK text path
    story.setLineIndex(2);
    drawHeadless(story, renderer, assets, fonts, options); // choice list
    VSTG_REQUIRE(story.setEnding(fixture.db, "story_test", "ending_good", &error));
    drawHeadless(story, renderer, assets, fonts, options); // ending card
    preview::StoryPreview invalid;
    drawHeadless(invalid, renderer, assets, fonts, options);
    VSTG_CHECK_TRUE(renderer.drawCalls() == 0);
}

// ===========================================================================
// BulletPreview — pattern / shape / motion / laser / spell card sandbox
// ===========================================================================

VSTG_TEST (PreviewBulletPatternSimulation)
{
    Fixture fixture;
    preview::BulletPreview preview;
    std::string error;
    VSTG_CHECK_FALSE(preview.valid());
    VSTG_CHECK_FALSE(preview.setPattern(fixture.db, "missing_pattern", &error));
    VSTG_CHECK_FALSE(error.empty());
    VSTG_CHECK_FALSE(preview.valid());
    VSTG_CHECK_EQ(preview.statusLine(), std::string("no bullet preview"));

    error.clear();
    VSTG_CHECK_TRUE(preview.setPattern(fixture.db, "pattern_sim", &error));
    VSTG_CHECK_TRUE(preview.valid());
    VSTG_CHECK_TRUE(preview.content() == &fixture.db);
    VSTG_CHECK_EQ(preview.tick(), 0);
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(0));
    VSTG_CHECK(contains(preview.statusLine(), "pattern 'pattern_sim'"));
    VSTG_CHECK(contains(preview.statusLine(), "tick 0"));

    preview.advance(1);
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(4));
    preview.advance(6);
    VSTG_CHECK_EQ(preview.tick(), 7);
    VSTG_CHECK(preview.bulletCount() > static_cast<std::size_t>(4));

    preview.seek(0);
    VSTG_CHECK_EQ(preview.tick(), 0);
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(0));

    preview.restart();
    preview.advance(13);
    const std::size_t advanced = preview.bulletCount();
    preview.restart();
    preview.seek(13);
    VSTG_CHECK_EQ(preview.tick(), 13);
    VSTG_CHECK_EQ(preview.bulletCount(), advanced);
    preview.seek(5);
    VSTG_CHECK_EQ(preview.tick(), 5);
    VSTG_CHECK(preview.bulletCount() <= advanced);

    // Target / position / helper toggles are safe and deterministic.
    preview.setSourcePosition(Vec2f{200.0f, 120.0f});
    preview.setTargetPosition(Vec2f{700.0f, 640.0f});
    preview.setTargetEnabled(false);
    preview.setShowGrid(false);
    preview.setShowTrails(true);
    preview.restart();
    preview.advance(9);
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(8));
}

VSTG_TEST (PreviewBulletDocumentSetters)
{
    Fixture fixture;
    preview::BulletPreview preview;
    std::string error;

    BulletShape shape = ContentDatabase::makeDefaultShape("shape_doc");
    shape.kind = ShapeKind::Star;
    preview.setShapeDocument(shape);
    VSTG_CHECK_TRUE(preview.valid());
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(1));
    VSTG_CHECK(contains(preview.statusLine(), "shape 'shape_doc'"));

    // A failed id-based setter keeps the working document-based preview.
    VSTG_CHECK_FALSE(preview.setShape(fixture.db, "missing_shape", &error));
    VSTG_CHECK(contains(error, "shape"));
    VSTG_CHECK_TRUE(preview.valid());
    VSTG_CHECK(contains(preview.statusLine(), "shape_doc"));

    BulletMotion motion = ContentDatabase::makeDefaultMotion("motion_doc");
    preview.setMotionDocument(motion);
    VSTG_CHECK_TRUE(preview.valid());
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(9));
    VSTG_CHECK(contains(preview.statusLine(), "motion 'motion_doc'"));
    preview.advance(10);
    VSTG_CHECK_EQ(preview.tick(), 10);
    preview.seek(4);
    VSTG_CHECK_EQ(preview.tick(), 4);

    LaserSpec laser = ContentDatabase::makeDefaultLaser("laser_doc");
    laser.warmupTicks = 10;
    laser.activeTicks = 30;
    laser.cooldownTicks = 10;
    preview.setLaserDocument(laser);
    VSTG_CHECK_TRUE(preview.valid());
    VSTG_CHECK(contains(preview.statusLine(), "laser 'laser_doc'"));
    VSTG_CHECK(contains(preview.statusLine(), "phase warmup"));
    preview.advance(12);
    VSTG_CHECK(contains(preview.statusLine(), "phase active"));
    preview.advance(30);
    VSTG_CHECK(contains(preview.statusLine(), "phase cooldown"));

    SpellCard spell = ContentDatabase::makeDefaultSpellCard("spell_doc");
    preview.setSpellCardDocument(spell);
    VSTG_CHECK_TRUE(preview.valid());
    VSTG_CHECK(contains(preview.statusLine(), "spellcard 'spell_doc'"));
    preview.advance(3);
    VSTG_CHECK_EQ(preview.tick(), 3);

    VSTG_CHECK_FALSE(preview.setPattern(fixture.db, "missing_pattern", &error));
    VSTG_CHECK_FALSE(preview.setMotion(fixture.db, "missing_motion", &error));
    VSTG_CHECK_FALSE(preview.setLaser(fixture.db, "missing_laser", &error));
    VSTG_CHECK_FALSE(preview.setSpellCard(fixture.db, "missing_spell", &error));
    VSTG_CHECK(contains(error, "spell card"));
    preview.clear();
    VSTG_CHECK_FALSE(preview.valid());
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(0));
    VSTG_CHECK_EQ(preview.statusLine(), std::string("no bullet preview"));
}

VSTG_TEST (PreviewBulletIdBasedModes)
{
    Fixture fixture;
    preview::BulletPreview preview;
    std::string error;
    VSTG_REQUIRE(preview.setShape(fixture.db, "shape_test", &error));
    VSTG_CHECK_TRUE(preview.valid());
    VSTG_CHECK(contains(preview.statusLine(), "shape 'shape_test'"));
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(1));

    VSTG_REQUIRE(preview.setMotion(fixture.db, "motion_test", &error));
    VSTG_CHECK(contains(preview.statusLine(), "motion 'motion_test'"));
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(9));

    VSTG_REQUIRE(preview.setLaser(fixture.db, "laser_test", &error));
    VSTG_CHECK_EQ(preview.tick(), 0);
    VSTG_CHECK(contains(preview.statusLine(), "phase warmup"));
    preview.advance(10);
    VSTG_CHECK(contains(preview.statusLine(), "phase active"));

    VSTG_REQUIRE(preview.setSpellCard(fixture.db, "spell_test", &error));
    VSTG_CHECK(contains(preview.statusLine(), "spellcard 'spell_test'"));
    VSTG_CHECK(contains(preview.statusLine(), "effect combined"));
    preview.advance(5);
    VSTG_CHECK(preview.bulletCount() > static_cast<std::size_t>(0));
    preview.seek(1);
    VSTG_CHECK_EQ(preview.tick(), 1);
    VSTG_CHECK(preview.bulletCount() > static_cast<std::size_t>(0));
}

VSTG_TEST (PreviewBulletDrawSmokeHeadless)
{
    Fixture fixture;
    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    preview::PreviewOptions options;
    options.drawHelpers = true;
    options.drawSafeArea = true;
    options.locale = "zh-CN";
    std::string error;

    preview::BulletPreview preview;
    drawHeadless(preview, renderer, assets, fonts, options); // empty state

    VSTG_REQUIRE(preview.setPattern(fixture.db, "pattern_sim", &error));
    preview.advance(8);
    preview.setShowTrails(true);
    drawHeadless(preview, renderer, assets, fonts, options);

    VSTG_REQUIRE(preview.setShape(fixture.db, "shape_test", &error));
    drawHeadless(preview, renderer, assets, fonts, options);

    VSTG_REQUIRE(preview.setMotion(fixture.db, "motion_test", &error));
    preview.advance(30);
    drawHeadless(preview, renderer, assets, fonts, options);

    VSTG_REQUIRE(preview.setLaser(fixture.db, "laser_test", &error));
    preview.advance(20);
    drawHeadless(preview, renderer, assets, fonts, options);

    VSTG_REQUIRE(preview.setSpellCard(fixture.db, "spell_test", &error));
    preview.advance(10);
    drawHeadless(preview, renderer, assets, fonts, options);

    VSTG_CHECK_TRUE(renderer.drawCalls() == 0);
}

// ===========================================================================
// Font stack integration — CJK text must go through GameFont/FontLibrary
// ===========================================================================

VSTG_TEST (PreviewTextUsesGameFontWhenAvailable)
{
    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    const std::filesystem::path fontFile = findSystemFont(fonts, 32);
    if (fontFile.empty())
    {
        std::printf("    (skipped: no loadable system TTF/OTF found)\n");
        return;
    }
    Fixture fixture;
    FontSpec systemFont;
    systemFont.id = "sys_font";
    systemFont.name = LocalizedText{"System Font"};
    systemFont.file = fontFile.string();
    fixture.db.insert(systemFont);

    // Screen label with CJK text in the font document.
    ScreenSpec screen;
    screen.id = "screen_font";
    screen.kind = ScreenKind::Title;
    UiElement label;
    label.id = "el-cjk";
    label.kind = UiElementKind::Label;
    label.text = LocalizedText{"Menu"};
    label.text.set("zh-CN", "\u4e3b\u83dc\u5355");
    label.rect = Rect{200.0f, 300.0f, 560.0f, 60.0f};
    label.fontId = "sys_font";
    label.fontSize = 32.0f;
    screen.elements.push_back(label);
    fixture.db.insert(screen);

    preview::PreviewOptions options;
    options.locale = "zh-CN";
    preview::ScreenPreview screenPreview;
    std::string error;
    VSTG_REQUIRE(screenPreview.setScreen(fixture.db, "screen_font", &error));
    drawHeadless(screenPreview, renderer, assets, fonts, options);
    // The preview resolved the font document and loaded its file at the
    // element's pixel size (proves text is not silently falling back).
    VSTG_CHECK_TRUE(fonts.find(fontFile, 32) != nullptr);

    // Story dialogue with CJK text must use the same font stack.
    Story story;
    story.id = "story_font";
    story.startScene = "scene_font";
    StoryScene scene;
    scene.id = "scene_font";
    StoryNode line;
    line.kind = StoryNodeKind::Line;
    line.text = LocalizedText{"Dialogue"};
    line.text.set("zh-CN", "\u4f60\u597d\uff0c\u4e16\u754c\uff01");
    line.fontId = "sys_font";
    scene.nodes.push_back(line);
    story.scenes.push_back(scene);
    fixture.db.insert(story);
    preview::StoryPreview storyPreview;
    VSTG_REQUIRE(storyPreview.setStory(fixture.db, "story_font", "", &error));
    storyPreview.advance(3);
    drawHeadless(storyPreview, renderer, assets, fonts, options);
    VSTG_CHECK_TRUE(fonts.find(fontFile, 22) != nullptr);
    VSTG_CHECK(contains(storyPreview.statusLine(), "reveal 6/6"));
}

// ===========================================================================
// Upgrade round — game screen layouts + canvas picking
// ===========================================================================

namespace
{
    struct LayoutPresetExpectation
    {
        const char *preset;
        int canvasWidth;
        int canvasHeight;
        float playfieldX;
        float playfieldY;
        float playfieldW;
        float playfieldH;
        bool sidebarVisible;
        float sidebarX;
        float sidebarY;
        float sidebarW;
        float sidebarH;
    };

    [[nodiscard]] data::GameScreenLayout makePreset(const char *presetId)
    {
        data::GameScreenLayout layout{};
        data::applyScreenLayoutPreset(layout, presetId);
        return layout;
    }

    [[nodiscard]] std::vector<LayoutPresetExpectation> presetExpectations()
    {
        return {
            {"full_canvas", 960, 720, 0.0f, 0.0f, 960.0f, 720.0f, false, 960.0f, 0.0f, 320.0f, 720.0f},
            {
                "touhou_classic", 1280, 720, 0.0f, 0.0f, 960.0f, 720.0f, true, 960.0f, 0.0f, 320.0f,
                720.0f
            },
            {"touhou_wide", 1440, 720, 0.0f, 0.0f, 960.0f, 720.0f, true, 960.0f, 0.0f, 480.0f, 720.0f},
            {"pc98_classic", 960, 860, 0.0f, 0.0f, 960.0f, 720.0f, true, 0.0f, 720.0f, 960.0f, 140.0f},
        };
    }

    [[nodiscard]] float stageMarkerX(const Rect &playfield, int tick, int length)
    {
        const float position =
                vstg::clamp(static_cast<float>(tick) / static_cast<float>(std::max(1, length)), 0.0f, 1.0f);
        return playfield.x + position * playfield.w;
    }
} // namespace

VSTG_TEST (PreviewStageLayoutPresets)
{
    Fixture fixture;
    preview::StagePreview stage;
    std::string error;

    // Defaults keep the pre-layout behaviour.
    preview::StagePreview unset;
    const data::ScreenLayoutMetrics defaults = unset.layoutMetrics();
    VSTG_CHECK_EQ(defaults.canvasWidth, 960);
    VSTG_CHECK_EQ(defaults.canvasHeight, 720);
    VSTG_CHECK_NEAR(defaults.playfield.x, 0.0, 1.0e-4);
    VSTG_CHECK_NEAR(defaults.playfield.w, 960.0, 1.0e-4);
    VSTG_CHECK_FALSE(defaults.sidebarVisible);

    // The default game config authored by the content layer uses touhou_classic.
    const data::GameConfig config = data::ContentDatabase::makeDefaultGameConfig("default");
    VSTG_CHECK_EQ(config.layout.preset, std::string("touhou_classic"));

    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    preview::PreviewOptions options;
    options.drawHelpers = true;
    options.drawSafeArea = true;

    for (const LayoutPresetExpectation &expected: presetExpectations())
    {
        data::GameScreenLayout layout = makePreset(expected.preset);
        // setLayout before setStage must survive the document (re)load.
        stage.setLayout(layout);
        VSTG_REQUIRE(stage.setStage(fixture.db, "stage_test", "reimu", Difficulty::Normal, &error));
        // Do not load a new layout after: assert the earlier one is kept.
        const data::ScreenLayoutMetrics metrics = stage.layoutMetrics();
        VSTG_CHECK_EQ(metrics.canvasWidth, expected.canvasWidth);
        VSTG_CHECK_EQ(metrics.canvasHeight, expected.canvasHeight);
        VSTG_CHECK_NEAR(metrics.playfield.x, expected.playfieldX, 1.0e-4);
        VSTG_CHECK_NEAR(metrics.playfield.y, expected.playfieldY, 1.0e-4);
        VSTG_CHECK_NEAR(metrics.playfield.w, expected.playfieldW, 1.0e-4);
        VSTG_CHECK_NEAR(metrics.playfield.h, expected.playfieldH, 1.0e-4);
        VSTG_CHECK_EQ(metrics.sidebarVisible, expected.sidebarVisible);
        VSTG_CHECK_NEAR(metrics.sidebar.x, expected.sidebarX, 1.0e-4);
        VSTG_CHECK_NEAR(metrics.sidebar.y, expected.sidebarY, 1.0e-4);
        VSTG_CHECK_NEAR(metrics.sidebar.w, expected.sidebarW, 1.0e-4);
        VSTG_CHECK_NEAR(metrics.sidebar.h, expected.sidebarH, 1.0e-4);
        VSTG_CHECK(contains(stage.statusLine(), std::string("layout ") + expected.preset));
        VSTG_CHECK(contains(stage.statusLine(), "warning") == false);
        stage.seek(120);
        drawHeadless(stage, renderer, assets, fonts, options);
    }

    // Preset switching changes the draw metrics immediately.
    stage.setLayout(makePreset("full_canvas"));
    VSTG_CHECK_EQ(stage.layoutMetrics().canvasWidth, 960);
    stage.setLayout(makePreset("touhou_classic"));
    VSTG_CHECK_EQ(stage.layoutMetrics().canvasWidth, 1280);
    stage.setLayout(makePreset("touhou_wide"));
    VSTG_CHECK_EQ(stage.layoutMetrics().canvasHeight, 720);
    VSTG_CHECK_EQ(stage.layoutMetrics().canvasWidth, 1440);
    stage.setLayout(makePreset("pc98_classic"));
    VSTG_CHECK_EQ(stage.layoutMetrics().canvasHeight, 860);
    VSTG_CHECK_NEAR(stage.layoutMetrics().sidebar.y, 720.0, 1.0e-4);
    VSTG_CHECK_TRUE(renderer.drawCalls() == 0);
}

VSTG_TEST (PreviewStageLayoutSidebarHudAndBorder)
{
    Fixture fixture;
    preview::StagePreview stage;
    std::string error;
    VSTG_REQUIRE(stage.setStage(fixture.db, "stage_test", "reimu", Difficulty::Lunatic, &error));

    // A sidebar HUD overlay screen authored in canvas coordinates.
    data::ScreenSpec overlay;
    overlay.id = "hud_overlay";
    overlay.kind = data::ScreenKind::Hud;
    data::UiElement label;
    label.id = "overlay-label";
    label.kind = data::UiElementKind::Label;
    label.text = data::LocalizedText{"HUD OVERLAY"};
    label.rect = Rect{980.0f, 20.0f, 280.0f, 32.0f};
    overlay.elements.push_back(label);
    VSTG_REQUIRE(fixture.db.insert(overlay));

    data::GameScreenLayout layout = makePreset("touhou_classic");
    layout.sidebarTitle = data::LocalizedText{"STATS"};
    layout.sidebarTexture = "missing_sidebar_texture";
    layout.hudOverlayScreen = "hud_overlay";
    layout.drawSidebarHud = true;
    layout.showFrameBorder = true;
    stage.setLayout(layout);
    VSTG_CHECK_EQ(stage.layoutMetrics().canvasWidth, 1280);

    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    preview::PreviewOptions options;
    options.drawHelpers = true;
    options.drawSafeArea = true;
    for (const char *locale: {"en", "zh-CN", "zh-TW", "ja", "ko"})
    {
        options.locale = locale;
        stage.seek(100);
        drawHeadless(stage, renderer, assets, fonts, options);
    }
    // Unknown overlay screen id and disabled HUD are safe no-ops.
    layout.hudOverlayScreen = "missing_overlay";
    layout.drawSidebarHud = false;
    stage.setLayout(layout);
    drawHeadless(stage, renderer, assets, fonts, options);
    VSTG_CHECK_TRUE(renderer.drawCalls() == 0);
}

VSTG_TEST (PreviewStagePickEventAt)
{
    Fixture fixture;
    preview::StagePreview stage;
    std::string error;
    VSTG_REQUIRE(stage.setStage(fixture.db, "stage_test", "reimu", Difficulty::Normal, &error));
    const data::ScreenLayoutMetrics metrics = stage.layoutMetrics();
    const Rect playfield = metrics.playfield;
    const int length = stage.timelineLength();
    VSTG_REQUIRE(stage.stage() != nullptr);
    const std::vector<data::StageEvent> &events = stage.stage()->events;
    VSTG_REQUIRE(events.size() == 4);

    // Hits on the rendered marker strip.
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        const float x = stageMarkerX(playfield, events[i].tick, length);
        VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{x, playfield.y + 5.0f}), static_cast<int>(i));
    }
    // ~8 px tolerance around a marker.
    const float firstX = stageMarkerX(playfield, events[0].tick, length);
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{firstX + 6.0f, playfield.y + 4.0f}), 0);
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{firstX + 14.0f, playfield.y + 4.0f}), -1);
    // Outside the marker strip band there is nothing to pick (nothing selected).
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{firstX, playfield.y + 80.0f}), -1);
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{-40.0f, -40.0f}), -1);

    // The selected event renders a full-height tick line; it is pickable.
    stage.setSelectedEvent(2);
    const float selectedX = stageMarkerX(playfield, events[2].tick, length);
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{selectedX, playfield.bottom() - 8.0f}), 2);
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{selectedX + 20.0f, playfield.bottom() - 8.0f}), -1);
    stage.setSelectedEvent(-1);

    // Markers can be disabled for clean previews; picking follows the render.
    stage.setShowEventMarkers(false);
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{firstX, playfield.y + 4.0f}), -1);
    stage.setShowEventMarkers(true);
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{firstX, playfield.y + 4.0f}), 0);

    // Picks use the layout playfield offset, not the authored 0,0 space.
    data::GameScreenLayout custom{};
    custom.preset = "custom";
    custom.playfield = data::ScreenLayoutRect{100, 50, 960, 720};
    custom.sidebarVisible = true;
    custom.sidebar = data::ScreenLayoutRect{1060, 50, 320, 720};
    stage.setLayout(custom);
    const data::ScreenLayoutMetrics offsetMetrics = stage.layoutMetrics();
    VSTG_CHECK_EQ(offsetMetrics.canvasWidth, 1380);
    VSTG_CHECK_EQ(offsetMetrics.canvasHeight, 770);
    const float offsetX = stageMarkerX(offsetMetrics.playfield, events[0].tick, length);
    VSTG_CHECK_NEAR(offsetX, 100.0 + 48.0, 1.0e-4);
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{offsetX, 55.0f}), 0);
    VSTG_CHECK_EQ(stage.pickEventAt(Vec2f{offsetX - 100.0f, 55.0f}), -1);

    preview::StagePreview invalid;
    VSTG_CHECK_EQ(invalid.pickEventAt(Vec2f{480.0f, 10.0f}), -1);
}

VSTG_TEST (PreviewStageLayoutSizeMismatch)
{
    Fixture fixture;
    preview::StagePreview stage;
    std::string error;
    VSTG_REQUIRE(stage.setStage(fixture.db, "stage_test", "reimu", Difficulty::Normal, &error));
    data::GameScreenLayout large{};
    large.preset = "custom";
    large.playfield = data::ScreenLayoutRect{0, 0, 1280, 720};
    stage.setLayout(large);
    const data::ScreenLayoutMetrics metrics = stage.layoutMetrics();
    VSTG_CHECK_EQ(metrics.canvasWidth, 1280);
    VSTG_CHECK_EQ(metrics.canvasHeight, 720);
    VSTG_CHECK(contains(stage.statusLine(), "layout custom"));
    VSTG_CHECK(contains(stage.statusLine(), "warning"));
    VSTG_CHECK(contains(stage.statusLine(), "playfield 1280x720"));

    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    preview::PreviewOptions options;
    options.drawHelpers = true;
    stage.seek(200);
    drawHeadless(stage, renderer, assets, fonts, options);
    VSTG_CHECK_TRUE(renderer.drawCalls() == 0);
}

VSTG_TEST (PreviewScreenLayoutAndPicking)
{
    Fixture fixture;
    preview::ScreenPreview screen;
    std::string error;
    VSTG_REQUIRE(screen.setScreen(fixture.db, "splash_test", &error));

    // Element order in the fixture: 0 panel(z-10), 1 label(z10), 2 button(z20),
    // 3 image(z5), 4 bar(z30).
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{480.0f, 400.0f}), 2); // button
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{480.0f, 240.0f}), 1); // label
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{760.0f, 160.0f}), 3); // image over panel
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{480.0f, 460.0f}), 4); // bar
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{10.0f, 10.0f}), -1);
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{-20.0f, -20.0f}), -1);

    // Hidden elements are not pickable (the panel underneath wins).
    data::ScreenSpec *splash = fixture.db.findScreen("splash_test");
    VSTG_REQUIRE(splash != nullptr);
    splash->elements[2].visible = false;
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{480.0f, 400.0f}), 0);
    splash->elements[2].visible = true;

    // Rotation-aware hit testing: a 90 degree rotated wide rect.
    data::ScreenSpec rotated;
    rotated.id = "rotated_screen";
    rotated.kind = data::ScreenKind::Custom;
    data::UiElement wide;
    wide.id = "rotated";
    wide.kind = data::UiElementKind::Panel;
    wide.rect = Rect{400.0f, 300.0f, 200.0f, 50.0f};
    wide.rotation = 90.0f;
    rotated.elements.push_back(wide);
    VSTG_REQUIRE(fixture.db.insert(rotated));
    VSTG_REQUIRE(screen.setScreen(fixture.db, "rotated_screen", &error));
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{500.0f, 325.0f}), 0); // center
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{500.0f, 400.0f}), 0); // rotated extent
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{410.0f, 320.0f}), -1); // AABB corner only
    VSTG_CHECK_EQ(screen.pickElementAt(Vec2f{650.0f, 325.0f}), -1);

    // Layouts: canvas metrics, persistence across setScreen, and drawGameWorld
    // backdrop inside the playfield only (exercised headlessly).
    preview::ScreenPreview layoutScreen;
    layoutScreen.setLayout(makePreset("touhou_classic"));
    VSTG_CHECK_EQ(layoutScreen.layoutMetrics().canvasWidth, 1280);
    VSTG_CHECK_EQ(layoutScreen.layoutMetrics().canvasHeight, 720);
    VSTG_REQUIRE(layoutScreen.setScreen(fixture.db, "title_test", &error));
    // clear() inside setScreen keeps the canvas-level layout setting.
    VSTG_CHECK_EQ(layoutScreen.layoutMetrics().canvasWidth, 1280);
    VSTG_CHECK_NEAR(layoutScreen.layoutMetrics().playfield.w, 960.0, 1.0e-4);

    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    preview::PreviewOptions options;
    options.drawHelpers = true;
    options.drawSafeArea = true;
    VSTG_REQUIRE(layoutScreen.setScreen(fixture.db, "splash_test", &error));
    layoutScreen.advance(40);
    drawHeadless(layoutScreen, renderer, assets, fonts, options);
    for (const LayoutPresetExpectation &expected: presetExpectations())
    {
        layoutScreen.setLayout(makePreset(expected.preset));
        VSTG_CHECK_EQ(layoutScreen.layoutMetrics().canvasWidth, expected.canvasWidth);
        drawHeadless(layoutScreen, renderer, assets, fonts, options);
    }
    // drawGameWorld screen renders its backdrop inside layout.playfield.
    preview::ScreenPreview worldScreen;
    worldScreen.setLayout(makePreset("touhou_wide"));
    VSTG_REQUIRE(worldScreen.setScreen(fixture.db, "title_test", &error));
    drawHeadless(worldScreen, renderer, assets, fonts, options);
    VSTG_CHECK_EQ(worldScreen.layoutMetrics().canvasWidth, 1440);

    preview::ScreenPreview invalid;
    VSTG_CHECK_EQ(invalid.pickElementAt(Vec2f{480.0f, 300.0f}), -1);
    VSTG_CHECK_TRUE(renderer.drawCalls() == 0);
}

VSTG_TEST (PreviewStoryPickNodeAt)
{
    Fixture fixture;
    preview::StoryPreview story;
    std::string error;
    VSTG_REQUIRE(story.setStory(fixture.db, "story_test", "scene_a", &error));
    gfx::Renderer2D renderer;
    gfx::AssetManager assets;
    gfx::FontLibrary fonts(renderer);
    preview::PreviewOptions options;
    options.drawHelpers = true;
    drawHeadless(story, renderer, assets, fonts, options); // establish canvas

    // Dialogue box hit -> current node index; empty space -> -1.
    VSTG_CHECK_EQ(story.lineIndex(), 0);
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{480.0f, 560.0f}), 0);
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{10.0f, 10.0f}), -1);
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{480.0f, 300.0f}), -1);

    // Choice rows -> the choice node index; the gap between rows hits nothing.
    story.setLineIndex(2);
    VSTG_CHECK_EQ(story.choiceCount(), 2);
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{480.0f, 560.0f}), 2); // dialogue box
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{480.0f, 400.0f}), 2); // first choice row
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{480.0f, 452.0f}), 2); // second choice row
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{480.0f, 436.0f}), -1); // gap between rows

    // An `ending` typed node renders the ending card; the card maps to that
    // node index.
    story.setLineIndex(3);
    drawHeadless(story, renderer, assets, fonts, options);
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{480.0f, 600.0f}), 3);
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{10.0f, 10.0f}), -1);

    // Explicit setEnding preview: the card maps to the ending scene's node.
    VSTG_REQUIRE(story.setEnding(fixture.db, "story_test", "ending_good", &error));
    drawHeadless(story, renderer, assets, fonts, options);
    VSTG_CHECK_EQ(story.lineCount(), 1);
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{480.0f, 600.0f}), 0);
    VSTG_CHECK_EQ(story.pickNodeAt(Vec2f{10.0f, 10.0f}), -1);

    preview::StoryPreview invalid;
    VSTG_CHECK_EQ(invalid.pickNodeAt(Vec2f{480.0f, 500.0f}), -1);
    VSTG_CHECK_TRUE(renderer.drawCalls() == 0);
}

#include "TestFramework.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "TestUtils.hpp"
#include "vstg/data/ContentDatabase.hpp"

using namespace vstg;
using namespace vstg::data;

namespace
{
    // ---------------------------------------------------------------------------
    // Small helpers
    // ---------------------------------------------------------------------------

    void expectNear(float actual, float expected) { VSTG_CHECK_NEAR(actual, expected, 1.0e-4); }

    void expectLayoutRect(const ScreenLayoutRect &rect, int x, int y, int width, int height)
    {
        VSTG_CHECK_EQ(rect.x, x);
        VSTG_CHECK_EQ(rect.y, y);
        VSTG_CHECK_EQ(rect.width, width);
        VSTG_CHECK_EQ(rect.height, height);
    }

    void expectLayoutRect(const Rect &rect, float x, float y, float width, float height)
    {
        expectNear(rect.x, x);
        expectNear(rect.y, y);
        expectNear(rect.w, width);
        expectNear(rect.h, height);
    }

    std::string readFileText(const std::filesystem::path &path)
    {
        std::ifstream stream(path, std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        return text;
    }

    void collectJsonFiles(const std::filesystem::path &root,
                          std::map<std::string, std::string> &out)
    {
        std::error_code ignored;
        for (const auto &entry: std::filesystem::recursive_directory_iterator(root, ignored))
        {
            if (!entry.is_regular_file() || entry.path().extension() != ".json") { continue; }
            const std::string relative = std::filesystem::relative(entry.path(), root, ignored).string();
            out[relative] = readFileText(entry.path());
        }
    }

    bool containsText(const std::string &haystack, const std::string &needle)
    {
        return haystack.find(needle) != std::string::npos;
    }

    // ---------------------------------------------------------------------------
    // Rich round-trip documents: every field carries a non-default value so the
    // serialize -> load -> serialize comparison exercises the complete schema.
    // ---------------------------------------------------------------------------

    GameManifest richManifest()
    {
        GameManifest manifest;
        manifest.id = "rt_game";
        manifest.title = LocalizedText{std::string("Round Trip Game")};
        manifest.title.set("zh-CN", "往返游戏");
        manifest.title.set("ja", "往復ゲーム");
        manifest.logicalWidth = 1280;
        manifest.logicalHeight = 960;
        manifest.tickRate = 120;
        manifest.defaultLocale = "ja";
        manifest.locales = {"en", "ja"};
        manifest.splashScreen = "rt_splash";
        manifest.titleScreen = "rt_title";
        manifest.story = "rt_story";
        manifest.startupStage = "rt_stage";
        manifest.gameConfig = "rt_config";
        manifest.characters = {"rt_character"};
        manifest.stages = {"rt_stage"};
        return manifest;
    }

    ProjectManifest richProject()
    {
        ProjectManifest project;
        project.projectId = "rt_project";
        project.name = LocalizedText{std::string("Round Trip Project")};
        project.name.set("ko", "왕복 프로젝트");
        project.engineVersion = "2.0.0";
        project.contentRoot = "Content";
        project.sourceRoot = "Source";
        project.buildRoot = "Builds";
        project.cacheRoot = "Cache";
        project.enginePath = "../Engine";
        project.vendoredEngine = false;
        project.defaultLocale = "ko";
        project.locales = {"en", "ko"};
        project.gameManifest = "Content/game.json";
        project.buildPreset = "debug";
        return project;
    }

    Character richCharacter()
    {
        Character character;
        character.id = "rt_character";
        character.name = LocalizedText{std::string("Round Trip Hero")};
        character.name.set("zh-CN", "往返英雄");
        character.role = CharacterRole::Boss;
        character.sprite = "rt_sprite";
        character.focusSprite = "rt_sprite_focus";
        character.speed = 3.75f;
        character.focusSpeed = 1.25f;
        character.hitbox = 4.5f;
        character.lives = 5;
        character.bombs = 2;
        character.defaultFont = "rt_font";
        character.nameColor = Color{0.25f, 0.5f, 0.75f, 0.9f};

        PortraitExpression normal;
        normal.id = "normal";
        normal.label = LocalizedText{std::string("Normal")};
        normal.label.set("ja", "通常");
        normal.texture = "rt_portrait";
        normal.frames.push_back(PortraitFrame{"rt_portrait_a", 7});
        normal.frames.push_back(PortraitFrame{"rt_portrait_b", 13});
        normal.loop = true;
        normal.scale = 1.5f;
        normal.offset = Vec2f{4.0f, -6.0f};
        normal.anchorX = 0.4f;
        normal.anchorY = 0.9f;
        character.portraits.push_back(normal);

        PortraitExpression angry;
        angry.id = "angry";
        angry.label = LocalizedText{std::string("Angry")};
        angry.texture = "rt_portrait_angry";
        angry.loop = false;
        angry.scale = 2.0f;
        character.portraits.push_back(angry);
        return character;
    }

    DanmakuPattern richPattern()
    {
        DanmakuPattern pattern;
        pattern.id = "rt_pattern";
        pattern.name = LocalizedText{std::string("Round Trip Pattern")};
        pattern.name.set("zh-CN", "往返弹幕");
        pattern.loop = true;

        EmitterSpec emitter;
        emitter.id = "rt_emitter";
        emitter.type = EmitterType::Spiral;
        emitter.startTick = 17;
        emitter.duration = 333;
        emitter.interval = 7;
        emitter.count = 21;
        emitter.angle = 45.5f;
        emitter.spread = 270.5f;
        emitter.speed = 3.125f;
        emitter.speedJitter = 0.4f;
        emitter.angleJitter = 5.5f;
        emitter.accel = 0.025f;
        emitter.maxSpeed = 4.5f;
        emitter.angularVelocity = 0.75f;
        emitter.aim = AimMode::PlayerLead;
        emitter.spinPerWave = 13.5f;
        emitter.aimSpread = 8.5f;
        emitter.aimLeadTicks = 12;
        emitter.origin = Vec2f{12.5f, -3.5f};
        emitter.bullet.sprite = "rt_bullet";
        emitter.bullet.color = Color{0.1f, 0.2f, 0.3f, 0.4f};
        emitter.bullet.size = 9.5f;
        emitter.bullet.hitbox = 1.75f;
        emitter.bullet.grazeRadius = 8.25f;
        emitter.bullet.lifetime = 777;
        emitter.bullet.shapeId = "rt_shape";
        emitter.shapeId = "rt_shape";
        emitter.motionId = "rt_motion";
        emitter.laserId = "rt_laser";
        emitter.advancedId = "rt_advanced";
        pattern.emitters.push_back(emitter);

        EmitterSpec bare;
        bare.id = "rt_emitter_bare";
        bare.type = EmitterType::Burst;
        pattern.emitters.push_back(bare);
        return pattern;
    }

    Stage richStage()
    {
        Stage stage;
        stage.id = "rt_stage";
        stage.name = LocalizedText{std::string("Round Trip Stage")};
        stage.name.set("zh-TW", "往返關卡");
        stage.background = "rt_background";
        stage.music = "rt_music";
        stage.bossMusic = "rt_boss_music";
        stage.bgmStyle = "battle";
        stage.length = 12345;
        stage.playerSpawn = Vec2f{123.0f, 456.0f};
        stage.storyScene = "rt_dialogue";
        stage.endingId = "rt_ending";

        StageEvent wait;
        wait.tick = 0;
        wait.type = StageEventType::Wait;
        wait.duration = 90;
        stage.events.push_back(wait);

        StageEvent music;
        music.tick = 10;
        music.type = StageEventType::Music;
        music.music = "rt_music";
        stage.events.push_back(music);

        StageEvent effect;
        effect.tick = 20;
        effect.type = StageEventType::Effect;
        effect.effect = "rt_effect";
        stage.events.push_back(effect);

        StageEvent dialogue;
        dialogue.tick = 30;
        dialogue.type = StageEventType::Dialogue;
        dialogue.dialogue = "rt_dialogue";
        stage.events.push_back(dialogue);

        StageEvent spell;
        spell.tick = 40;
        spell.type = StageEventType::SpellCard;
        spell.spellCard = "rt_spell";
        stage.events.push_back(spell);

        StageEvent wave;
        wave.tick = 50;
        wave.type = StageEventType::Wave;
        wave.wave.sprite = "rt_enemy";
        wave.wave.pattern = "rt_pattern";
        wave.wave.count = 8;
        wave.wave.spawnInterval = 11;
        wave.wave.hp = 77;
        wave.wave.path = EnemyPath::SineRight;
        wave.wave.start = Vec2f{800.0f, 130.0f};
        wave.wave.end = Vec2f{100.0f, 330.0f};
        wave.wave.speed = 2.25f;
        wave.wave.dropItem = "bomb";
        wave.wave.music = "rt_music";
        wave.wave.sfx = "rt_sfx";
        stage.events.push_back(wave);

        StageEvent boss;
        boss.tick = 60;
        boss.type = StageEventType::Boss;
        boss.boss.characterId = "rt_character";
        boss.boss.sprite = "rt_boss";
        boss.boss.name = LocalizedText{std::string("Round Trip Boss")};
        boss.boss.name.set("ko", "왕복 보스");
        boss.boss.hp = 7777;
        boss.boss.dialogue = "rt_dialogue";
        boss.boss.enter = Vec2f{240.0f, 120.0f};
        boss.boss.music = "rt_boss_music";
        boss.boss.bgmStyle = "boss";
        BossPhaseSpec phase;
        phase.hp = 1111;
        phase.duration = 999;
        phase.pattern = "rt_pattern";
        phase.spellCard = "rt_spell";
        phase.label = LocalizedText{std::string("Phase One")};
        boss.boss.phases.push_back(phase);
        stage.events.push_back(boss);

        StageEvent clear;
        clear.tick = 70;
        clear.type = StageEventType::Clear;
        stage.events.push_back(clear);
        return stage;
    }

    Dialogue richDialogue()
    {
        Dialogue dialogue;
        dialogue.id = "rt_dialogue";
        dialogue.name = LocalizedText{std::string("Round Trip Dialogue")};
        DialogueLine line;
        line.speaker = "rt_speaker";
        line.portrait = "rt_portrait";
        line.side = Side::Right;
        line.text = LocalizedText{std::string("Round trip line.")};
        line.text.set("zh-CN", "往返台词。");
        line.duration = 222;
        line.fontId = "rt_font";
        line.voiceId = "rt_voice";
        line.expression = "smile";
        dialogue.lines.push_back(line);
        DialogueLine silent;
        silent.duration = 0;
        dialogue.lines.push_back(silent);
        return dialogue;
    }

    Background richBackground()
    {
        Background background;
        background.id = "rt_background";
        background.name = LocalizedText{std::string("Round Trip Background")};
        background.topColor = Color{0.11f, 0.22f, 0.33f, 0.44f};
        background.bottomColor = Color{0.55f, 0.66f, 0.77f, 0.88f};
        background.starCount = 123;
        background.starSpeed = 7.5f;
        background.starColor = Color{0.9f, 0.8f, 0.7f, 0.6f};
        BgLayer layer;
        layer.texture = "rt_layer";
        layer.scroll = Vec2f{0.5f, -1.25f};
        layer.repeat = false;
        layer.alpha = 0.75f;
        layer.tint = Color{0.2f, 0.4f, 0.6f, 0.8f};
        layer.scale = 1.75f;
        layer.offset = Vec2f{-3.0f, 9.0f};
        background.layers.push_back(layer);
        return background;
    }

    AudioAsset richAudio()
    {
        AudioAsset audio;
        audio.id = "rt_audio";
        audio.title = LocalizedText{std::string("Round Trip Audio")};
        audio.path = "audio/voice/rt_voice.ogg";
        audio.category = AudioCategory::Voice;
        audio.volume = 0.65f;
        audio.loop = false;
        audio.fadeInTicks = 12.5f;
        audio.fadeOutTicks = 34.5f;
        audio.styleTags = {"rt_tag_a", "rt_tag_b"};
        audio.loopStartTick = 42;
        audio.durationTicks = 4242;
        return audio;
    }

    ScreenSpec richScreen()
    {
        ScreenSpec screen;
        screen.id = "rt_screen";
        screen.title = LocalizedText{std::string("Round Trip Screen")};
        screen.kind = ScreenKind::Pause;
        screen.background = "rt_background";
        screen.music = "rt_music";
        screen.ambience = "rt_audio";
        UiElement button;
        button.id = "rt_button";
        button.name = "RoundTripButton";
        button.kind = UiElementKind::Button;
        button.text = LocalizedText{std::string("Press Me")};
        button.text.set("ja", "押して");
        button.texture = "rt_button_texture";
        button.rect = Rect{11.0f, 12.0f, 210.0f, 49.0f};
        button.rotation = 15.5f;
        button.color = Color{0.2f, 0.3f, 0.4f, 0.5f};
        button.textColor = Color{0.6f, 0.7f, 0.8f, 0.9f};
        button.fontId = "rt_font";
        button.fontSize = 27.5f;
        button.zOrder = 7;
        button.visible = false;
        button.action = UiAction::GotoScreen;
        button.actionTarget = "rt_screen_2";
        button.visibleFlag = "rt_flag";
        button.value = 0.75f;
        button.barColor = Color{0.3f, 0.6f, 0.9f, 1.0f};
        screen.elements.push_back(button);

        UiElement bar;
        bar.id = "rt_bar";
        bar.kind = UiElementKind::Bar;
        bar.rect = Rect{4.0f, 5.0f, 300.0f, 12.0f};
        bar.value = 0.25f;
        screen.elements.push_back(bar);

        screen.autoAdvanceTicks = 240;
        screen.nextScreen = "rt_screen_2";
        screen.skipAction = "cancel";
        screen.fadeInTicks = 12.5f;
        screen.fadeOutTicks = 17.5f;
        screen.drawGameWorld = true;
        return screen;
    }

    Story richStory()
    {
        Story story;
        story.id = "rt_story";
        story.title = LocalizedText{std::string("Round Trip Story")};
        story.startScene = "rt_scene";
        StoryScene scene;
        scene.id = "rt_scene";
        scene.name = LocalizedText{std::string("Round Trip Scene")};
        scene.backgroundId = "rt_background";
        scene.musicId = "rt_music";

        StoryNode line;
        line.kind = StoryNodeKind::Line;
        line.speakerId = "rt_character";
        line.expression = "normal";
        line.side = Side::Center;
        line.text = LocalizedText{std::string("A round trip line.")};
        line.text.set("zh-TW", "往返台詞。");
        line.fontId = "rt_font";
        line.autoAdvanceTicks = 111;
        line.voiceId = "rt_voice";
        line.backgroundId = "rt_background";
        line.musicId = "rt_music";
        line.effectId = "rt_effect";
        line.waitTicks = 45;
        scene.nodes.push_back(line);

        StoryNode choice;
        choice.kind = StoryNodeKind::Choice;
        choice.text = LocalizedText{std::string("Choose")};
        StoryChoice accept;
        accept.text = LocalizedText{std::string("Accept")};
        accept.targetScene = "rt_scene";
        accept.setFlag = "rt_flag";
        accept.requireFlag = "rt_required";
        choice.choices.push_back(accept);
        scene.nodes.push_back(choice);

        StoryNode jump;
        jump.kind = StoryNodeKind::Jump;
        jump.targetScene = "rt_scene";
        jump.setFlag = "rt_jump_flag";
        jump.requireFlag = "rt_jump_required";
        scene.nodes.push_back(jump);

        StoryNode musicChange;
        musicChange.kind = StoryNodeKind::MusicChange;
        musicChange.musicId = "rt_boss_music";
        scene.nodes.push_back(musicChange);

        StoryNode backgroundChange;
        backgroundChange.kind = StoryNodeKind::BackgroundChange;
        backgroundChange.backgroundId = "rt_background";
        scene.nodes.push_back(backgroundChange);

        StoryNode effect;
        effect.kind = StoryNodeKind::Effect;
        effect.effectId = "rt_effect";
        scene.nodes.push_back(effect);

        StoryNode wait;
        wait.kind = StoryNodeKind::Wait;
        wait.waitTicks = 77;
        scene.nodes.push_back(wait);

        StoryNode ending;
        ending.kind = StoryNodeKind::Ending;
        ending.endingId = "rt_ending";
        scene.nodes.push_back(ending);

        StoryNode end;
        end.kind = StoryNodeKind::End;
        scene.nodes.push_back(end);
        story.scenes.push_back(scene);

        EndingSpec good;
        good.id = "rt_ending";
        good.title = LocalizedText{std::string("Round Trip Ending")};
        good.description = LocalizedText{std::string("A round trip description.")};
        good.condition = "rt_flag";
        good.sceneId = "rt_scene";
        good.screenId = "rt_screen";
        good.musicId = "rt_music";
        good.backgroundId = "rt_background";
        good.imageTexture = "rt_image";
        good.trueEnding = true;
        good.sortOrder = 3;
        story.endings.push_back(good);
        return story;
    }

    FontSpec richFont()
    {
        FontSpec font;
        font.id = "rt_font";
        font.name = LocalizedText{std::string("Round Trip Font")};
        font.family = "RT Sans";
        font.file = "fonts/rt.otf";
        font.pixelSize = 31.5f;
        font.weight = 700;
        font.italic = true;
        font.pixelArt = true;
        font.lineHeight = 1.75f;
        font.letterSpacing = 2.5f;
        font.locales = {"en", "ko"};
        font.usages = {"hud", "story"};
        font.fallbackId = "rt_fallback_font";
        return font;
    }

    BulletShape richShape()
    {
        BulletShape shape;
        shape.id = "rt_shape";
        shape.name = LocalizedText{std::string("Round Trip Shape")};
        shape.kind = ShapeKind::Polygon;
        shape.texture = "rt_shape_texture";
        shape.color = Color{0.9f, 0.1f, 0.5f, 0.8f};
        shape.radius = 6.5f;
        shape.outline = 2.5f;
        shape.additive = true;
        shape.sides = 7;
        shape.innerRadius = 0.3f;
        shape.points = {Vec2f{0.0f, 1.0f}, Vec2f{0.5f, -0.5f}, Vec2f{-0.5f, -0.5f}};
        shape.generatorExpression = "cos(t), sin(t)";
        return shape;
    }

    BulletMotion richMotion()
    {
        BulletMotion motion;
        motion.id = "rt_motion";
        motion.name = LocalizedText{std::string("Round Trip Motion")};
        motion.kind = MotionKind::Parametric;
        motion.speedExpression = "speed * 1.1";
        motion.angleExpression = "angle + 3";
        motion.accelExpression = "0.01";
        motion.xExpression = "x + 2";
        motion.yExpression = "y - 1";
        motion.sizeExpression = "size * 0.99";
        motion.latexSource = "x = t^2";
        motion.variables = {"t", "x"};
        return motion;
    }

    LaserSpec richLaser()
    {
        LaserSpec laser;
        laser.id = "rt_laser";
        laser.name = LocalizedText{std::string("Round Trip Laser")};
        laser.kind = LaserKind::Bent;
        laser.width = 21.5f;
        laser.length = 640.5f;
        laser.warmupTicks = 25;
        laser.activeTicks = 175;
        laser.cooldownTicks = 55;
        laser.rotateSpeed = 2.5f;
        laser.lengthSpeed = 3.5f;
        laser.hitboxEnabled = false;
        laser.grazeEnabled = false;
        laser.texture = "rt_laser_texture";
        laser.color = Color{0.5f, 0.2f, 0.9f, 0.7f};
        laser.warmupAlpha = 0.35f;
        laser.motionId = "rt_motion";
        return laser;
    }

    AdvancedBulletSpec richAdvanced()
    {
        AdvancedBulletSpec advanced;
        advanced.id = "rt_advanced";
        advanced.name = LocalizedText{std::string("Round Trip Advanced")};
        advanced.shapeId = "rt_shape";
        advanced.motionId = "rt_motion";
        advanced.aim = AimMode::Fixed;
        advanced.aimSpread = 15.5f;
        advanced.aimLeadTicks = 14;
        advanced.count = 6;
        advanced.spread = 150.5f;
        advanced.speed = 5.5f;
        advanced.accel = 0.05f;
        advanced.maxSpeed = 6.5f;
        advanced.angularVelocity = 0.15f;
        advanced.lifetime = 333;
        advanced.hitbox = 1.5f;
        advanced.grazeRadius = 9.5f;
        advanced.splitShapeId = "rt_shape";
        advanced.splitAtTick = 45;
        advanced.splitCount = 5;
        advanced.splitSpeed = 2.5f;
        advanced.splitSpread = 270.0f;
        return advanced;
    }

    SpellCard richSpellCard()
    {
        SpellCard spell;
        spell.id = "rt_spell";
        spell.name = LocalizedText{std::string("Round Trip Spell")};
        spell.owner = LocalizedText{std::string("Round Trip Owner")};
        spell.owner.set("ja", "往復の主");
        spell.characterId = "rt_character";
        spell.patternId = "rt_pattern";
        spell.durationTicks = 2222;
        spell.hp = 4444;
        spell.bonus = 2222222;
        spell.timeOut = true;
        spell.backgroundTexture = "rt_spell_bg";
        spell.backgroundTint = Color{0.1f, 0.2f, 0.3f, 0.45f};
        spell.portraitExpression = "angry";
        spell.effectKind = SpellEffectKind::Slowdown;
        spell.flashStrength = 0.55f;
        spell.flashTicks = 21;
        spell.shakeStrength = 3.5f;
        spell.shakeTicks = 31;
        spell.tint = Color{0.4f, 0.8f, 0.2f, 1.0f};
        spell.tintAlpha = 0.25f;
        spell.slowdownTicks = 55;
        spell.overlayTexture = "rt_overlay";
        spell.startSfx = "rt_sfx";
        spell.declareVoice = "rt_voice";
        spell.bgmStyle = "spell";
        return spell;
    }

    GameConfig richGameConfig()
    {
        GameConfig config;
        config.id = "rt_config";
        config.title = LocalizedText{std::string("Round Trip Config")};
        config.logicalWidth = 1280;
        config.logicalHeight = 960;
        config.resolutionMode = ResolutionMode::IntegerScale;
        ResolutionPreset preset;
        preset.label = LocalizedText{std::string("RT Preset")};
        preset.width = 800;
        preset.height = 600;
        preset.simulateHighDpi = true;
        config.resolutionPresets.push_back(preset);
        config.vsync = false;
        config.frameRateLimit = 144;
        config.integerScaling = true;
        config.masterVolume = 0.55f;
        config.musicVolume = 0.45f;
        config.sfxVolume = 0.65f;
        config.voiceVolume = 0.75f;
        config.bgmCrossFade = false;
        config.bgmFadeTicks = 33;
        BgmStyleRule rule;
        rule.style = "rt_style";
        rule.trackId = "rt_audio";
        rule.fadeTicks = 44;
        rule.priority = 5;
        rule.requireFlag = "rt_flag";
        config.bgmStyles.push_back(rule);
        config.keyBindings.push_back(KeyBinding{"rt_action", 3, 4});
        config.allowPlayerRebinding = false;
        config.arrowKeyMode = 1;
        config.startingLives = 5;
        config.startingBombs = 4;
        config.defaultDifficulty = Difficulty::Lunatic;
        config.showHitbox = false;
        config.hitboxVisualScale = 1.5f;
        config.continueCount = 2;
        config.splashScreen = "rt_splash";
        config.titleScreen = "rt_title";
        config.story = "rt_story";
        config.startupStage = "rt_stage";
        config.endingScreen = "rt_ending_screen";
        config.defaultFont = "rt_font";
        config.layout.preset = "custom";
        config.layout.playfield = ScreenLayoutRect{40, 20, 800, 600};
        config.layout.sidebarVisible = true;
        config.layout.sidebar = ScreenLayoutRect{840, 20, 300, 600};
        config.layout.sidebarColor = Color{0.11f, 0.22f, 0.33f, 0.44f};
        config.layout.sidebarTexture = "rt_sidebar_texture";
        config.layout.sidebarTitle = LocalizedText{std::string("Round Trip Sidebar")};
        config.layout.sidebarTitle.set("ja", "往復サイドバー");
        config.layout.hudOverlayScreen = "rt_screen";
        config.layout.drawSidebarHud = false;
        config.layout.showFrameBorder = true;
        return config;
    }

    // Saves every rich document into `database` (which must already be loaded).
    bool saveAllRichDocuments(ContentDatabase &database, std::string &error)
    {
        return database.saveCharacter(richCharacter(), &error) &&
               database.savePattern(richPattern(), &error) &&
               database.saveStage(richStage(), &error) &&
               database.saveDialogue(richDialogue(), &error) &&
               database.saveBackground(richBackground(), &error) &&
               database.saveAudio(richAudio(), &error) &&
               database.saveScreen(richScreen(), &error) &&
               database.saveStory(richStory(), &error) &&
               database.saveFont(richFont(), &error) &&
               database.saveShape(richShape(), &error) &&
               database.saveMotion(richMotion(), &error) &&
               database.saveLaser(richLaser(), &error) &&
               database.saveAdvanced(richAdvanced(), &error) &&
               database.saveSpellCard(richSpellCard(), &error) &&
               database.saveGameConfig(richGameConfig(), &error);
    }

    // ---------------------------------------------------------------------------
    // Starter project: all default factories with their conventional ids.
    // ---------------------------------------------------------------------------

    bool writeStarterProject(const std::filesystem::path &root, std::string &error)
    {
        GameManifest manifest;
        manifest.id = "starter";
        manifest.title = LocalizedText{std::string("Starter Project")};
        manifest.splashScreen = "splash";
        manifest.titleScreen = "title";
        manifest.story = "story_main";
        manifest.startupStage = "stage1";
        manifest.gameConfig = "default";
        manifest.characters = {"reimu", "remilia"};
        manifest.stages = {"stage1"};
        if (!ContentDatabase::saveGameManifestFile(root / "game.json", manifest, &error)) { return false; }
        ContentDatabase database;
        if (!database.load(root, &error)) { return false; }
        auto savePatterns = [&database, &error](const char *id)
        {
            return database.savePattern(ContentDatabase::makeDefaultPattern(id), &error);
        };
        auto saveDialogue = [&database, &error](const char *id)
        {
            return database.saveDialogue(ContentDatabase::makeDefaultDialogue(id), &error);
        };
        return savePatterns("aimed_basic") && savePatterns("spiral_orbs") &&
               savePatterns("arrow_storm") && savePatterns("finale") &&
               saveDialogue("stage1_intro") && saveDialogue("boss_intro") &&
               database.saveStage(ContentDatabase::makeDefaultStage("stage1"), &error) &&
               database.saveCharacter(
                   ContentDatabase::makeDefaultCharacter("reimu", CharacterRole::Player), &error) &&
               database.saveCharacter(
                   ContentDatabase::makeDefaultCharacter("remilia", CharacterRole::Boss), &error) &&
               database.saveScreen(ContentDatabase::makeDefaultScreen("splash", ScreenKind::Splash),
                                   &error) &&
               database.saveScreen(ContentDatabase::makeDefaultScreen("title", ScreenKind::Title),
                                   &error) &&
               database.saveStory(ContentDatabase::makeDefaultStory("story_main"), &error) &&
               database.saveShape(ContentDatabase::makeDefaultShape("orb_red"), &error) &&
               database.saveShape(ContentDatabase::makeDefaultShape("star_gold"), &error) &&
               database.saveMotion(ContentDatabase::makeDefaultMotion("drift"), &error) &&
               database.saveLaser(ContentDatabase::makeDefaultLaser("laser_thin"), &error) &&
               database.saveAdvanced(ContentDatabase::makeDefaultAdvanced("advanced_spread"), &error) &&
               database.saveSpellCard(ContentDatabase::makeDefaultSpellCard("spell_starfall"),
                                      &error) &&
               database.saveBackground([]
               {
                   Background background;
                   background.id = "bg_forest";
                   background.name = LocalizedText{std::string("Scarlet Forest")};
                   background.starCount = 90;
                   BgLayer layer;
                   layer.texture = "bg_clouds";
                   background.layers.push_back(layer);
                   return background;
               }(), &error) &&
               database.saveFont(ContentDatabase::makeDefaultFont("font_ui"), &error) &&
               database.saveGameConfig(ContentDatabase::makeDefaultGameConfig("default"), &error) &&
               database.saveAudio(
                   ContentDatabase::makeDefaultAudio("bgm_stage1", AudioCategory::Music), &error) &&
               database.saveAudio(ContentDatabase::makeDefaultAudio("bgm_boss", AudioCategory::Music),
                                  &error) &&
               database.saveAudio(ContentDatabase::makeDefaultAudio("sfx_hit", AudioCategory::Sfx),
                                  &error) &&
               database.saveAudio(ContentDatabase::makeDefaultAudio("sfx_bomb", AudioCategory::Sfx),
                                  &error);
    }
} // namespace

// ===========================================================================
// Round-trip of every document type
// ===========================================================================

VSTG_TEST (ContentSchemaRoundTripAllTypes)
{
    const std::filesystem::path rootA = vstgtest::makeTempDir("vstg_schema_a");
    const std::filesystem::path rootC = vstgtest::makeTempDir("vstg_schema_c");
    std::string error;
    VSTG_REQUIRE(ContentDatabase::saveGameManifestFile(rootA / "game.json", richManifest(), &error));

    // Root A: canonical v2 serialization produced from in-memory documents.
    ContentDatabase source;
    VSTG_REQUIRE(source.load(rootA, &error));
    VSTG_REQUIRE(error.empty());
    VSTG_REQUIRE(saveAllRichDocuments(source, error));
    VSTG_REQUIRE(source.saveAll(&error));
    VSTG_CHECK(error.empty());

    // Re-load from disk. This is the parse half of the round trip.
    ContentDatabase reloaded;
    VSTG_REQUIRE(reloaded.load(rootA, &error));
    VSTG_CHECK(error.empty());
    VSTG_CHECK(reloaded.loaded());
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

    // Root C: re-serialize the re-loaded documents. Identical bytes prove that
    // every field of every document type survived the round trip.
    VSTG_REQUIRE(ContentDatabase::saveGameManifestFile(rootC / "game.json", richManifest(), &error));
    ContentDatabase second;
    VSTG_REQUIRE(second.load(rootC, &error));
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
    VSTG_CHECK(error.empty());

    std::map<std::string, std::string> filesA;
    std::map<std::string, std::string> filesC;
    collectJsonFiles(rootA, filesA);
    collectJsonFiles(rootC, filesC);
    VSTG_CHECK_EQ(filesA.size(), filesC.size());
    for (const auto &entry: filesA)
    {
        const auto other = filesC.find(entry.first);
        VSTG_CHECK(other != filesC.end());
        if (other != filesC.end() && other->second != entry.second) { VSTG_CHECK_EQ(other->second, entry.second); }
    }

    // Spot-check representative fields of the re-parsed documents.
    const Character *character = reloaded.findCharacter("rt_character");
    VSTG_REQUIRE(character != nullptr);
    VSTG_CHECK_EQ(character->name.resolve("en"), std::string("Round Trip Hero"));
    VSTG_CHECK_EQ(character->role, CharacterRole::Boss);
    VSTG_CHECK_EQ(character->portraits.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(character->portraits[0].frames.size(), static_cast<std::size_t>(2));
    expectNear(character->portraits[0].scale, 1.5f);

    const DanmakuPattern *pattern = reloaded.findPattern("rt_pattern");
    VSTG_REQUIRE(pattern != nullptr);
    VSTG_REQUIRE(pattern->emitters.size() == 2);
    VSTG_CHECK_EQ(pattern->emitters[0].type, EmitterType::Spiral);
    VSTG_CHECK_EQ(pattern->emitters[0].aim, AimMode::PlayerLead);
    VSTG_CHECK_EQ(pattern->emitters[0].bullet.shapeId, std::string("rt_shape"));
    VSTG_CHECK_EQ(pattern->emitters[0].advancedId, std::string("rt_advanced"));

    const Stage *stage = reloaded.findStage("rt_stage");
    VSTG_REQUIRE(stage != nullptr);
    VSTG_CHECK_EQ(stage->events.size(), static_cast<std::size_t>(8));
    VSTG_CHECK_EQ(stage->events[5].type, StageEventType::Wave);
    VSTG_CHECK_EQ(stage->events[5].wave.path, EnemyPath::SineRight);
    VSTG_CHECK_EQ(stage->events[6].type, StageEventType::Boss);
    VSTG_CHECK_EQ(stage->events[6].boss.name.resolve("ko"), std::string("왕복 보스"));
    VSTG_CHECK_EQ(stage->events[6].boss.phases.size(), static_cast<std::size_t>(1));

    const ScreenSpec *screen = reloaded.findScreen("rt_screen");
    VSTG_REQUIRE(screen != nullptr);
    VSTG_CHECK_EQ(screen->elements.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(screen->elements[0].action, UiAction::GotoScreen);
    VSTG_CHECK_NEAR(screen->elements[0].rect.w, 210.0f, 1.0e-4f);

    const Story *story = reloaded.findStory("rt_story");
    VSTG_REQUIRE(story != nullptr);
    VSTG_REQUIRE(story->scenes.size() == 1);
    VSTG_CHECK_EQ(story->scenes[0].nodes.size(), static_cast<std::size_t>(9));
    VSTG_CHECK_EQ(story->endings.size(), static_cast<std::size_t>(1));
    VSTG_CHECK(story->endings[0].trueEnding);

    const GameConfig *config = reloaded.findGameConfig("rt_config");
    VSTG_REQUIRE(config != nullptr);
    VSTG_CHECK_EQ(config->defaultDifficulty, Difficulty::Lunatic);
    VSTG_CHECK_EQ(config->keyBindings.size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(config->bgmStyles.size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(config->layout.preset, std::string("custom"));
    expectLayoutRect(config->layout.playfield, 40, 20, 800, 600);
    VSTG_CHECK(config->layout.sidebarVisible);
    expectLayoutRect(config->layout.sidebar, 840, 20, 300, 600);
    VSTG_CHECK_EQ(config->layout.sidebarTexture, std::string("rt_sidebar_texture"));
    VSTG_CHECK_EQ(config->layout.sidebarTitle.resolve("ja"), std::string("往復サイドバー"));
    VSTG_CHECK_EQ(config->layout.hudOverlayScreen, std::string("rt_screen"));
    VSTG_CHECK_FALSE(config->layout.drawSidebarHud);
    VSTG_CHECK(config->layout.showFrameBorder);

    vstgtest::removeTree(rootA);
    vstgtest::removeTree(rootC);
}

VSTG_TEST (ContentSchemaStaticFileHelpers)
{
    const std::filesystem::path directory = vstgtest::makeTempDir("vstg_schema_helpers");
    std::string error;

    const std::filesystem::path characterPath = directory / "standalone_character.json";
    VSTG_REQUIRE(ContentDatabase::saveCharacterFile(characterPath, richCharacter(), &error));
    Character character;
    VSTG_REQUIRE(ContentDatabase::loadCharacterFile(characterPath, character, &error));
    VSTG_CHECK_EQ(character.id, std::string("rt_character"));
    VSTG_CHECK_EQ(character.name.resolve("zh-CN"), std::string("往返英雄"));
    VSTG_CHECK_EQ(character.portraits.size(), static_cast<std::size_t>(2));

    const std::filesystem::path patternPath = directory / "standalone_pattern.json";
    VSTG_REQUIRE(ContentDatabase::savePatternFile(patternPath, richPattern(), &error));
    DanmakuPattern pattern;
    VSTG_REQUIRE(ContentDatabase::loadPatternFile(patternPath, pattern, &error));
    VSTG_CHECK_EQ(pattern.id, std::string("rt_pattern"));
    VSTG_CHECK_EQ(pattern.emitters.size(), static_cast<std::size_t>(2));

    const std::filesystem::path stagePath = directory / "standalone_stage.json";
    VSTG_REQUIRE(ContentDatabase::saveStageFile(stagePath, richStage(), &error));
    Stage stage;
    VSTG_REQUIRE(ContentDatabase::loadStageFile(stagePath, stage, &error));
    VSTG_CHECK_EQ(stage.events.size(), static_cast<std::size_t>(8));

    const std::filesystem::path dialoguePath = directory / "standalone_dialogue.json";
    VSTG_REQUIRE(ContentDatabase::saveDialogueFile(dialoguePath, richDialogue(), &error));
    Dialogue dialogue;
    VSTG_REQUIRE(ContentDatabase::loadDialogueFile(dialoguePath, dialogue, &error));
    VSTG_CHECK_EQ(dialogue.lines.size(), static_cast<std::size_t>(2));

    const std::filesystem::path configPath = directory / "standalone_config.json";
    VSTG_REQUIRE(ContentDatabase::saveGameConfigFile(configPath, richGameConfig(), &error));
    GameConfig config;
    VSTG_REQUIRE(ContentDatabase::loadGameConfigFile(configPath, config, &error));
    VSTG_CHECK_EQ(config.keyBindings.size(), static_cast<std::size_t>(1));

    const std::filesystem::path manifestPath = directory / "game.json";
    VSTG_REQUIRE(ContentDatabase::saveGameManifestFile(manifestPath, richManifest(), &error));
    GameManifest manifest;
    VSTG_REQUIRE(ContentDatabase::loadGameManifest(manifestPath, manifest, &error));
    VSTG_CHECK_EQ(manifest.id, std::string("rt_game"));
    VSTG_CHECK_EQ(manifest.title.resolve("en"), std::string("Round Trip Game"));
    VSTG_CHECK_EQ(manifest.tickRate, 120);

    const std::filesystem::path projectPath = directory / "project.vstg.json";
    VSTG_REQUIRE(ContentDatabase::saveProjectManifest(projectPath, richProject(), &error));
    ProjectManifest project;
    VSTG_REQUIRE(ContentDatabase::loadProjectManifest(projectPath, project, &error));
    VSTG_CHECK_EQ(project.projectId, std::string("rt_project"));
    VSTG_CHECK_EQ(project.name.resolve("ko"), std::string("왕복 프로젝트"));
    VSTG_CHECK_FALSE(project.vendoredEngine);

    // A file without an id takes its id from the file name.
    vstgtest::writeTextFile(directory / "unnamed.json",
                            R"({"formatVersion":2,"name":"Unnamed","portraits":[]})");
    Character unnamed;
    VSTG_REQUIRE(ContentDatabase::loadCharacterFile(directory / "unnamed.json", unnamed, &error));
    VSTG_CHECK_EQ(unnamed.id, std::string("unnamed"));
    VSTG_CHECK_EQ(unnamed.name.resolve("en"), std::string("Unnamed"));

    vstgtest::removeTree(directory);
}

// ===========================================================================
// Schema v1 migration
// ===========================================================================

VSTG_TEST (ContentSchemaV1Migration)
{
    const std::filesystem::path directory = vstgtest::makeTempDir("vstg_schema_v1");
    vstgtest::writeTextFile(directory / "game.json",
                            R"({"formatVersion":1,"id":"legacy_game","title":"Legacy Game",
                                "logicalWidth":960,"logicalHeight":720,"tickRate":60,
                                "characters":["reimu"],"stages":["stage1"]})");
    vstgtest::writeTextFile(directory / "characters" / "reimu.json",
                            R"({"formatVersion":1,"id":"reimu","name":"Reimu",
                                "sprite":"player_reimu","focusSprite":"player_reimu_focus",
                                "speed":4.2,"focusSpeed":2.2,"hitbox":3.0,"lives":3,"bombs":3,
                                "shot":{"sprite":"bullet_player","damage":1.0,"cooldown":4,
                                        "streams":2,"spread":8.0,"speed":14.0,
                                        "color":[1.0,0.45,0.55,1.0]},
                                "bomb":{"duration":180,"radius":280.0,
                                        "color":[0.8,0.7,1.0,0.7]}})");
    vstgtest::writeTextFile(directory / "danmaku" / "legacy_pattern.json",
                            R"({"formatVersion":1,"id":"legacy_pattern","name":"Legacy Pattern",
                                "loop":false,
                                "emitters":[{"id":"legacy-emitter","type":"fan","startTick":0,
                                             "duration":60,"interval":10,"count":5,"angle":0.0,
                                             "spread":45.0,"speed":2.0,"aim":"aimed",
                                             "bullet":{"sprite":"bullet_orb_red","size":12.0,
                                                       "hitbox":2.6,"grazeRadius":10.0,
                                                       "lifetime":420,
                                                       "color":[1.0,0.35,0.35,1.0]}}]})");
    vstgtest::writeTextFile(directory / "backgrounds" / "legacy_bg.json",
                            R"({"formatVersion":1,"id":"legacy_bg","name":"Legacy Background",
                                "topColor":[0.1,0.1,0.2,1.0],"bottomColor":[0.2,0.2,0.3,1.0],
                                "stars":{"count":120,"speed":9.5,"color":[1.0,1.0,1.0,0.8]},
                                "layers":[{"texture":"bg_clouds","scroll":[0.0,4.0],
                                           "repeat":true,"alpha":0.5,
                                           "tint":[1.0,1.0,1.0,1.0]}]})");
    vstgtest::writeTextFile(directory / "dialogue" / "legacy_dialogue.json",
                            R"({"formatVersion":1,"id":"legacy_dialogue","lines":[
                                {"speaker":"Reimu","portrait":"portrait_reimu",
                                 "side":"left","text":"A legacy line.","duration":150}]})");
    vstgtest::writeTextFile(directory / "stages" / "stage1.json",
                            R"({"formatVersion":1,"id":"stage1","name":"Legacy Stage",
                                "background":"legacy_bg","music":"","length":5400,
                                "playerSpawn":[480.0,640.0],
                                "events":[
                                  {"tick":60,"dialogue":"legacy_dialogue"},
                                  {"tick":120,"wave":{"sprite":"enemy_fairy",
                                                      "pattern":"legacy_pattern","count":2}},
                                  {"tick":5200,"type":"clear"}]})");

    ContentDatabase database;
    std::string error;
    VSTG_REQUIRE(database.load(directory, &error));
    VSTG_CHECK(error.empty());
    VSTG_CHECK(database.loaded());

    const GameManifest &manifest = database.manifest();
    VSTG_CHECK_EQ(manifest.id, std::string("legacy_game"));
    VSTG_CHECK_EQ(manifest.title.resolve("en"), std::string("Legacy Game"));
    VSTG_CHECK_EQ(manifest.formatVersion, kFormatVersion);
    VSTG_CHECK_EQ(manifest.defaultLocale, std::string("en"));
    VSTG_CHECK_EQ(manifest.locales.size(), static_cast<std::size_t>(5));
    VSTG_CHECK_EQ(manifest.characters.size(), static_cast<std::size_t>(1));
    // Entry-point fallback: the v1 manifest has no startupStage field.
    VSTG_CHECK_EQ(manifest.startupStage, std::string("stage1"));

    const Character *reimu = database.findCharacter("reimu");
    VSTG_REQUIRE(reimu != nullptr);
    VSTG_CHECK_EQ(reimu->name.resolve("en"), std::string("Reimu"));
    VSTG_CHECK_EQ(reimu->role, CharacterRole::Player);
    VSTG_CHECK_EQ(reimu->formatVersion, kFormatVersion);
    VSTG_CHECK(reimu->portraits.empty());
    expectNear(reimu->speed, 4.2f);
    VSTG_CHECK_EQ(reimu->lives, 3);

    const DanmakuPattern *pattern = database.findPattern("legacy_pattern");
    VSTG_REQUIRE(pattern != nullptr);
    VSTG_CHECK_EQ(pattern->name.resolve("en"), std::string("Legacy Pattern"));
    VSTG_REQUIRE(pattern->emitters.size() == 1);
    VSTG_CHECK_EQ(pattern->emitters[0].type, EmitterType::Fan);
    // v1 wrote "aimed" for AimMode::Player.
    VSTG_CHECK_EQ(pattern->emitters[0].aim, AimMode::Player);
    VSTG_CHECK_EQ(pattern->emitters[0].aimLeadTicks, 0);
    VSTG_CHECK_EQ(pattern->emitters[0].shapeId, std::string(""));

    const Background *background = database.findBackground("legacy_bg");
    VSTG_REQUIRE(background != nullptr);
    VSTG_CHECK_EQ(background->name.resolve("en"), std::string("Legacy Background"));
    // v1 nested stars object migrated to the flat v2 fields.
    VSTG_CHECK_EQ(background->starCount, 120);
    expectNear(background->starSpeed, 9.5f);
    VSTG_CHECK_EQ(background->layers.size(), static_cast<std::size_t>(1));
    expectNear(background->layers[0].scale, 1.0f);

    const Dialogue *dialogue = database.findDialogue("legacy_dialogue");
    VSTG_REQUIRE(dialogue != nullptr);
    VSTG_REQUIRE(dialogue->lines.size() == 1);
    VSTG_CHECK_EQ(dialogue->lines[0].text.resolve("en"), std::string("A legacy line."));
    VSTG_CHECK_EQ(dialogue->lines[0].side, Side::Left);

    const Stage *stage = database.findStage("stage1");
    VSTG_REQUIRE(stage != nullptr);
    VSTG_CHECK_EQ(stage->name.resolve("en"), std::string("Legacy Stage"));
    VSTG_REQUIRE(stage->events.size() == 3);
    // Untyped v1 events inferred their type from the payload.
    VSTG_CHECK_EQ(stage->events[0].type, StageEventType::Dialogue);
    VSTG_CHECK_EQ(stage->events[1].type, StageEventType::Wave);
    VSTG_CHECK_EQ(stage->events[1].wave.pattern, std::string("legacy_pattern"));
    VSTG_CHECK_EQ(stage->events[2].type, StageEventType::Clear);

    // Migrating saves canonical v2 documents.
    VSTG_REQUIRE(database.saveAll(&error));
    const std::string characterText =
            readFileText(directory / "characters" / "reimu.json");
    VSTG_CHECK(containsText(characterText, "\"formatVersion\": 2"));
    VSTG_CHECK(containsText(characterText, "\"role\": \"player\""));
    const std::string backgroundText =
            readFileText(directory / "backgrounds" / "legacy_bg.json");
    VSTG_CHECK(containsText(backgroundText, "\"starCount\": 120"));
    VSTG_CHECK(!containsText(backgroundText, "\"stars\""));

    ContentDatabase again;
    VSTG_REQUIRE(again.load(directory, &error));
    VSTG_CHECK(error.empty());
    VSTG_REQUIRE(again.findCharacter("reimu") != nullptr);
    VSTG_CHECK_EQ(again.findCharacter("reimu")->name.resolve("en"), std::string("Reimu"));

    vstgtest::removeTree(directory);
}

// ===========================================================================
// LocalizedText semantics
// ===========================================================================

VSTG_TEST (ContentSchemaLocalizedText)
{
    LocalizedText empty;
    VSTG_CHECK(empty.empty());
    VSTG_CHECK_FALSE(empty.has("en"));
    VSTG_CHECK_EQ(empty.resolve("en"), std::string(""));
    VSTG_CHECK_EQ(empty.get("en"), std::string(""));

    LocalizedText english{std::string("Hello")};
    VSTG_CHECK_FALSE(english.empty());
    VSTG_CHECK(english.has("en"));
    VSTG_CHECK_EQ(english.resolve("en"), std::string("Hello"));
    // Missing locale falls back to English.
    VSTG_CHECK_EQ(english.resolve("ja"), std::string("Hello"));
    VSTG_CHECK_EQ(english.resolve("ko"), std::string("Hello"));
    VSTG_CHECK_EQ(english.get("ja"), std::string(""));

    english.set("zh-CN", "你好");
    english.set("ja", "こんにちは");
    english.set("de", "Hallo");
    VSTG_CHECK(english.has("zh-CN"));
    VSTG_CHECK_EQ(english.resolve("zh-CN"), std::string("你好"));
    VSTG_CHECK_EQ(english.resolve("ja"), std::string("こんにちは"));
    VSTG_CHECK_EQ(english.resolve("de"), std::string("Hallo"));
    // Shipped locales first (in canonical order), then extra locales.
    const std::vector<std::string> locales = english.locales();
    VSTG_REQUIRE(locales.size() == 4);
    VSTG_CHECK_EQ(locales[0], std::string("en"));
    VSTG_CHECK_EQ(locales[1], std::string("zh-CN"));
    VSTG_CHECK_EQ(locales[2], std::string("ja"));
    VSTG_CHECK_EQ(locales[3], std::string("de"));

    english.set("zh-CN", "您好");
    VSTG_CHECK_EQ(english.resolve("zh-CN"), std::string("您好"));

    // Only a non-English locale authored: resolves through the first authored
    // entry so UI never shows an empty line.
    LocalizedText onlyJapanese;
    onlyJapanese.set("ja", "テスト");
    VSTG_CHECK_EQ(onlyJapanese.resolve("en"), std::string("テスト"));
    VSTG_CHECK_EQ(onlyJapanese.resolve("ko"), std::string("テスト"));

    // An empty authored translation falls through to English.
    LocalizedText partial{std::string("Fallback")};
    partial.set("ja", "");
    VSTG_CHECK_EQ(partial.resolve("ja"), std::string("Fallback"));
}

// ===========================================================================
// Enum conversion helpers
// ===========================================================================

VSTG_TEST (ContentSchemaEnums)
{
    for (int i = 0; i < static_cast<int>(kDifficultyNames.size()); ++i)
    {
        const Difficulty value = static_cast<Difficulty>(i);
        Difficulty parsed = Difficulty::Easy;
        VSTG_CHECK(parseDifficulty(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kEmitterTypeNames.size()); ++i)
    {
        const EmitterType value = static_cast<EmitterType>(i);
        EmitterType parsed = EmitterType::Ring;
        VSTG_CHECK(parseEmitterType(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kAimModeNames.size()); ++i)
    {
        const AimMode value = static_cast<AimMode>(i);
        AimMode parsed = AimMode::None;
        VSTG_CHECK(parseAimMode(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kEnemyPathNames.size()); ++i)
    {
        const EnemyPath value = static_cast<EnemyPath>(i);
        EnemyPath parsed = EnemyPath::LeftToRight;
        VSTG_CHECK(parseEnemyPath(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kEventTypeNames.size()); ++i)
    {
        const StageEventType value = static_cast<StageEventType>(i);
        StageEventType parsed = StageEventType::Wave;
        VSTG_CHECK(parseStageEventType(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kSideNames.size()); ++i)
    {
        const Side value = static_cast<Side>(i);
        Side parsed = Side::Left;
        VSTG_CHECK(parseSide(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kAudioCategoryNames.size()); ++i)
    {
        const AudioCategory value = static_cast<AudioCategory>(i);
        AudioCategory parsed = AudioCategory::Music;
        VSTG_CHECK(parseAudioCategory(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kScreenKindNames.size()); ++i)
    {
        const ScreenKind value = static_cast<ScreenKind>(i);
        ScreenKind parsed = ScreenKind::Custom;
        VSTG_CHECK(parseScreenKind(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kUiElementKindNames.size()); ++i)
    {
        const UiElementKind value = static_cast<UiElementKind>(i);
        UiElementKind parsed = UiElementKind::Label;
        VSTG_CHECK(parseUiElementKind(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kUiActionNames.size()) - 1; ++i)
    {
        const UiAction value = static_cast<UiAction>(i);
        UiAction parsed = UiAction::None;
        VSTG_CHECK(parseUiAction(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kStoryNodeKindNames.size()); ++i)
    {
        const StoryNodeKind value = static_cast<StoryNodeKind>(i);
        StoryNodeKind parsed = StoryNodeKind::Line;
        VSTG_CHECK(parseStoryNodeKind(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kShapeKindNames.size()); ++i)
    {
        const ShapeKind value = static_cast<ShapeKind>(i);
        ShapeKind parsed = ShapeKind::Texture;
        VSTG_CHECK(parseShapeKind(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kMotionKindNames.size()); ++i)
    {
        const MotionKind value = static_cast<MotionKind>(i);
        MotionKind parsed = MotionKind::Linear;
        VSTG_CHECK(parseMotionKind(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kLaserKindNames.size()); ++i)
    {
        const LaserKind value = static_cast<LaserKind>(i);
        LaserKind parsed = LaserKind::Straight;
        VSTG_CHECK(parseLaserKind(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kSpellEffectKindNames.size()); ++i)
    {
        const SpellEffectKind value = static_cast<SpellEffectKind>(i);
        SpellEffectKind parsed = SpellEffectKind::None;
        VSTG_CHECK(parseSpellEffectKind(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kResolutionModeNames.size()); ++i)
    {
        const ResolutionMode value = static_cast<ResolutionMode>(i);
        ResolutionMode parsed = ResolutionMode::Letterbox;
        VSTG_CHECK(parseResolutionMode(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }
    for (int i = 0; i < static_cast<int>(kCharacterRoleNames.size()); ++i)
    {
        const CharacterRole value = static_cast<CharacterRole>(i);
        CharacterRole parsed = CharacterRole::Player;
        VSTG_CHECK(parseCharacterRole(toString(value), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), i);
    }

    // Case-insensitive and camelCase authoring is accepted.
    EmitterType emitter = EmitterType::Ring;
    VSTG_CHECK(parseEmitterType("Spiral", emitter));
    VSTG_CHECK_EQ(emitter, EmitterType::Spiral);
    EnemyPath path = EnemyPath::LeftToRight;
    VSTG_CHECK(parseEnemyPath("leftToRight", path));
    VSTG_CHECK_EQ(path, EnemyPath::LeftToRight);
    Difficulty difficulty = Difficulty::Easy;
    VSTG_CHECK(parseDifficulty("LUNATIC", difficulty));
    VSTG_CHECK_EQ(difficulty, Difficulty::Lunatic);

    // Legacy v1 aliases and empty defaults.
    AimMode aim = AimMode::None;
    VSTG_CHECK(parseAimMode("aimed", aim));
    VSTG_CHECK_EQ(aim, AimMode::Player);
    VSTG_CHECK(parseAimMode("", aim));
    VSTG_CHECK_EQ(aim, AimMode::None);
    Side side = Side::Right;
    VSTG_CHECK(parseSide("", side));
    VSTG_CHECK_EQ(side, Side::Left);

    // Unknown names are rejected instead of silently becoming a default.
    VSTG_CHECK_FALSE(parseEmitterType("not-a-type", emitter));
    UiAction action = UiAction::None;
    VSTG_CHECK_FALSE(parseUiAction("not-an-action", action));
    VSTG_CHECK_FALSE(parseDifficulty("nightmare", difficulty));
}

// ===========================================================================
// Default documents
// ===========================================================================

VSTG_TEST (ContentSchemaDefaults)
{
    const DanmakuPattern pattern = ContentDatabase::makeDefaultPattern("test_pattern");
    VSTG_CHECK_EQ(pattern.id, std::string("test_pattern"));
    VSTG_CHECK_EQ(pattern.formatVersion, kFormatVersion);
    VSTG_CHECK_EQ(pattern.name.resolve("en"), std::string("test_pattern"));
    VSTG_CHECK_EQ(pattern.emitters.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(pattern.emitters[0].type, EmitterType::Ring);
    VSTG_CHECK_EQ(pattern.emitters[0].count, 12);
    VSTG_CHECK_EQ(pattern.emitters[1].aim, AimMode::Player);
    VSTG_CHECK_EQ(pattern.emitters[0].bullet.sprite, std::string("bullet_orb_red"));

    const Stage stage = ContentDatabase::makeDefaultStage("test_stage");
    VSTG_CHECK_EQ(stage.id, std::string("test_stage"));
    VSTG_CHECK_EQ(stage.length, 5400);
    VSTG_CHECK_EQ(stage.background, std::string("bg_forest"));
    VSTG_CHECK_EQ(stage.events.back().type, StageEventType::Clear);
    bool sawWave = false;
    bool sawBoss = false;
    for (const StageEvent &event: stage.events)
    {
        if (event.type == StageEventType::Wave)
        {
            sawWave = true;
            VSTG_CHECK(!event.wave.pattern.empty());
        }
        if (event.type == StageEventType::Boss)
        {
            sawBoss = true;
            VSTG_CHECK_EQ(event.boss.name.resolve("en"), std::string("Remilia"));
            VSTG_CHECK(event.boss.phases.size() >= 3);
            VSTG_CHECK(!event.boss.phases[1].spellCard.empty());
        }
    }
    VSTG_CHECK(sawWave);
    VSTG_CHECK(sawBoss);

    const Dialogue dialogue = ContentDatabase::makeDefaultDialogue("test_dialogue");
    VSTG_CHECK_EQ(dialogue.lines.size(), static_cast<std::size_t>(2));
    VSTG_CHECK(!dialogue.name.empty());

    const ScreenSpec title = ContentDatabase::makeDefaultScreen("test_title", ScreenKind::Title);
    VSTG_CHECK_EQ(title.kind, ScreenKind::Title);
    VSTG_CHECK(title.elements.size() >= 4);
    const ScreenSpec splash = ContentDatabase::makeDefaultScreen("test_splash", ScreenKind::Splash);
    VSTG_CHECK(splash.autoAdvanceTicks > 0);
    VSTG_CHECK_EQ(splash.nextScreen, std::string("title"));

    const Story story = ContentDatabase::makeDefaultStory("test_story");
    VSTG_CHECK_EQ(story.scenes.size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(story.endings.size(), static_cast<std::size_t>(1));
    VSTG_CHECK(story.scenes[0].nodes.size() >= 3);
    VSTG_CHECK_EQ(story.endings[0].id, std::string("ending_good"));

    const Character player =
            ContentDatabase::makeDefaultCharacter("test_player", CharacterRole::Player);
    VSTG_CHECK_EQ(player.role, CharacterRole::Player);
    VSTG_CHECK_EQ(player.portraits.size(), static_cast<std::size_t>(2));
    VSTG_CHECK_EQ(player.lives, 3);
    VSTG_CHECK_EQ(player.bombs, 3);
    VSTG_CHECK_EQ(player.portraits[0].frames.size(), static_cast<std::size_t>(2));
    const Character boss =
            ContentDatabase::makeDefaultCharacter("test_boss", CharacterRole::Boss);
    VSTG_CHECK_EQ(boss.role, CharacterRole::Boss);
    VSTG_CHECK_EQ(boss.portraits.size(), static_cast<std::size_t>(2));

    const BulletShape shape = ContentDatabase::makeDefaultShape("test_shape");
    VSTG_CHECK_EQ(shape.kind, ShapeKind::Star);
    VSTG_CHECK(shape.points.size() >= 8);
    VSTG_CHECK(!shape.name.empty());

    const BulletMotion motion = ContentDatabase::makeDefaultMotion("test_motion");
    VSTG_CHECK(!motion.speedExpression.empty());
    VSTG_CHECK(!motion.variables.empty());

    const LaserSpec laser = ContentDatabase::makeDefaultLaser("test_laser");
    VSTG_CHECK(laser.activeTicks > 0);
    VSTG_CHECK(laser.width > 0.0f);

    const AdvancedBulletSpec advanced = ContentDatabase::makeDefaultAdvanced("test_advanced");
    VSTG_CHECK(advanced.count > 1);
    VSTG_CHECK(advanced.splitCount > 0);

    const SpellCard spell = ContentDatabase::makeDefaultSpellCard("test_spell");
    VSTG_CHECK_EQ(spell.durationTicks, 1800);
    VSTG_CHECK(!spell.patternId.empty());
    VSTG_CHECK(!spell.owner.empty());

    const FontSpec font = ContentDatabase::makeDefaultFont("test_font");
    VSTG_CHECK(!font.usages.empty());
    VSTG_CHECK(font.pixelSize > 0.0f);

    const GameConfig config = ContentDatabase::makeDefaultGameConfig("test_config");
    VSTG_CHECK_EQ(config.keyBindings.size(), static_cast<std::size_t>(11));
    // Default key bindings use the platform independent key codes shared with
    // the project generator and the Config editor (not logical Button masks).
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
        for (std::size_t i = 0; i < config.keyBindings.size(); ++i)
        {
            VSTG_CHECK_EQ(config.keyBindings[i].action, std::string(expected[i].action));
            VSTG_CHECK_EQ(config.keyBindings[i].primary, expected[i].primary);
            VSTG_CHECK_EQ(config.keyBindings[i].secondary, expected[i].secondary);
        }
    }
    VSTG_CHECK_EQ(config.bgmStyles.size(), static_cast<std::size_t>(3));
    VSTG_CHECK_EQ(config.resolutionPresets.size(), static_cast<std::size_t>(3));
    VSTG_CHECK(!config.splashScreen.empty());
    VSTG_CHECK(!config.titleScreen.empty());
    VSTG_CHECK(!config.startupStage.empty());
    VSTG_CHECK_EQ(config.layout.preset, std::string("touhou_classic"));
    expectLayoutRect(config.layout.playfield, 0, 0, 960, 720);
    VSTG_CHECK(config.layout.sidebarVisible);
    expectLayoutRect(config.layout.sidebar, 960, 0, 320, 720);
    const ScreenLayoutMetrics defaultMetrics = layoutMetrics(config.layout);
    VSTG_CHECK_EQ(defaultMetrics.canvasWidth, 1280);
    VSTG_CHECK_EQ(defaultMetrics.canvasHeight, 720);

    const AudioAsset music =
            ContentDatabase::makeDefaultAudio("test_music", AudioCategory::Music);
    VSTG_CHECK(music.loop);
    VSTG_CHECK(music.volume > 0.0f);
    VSTG_CHECK(!music.path.empty());
    const AudioAsset fx = ContentDatabase::makeDefaultAudio("test_fx", AudioCategory::Sfx);
    VSTG_CHECK_FALSE(fx.loop);
}

// ===========================================================================
// Screen layout presets
// ===========================================================================

VSTG_TEST (ContentSchemaScreenLayoutPresets)
{
    const std::vector<std::string_view> ids = screenLayoutPresetIds();
    VSTG_REQUIRE(ids.size() == static_cast<std::size_t>(5));
    VSTG_CHECK_EQ(std::string(ids[0]), std::string("full_canvas"));
    VSTG_CHECK_EQ(std::string(ids[1]), std::string("touhou_classic"));
    VSTG_CHECK_EQ(std::string(ids[2]), std::string("touhou_wide"));
    VSTG_CHECK_EQ(std::string(ids[3]), std::string("pc98_classic"));
    VSTG_CHECK_EQ(std::string(ids[4]), std::string("custom"));

    // A default-constructed layout is the full_canvas preset.
    GameScreenLayout layout;
    VSTG_CHECK_EQ(layout.preset, std::string("full_canvas"));
    expectLayoutRect(layout.playfield, 0, 0, 960, 720);
    VSTG_CHECK_FALSE(layout.sidebarVisible);
    expectLayoutRect(layout.sidebar, 960, 0, 320, 720);
    VSTG_CHECK_EQ(layout.sidebarTexture, std::string(""));
    VSTG_CHECK(layout.sidebarTitle.empty());
    VSTG_CHECK_EQ(layout.hudOverlayScreen, std::string(""));
    VSTG_CHECK(layout.drawSidebarHud);
    VSTG_CHECK_FALSE(layout.showFrameBorder);
    ScreenLayoutMetrics metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 960);
    VSTG_CHECK_EQ(metrics.canvasHeight, 720);
    VSTG_CHECK_FALSE(metrics.sidebarVisible);
    expectLayoutRect(metrics.playfield, 0.0f, 0.0f, 960.0f, 720.0f);

    applyScreenLayoutPreset(layout, "full_canvas");
    VSTG_CHECK_EQ(layout.preset, std::string("full_canvas"));
    expectLayoutRect(layout.playfield, 0, 0, 960, 720);
    VSTG_CHECK_FALSE(layout.sidebarVisible);
    expectLayoutRect(layout.sidebar, 960, 0, 320, 720);
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 960);
    VSTG_CHECK_EQ(metrics.canvasHeight, 720);

    applyScreenLayoutPreset(layout, "touhou_classic");
    VSTG_CHECK_EQ(layout.preset, std::string("touhou_classic"));
    expectLayoutRect(layout.playfield, 0, 0, 960, 720);
    VSTG_CHECK(layout.sidebarVisible);
    expectLayoutRect(layout.sidebar, 960, 0, 320, 720);
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 1280);
    VSTG_CHECK_EQ(metrics.canvasHeight, 720);
    VSTG_CHECK(metrics.sidebarVisible);
    expectLayoutRect(metrics.playfield, 0.0f, 0.0f, 960.0f, 720.0f);
    expectLayoutRect(metrics.sidebar, 960.0f, 0.0f, 320.0f, 720.0f);

    applyScreenLayoutPreset(layout, "touhou_wide");
    VSTG_CHECK_EQ(layout.preset, std::string("touhou_wide"));
    expectLayoutRect(layout.playfield, 0, 0, 960, 720);
    VSTG_CHECK(layout.sidebarVisible);
    expectLayoutRect(layout.sidebar, 960, 0, 480, 720);
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 1440);
    VSTG_CHECK_EQ(metrics.canvasHeight, 720);
    expectLayoutRect(metrics.sidebar, 960.0f, 0.0f, 480.0f, 720.0f);

    applyScreenLayoutPreset(layout, "pc98_classic");
    VSTG_CHECK_EQ(layout.preset, std::string("pc98_classic"));
    expectLayoutRect(layout.playfield, 0, 0, 960, 720);
    VSTG_CHECK(layout.sidebarVisible);
    expectLayoutRect(layout.sidebar, 0, 720, 960, 140);
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 960);
    VSTG_CHECK_EQ(metrics.canvasHeight, 860);
    expectLayoutRect(metrics.sidebar, 0.0f, 720.0f, 960.0f, 140.0f);

    // Applying a preset resets geometry/flags but keeps authored appearance,
    // title and overlay references.
    layout.sidebarColor = Color{0.11f, 0.22f, 0.33f, 0.44f};
    layout.sidebarTexture = "custom_sidebar";
    layout.sidebarTitle = LocalizedText{std::string("Records")};
    layout.sidebarTitle.set("zh-CN", "记录");
    layout.hudOverlayScreen = "hud_screen";
    layout.drawSidebarHud = false;
    layout.showFrameBorder = true;
    layout.playfield = ScreenLayoutRect{12, 34, 200, 100};
    layout.sidebar = ScreenLayoutRect{220, 34, 80, 100};
    applyScreenLayoutPreset(layout, "touhou_wide");
    expectLayoutRect(layout.playfield, 0, 0, 960, 720);
    expectLayoutRect(layout.sidebar, 960, 0, 480, 720);
    expectNear(layout.sidebarColor.r, 0.11f);
    expectNear(layout.sidebarColor.a, 0.44f);
    VSTG_CHECK_EQ(layout.sidebarTexture, std::string("custom_sidebar"));
    VSTG_CHECK_EQ(layout.sidebarTitle.resolve("zh-CN"), std::string("记录"));
    VSTG_CHECK_EQ(layout.hudOverlayScreen, std::string("hud_screen"));
    VSTG_CHECK_FALSE(layout.drawSidebarHud);
    VSTG_CHECK(layout.showFrameBorder);

    // "custom" (and unknown ids) keeps the current geometry in place.
    const ScreenLayoutRect playfieldBefore = layout.playfield;
    const ScreenLayoutRect sidebarBefore = layout.sidebar;
    const bool visibleBefore = layout.sidebarVisible;
    applyScreenLayoutPreset(layout, "custom");
    VSTG_CHECK_EQ(layout.preset, std::string("custom"));
    expectLayoutRect(layout.playfield, playfieldBefore.x, playfieldBefore.y, playfieldBefore.width,
                     playfieldBefore.height);
    expectLayoutRect(layout.sidebar, sidebarBefore.x, sidebarBefore.y, sidebarBefore.width,
                     sidebarBefore.height);
    VSTG_CHECK_EQ(layout.sidebarVisible, visibleBefore);
    layout.playfield = ScreenLayoutRect{7, 8, 300, 200};
    applyScreenLayoutPreset(layout, "made_up_preset");
    VSTG_CHECK_EQ(layout.preset, std::string("custom"));
    expectLayoutRect(layout.playfield, 7, 8, 300, 200);
}

// ===========================================================================
// Screen layout metrics: bounding box and defensive behaviour
// ===========================================================================

VSTG_TEST (ContentSchemaScreenLayoutMetrics)
{
    GameScreenLayout layout;
    layout.preset = "custom";

    // Custom playfield only: the hidden sidebar is not part of the canvas.
    layout.playfield = ScreenLayoutRect{100, 50, 640, 480};
    layout.sidebarVisible = false;
    layout.sidebar = ScreenLayoutRect{5000, 5000, 10, 10};
    ScreenLayoutMetrics metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 740);
    VSTG_CHECK_EQ(metrics.canvasHeight, 530);
    VSTG_CHECK_FALSE(metrics.sidebarVisible);
    expectLayoutRect(metrics.playfield, 100.0f, 50.0f, 640.0f, 480.0f);

    // Sidebar to the left of a shifted playfield: canvas is the union extent.
    layout.playfield = ScreenLayoutRect{320, 0, 960, 720};
    layout.sidebarVisible = true;
    layout.sidebar = ScreenLayoutRect{0, 0, 320, 720};
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 1280);
    VSTG_CHECK_EQ(metrics.canvasHeight, 720);
    expectLayoutRect(metrics.sidebar, 0.0f, 0.0f, 320.0f, 720.0f);

    // Sidebar above the playfield.
    layout.playfield = ScreenLayoutRect{0, 140, 960, 720};
    layout.sidebar = ScreenLayoutRect{0, 0, 960, 140};
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 960);
    VSTG_CHECK_EQ(metrics.canvasHeight, 860);
    expectLayoutRect(metrics.playfield, 0.0f, 140.0f, 960.0f, 720.0f);

    // pc98_classic preset: bottom info bar.
    applyScreenLayoutPreset(layout, "pc98_classic");
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 960);
    VSTG_CHECK_EQ(metrics.canvasHeight, 860);
    expectLayoutRect(metrics.sidebar, 0.0f, 720.0f, 960.0f, 140.0f);

    // A hidden, oversized sidebar is ignored (pc98 playfield is 960x720).
    layout.sidebarVisible = false;
    layout.sidebar = ScreenLayoutRect{4000, 0, 4000, 4000};
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 960);
    VSTG_CHECK_EQ(metrics.canvasHeight, 720);

    // Negative sizes are treated as zero and the canvas is clamped to 320x240.
    layout.playfield = ScreenLayoutRect{0, 0, -100, -50};
    layout.sidebarVisible = true;
    layout.sidebar = ScreenLayoutRect{10, 20, -5, -7};
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 320);
    VSTG_CHECK_EQ(metrics.canvasHeight, 240);
    expectLayoutRect(metrics.playfield, 0.0f, 0.0f, 0.0f, 0.0f);
    expectLayoutRect(metrics.sidebar, 10.0f, 20.0f, 0.0f, 0.0f);

    // Fully empty geometry still yields a usable minimum canvas.
    layout.playfield = ScreenLayoutRect{};
    layout.sidebarVisible = false;
    layout.sidebar = ScreenLayoutRect{};
    metrics = layoutMetrics(layout);
    VSTG_CHECK_EQ(metrics.canvasWidth, 320);
    VSTG_CHECK_EQ(metrics.canvasHeight, 240);
}

// ===========================================================================
// Screen layout JSON serialization and back-compat
// ===========================================================================

VSTG_TEST (ContentSchemaScreenLayoutSerialization)
{
    const std::filesystem::path directory = vstgtest::makeTempDir("vstg_schema_layout");
    std::string error;
    const std::vector<std::string_view> ids = screenLayoutPresetIds();

    for (std::size_t i = 0; i < ids.size(); ++i)
    {
        GameConfig config = ContentDatabase::makeDefaultGameConfig("layout_config");
        applyScreenLayoutPreset(config.layout, ids[i]);
        if (ids[i] == "custom")
        {
            config.layout.playfield = ScreenLayoutRect{16, 24, 800, 560};
            config.layout.sidebarVisible = true;
            config.layout.sidebar = ScreenLayoutRect{816, 24, 304, 560};
        }
        config.layout.sidebarColor = Color{0.2f, 0.3f, 0.4f, 0.5f};
        config.layout.sidebarTexture = "sidebar_tex";
        config.layout.sidebarTitle = LocalizedText{std::string("Sidebar")};
        config.layout.sidebarTitle.set("ko", "사이드바");
        config.layout.hudOverlayScreen = "hud_overlay";
        config.layout.drawSidebarHud = false;
        config.layout.showFrameBorder = true;

        const std::filesystem::path first =
                directory / ("config_" + std::to_string(i) + ".json");
        const std::filesystem::path second =
                directory / ("config_" + std::to_string(i) + "_rt.json");
        VSTG_REQUIRE(ContentDatabase::saveGameConfigFile(first, config, &error));
        GameConfig loaded;
        VSTG_REQUIRE(ContentDatabase::loadGameConfigFile(first, loaded, &error));

        VSTG_CHECK_EQ(loaded.layout.preset, config.layout.preset);
        expectLayoutRect(loaded.layout.playfield, config.layout.playfield.x,
                         config.layout.playfield.y, config.layout.playfield.width,
                         config.layout.playfield.height);
        VSTG_CHECK_EQ(loaded.layout.sidebarVisible, config.layout.sidebarVisible);
        expectLayoutRect(loaded.layout.sidebar, config.layout.sidebar.x, config.layout.sidebar.y,
                         config.layout.sidebar.width, config.layout.sidebar.height);
        expectNear(loaded.layout.sidebarColor.r, 0.2f);
        expectNear(loaded.layout.sidebarColor.a, 0.5f);
        VSTG_CHECK_EQ(loaded.layout.sidebarTexture, std::string("sidebar_tex"));
        VSTG_CHECK_EQ(loaded.layout.sidebarTitle.resolve("ko"), std::string("사이드바"));
        VSTG_CHECK_EQ(loaded.layout.hudOverlayScreen, std::string("hud_overlay"));
        VSTG_CHECK_FALSE(loaded.layout.drawSidebarHud);
        VSTG_CHECK(loaded.layout.showFrameBorder);

        const ScreenLayoutMetrics metricsA = layoutMetrics(config.layout);
        const ScreenLayoutMetrics metricsB = layoutMetrics(loaded.layout);
        VSTG_CHECK_EQ(metricsA.canvasWidth, metricsB.canvasWidth);
        VSTG_CHECK_EQ(metricsA.canvasHeight, metricsB.canvasHeight);
        expectLayoutRect(metricsB.playfield, metricsA.playfield.x, metricsA.playfield.y,
                         metricsA.playfield.w, metricsA.playfield.h);
        expectLayoutRect(metricsB.sidebar, metricsA.sidebar.x, metricsA.sidebar.y,
                         metricsA.sidebar.w, metricsA.sidebar.h);

        // Serialize the re-loaded document again: exact deterministic bytes.
        VSTG_REQUIRE(ContentDatabase::saveGameConfigFile(second, loaded, &error));
        VSTG_CHECK_EQ(readFileText(first), readFileText(second));
    }

    // Serialized shape: camelCase layout object, rects as {x,y,width,height}.
    const std::string serialized = readFileText(directory / "config_1.json");
    VSTG_CHECK(containsText(serialized, "\"layout\""));
    VSTG_CHECK(containsText(serialized, "\"preset\": \"touhou_classic\""));
    VSTG_CHECK(containsText(serialized, "\"playfield\""));
    VSTG_CHECK(containsText(serialized, "\"width\": 960"));
    VSTG_CHECK(containsText(serialized, "\"sidebarVisible\": true"));
    VSTG_CHECK(containsText(serialized, "\"drawSidebarHud\": false"));
    VSTG_CHECK(containsText(serialized, "\"showFrameBorder\": true"));

    // Back-compat: a v2 GameConfig without a layout object loads as full_canvas.
    const std::filesystem::path legacyPath = directory / "legacy_config.json";
    vstgtest::writeTextFile(legacyPath,
                            R"({"formatVersion":2,"id":"legacy_layout",
                                "logicalWidth":960,"logicalHeight":720})");
    GameConfig legacy;
    VSTG_REQUIRE(ContentDatabase::loadGameConfigFile(legacyPath, legacy, &error));
    VSTG_CHECK_EQ(legacy.id, std::string("legacy_layout"));
    VSTG_CHECK_EQ(legacy.layout.preset, std::string("full_canvas"));
    expectLayoutRect(legacy.layout.playfield, 0, 0, 960, 720);
    VSTG_CHECK_FALSE(legacy.layout.sidebarVisible);
    const ScreenLayoutMetrics legacyMetrics = layoutMetrics(legacy.layout);
    VSTG_CHECK_EQ(legacyMetrics.canvasWidth, 960);
    VSTG_CHECK_EQ(legacyMetrics.canvasHeight, 720);

    // The same back-compat rule applies when the document is loaded through a
    // ContentDatabase content root.
    const std::filesystem::path root = vstgtest::makeTempDir("vstg_schema_layout_root");
    vstgtest::writeTextFile(root / "game.json",
                            R"({"formatVersion":2,"id":"layout_backcompat","tickRate":60,
                                "gameConfig":"legacy_layout"})");
    vstgtest::writeTextFile(root / "config" / "legacy_layout.json",
                            R"({"formatVersion":2,"id":"legacy_layout",
                                "logicalWidth":960,"logicalHeight":720})");
    ContentDatabase database;
    VSTG_REQUIRE(database.load(root, &error));
    const GameConfig *loadedLegacy = database.findGameConfig("legacy_layout");
    VSTG_REQUIRE(loadedLegacy != nullptr);
    VSTG_CHECK_EQ(loadedLegacy->layout.preset, std::string("full_canvas"));
    expectLayoutRect(loadedLegacy->layout.playfield, 0, 0, 960, 720);

    // An explicit camelCase layout object is read field-for-field.
    const std::filesystem::path explicitPath = directory / "explicit_config.json";
    vstgtest::writeTextFile(explicitPath, R"({
        "formatVersion": 2,
        "id": "explicit_layout",
        "layout": {
            "preset": "touhou_wide",
            "playfield": {"x": 0, "y": 0, "width": 960, "height": 720},
            "sidebarVisible": true,
            "sidebar": {"x": 960, "y": 0, "width": 480, "height": 720},
            "sidebarColor": [0.5, 0.4, 0.3, 1.0],
            "sidebarTexture": "wide_tex",
            "sidebarTitle": {"en": "Wide Sidebar"},
            "hudOverlayScreen": "hud_screen",
            "drawSidebarHud": false,
            "showFrameBorder": true
        }
    })");
    GameConfig explicitConfig;
    VSTG_REQUIRE(ContentDatabase::loadGameConfigFile(explicitPath, explicitConfig, &error));
    VSTG_CHECK_EQ(explicitConfig.layout.preset, std::string("touhou_wide"));
    expectLayoutRect(explicitConfig.layout.playfield, 0, 0, 960, 720);
    VSTG_CHECK(explicitConfig.layout.sidebarVisible);
    expectLayoutRect(explicitConfig.layout.sidebar, 960, 0, 480, 720);
    expectNear(explicitConfig.layout.sidebarColor.r, 0.5f);
    VSTG_CHECK_EQ(explicitConfig.layout.sidebarTexture, std::string("wide_tex"));
    VSTG_CHECK_EQ(explicitConfig.layout.sidebarTitle.resolve("en"), std::string("Wide Sidebar"));
    VSTG_CHECK_EQ(explicitConfig.layout.hudOverlayScreen, std::string("hud_screen"));
    VSTG_CHECK_FALSE(explicitConfig.layout.drawSidebarHud);
    VSTG_CHECK(explicitConfig.layout.showFrameBorder);

    vstgtest::removeTree(directory);
    vstgtest::removeTree(root);
}

VSTG_TEST (ContentSchemaStarterProjectIsPlayable)
{
    const std::filesystem::path root = vstgtest::makeTempDir("vstg_schema_starter");
    std::string error;
    VSTG_REQUIRE(writeStarterProject(root, error));

    ContentDatabase database;
    VSTG_REQUIRE(database.load(root, &error));
    VSTG_CHECK(error.empty());

    // Every document type is present.
    VSTG_CHECK(!database.characterIds().empty());
    VSTG_CHECK(!database.patternIds().empty());
    VSTG_CHECK(!database.stageIds().empty());
    VSTG_CHECK(!database.dialogueIds().empty());
    VSTG_CHECK(!database.screenIds().empty());
    VSTG_CHECK(!database.storyIds().empty());
    VSTG_CHECK(!database.fontIds().empty());
    VSTG_CHECK(!database.shapeIds().empty());
    VSTG_CHECK(!database.motionIds().empty());
    VSTG_CHECK(!database.laserIds().empty());
    VSTG_CHECK(!database.advancedIds().empty());
    VSTG_CHECK(!database.spellCardIds().empty());
    VSTG_CHECK(!database.gameConfigIds().empty());
    VSTG_CHECK(!database.audioIds().empty());

    // Manifest entry points resolve.
    const GameManifest &manifest = database.manifest();
    VSTG_CHECK(database.findScreen(manifest.splashScreen) != nullptr);
    VSTG_CHECK(database.findScreen(manifest.titleScreen) != nullptr);
    VSTG_CHECK(database.findStory(manifest.story) != nullptr);
    VSTG_CHECK(database.findStage(manifest.startupStage) != nullptr);
    VSTG_CHECK(database.findGameConfig(manifest.gameConfig) != nullptr);

    // Stage references resolve or are optional.
    const Stage *stage = database.findStage(manifest.startupStage);
    VSTG_REQUIRE(stage != nullptr);
    VSTG_CHECK(stage->events.size() >= 4);
    if (!stage->background.empty()) VSTG_CHECK(database.findBackground(stage->background) != nullptr);
    if (!stage->music.empty()) VSTG_CHECK(database.findAudio(stage->music) != nullptr);
    if (!stage->bossMusic.empty()) VSTG_CHECK(database.findAudio(stage->bossMusic) != nullptr);
    if (!stage->storyScene.empty()) VSTG_CHECK(database.findDialogue(stage->storyScene) != nullptr);
    for (const StageEvent &event: stage->events)
    {
        if (event.type == StageEventType::Wave && !event.wave.pattern.empty())
        {
            VSTG_CHECK(database.findPattern(event.wave.pattern) != nullptr);
        }
        if (event.type == StageEventType::Dialogue && !event.dialogue.empty())
        {
            VSTG_CHECK(database.findDialogue(event.dialogue) != nullptr);
        }
        if (event.type == StageEventType::Boss)
        {
            if (!event.boss.dialogue.empty()) { VSTG_CHECK(database.findDialogue(event.boss.dialogue) != nullptr); }
            for (const BossPhaseSpec &phase: event.boss.phases)
            {
                if (!phase.pattern.empty()) VSTG_CHECK(database.findPattern(phase.pattern) != nullptr);
                if (!phase.spellCard.empty()) { VSTG_CHECK(database.findSpellCard(phase.spellCard) != nullptr); }
            }
        }
    }

    // Story references resolve.
    const Story *story = database.findStory(manifest.story);
    VSTG_REQUIRE(story != nullptr);
    for (const StoryScene &scene: story->scenes)
    {
        if (!scene.backgroundId.empty()) VSTG_CHECK(database.findBackground(scene.backgroundId) != nullptr);
        if (!scene.musicId.empty()) VSTG_CHECK(database.findAudio(scene.musicId) != nullptr);
        for (const StoryNode &node: scene.nodes)
        {
            if (!node.speakerId.empty()) VSTG_CHECK(database.findCharacter(node.speakerId) != nullptr);
            if (!node.backgroundId.empty()) VSTG_CHECK(database.findBackground(node.backgroundId) != nullptr);
            if (!node.musicId.empty()) VSTG_CHECK(database.findAudio(node.musicId) != nullptr);
        }
    }
    for (const EndingSpec &ending: story->endings)
    {
        if (!ending.musicId.empty()) VSTG_CHECK(database.findAudio(ending.musicId) != nullptr);
        if (!ending.backgroundId.empty()) VSTG_CHECK(database.findBackground(ending.backgroundId) != nullptr);
        if (!ending.screenId.empty()) VSTG_CHECK(database.findScreen(ending.screenId) != nullptr);
    }

    // Config references resolve.
    const GameConfig *config = database.findGameConfig(manifest.gameConfig);
    VSTG_REQUIRE(config != nullptr);
    VSTG_CHECK(!config->keyBindings.empty());
    VSTG_CHECK(!config->bgmStyles.empty());
    for (const BgmStyleRule &rule: config->bgmStyles)
    {
        if (!rule.trackId.empty()) VSTG_CHECK(database.findAudio(rule.trackId) != nullptr);
    }
    if (!config->defaultFont.empty()) VSTG_CHECK(database.findFont(config->defaultFont) != nullptr);
    if (!config->splashScreen.empty()) VSTG_CHECK(database.findScreen(config->splashScreen) != nullptr);
    if (!config->titleScreen.empty()) VSTG_CHECK(database.findScreen(config->titleScreen) != nullptr);
    if (!config->story.empty()) VSTG_CHECK(database.findStory(config->story) != nullptr);
    if (!config->startupStage.empty()) VSTG_CHECK(database.findStage(config->startupStage) != nullptr);

    // Screens: UI element font/action references resolve where required.
    for (const auto &entry: database.screens())
    {
        const ScreenSpec &screen = entry.second;
        for (const UiElement &element: screen.elements)
        {
            if (!element.fontId.empty()) VSTG_CHECK(database.findFont(element.fontId) != nullptr);
            if (element.action == UiAction::ShowStory && !element.actionTarget.empty())
            {
                VSTG_CHECK(database.findStory(element.actionTarget) != nullptr);
            }
            if (element.action == UiAction::GotoScreen && !element.actionTarget.empty())
            {
                VSTG_CHECK(database.findScreen(element.actionTarget) != nullptr);
            }
        }
    }

    // Spell cards reference an existing character/pattern when authored.
    for (const auto &entry: database.spellCards())
    {
        const SpellCard &spell = entry.second;
        if (!spell.characterId.empty()) VSTG_CHECK(database.findCharacter(spell.characterId) != nullptr);
        if (!spell.patternId.empty()) VSTG_CHECK(database.findPattern(spell.patternId) != nullptr);
    }

    // The stage is finishable: the simulation agrees with the authored length.
    VSTG_CHECK(stage->events.back().tick <= stage->length);

    vstgtest::removeTree(root);
}

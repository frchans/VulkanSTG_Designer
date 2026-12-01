#pragma once

// =============================================================================
// VulkanSTG content model (schema v2)
//
// Versioned, data-driven content shared by the Designer, the game runtime and
// the toolchain. Everything a creator authors lives in one of these structures;
// the ContentDatabase serializes them to JSON under the project content root.
//
// Units and conventions
//   * Angles in authored structures are DEGREES unless the field says radians.
//   * Positions are logical pixels in the 960x720-authored playfield space
//     (the actual logical size comes from GameManifest, default 960x720).
//   * Durations are integer ticks at GameManifest::tickRate (default 60 Hz).
//   * Texture / audio / font references are ids or content-relative paths;
//     never absolute paths, so projects stay portable.
//   * User visible strings are LocalizedText so every document supports the
//     five shipped locales: en, zh-CN, zh-TW, ja, ko.
// =============================================================================

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "vstg/core/Math.hpp"

namespace vstg::data
{
    inline constexpr int kFormatVersion = 2;
    inline constexpr int kMinSupportedFormatVersion = 1;

    // The locales the engine and editor guarantee. Order is the editor's display
    // order (English first so missing translations are obvious).
    inline constexpr std::array<std::string_view, 5> kLocales{"en", "zh-CN", "zh-TW", "ja", "ko"};
    inline constexpr std::string_view kDefaultLocale = "en";

    // -----------------------------------------------------------------------------
    // Localized text
    // -----------------------------------------------------------------------------

    // A string that can differ per locale. Missing entries fall back to English,
    // then to the first authored entry, then to `fallback`.
    struct LocalizedText
    {
        std::map<std::string, std::string> byLocale{};

        LocalizedText() = default;

        explicit LocalizedText(std::string english) { byLocale[std::string(kDefaultLocale)] = std::move(english); }

        [[nodiscard]] bool empty() const noexcept { return byLocale.empty(); }

        [[nodiscard]] bool has(std::string_view locale) const
        {
            return byLocale.find(std::string(locale)) != byLocale.end();
        }

        [[nodiscard]] const std::string &get(std::string_view locale) const;

        [[nodiscard]] std::string resolve(std::string_view locale) const;

        void set(std::string_view locale, std::string value);

        // Returns the authored locales in kLocales order, then any extras.
        [[nodiscard]] std::vector<std::string> locales() const;
    };

    // -----------------------------------------------------------------------------
    // Enumerations
    // -----------------------------------------------------------------------------

    enum class Difficulty : int { Easy = 0, Normal = 1, Hard = 2, Lunatic = 3 };

    enum class Side { Left, Right, Center };

    enum class EmitterType { Ring, Fan, Aimed, Random, Spiral, Burst, Laser };

    enum class AimMode { None, Player, PlayerLead, Fixed, Random };

    enum class EnemyPath { LeftToRight, RightToLeft, TopCenter, SineLeft, SineRight, Custom };

    enum class StageEventType { Wave, Dialogue, Boss, Clear, Music, Effect, SpellCard, Wait };

    // New in schema v2 -------------------------------------------------------------

    enum class AudioCategory { Music, Sfx, Ambience, Voice };

    enum class ScreenKind { Splash, Title, MainMenu, StageSelect, Hud, Pause, GameOver, Story, Ending, Custom };

    enum class UiElementKind { Label, Button, Image, Bar, Panel, Spacer };

    enum class UiAction { None, StartGame, Continue, Resume, Restart, Quit, GotoScreen, ShowStory, OpenSettings, Back };

    enum class StoryNodeKind { Line, Choice, Jump, End, Ending, MusicChange, BackgroundChange, Effect, Wait };

    enum class ShapeKind { Texture, Circle, Ellipse, Polygon, Ring, Star, Capsule };

    enum class MotionKind { Linear, Accelerate, Curve, Sinusoidal, Homing, Parametric };

    enum class LaserKind { Straight, Rotating, Sweeping, Homing, Bent };

    enum class SpellEffectKind { None, Flash, Shake, Tint, Slowdown, Overlay, Combined };

    enum class ResolutionMode { Letterbox, Stretch, IntegerScale };

    enum class CharacterRole { Player, Boss, Midboss, Enemy, Narrator, Extra };

    // -----------------------------------------------------------------------------
    // Game manifest  (Content/game.json)
    // -----------------------------------------------------------------------------

    struct GameManifest
    {
        int formatVersion{kFormatVersion};
        std::string id{"game"};
        LocalizedText title{"Vulkan STG"};
        int logicalWidth{960};
        int logicalHeight{720};
        int tickRate{60};
        std::string defaultLocale{std::string(kDefaultLocale)};
        std::vector<std::string> locales{"en", "zh-CN", "zh-TW", "ja", "ko"};

        // Entry points. Empty ids fall back to the first authored document.
        std::string splashScreen{};
        std::string titleScreen{};
        std::string story{};
        std::string startupStage{};
        std::string gameConfig{"default"};

        // Legacy v1 convenience lists kept for round-tripping.
        std::vector<std::string> characters{};
        std::vector<std::string> stages{};
    };

    // -----------------------------------------------------------------------------
    // Project manifest  (<project>/project.vstg.json)
    // -----------------------------------------------------------------------------

    // Editor level description of a project folder. The game runtime only needs
    // contentRoot + entry points, but the Designer and the build toolchain use the
    // build fields to generate/compile the standalone game.
    struct ProjectManifest
    {
        int formatVersion{1};
        std::string projectId{};
        LocalizedText name{"Untitled STG"};
        std::string engineVersion{"2.0.0"};
        std::string contentRoot{"Content"};
        std::string sourceRoot{"Source"};
        std::string buildRoot{"Builds"};
        std::string cacheRoot{"Cache"};
        std::string enginePath{}; // absolute or project-relative engine location
        bool vendoredEngine{true}; // project carries its own engine copy
        std::string defaultLocale{std::string(kDefaultLocale)};
        std::vector<std::string> locales{"en", "zh-CN", "zh-TW", "ja", "ko"};
        std::string gameManifest{"Content/game.json"};
        std::string buildPreset{"release"};
    };

    // -----------------------------------------------------------------------------
    // Audio library  (Content/audio/*.json)
    // -----------------------------------------------------------------------------

    struct AudioAsset
    {
        int formatVersion{kFormatVersion};
        std::string id{"audio"};
        LocalizedText title{};
        std::string path{}; // content-relative: audio/bgm/track01.ogg
        AudioCategory category{AudioCategory::Music};
        float volume{1.0f};
        bool loop{true};
        float fadeInTicks{0.0f};
        float fadeOutTicks{0.0f};
        // Style tags drive BGM style switching: "calm", "battle", "boss", "spell".
        std::vector<std::string> styleTags{};
        int loopStartTick{0};
        int durationTicks{0};
    };

    // -----------------------------------------------------------------------------
    // Bullets, shapes, motion and advanced patterns
    // -----------------------------------------------------------------------------

    struct BulletSpec
    {
        std::string sprite{"bullet_orb_red"};
        Color color{1.0f, 0.35f, 0.35f, 1.0f};
        float size{12.0f};
        float hitbox{2.6f};
        float grazeRadius{10.0f};
        int lifetime{420};
        std::string shapeId{}; // v2: reference BulletShape; sprite used when empty
    };

    struct EmitterSpec
    {
        std::string id{"emitter"};
        EmitterType type{EmitterType::Ring};
        int startTick{0};
        int duration{120};
        int interval{6};
        int count{12};
        float angle{0.0f}; // degrees
        float spread{360.0f}; // degrees
        float speed{2.6f}; // pixels / tick
        float speedJitter{0.0f};
        float angleJitter{0.0f};
        float accel{0.0f};
        float maxSpeed{0.0f};
        float angularVelocity{0.0f}; // degrees / tick
        AimMode aim{AimMode::None};
        float spinPerWave{6.0f}; // degrees added per wave
        float aimSpread{0.0f}; // degrees of random spread when aiming
        int aimLeadTicks{0}; // predictive aiming
        Vec2f origin{0.0f, 0.0f};
        BulletSpec bullet{};

        // v2 references. Empty = use the inline BulletSpec / built-in behaviour.
        std::string shapeId{};
        std::string motionId{};
        std::string laserId{};
        std::string advancedId{};
    };

    struct DanmakuPattern
    {
        int formatVersion{kFormatVersion};
        std::string id{"pattern"};
        LocalizedText name{"Pattern"};
        bool loop{false};
        std::vector<EmitterSpec> emitters{};
    };

    // A user authored bullet shape. `math`-driven shapes may reference a polygon
    // generated by the Designer from a parametric expression.
    struct BulletShape
    {
        int formatVersion{kFormatVersion};
        std::string id{"shape"};
        LocalizedText name{"Shape"};
        ShapeKind kind{ShapeKind::Texture};
        std::string texture{}; // content-relative texture path when kind == Texture
        Color color{1.0f, 0.4f, 0.5f, 1.0f};
        float radius{7.0f};
        float outline{0.0f};
        bool additive{false};
        int sides{6}; // polygons / stars
        float innerRadius{0.0f};
        std::vector<Vec2f> points{}; // normalised [-1,1] polygon hull
        std::string generatorExpression{}; // optional math expression producing points
    };

    // User authored motion function. Expressions are parsed by the Designer into a
    // safe AST, validated, and compiled for preview and code generation.
    struct BulletMotion
    {
        int formatVersion{kFormatVersion};
        std::string id{"motion"};
        LocalizedText name{"Motion"};
        MotionKind kind{MotionKind::Linear};
        // Expressions over: t (ticks since spawn), tick, speed, angle, x, y,
        // playerX, playerY. Empty expression = neutral.
        std::string speedExpression{};
        std::string angleExpression{};
        std::string accelExpression{};
        std::string xExpression{};
        std::string yExpression{};
        std::string sizeExpression{};
        std::string latexSource{}; // LaTeX the author typed, for reference
        std::vector<std::string> variables{"t", "speed", "angle", "x", "y", "playerX", "playerY"};
    };

    struct LaserSpec
    {
        int formatVersion{kFormatVersion};
        std::string id{"laser"};
        LocalizedText name{"Laser"};
        LaserKind kind{LaserKind::Straight};
        float width{14.0f};
        float length{480.0f};
        int warmupTicks{30};
        int activeTicks{120};
        int cooldownTicks{60};
        float rotateSpeed{0.0f}; // degrees / tick
        float lengthSpeed{0.0f}; // pixels / tick
        bool hitboxEnabled{true};
        bool grazeEnabled{true};
        std::string texture{};
        Color color{1.0f, 0.3f, 0.6f, 0.9f};
        float warmupAlpha{0.25f};
        std::string motionId{};
    };

    struct AdvancedBulletSpec
    {
        int formatVersion{kFormatVersion};
        std::string id{"advanced"};
        LocalizedText name{"Advanced Bullet"};
        std::string shapeId{};
        std::string motionId{};
        AimMode aim{AimMode::None};
        float aimSpread{0.0f};
        int aimLeadTicks{0};
        int count{1};
        float spread{0.0f};
        float speed{2.6f};
        float accel{0.0f};
        float maxSpeed{0.0f};
        float angularVelocity{0.0f};
        int lifetime{420};
        float hitbox{2.6f};
        float grazeRadius{10.0f};
        // Secondary split (a bullet that spawns more bullets mid-flight).
        std::string splitShapeId{};
        int splitAtTick{0};
        int splitCount{0};
        float splitSpeed{0.0f};
        float splitSpread{360.0f};
    };

    struct SpellCard
    {
        int formatVersion{kFormatVersion};
        std::string id{"spell"};
        LocalizedText name{"Spell Card"};
        LocalizedText owner{};
        std::string characterId{};
        std::string patternId{};
        int durationTicks{1800};
        int hp{1000};
        int bonus{1000000};
        bool timeOut{false};
        std::string backgroundTexture{};
        Color backgroundTint{0.4f, 0.2f, 0.7f, 0.55f};
        std::string portraitExpression{};
        SpellEffectKind effectKind{SpellEffectKind::None};
        // Effect parameters (interpreted according to effectKind).
        float flashStrength{0.8f};
        int flashTicks{30};
        float shakeStrength{6.0f};
        int shakeTicks{40};
        Color tint{1.0f, 1.0f, 1.0f, 1.0f};
        float tintAlpha{0.0f};
        int slowdownTicks{0};
        std::string overlayTexture{};
        std::string startSfx{};
        std::string declareVoice{};
        std::string bgmStyle{"spell"};
    };

    // -----------------------------------------------------------------------------
    // Characters, portraits and animation
    // -----------------------------------------------------------------------------

    struct PortraitFrame
    {
        std::string texture{};
        int durationTicks{6};
    };

    // One portrait expression (normal, smile, angry, ...). A single texture plus an
    // optional frame animation (blink, idle loop).
    struct PortraitExpression
    {
        std::string id{"normal"};
        LocalizedText label{};
        std::string texture{};
        std::vector<PortraitFrame> frames{};
        bool loop{false};
        float scale{1.0f};
        Vec2f offset{0.0f, 0.0f};
        float anchorX{0.5f};
        float anchorY{1.0f};
    };

    struct Character
    {
        int formatVersion{kFormatVersion};
        std::string id{"reimu"};
        LocalizedText name{"Reimu"};
        CharacterRole role{CharacterRole::Player};
        std::string sprite{"player_reimu"};
        std::string focusSprite{"player_reimu_focus"};
        float speed{4.2f};
        float focusSpeed{2.2f};
        float hitbox{3.0f};
        int lives{3};
        int bombs{3};
        std::string defaultFont{};
        Color nameColor{1.0f, 1.0f, 1.0f, 1.0f};
        std::vector<PortraitExpression> portraits{};
    };

    struct ShotSpec
    {
        std::string sprite{"bullet_player"};
        float damage{1.0f};
        int cooldown{4};
        int streams{2};
        float spread{8.0f}; // degrees between streams
        float speed{14.0f}; // pixels / tick
        Color color{1.0f, 0.45f, 0.55f, 1.0f};
    };

    struct BombSpec
    {
        int duration{180}; // ticks of invulnerability
        float radius{280.0f};
        Color color{0.8f, 0.7f, 1.0f, 0.7f};
    };

    // -----------------------------------------------------------------------------
    // Backgrounds, dialogue, stages
    // -----------------------------------------------------------------------------

    struct BgLayer
    {
        std::string texture{"bg_layer"};
        Vec2f scroll{0.0f, 0.15f}; // pixels / tick, fractional allowed
        bool repeat{true};
        float alpha{0.85f};
        Color tint{1.0f, 1.0f, 1.0f, 1.0f};
        float scale{1.0f};
        Vec2f offset{0.0f, 0.0f};
    };

    struct Background
    {
        int formatVersion{kFormatVersion};
        std::string id{"bg"};
        LocalizedText name{"Background"};
        Color topColor{0.03f, 0.02f, 0.08f, 1.0f};
        Color bottomColor{0.10f, 0.04f, 0.16f, 1.0f};
        int starCount{90};
        float starSpeed{18.0f};
        Color starColor{1.0f, 0.9f, 0.8f, 0.7f};
        std::vector<BgLayer> layers{};
    };

    struct DialogueLine
    {
        std::string speaker{"Reimu"};
        std::string portrait{"portrait_reimu"};
        Side side{Side::Left};
        LocalizedText text{"..."};
        int duration{150}; // ticks; 0 = wait for input
        std::string fontId{};
        std::string voiceId{};
        std::string expression{"normal"};
    };

    struct Dialogue
    {
        int formatVersion{kFormatVersion};
        std::string id{"dialogue"};
        LocalizedText name{"Dialogue"};
        std::vector<DialogueLine> lines{};
    };

    struct WaveSpec
    {
        std::string sprite{"enemy_fairy"};
        std::string pattern{};
        int count{1};
        int spawnInterval{30};
        int hp{30};
        EnemyPath path{EnemyPath::LeftToRight};
        Vec2f start{80.0f, 160.0f};
        Vec2f end{880.0f, 160.0f};
        float speed{1.6f};
        std::string dropItem{"point"};
        std::string music{};
        std::string sfx{};
    };

    struct BossPhaseSpec
    {
        int hp{1000};
        int duration{1200};
        std::string pattern{};
        std::string spellCard{};
        LocalizedText label{};
    };

    struct BossSpec
    {
        std::string characterId{};
        std::string sprite{"boss_remilia"};
        LocalizedText name{"Boss"};
        int hp{3000};
        std::string dialogue{};
        Vec2f enter{480.0f, 180.0f};
        std::string music{};
        std::string bgmStyle{"boss"};
        std::vector<BossPhaseSpec> phases{};
    };

    struct StageEvent
    {
        int tick{0};
        StageEventType type{StageEventType::Wave};
        std::string dialogue{}; // type == Dialogue
        std::string music{}; // type == Music
        std::string effect{}; // type == Effect
        WaveSpec wave{}; // type == Wave
        BossSpec boss{}; // type == Boss
        std::string spellCard{}; // type == SpellCard
        int duration{0}; // type == Wait
    };

    struct Stage
    {
        int formatVersion{kFormatVersion};
        std::string id{"stage"};
        LocalizedText name{"Stage"};
        std::string background{"bg"};
        std::string music{};
        std::string bossMusic{};
        std::string bgmStyle{"calm"};
        int length{5400};
        Vec2f playerSpawn{480.0f, 640.0f};
        std::string storyScene{}; // pre-boss dialogue scene
        std::string endingId{}; // optional ending after clear
        std::vector<StageEvent> events{};
    };

    // -----------------------------------------------------------------------------
    // Screens / UI  (title, splash, menus, HUD, pause, ending screens)
    // -----------------------------------------------------------------------------

    struct UiElement
    {
        std::string id{"element"};
        UiElementKind kind{UiElementKind::Button};
        LocalizedText text{};
        std::string texture{};
        Rect rect{0.0f, 0.0f, 200.0f, 48.0f};
        float rotation{0.0f};
        Color color{1.0f, 1.0f, 1.0f, 1.0f};
        Color textColor{1.0f, 1.0f, 1.0f, 1.0f};
        std::string fontId{};
        float fontSize{20.0f};
        int zOrder{0};
        bool visible{true};
        UiAction action{UiAction::None};
        std::string actionTarget{}; // screen id / story id
        std::string visibleFlag{};
        std::string name{}; // element name for the outline view
        float value{1.0f}; // Bar fill 0..1
        Color barColor{0.9f, 0.3f, 0.4f, 1.0f};
    };

    struct ScreenSpec
    {
        int formatVersion{kFormatVersion};
        std::string id{"screen"};
        LocalizedText title{};
        ScreenKind kind{ScreenKind::Custom};
        std::string background{};
        std::string music{};
        std::string ambience{};
        std::vector<UiElement> elements{};
        int autoAdvanceTicks{0}; // Splash: 0 = wait for input
        std::string nextScreen{};
        std::string skipAction{"confirm"};
        float fadeInTicks{0.0f};
        float fadeOutTicks{0.0f};
        bool drawGameWorld{false}; // HUD-style screens draw the stage behind UI
    };

    // -----------------------------------------------------------------------------
    // Story / endings
    // -----------------------------------------------------------------------------

    struct StoryChoice
    {
        LocalizedText text{};
        std::string targetScene{};
        std::string setFlag{};
        std::string requireFlag{};
    };

    struct StoryNode
    {
        StoryNodeKind kind{StoryNodeKind::Line};
        std::string speakerId{}; // character id
        std::string expression{"normal"};
        Side side{Side::Left};
        LocalizedText text{};
        std::string fontId{};
        int autoAdvanceTicks{0}; // 0 = wait for input
        std::string voiceId{};
        std::string backgroundId{};
        std::string musicId{};
        std::string effectId{};
        std::vector<StoryChoice> choices{};
        std::string targetScene{};
        std::string setFlag{};
        std::string requireFlag{};
        std::string endingId{};
        int waitTicks{30};
    };

    struct StoryScene
    {
        std::string id{"scene"};
        LocalizedText name{};
        std::string backgroundId{};
        std::string musicId{};
        std::vector<StoryNode> nodes{};
    };

    struct EndingSpec
    {
        std::string id{"ending"};
        LocalizedText title{};
        LocalizedText description{};
        std::string condition{}; // flag expression, empty = always reachable
        std::string sceneId{}; // story scene played for this ending
        std::string screenId{}; // ending screen kind == Ending
        std::string musicId{};
        std::string backgroundId{};
        std::string imageTexture{};
        bool trueEnding{false};
        int sortOrder{0};
    };

    struct Story
    {
        int formatVersion{kFormatVersion};
        std::string id{"story"};
        LocalizedText title{};
        std::string startScene{};
        std::vector<StoryScene> scenes{};
        std::vector<EndingSpec> endings{};
    };

    // -----------------------------------------------------------------------------
    // Fonts
    // -----------------------------------------------------------------------------

    struct FontSpec
    {
        int formatVersion{kFormatVersion};
        std::string id{"font"};
        LocalizedText name{"Game Font"};
        std::string family{"Sans"};
        std::string file{}; // content-relative: fonts/NotoSansSC-Regular.otf
        float pixelSize{24.0f};
        int weight{400};
        bool italic{false};
        bool pixelArt{false}; // nearest-neighbour sampling
        float lineHeight{1.25f};
        float letterSpacing{0.0f};
        std::vector<std::string> locales{}; // locales this font is used for
        std::vector<std::string> usages{"ui"}; // ui, hud, story, ending, splash
        std::string fallbackId{};
    };

    // -----------------------------------------------------------------------------
    // Game configuration  (Content/config/*.json)
    // -----------------------------------------------------------------------------

    struct KeyBinding
    {
        std::string action{"shoot"}; // shoot, bomb, focus, pause, up/down/left/right, skip, confirm, cancel
        // Platform independent key codes shared by the runtime, the project
        // generator and the Config editor: letter keys use their uppercase ASCII
        // code (W=87, A=65, S=83, D=68, Z=90, X=88) and control keys use the
        // generator's table (Shift=16, Esc=27, Tab=9, Enter=13, Backspace=8).
        int primary{0};
        int secondary{0};
    };

    // Background music style switching rule. When the runtime enters `style` and a
    // higher priority rule matches, it crossfades to `trackId`.
    struct BgmStyleRule
    {
        std::string style{"battle"};
        std::string trackId{};
        int fadeTicks{60};
        int priority{0};
        std::string requireFlag{};
    };

    struct ResolutionPreset
    {
        LocalizedText label{};
        int width{960};
        int height{720};
        bool simulateHighDpi{false};
    };

    // -----------------------------------------------------------------------------
    // Game screen layout  (GameConfig::layout)
    //
    // The canvas the standalone game and the previews render into is larger than
    // the 960x720 playfield when a sidebar is visible. Coordinates are integer
    // logical pixels relative to the canvas origin (0,0); the authored playfield
    // keeps the game's own logical coordinate space.
    // -----------------------------------------------------------------------------

    struct ScreenLayoutRect
    {
        int x{0};
        int y{0};
        int width{0};
        int height{0};
    };

    struct GameScreenLayout
    {
        // Built-in preset id: "full_canvas" | "touhou_classic" | "touhou_wide"
        //                      | "pc98_classic" | "custom"
        std::string preset{"full_canvas"};
        ScreenLayoutRect playfield{0, 0, 960, 720}; // game area inside the canvas
        bool sidebarVisible{false};
        ScreenLayoutRect sidebar{960, 0, 320, 720};
        Color sidebarColor{0.06f, 0.05f, 0.08f, 1.0f};
        std::string sidebarTexture{};
        LocalizedText sidebarTitle{};
        // Optional ScreenSpec id whose UiElements are drawn over the sidebar HUD.
        std::string hudOverlayScreen{};
        bool drawSidebarHud{true};
        bool showFrameBorder{false}; // thin decorative frame
    };

    // Resolved geometry for the current GameScreenLayout: the canvas is the
    // bounding box of the playfield and the (visible) sidebar, clamped to 320x240.
    struct ScreenLayoutMetrics
    {
        int canvasWidth{960};
        int canvasHeight{720};
        Rect playfield{};
        Rect sidebar{};
        bool sidebarVisible{false};
    };

    struct GameConfig
    {
        int formatVersion{kFormatVersion};
        std::string id{"default"};
        LocalizedText title{};

        // Display
        int logicalWidth{960};
        int logicalHeight{720};
        ResolutionMode resolutionMode{ResolutionMode::Letterbox};
        std::vector<ResolutionPreset> resolutionPresets{};
        bool vsync{true};
        int frameRateLimit{0}; // 0 = unlimited (display rate)
        bool integerScaling{false};

        // Audio
        float masterVolume{0.9f};
        float musicVolume{0.8f};
        float sfxVolume{0.9f};
        float voiceVolume{1.0f};
        bool bgmCrossFade{true};
        int bgmFadeTicks{60};
        std::vector<BgmStyleRule> bgmStyles{};

        // Input
        std::vector<KeyBinding> keyBindings{};
        bool allowPlayerRebinding{true};
        int arrowKeyMode{0}; // 0 = move, 1 = shoot (Touhou style)

        // Gameplay
        int startingLives{3};
        int startingBombs{3};
        Difficulty defaultDifficulty{Difficulty::Normal};
        bool showHitbox{true};
        float hitboxVisualScale{1.0f};
        int continueCount{3};

        // Startup flow
        std::string splashScreen{};
        std::string titleScreen{};
        std::string story{};
        std::string startupStage{};
        std::string endingScreen{};
        std::string defaultFont{};

        // Game screen layout (playfield + optional sidebar). Missing in v1/v2 files
        // written before the layout model existed; loading falls back to
        // full_canvas defaults.
        GameScreenLayout layout{};
    };

    // -----------------------------------------------------------------------------
    // Screen layout helpers
    // -----------------------------------------------------------------------------

    // Resolves the authored layout into canvas size and concrete rectangles.
    // Negative rect sizes are treated as zero so malformed documents cannot produce
    // a negative canvas. The canvas is clamped to at least 320x240.
    [[nodiscard]] ScreenLayoutMetrics layoutMetrics(const GameScreenLayout &layout) noexcept;

    // Applies one of the built-in presets in place (geometry + sidebar visibility),
    // preserving authored colors, textures, titles, overlay ids and flags. Unknown
    // ids (including "custom") keep the current geometry and set preset = "custom".
    void applyScreenLayoutPreset(GameScreenLayout &layout, std::string_view presetId);

    // Shipped preset ids in editor display order.
    [[nodiscard]] std::vector<std::string_view> screenLayoutPresetIds();

    // -----------------------------------------------------------------------------
    // String conversion helpers
    // -----------------------------------------------------------------------------

    std::string_view toString(Difficulty value) noexcept;

    std::string_view toString(Side value) noexcept;

    std::string_view toString(EmitterType value) noexcept;

    std::string_view toString(AimMode value) noexcept;

    std::string_view toString(EnemyPath value) noexcept;

    std::string_view toString(StageEventType value) noexcept;

    std::string_view toString(AudioCategory value) noexcept;

    std::string_view toString(ScreenKind value) noexcept;

    std::string_view toString(UiElementKind value) noexcept;

    std::string_view toString(UiAction value) noexcept;

    std::string_view toString(StoryNodeKind value) noexcept;

    std::string_view toString(ShapeKind value) noexcept;

    std::string_view toString(MotionKind value) noexcept;

    std::string_view toString(LaserKind value) noexcept;

    std::string_view toString(SpellEffectKind value) noexcept;

    std::string_view toString(ResolutionMode value) noexcept;

    std::string_view toString(CharacterRole value) noexcept;

    bool parseDifficulty(std::string_view text, Difficulty &out) noexcept;

    bool parseSide(std::string_view text, Side &out) noexcept;

    bool parseEmitterType(std::string_view text, EmitterType &out) noexcept;

    bool parseAimMode(std::string_view text, AimMode &out) noexcept;

    bool parseEnemyPath(std::string_view text, EnemyPath &out) noexcept;

    bool parseStageEventType(std::string_view text, StageEventType &out) noexcept;

    bool parseAudioCategory(std::string_view text, AudioCategory &out) noexcept;

    bool parseScreenKind(std::string_view text, ScreenKind &out) noexcept;

    bool parseUiElementKind(std::string_view text, UiElementKind &out) noexcept;

    bool parseUiAction(std::string_view text, UiAction &out) noexcept;

    bool parseStoryNodeKind(std::string_view text, StoryNodeKind &out) noexcept;

    bool parseShapeKind(std::string_view text, ShapeKind &out) noexcept;

    bool parseMotionKind(std::string_view text, MotionKind &out) noexcept;

    bool parseLaserKind(std::string_view text, LaserKind &out) noexcept;

    bool parseSpellEffectKind(std::string_view text, SpellEffectKind &out) noexcept;

    bool parseResolutionMode(std::string_view text, ResolutionMode &out) noexcept;

    bool parseCharacterRole(std::string_view text, CharacterRole &out) noexcept;

    constexpr std::array<std::string_view, 4> kDifficultyNames{"Easy", "Normal", "Hard", "Lunatic"};
    constexpr std::array<std::string_view, 7> kEmitterTypeNames{
        "ring", "fan", "aimed", "random", "spiral", "burst", "laser"
    };
    constexpr std::array<std::string_view, 5> kAimModeNames{"none", "player", "player_lead", "fixed", "random"};
    constexpr std::array<std::string_view, 6> kEnemyPathNames{
        "left_to_right", "right_to_left", "top_center", "sine_left", "sine_right", "custom"
    };
    constexpr std::array<std::string_view, 8> kEventTypeNames{
        "wave", "dialogue", "boss", "clear", "music", "effect", "spellcard", "wait"
    };
    constexpr std::array<std::string_view, 3> kSideNames{"left", "right", "center"};
    constexpr std::array<std::string_view, 4> kAudioCategoryNames{"music", "sfx", "ambience", "voice"};
    constexpr std::array<std::string_view, 10> kScreenKindNames{
        "splash", "title", "main_menu", "stage_select", "hud", "pause", "game_over", "story", "ending", "custom"
    };
    constexpr std::array<std::string_view, 6> kUiElementKindNames{"label", "button", "image", "bar", "panel", "spacer"};
    constexpr std::array<std::string_view, 10> kUiActionNames{
        "none", "start_game", "continue", "resume", "restart", "quit", "goto_screen", "show_story", "open_settings",
        "back"
    };
    constexpr std::array<std::string_view, 9> kStoryNodeKindNames{
        "line", "choice", "jump", "end", "ending", "music_change", "background_change", "effect", "wait"
    };
    constexpr std::array<std::string_view, 7> kShapeKindNames{
        "texture", "circle", "ellipse", "polygon", "ring", "star", "capsule"
    };
    constexpr std::array<std::string_view, 6> kMotionKindNames{
        "linear", "accelerate", "curve", "sinusoidal", "homing", "parametric"
    };
    constexpr std::array<std::string_view, 5> kLaserKindNames{"straight", "rotating", "sweeping", "homing", "bent"};
    constexpr std::array<std::string_view, 7> kSpellEffectKindNames{
        "none", "flash", "shake", "tint", "slowdown", "overlay", "combined"
    };
    constexpr std::array<std::string_view, 3> kResolutionModeNames{"letterbox", "stretch", "integer_scale"};
    constexpr std::array<std::string_view, 6> kCharacterRoleNames{
        "player", "boss", "midboss", "enemy", "narrator", "extra"
    };
} // namespace vstg::data

#pragma once

// =============================================================================
// Editor preview scenes (engine-side).
//
// The Designer has exactly one Vulkan rendering surface: the central Canvas.
// Each feature module builds a PreviewScene (Designer) which delegates the
// actual game drawing to one of these engine classes. Keeping the drawing code
// in the engine guarantees that what the editor shows is produced by the same
// deterministic runtime, renderer and font stack as the generated game.
//
// All classes are CPU/state objects: they never own a window, swapchain or
// Vulkan object. draw() must be called between Renderer2D::beginFrame/endFrame.
// =============================================================================

#include <cstdint>
#include <memory>
#include <string>

#include "vstg/core/Math.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/gfx/Font.hpp"
#include "vstg/gfx/Renderer.hpp"

namespace vstg::stg
{
    class GameSession;
    class BulletSystem;
} // namespace vstg::stg

namespace vstg::preview
{
    // Shared options for every preview.
    struct PreviewOptions
    {
        std::string locale{"en"}; // content locale for localized text
        bool drawHelpers{true}; // editor-only overlays (markers, guides)
        bool drawHud{true}; // game HUD
        bool drawSafeArea{false}; // 90% safe-area guide
        float fontScale{1.0f};
    };

    // -----------------------------------------------------------------------------
    // StagePreview — full stage simulation (background, waves, boss, bullets, HUD).
    // Driven by stg::GameSession, i.e. exactly the generated game's runtime.
    // -----------------------------------------------------------------------------
    class StagePreview
    {
    public:
        StagePreview();

        ~StagePreview();

        StagePreview(const StagePreview &) = delete;

        StagePreview &operator=(const StagePreview &) = delete;

        bool setStage(const data::ContentDatabase &content, std::string stageId,
                      std::string characterId, data::Difficulty difficulty,
                      std::string *error = nullptr);

        // Game screen layout: playfield/sidebar placement inside the logical
        // canvas. Defaults to the full_canvas preset (960x720, no sidebar), which
        // keeps the pre-layout behaviour for existing callers.
        void setLayout(const data::GameScreenLayout &layout);

        [[nodiscard]] data::ScreenLayoutMetrics layoutMetrics() const;

        void clear();

        [[nodiscard]] bool valid() const;

        [[nodiscard]] const data::Stage *stage() const;

        [[nodiscard]] const data::ContentDatabase *content() const;

        [[nodiscard]] const stg::GameSession *session() const;

        void restart();

        void seek(int tick);

        void advance(int tick);

        [[nodiscard]] int tick() const;

        [[nodiscard]] int timelineLength() const;

        // Editor overlays
        void setSelectedEvent(int eventIndex);

        void setShowEventMarkers(bool show);

        void setShowPlayer(bool show);

        void setSimulateInput(bool autoShoot, bool autoMove);

        // Hit-tests the rendered event markers / selected event tick line inside
        // the playfield (8 px tolerance). Returns the stage event index or -1.
        [[nodiscard]] int pickEventAt(Vec2f logical) const;

        void draw(gfx::Renderer2D &renderer, gfx::AssetManager &assets, gfx::FontLibrary &fonts,
                  const PreviewOptions &options);

        [[nodiscard]] std::string statusLine() const;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };

    // -----------------------------------------------------------------------------
    // ScreenPreview — splash / title / main menu / stage select / HUD / pause /
    // game-over / ending screens: background, music-driven time, UI elements.
    // -----------------------------------------------------------------------------
    class ScreenPreview
    {
    public:
        ScreenPreview();

        ~ScreenPreview();

        ScreenPreview(const ScreenPreview &) = delete;

        ScreenPreview &operator=(const ScreenPreview &) = delete;

        // Game screen layout (playfield used for the drawGameWorld backdrop and
        // the canvas size used for editor overlays). Defaults to full_canvas.
        void setLayout(const data::GameScreenLayout &layout);

        [[nodiscard]] data::ScreenLayoutMetrics layoutMetrics() const;

        bool setScreen(const data::ContentDatabase &content, std::string screenId,
                       std::string *error = nullptr);

        void clear();

        [[nodiscard]] bool valid() const;

        [[nodiscard]] const data::ScreenSpec *screen() const;

        [[nodiscard]] const data::ContentDatabase *content() const;

        void restart();

        void seek(int tick);

        void advance(int tick);

        [[nodiscard]] int tick() const;

        [[nodiscard]] int durationTicks() const;

        // Element editing overlay: -1 clears.
        void setSelectedElement(int index);

        void setHovertElement(int index);

        // Returns the topmost visible element containing `logical` (zOrder aware,
        // rotation-aware hit box) or -1. Uses canvas logical coordinates.
        [[nodiscard]] int pickElementAt(Vec2f logical) const;

        void draw(gfx::Renderer2D &renderer, gfx::AssetManager &assets, gfx::FontLibrary &fonts,
                  const PreviewOptions &options);

        [[nodiscard]] std::string statusLine() const;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };

    // -----------------------------------------------------------------------------
    // StoryPreview — a story scene: background, character portraits with animated
    // blinking/idle frames, dialogue box, typewriter text, choices and endings.
    // -----------------------------------------------------------------------------
    class StoryPreview
    {
    public:
        StoryPreview();

        ~StoryPreview();

        StoryPreview(const StoryPreview &) = delete;

        StoryPreview &operator=(const StoryPreview &) = delete;

        bool setStory(const data::ContentDatabase &content, std::string storyId,
                      std::string sceneId, std::string *error = nullptr);

        // Select a specific ending scene (endings are part of the story).
        bool setEnding(const data::ContentDatabase &content, std::string storyId,
                       std::string endingId, std::string *error = nullptr);

        void clear();

        [[nodiscard]] bool valid() const;

        [[nodiscard]] const data::StoryScene *scene() const;

        [[nodiscard]] const data::Story *story() const;

        void restart();

        void seek(int tick);

        void advance(int tick);

        void setLineIndex(int index);

        [[nodiscard]] int lineIndex() const;

        [[nodiscard]] int lineCount() const;

        [[nodiscard]] int tick() const;

        // Choices shown for the current node, for the editor's choice list.
        [[nodiscard]] int choiceCount() const;

        [[nodiscard]] std::string choiceText(int index, const std::string &locale) const;

        // Hit-tests the rendered dialogue box / choice rows / ending card and
        // returns the story node index, or -1 when the point hits neither.
        [[nodiscard]] int pickNodeAt(Vec2f logical) const;

        void draw(gfx::Renderer2D &renderer, gfx::AssetManager &assets, gfx::FontLibrary &fonts,
                  const PreviewOptions &options);

        [[nodiscard]] std::string statusLine() const;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };

    // -----------------------------------------------------------------------------
    // BulletPreview — isolated bullet authoring sandbox used by the Bullet Designer:
    // one danmaku pattern, one shape/motion pair, one laser or one spell card at a
    // time, with an optional target marker and motion trails.
    // -----------------------------------------------------------------------------
    class BulletPreview
    {
    public:
        BulletPreview();

        ~BulletPreview();

        BulletPreview(const BulletPreview &) = delete;

        BulletPreview &operator=(const BulletPreview &) = delete;

        bool setPattern(const data::ContentDatabase &content, std::string patternId,
                        std::string *error = nullptr);

        bool setShape(const data::ContentDatabase &content, std::string shapeId,
                      std::string *error = nullptr);

        bool setMotion(const data::ContentDatabase &content, std::string motionId,
                       std::string *error = nullptr);

        bool setLaser(const data::ContentDatabase &content, std::string laserId,
                      std::string *error = nullptr);

        bool setSpellCard(const data::ContentDatabase &content, std::string spellCardId,
                          std::string *error = nullptr);

        // Same as the id-based setters above but for in-memory documents. Editors
        // use these for unsaved scratch edits so the preview updates per keystroke
        // without touching (or re-looking-up) the ContentDatabase.
        void setPatternDocument(const data::DanmakuPattern &pattern);

        void setShapeDocument(const data::BulletShape &shape);

        void setMotionDocument(const data::BulletMotion &motion);

        void setLaserDocument(const data::LaserSpec &laser);

        void setSpellCardDocument(const data::SpellCard &spellCard);

        void clear();

        [[nodiscard]] bool valid() const;

        [[nodiscard]] const data::ContentDatabase *content() const;

        void restart();

        void seek(int tick);

        void advance(int tick);

        [[nodiscard]] int tick() const;

        [[nodiscard]] std::size_t bulletCount() const;

        void setSourcePosition(Vec2f position);

        void setTargetPosition(Vec2f position);

        void setTargetEnabled(bool enabled);

        void setShowGrid(bool show);

        void setShowTrails(bool show);

        void draw(gfx::Renderer2D &renderer, gfx::AssetManager &assets, gfx::FontLibrary &fonts,
                  const PreviewOptions &options);

        [[nodiscard]] std::string statusLine() const;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
} // namespace vstg::preview

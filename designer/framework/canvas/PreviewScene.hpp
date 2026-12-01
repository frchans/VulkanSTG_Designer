// =============================================================================
// PreviewScene — the contract between feature modules and the single Vulkan
// canvas.
//
// ARCHITECTURAL RULE: only CanvasWindow ever touches vstg::gfx::Renderer2D for
// on-screen drawing. Modules implement this interface; the canvas ticks them and
// calls draw() inside its frame. That confines every pixel of game rendering to
// the central Canvas, exactly as required.
//
// A scene is stateless with respect to GPU objects: textures must be requested
// through AssetManager (cached by the engine) during draw(). Scenes may keep
// simulation state (bullet systems, timelines) and implement seek()/advance().
// =============================================================================

#pragma once

#include <QPointF>
#include <QSize>
#include <QString>

#include <Qt>

#include "vstg/data/ContentDatabase.hpp"
#include "vstg/gfx/Font.hpp"
#include "vstg/gfx/Renderer.hpp"

namespace vstg::designer
{
    // Services handed to scenes once the renderer is alive.
    struct PreviewServices
    {
        vstg::gfx::Renderer2D *renderer{nullptr};
        vstg::gfx::AssetManager *assets{nullptr};
        vstg::gfx::FontLibrary *fonts{nullptr};
        vstg::data::ContentDatabase *content{nullptr};
        QString contentRoot{};
        QString locale{"en"};
    };

    // A pointer event mapped into the logical playfield space. Scenes hit-test
    // against their rendered geometry and update selection/inspector on press;
    // drags commit once on release.
    struct PreviewPointerEvent
    {
        vstg::Vec2f logical{};
        QPointF pixel{};
        Qt::MouseButton button{Qt::LeftButton};
        Qt::KeyboardModifiers modifiers{};
        bool doubleClick{false};
        int wheelDelta{0};
    };

    class PreviewScene
    {
    public:
        virtual ~PreviewScene() = default;

        // Human readable preview name shown in the canvas toolbar/status bar.
        [[nodiscard]] virtual QString previewName() const { return QStringLiteral("Preview"); }

        // Lifecycle. onAttached() runs after the Vulkan renderer is ready, and again
        // whenever the project is reloaded; load textures here through services.
        virtual void onAttached(PreviewServices &services) { (void) services; }
        virtual void onDetached() {}
        virtual void onProjectReloaded() {}

        // Logical playfield size. The canvas pushes this into the renderer so the
        // resolution simulation shows the real authored resolution.
        [[nodiscard]] virtual QSize logicalSize() const { return QSize(960, 720); }
        [[nodiscard]] virtual bool usesTimeline() const { return true; }
        [[nodiscard]] virtual int timelineLength() const { return 3600; }

        // Fixed 60 Hz preview clock. seek() must rebuild deterministic state for the
        // requested tick (editors scrub with it); advance() steps exactly one tick.
        virtual void seek(int tick) { (void) tick; }
        virtual void advance(int tick) { (void) tick; }

        // Called between beginFrame()/endFrame() in logical playfield coordinates.
        virtual void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                          double interpolation) = 0;

        // Optional one-line status for the canvas/canvas status bar.
        [[nodiscard]] virtual QString statusLine(int tick) const
        {
            (void) tick;
            return {};
        }

        // ---- direct canvas manipulation ----------------------------------------
        // The framework maps window pixels to logical playfield coordinates; scenes
        // hit-test their rendered geometry and drive the module's selection.
        virtual void onPointerPress(const PreviewPointerEvent &) {}
        virtual void onPointerMove(const PreviewPointerEvent &) {} // only while dragging
        virtual void onPointerRelease(const PreviewPointerEvent &) {}
        virtual void onPointerDoubleClick(const PreviewPointerEvent &) {}
        virtual void onPointerWheel(const PreviewPointerEvent &) {}
        // True when the scene supports click-selection (canvas shows an edit cursor).
        [[nodiscard]] virtual bool wantsPointerInput() const { return false; }
        // Optional hint shown in the canvas status line while pointer input is active.
        [[nodiscard]] virtual QString pointerHint() const { return {}; }
    };
} // namespace vstg::designer

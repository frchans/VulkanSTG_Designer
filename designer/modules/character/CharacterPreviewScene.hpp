#pragma once

// =============================================================================
// CharacterPreviewScene — the portrait / portrait-animation preview.
//
// ScreenPreview and StoryPreview live in the engine, but there is no engine
// class for "one character portrait", so this PreviewScene draws the character
// portrait itself through vstg::gfx::Renderer2D inside the central Canvas:
//
//   * the current preview background (project Background document: gradient +
//     texture layers),
//   * the selected portrait expression texture (or its animated frame chosen
//     from the canvas tick, honouring per-frame durationTicks and loop),
//   * anchor / offset / scale exactly as authored on the expression,
//   * editor guides (anchor crosshair, frame counter, expression id) and the
//     localized character name through the project font when available.
//
// ARCHITECTURAL RULE: nothing here creates a surface or draws outside draw();
// every frame is produced by the single Vulkan Canvas.
// =============================================================================

#include <QSize>
#include <QString>

#include <functional>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    class LanguageManager;
    class Project;

    class CharacterPreviewScene final : public PreviewScene
    {
    public:
        CharacterPreviewScene();

        ~CharacterPreviewScene() override;

        // Module wiring.
        void setSource(Project *project, const QString &characterId);

        void setExpressionIndex(int index);

        void setBackdrop(const QString &backgroundId);

        void setLogicalSize(const QSize &size);

        void setContentLocale(const QString &locale);

        void setLanguageManager(LanguageManager *i18n);

        void refresh();

        [[nodiscard]] const QString &characterId() const { return characterId_; }
        [[nodiscard]] int expressionIndex() const { return expressionIndex_; }

        [[nodiscard]] int currentFrame() const;

        [[nodiscard]] int frameCount() const;

        [[nodiscard]] int previewTick() const { return tick_; }

        // Canvas direct manipulation callbacks (installed by CharacterModule).
        void setExpressionPickedCallback(std::function<void(int)> callback);

        void setExpressionDoubleClickCallback(std::function<void(int)> callback);

        // Called once per drag gesture after release with the offset before the drag.
        void setOffsetCommittedCallback(
            std::function<void(int, const vstg::Vec2f &)> callback);

        // PreviewScene
        [[nodiscard]] QString previewName() const override;

        void onAttached(PreviewServices &services) override;

        void onDetached() override;

        void onProjectReloaded() override;

        [[nodiscard]] QSize logicalSize() const override;

        [[nodiscard]] bool usesTimeline() const override { return true; }

        [[nodiscard]] int timelineLength() const override;

        void seek(int tick) override;

        void advance(int tick) override;

        void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                  double interpolation) override;

        [[nodiscard]] QString statusLine(int tick) const override;

        void onPointerPress(const PreviewPointerEvent &event) override;

        void onPointerMove(const PreviewPointerEvent &event) override;

        void onPointerRelease(const PreviewPointerEvent &event) override;

        void onPointerDoubleClick(const PreviewPointerEvent &event) override;

        [[nodiscard]] bool wantsPointerInput() const override { return true; }

        [[nodiscard]] QString pointerHint() const override;

    private:
        [[nodiscard]] const vstg::data::Character *character() const;

        [[nodiscard]] const vstg::data::PortraitExpression *expression() const;

        [[nodiscard]] const vstg::data::Background *background() const;

        [[nodiscard]] int frameAtTick(int tick) const;

        void drawBackground(vstg::gfx::Renderer2D &renderer, vstg::gfx::AssetManager &assets,
                            const QSize &logical);

        void drawPortrait(vstg::gfx::Renderer2D &renderer, vstg::gfx::AssetManager &assets,
                          gfx::FontLibrary &fonts, const PreviewServices &services);

        void drawGuides(vstg::gfx::Renderer2D &renderer, const QSize &logical);

        vstg::data::ContentDatabase *content_{nullptr};
        Project *project_{nullptr};
        LanguageManager *i18n_{nullptr};
        QString characterId_{};
        QString backdropId_{};
        QString locale_{QStringLiteral("en")};
        QSize logical_{960, 720};
        int expressionIndex_{0};
        int tick_{0};

        std::function<void(int)> expressionPicked_;
        std::function<void(int)> expressionDoubleClicked_;
        std::function<void(int, const vstg::Vec2f &)> offsetCommitted_;

        // Drawn geometry of the current portrait (hit-testing) + drag gesture.
        vstg::Rect lastPortraitRect_{};
        bool lastPortraitValid_{false};
        bool dragging_{false};
        bool dragMoved_{false};
        int dragIndex_{-1};
        vstg::Vec2f pressLogical_{};
        vstg::Vec2f dragOriginOffset_{};
    };
} // namespace vstg::designer

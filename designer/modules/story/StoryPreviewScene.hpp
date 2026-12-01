#pragma once

// =============================================================================
// StoryPreviewScene — Designer PreviewScene for vstg::data::Story documents.
//
// Wraps the engine's vstg::preview::StoryPreview: background, character
// portraits with their expression animations, dialogue box, typewriter text,
// choices and the ending card. Two modes:
//   * scene mode  — a story scene with the selected node as the current line
//                   (setLineIndex), driven by the canvas typewriter clock;
//   * ending mode — an ending card (setEnding) for the endings editor.
// All drawing happens inside the central Canvas; the adapter only forwards ids.
// =============================================================================

#include <QSize>
#include <QString>

#include <functional>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/preview/Previews.hpp"

namespace vstg::designer
{
    class LanguageManager;
    class Project;

    class StoryPreviewScene final : public PreviewScene
    {
    public:
        StoryPreviewScene();

        ~StoryPreviewScene() override;

        // Module wiring.
        void setSource(Project *project, const QString &storyId, const QString &sceneId);

        void setEnding(Project *project, const QString &storyId, const QString &endingId);

        void setNodeIndex(int index);

        void setLogicalSize(const QSize &size);

        void setContentLocale(const QString &locale);

        void setLanguageManager(LanguageManager *i18n);

        void refresh();

        [[nodiscard]] bool endingMode() const { return endingMode_; }

        [[nodiscard]] int currentNodeIndex() const;

        [[nodiscard]] const QString &storyId() const { return storyId_; }
        [[nodiscard]] const QString &sceneId() const { return sceneId_; }

        [[nodiscard]] bool valid() const;

        // Canvas direct manipulation callbacks (installed by StoryModule).
        // `nodeIndex` is the story node under the cursor and `choiceIndex` the choice
        // row inside a choice node (-1 when the press was not on a choice row).
        void setNodePickedCallback(std::function<void(int, int)> callback);

        void setNodeDoubleClickCallback(std::function<void(int)> callback);

        // PreviewScene
        [[nodiscard]] QString previewName() const override;

        void onAttached(PreviewServices &services) override;

        void onDetached() override;

        void onProjectReloaded() override;

        [[nodiscard]] QSize logicalSize() const override;

        [[nodiscard]] bool usesTimeline() const override { return false; }
        [[nodiscard]] int timelineLength() const override { return 0; }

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
        void rebuildPreview();

        // Mirrors the engine's dialogue/choice geometry so a click on a choice row
        // can select the owning node and the specific choice.
        [[nodiscard]] int choiceAt(const vstg::Vec2f &logical) const;

        vstg::preview::StoryPreview preview_;
        vstg::preview::PreviewOptions options_{};
        vstg::data::ContentDatabase *content_{nullptr};
        LanguageManager *i18n_{nullptr};
        std::function<void(int, int)> nodePicked_;
        std::function<void(int)> nodeDoubleClicked_;
        Project *project_{nullptr};
        QString storyId_{};
        QString sceneId_{};
        QString endingId_{};
        QString error_{};
        QSize logical_{960, 720};
        int nodeIndex_{-1};
        int tick_{0};
        bool endingMode_{false};
    };
} // namespace vstg::designer

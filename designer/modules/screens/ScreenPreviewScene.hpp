#pragma once

// =============================================================================
// ScreenPreviewScene — Designer PreviewScene for ScreenSpec documents.
//
// Wraps the engine's vstg::preview::ScreenPreview (splash / title / main menu /
// stage select / HUD / pause / game over / ending / custom screens) and adds
// direct canvas manipulation (docs/UPGRADE_SPEC.md §1):
//
//   * press          -> ScreenPreview::pickElementAt(logical) selects the
//                       topmost UiElement (element list + inspector follow);
//                       empty space clears the selection,
//   * drag           -> moves the picked element's rect by the logical delta,
//                       snapped to 1 px (Shift = 10 px); the document is updated
//                       live for an accurate preview and the whole gesture is
//                       committed to the module as ONE undo snapshot on release,
//   * double click   -> asks the module to focus the element inspector.
//
// The scene is layout-aware (docs/UPGRADE_SPEC.md §2): logicalSize() is the
// canvas bounding box derived from the project GameConfig's GameScreenLayout and
// preview.setLayout() is forwarded, so drawGameWorld backdrops stay inside the
// playfield. Nothing is ever drawn outside the central Canvas.
// =============================================================================

#include <QPointF>
#include <QSize>
#include <QString>

#include <functional>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/data/Types.hpp"
#include "vstg/preview/Previews.hpp"

namespace vstg::designer
{
    class LanguageManager;
    class Project;

    class ScreenPreviewScene final : public PreviewScene
    {
    public:
        ScreenPreviewScene();

        ~ScreenPreviewScene() override;

        // Module wiring (all safe to call before the canvas is attached).
        void setSource(Project *project, const QString &screenId);

        void setSelectedElement(int index);

        void setLogicalSize(const QSize &size);

        void setContentLocale(const QString &locale);

        void setLanguageManager(LanguageManager *i18n);

        void setLayout(const vstg::data::GameScreenLayout &layout);

        const vstg::data::GameScreenLayout &layout() const { return layout_; }
        // Re-reads the document from the live ContentDatabase (cheap; no texture
        // cache flush) so edits show on the next canvas frame.
        void refresh();

        [[nodiscard]] const QString &screenId() const { return screenId_; }
        [[nodiscard]] int selectedElement() const { return selectedElement_; }

        [[nodiscard]] bool valid() const;

        // Direct-manipulation callbacks (installed by ScreensModule).
        void setElementPickedCallback(std::function<void(int)> callback);

        void setElementDoubleClickCallback(std::function<void(int)> callback);

        // Called once per drag gesture after release: element index + rect before
        // the gesture (the live document already holds the new rect).
        void setElementDragCommittedCallback(
            std::function<void(int, const vstg::Rect &)> callback);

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
        [[nodiscard]] vstg::data::ScreenSpec *currentScreen() const;

        [[nodiscard]] const vstg::data::UiElement *elementAt(int index) const;

        void rebuildPreview();

        void applyLiveDrag(const PreviewPointerEvent &event);

        void drawDragChrome(vstg::gfx::Renderer2D &renderer) const;

        vstg::preview::ScreenPreview preview_;
        vstg::preview::PreviewOptions options_{};
        vstg::data::ContentDatabase *content_{nullptr};
        Project *project_{nullptr};
        LanguageManager *i18n_{nullptr};
        vstg::data::GameScreenLayout layout_{};
        QString screenId_{};
        QString error_{};
        QSize logical_{960, 720};
        int selectedElement_{-1};
        int tick_{0};
        bool needsRebuild_{false};

        std::function<void(int)> elementPicked_;
        std::function<void(int)> elementDoubleClicked_;
        std::function<void(int, const vstg::Rect &)> elementDragCommitted_;

        // Active drag gesture (document rects are only committed on release).
        bool dragging_{false};
        bool dragMoved_{false};
        int dragIndex_{-1};
        vstg::Vec2f pressLogical_{};
        vstg::Rect dragOriginRect_{};
    };
} // namespace vstg::designer

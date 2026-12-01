#pragma once

// =============================================================================
// BulletPreviewScene — the Bullet Designer's canvas scene.
//
// One scene, six modes: depends on the selected document type, it switches the
// engine preview (BulletPreview::setShape / setMotion / setLaser /
// setSpellCard) or runs the module's own advanced-bullet simulation because the
// engine contract has no setAdvanced(). Every pixel is drawn inside the canvas
// frame (PreviewScene::draw); nothing here creates a GPU object.
//
// The module calls reload() after each document edit; seek() is deterministic
// because engine previews rebuild their simulation and the advanced simulation
// replays from tick 0.
// =============================================================================

#include <QSize>
#include <QString>

#include <memory>

#include "framework/canvas/PreviewScene.hpp"
#include "modules/bullet/AdvancedBulletSim.hpp"

namespace vstg::preview
{
    class BulletPreview;
}

namespace vstg::designer
{
    class LanguageManager;

    namespace bullet
    {
        class BulletPreviewScene final : public PreviewScene
        {
        public:
            enum class Mode { Empty, Shape, Motion, Laser, SpellCard, Advanced };

            BulletPreviewScene();

            ~BulletPreviewScene() override;

            // ---- Document selection ------------------------------------------------
            void clearDocument();

            void showShape(const QString &id);

            void showMotion(const QString &id);

            void showLaser(const QString &id);

            void showSpellCard(const QString &id);

            void showAdvanced(const QString &id);

            // Re-applies the current document to the preview (called after edits).
            void reload();

            void setLanguageManager(LanguageManager *i18n) { i18n_ = i18n; }

            // ---- Sandbox options (inspector "Preview" section) ---------------------
            void setSourcePosition(vstg::Vec2f position);

            void setTargetPosition(vstg::Vec2f position);

            void setTargetEnabled(bool enabled);

            void setShowGrid(bool show);

            void setShowTrails(bool show);

            void setMovingTarget(bool moving);

            [[nodiscard]] Mode mode() const { return mode_; }
            [[nodiscard]] QString documentId() const { return documentId_; }
            [[nodiscard]] vstg::Vec2f sourcePosition() const { return source_; }
            [[nodiscard]] vstg::Vec2f targetPosition() const { return target_; }
            [[nodiscard]] bool targetEnabled() const { return targetEnabled_; }
            [[nodiscard]] bool showGrid() const { return showGrid_; }
            [[nodiscard]] bool showTrails() const { return showTrails_; }
            [[nodiscard]] bool movingTarget() const { return movingTarget_; }
            [[nodiscard]] int tick() const { return tick_; }
            // Bullets currently alive for the active document (advanced mode: the
            // module simulation; other modes: the engine preview).
            [[nodiscard]] int bulletCount() const;

            // ---- PreviewScene ------------------------------------------------------
            [[nodiscard]] QString previewName() const override;

            void onAttached(PreviewServices &services) override;

            void onDetached() override;

            void onProjectReloaded() override;

            [[nodiscard]] QSize logicalSize() const override;

            [[nodiscard]] bool usesTimeline() const override;

            [[nodiscard]] int timelineLength() const override;

            void seek(int tick) override;

            void advance(int tick) override;

            void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                      double interpolation) override;

            [[nodiscard]] QString statusLine(int tick) const override;

        private:
            void loadDocumentIntoPreview();

            void applyOptions();

            void drawAdvanced(vstg::gfx::Renderer2D &renderer, const PreviewServices &services);

            void drawMessage(vstg::gfx::Renderer2D &renderer, const QString &message) const;

            [[nodiscard]] QString modeLabel() const;

            // i18n helper: BulletPreviewScene is not a QObject, so this never collides
            // with the Q_OBJECT static tr(const char*, const char*, int) overload.
            [[nodiscard]] QString tr(const QString &key, const QString &fallback) const;

            Mode mode_{Mode::Empty};
            QString documentId_{};
            PreviewServices services_{};
            LanguageManager *i18n_{nullptr};
            std::unique_ptr<vstg::preview::BulletPreview> preview_;
            AdvancedBulletSim advanced_;
            vstg::Vec2f source_{480.0f, 160.0f};
            vstg::Vec2f target_{480.0f, 600.0f};
            bool targetEnabled_{true};
            bool showGrid_{false};
            bool showTrails_{true};
            bool movingTarget_{false};
            int tick_{0};
            QString loadError_{};
        };
    } // namespace bullet
} // namespace vstg::designer

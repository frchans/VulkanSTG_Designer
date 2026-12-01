#pragma once

// =============================================================================
// LaserEditor — LaserSpec authoring panel.
//
// Covers the laser lifecycle (warmup → active → cooldown, drawn as a small
// proportional strip), movement (rotate/length speed + motion reference),
// hitbox/graze flags and visuals (texture, colour, warmup alpha).
// The canvas preview is BulletPreview::setLaser, driven by the module.
// =============================================================================

#include <QColor>
#include <QWidget>

#include <functional>
#include <memory>

#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    class PropertyGrid;
    class ThemeManager;

    namespace bullet
    {
        struct BulletEditorHost;
        class BulletUi;

        // Small lifecycle bar: warmup (dim) / active (bright) / cooldown (dim) scaled by
        // their tick counts so an author sees the laser's timing at a glance.
        class LaserLifecycleStrip : public QWidget
        {
            Q_OBJECT

        public:
            explicit LaserLifecycleStrip(QWidget *parent = nullptr);

            ~LaserLifecycleStrip() override;

            void setTicks(int warmupTicks, int activeTicks, int cooldownTicks);

            void setTheme(ThemeManager *theme);

            [[nodiscard]] QSize sizeHint() const override;

        protected:
            void paintEvent(QPaintEvent *event) override;

        private:
            ThemeManager *theme_{nullptr};
            int warmupTicks_{30};
            int activeTicks_{120};
            int cooldownTicks_{60};
        };

        class LaserEditor : public QWidget
        {
            Q_OBJECT

        public:
            using DocumentAccessor = std::function<vstg::data::LaserSpec*()>;

            LaserEditor(BulletEditorHost &host, DocumentAccessor document, QWidget *parent = nullptr);

            ~LaserEditor() override;

            void loadDocument();

            void retranslate();

            signals:


            void documentChanged();

        private:
            void rebuild();

            BulletEditorHost *host_{nullptr};
            DocumentAccessor document_{};
            std::unique_ptr<BulletUi> ui_;
            PropertyGrid *grid_{nullptr};
            LaserLifecycleStrip *lifecycle_{nullptr};
        };
    } // namespace bullet
} // namespace vstg::designer

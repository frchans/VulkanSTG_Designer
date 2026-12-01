#pragma once

// =============================================================================
// AdvancedBulletEditor — AdvancedBulletSpec authoring panel.
//
// Advanced bullets are the "aimed-at-player shots / custom-shape bullets /
// splitting bullets" requirement. BulletPreview has no setAdvanced() in the
// engine contract, so this document is previewed by the module's own in-canvas
// simulation (BulletPreviewScene); this panel only authors the document.
// =============================================================================

#include <QWidget>

#include <functional>
#include <memory>

#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    class PropertyGrid;

    namespace bullet
    {
        struct BulletEditorHost;
        class BulletUi;

        class AdvancedBulletEditor : public QWidget
        {
            Q_OBJECT

        public:
            using DocumentAccessor = std::function<vstg::data::AdvancedBulletSpec*()>;

            AdvancedBulletEditor(BulletEditorHost &host, DocumentAccessor document,
                                 QWidget *parent = nullptr);

            ~AdvancedBulletEditor() override;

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
        };
    } // namespace bullet
} // namespace vstg::designer

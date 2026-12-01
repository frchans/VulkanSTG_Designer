#pragma once

// =============================================================================
// SpellCardEditor — SpellCard authoring panel.
//
// Spell cards are the "spell-card effects" requirement: localized name/owner,
// character + pattern references, duration/HP/bonus/timeout, background texture
// and tint, portrait expression, one of the seven spell effects with their
// parameters, plus audio cues and BGM style. The module previews it through
// BulletPreview::setSpellCard (pattern + effect overlay + name plate).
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

        class SpellCardEditor : public QWidget
        {
            Q_OBJECT

        public:
            using DocumentAccessor = std::function<vstg::data::SpellCard*()>;

            SpellCardEditor(BulletEditorHost &host, DocumentAccessor document, QWidget *parent = nullptr);

            ~SpellCardEditor() override;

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

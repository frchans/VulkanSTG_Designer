#pragma once

// =============================================================================
// ShapeEditor — BulletShape authoring panel.
//
// Edits every BulletShape field (kind, texture with import, colour, outline,
// additive, radius/inner radius/sides, polygon hull) and the optional mathexpr
// hull generator. The canvas preview (BulletPreview::setShape) is driven by the
// module, not by this widget.
//
// The form is rebuilt from the document whenever a structural field changes
// (kind), so dependent rows hide/show without stale state.
// =============================================================================

#include <QWidget>

#include <functional>
#include <memory>

#include "vstg/data/Types.hpp"

class QLabel;
class QTableWidget;

namespace vstg::designer
{
    class PropertyGrid;

    namespace bullet
    {
        struct BulletEditorHost;
        class BulletUi;

        class ShapeEditor : public QWidget
        {
            Q_OBJECT

        public:
            using DocumentAccessor = std::function<vstg::data::BulletShape*()>;

            ShapeEditor(BulletEditorHost &host, DocumentAccessor document, QWidget *parent = nullptr);

            ~ShapeEditor() override;

            void loadDocument();

            void retranslate();

            signals:


            void documentChanged();

        private:
            void rebuild();

            void generateHullFromExpression(const QString &expression);

            void writePointsFromTable();

            void fillPointsTable();

            void resetToRegularPolygon();

            BulletEditorHost *host_{nullptr};
            DocumentAccessor document_{};
            std::unique_ptr<BulletUi> ui_;
            PropertyGrid *grid_{nullptr};
            QTableWidget *pointsTable_{nullptr};
            QLabel *generatorError_{nullptr};
            bool loadingTable_{false};
        };
    } // namespace bullet
} // namespace vstg::designer

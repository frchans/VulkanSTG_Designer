#pragma once

// =============================================================================
// ProjectPanel — the project/asset browser dock.
//
// Shows every content document of the open project grouped by type, plus the
// imported binary assets (textures, audio, fonts). Emits typed signals so the
// main window can route document clicks to their owning module and offer
// create/delete/import commands.
// =============================================================================

#include <QWidget>

#include "vstg/data/ContentDatabase.hpp"

class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;

namespace vstg::designer
{
    class AssetDatabase;
    class LanguageManager;

    class ProjectPanel : public QWidget
    {
        Q_OBJECT

    public:
        ProjectPanel(LanguageManager *i18n, AssetDatabase *assets, QWidget *parent = nullptr);

        void setAssets(AssetDatabase *assets);

        void refresh();

        void retranslate();

        void expandAll();

        void selectDocument(vstg::data::DocumentType type, const QString &id);

        signals:


        void documentActivated(vstg::data::DocumentType type, const QString &id);

        void createDocumentRequested(vstg::data::DocumentType type);

        void deleteDocumentRequested(vstg::data::DocumentType type, const QString &id);

        void duplicateDocumentRequested(vstg::data::DocumentType type, const QString &id);

        void importRequested(const QString &kind); // "texture", "audio", "font"
        void copyIdRequested(const QString &id);

        void documentRenamed(vstg::data::DocumentType type, const QString &oldId,
                             const QString &newId);

    private:
        void rebuildTree();

        void filter(const QString &text);

        void showContextMenu(const QPoint &position);

        void renameDocument(vstg::data::DocumentType type, const QString &id);

        [[nodiscard]] QString typeLabel(vstg::data::DocumentType type) const;

        LanguageManager *i18n_{nullptr};
        AssetDatabase *assets_{nullptr};
        QLineEdit *search_{nullptr};
        QTreeWidget *tree_{nullptr};
        QString lastFilter_;
    };
} // namespace vstg::designer

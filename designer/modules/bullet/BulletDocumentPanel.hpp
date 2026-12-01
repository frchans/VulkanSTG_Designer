#pragma once

// =============================================================================
// BulletDocumentPanel — the Bullet Designer's left-hand document browser.
//
// A type combo (shape / motion / laser / advanced bullet / spell card) plus the
// list of documents of that type and New / Clone / Delete buttons. It is pure
// navigation: the module owns the actual creation/deletion so the same commands
// are reusable from the Tools menu actions.
// =============================================================================

#include <QList>
#include <QWidget>

#include <memory>

#include "vstg/data/ContentDatabase.hpp"

class QComboBox;
class QListWidget;
class QListWidgetItem;
class QPushButton;

namespace vstg::designer
{
    class LanguageManager;
    class Project;

    namespace bullet
    {
        class BulletUi;
        struct BulletEditorHost;

        class BulletDocumentPanel : public QWidget
        {
            Q_OBJECT

        public:
            explicit BulletDocumentPanel(BulletEditorHost &host, QWidget *parent = nullptr);

            ~BulletDocumentPanel() override;

            // The five document types this module edits, in panel order.
            [[nodiscard]] static QList<vstg::data::DocumentType> documentTypes();

            // Rebuilds the list for the active type; the current selection is preserved
            // by id when it still exists.
            void refresh();

            // Updates the label of the selected row in place (document renamed) without
            // rebuilding the list, so focus is never stolen from an editor.
            void updateCurrentItemLabel();

            // Loads `type`/`id` into the browser without emitting documentActivated().
            void showDocument(vstg::data::DocumentType type, const QString &id);

            // Programmatic selection that does emit documentActivated() (used after
            // creating/cloning a document).
            void activateDocument(vstg::data::DocumentType type, const QString &id);

            [[nodiscard]] vstg::data::DocumentType currentType() const;

            [[nodiscard]] QString currentId() const;

            void retranslate();

            signals:


            void documentActivated(vstg::data::DocumentType type, const QString &id);

            // The active type has no documents (or the project closed): the module
            // should show its empty state and clear the preview.
            void noDocumentActive(vstg::data::DocumentType type);

            void createRequested(vstg::data::DocumentType type);

            void cloneRequested(vstg::data::DocumentType type, const QString &id);

            void deleteRequested(vstg::data::DocumentType type, const QString &id);

        private:
            void onTypeChanged(int index);

            void onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous);

            void updateButtonState();

            BulletEditorHost *host_{nullptr};
            QList<vstg::data::DocumentType> types_;
            QComboBox *typeCombo_{nullptr};
            QListWidget *list_{nullptr};
            QPushButton *newButton_{nullptr};
            QPushButton *cloneButton_{nullptr};
            QPushButton *deleteButton_{nullptr};
            std::unique_ptr<BulletUi> ui_;
            bool suppressSignals_{false};
        };
    } // namespace bullet
} // namespace vstg::designer

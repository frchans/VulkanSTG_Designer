#pragma once

// =============================================================================
// NewProjectDialog — collects everything needed to create a fresh project.
//
// Fields: a single project display name (one name for every UI locale; it is the
// generated game title), a parent folder with a browse button, an editable
// project id that is auto-derived from the name until the user edits it, the
// project template choice (playable example vs. blank project), the "bundle
// engine sources" option (self-building project; default on), the initial
// logical resolution and a short note about what will be generated.
//
// IMPORTANT: this dialog does not create anything. MainWindow calls
// Project::create(ProjectCreationOptions) after exec() == QDialog::Accepted,
// passing templateId(), vendorEngine(), logicalWidth() and logicalHeight().
// projectDirectory() is the chosen PARENT directory; projectPath() is
// projectDirectory()/projectId().
//
// The OK button stays disabled while the input is invalid (missing name, invalid
// id, missing parent folder, or an existing target folder). Geometry, the last
// parent folder and the last template are remembered in EditorSettings module
// state "newProject" when `settings` is supplied. Restored geometry is clamped
// up to the layout's own minimum, so a stale persisted size can never squeeze
// the form rows again.
// =============================================================================

#include <QDialog>
#include <QString>

#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;

namespace vstg::designer
{
    class EditorSettings;
    class LanguageManager;
    class OpenFolderButton;

    namespace dialogs
    {
        class TranslationBinder;
    }

    class NewProjectDialog final : public QDialog
    {
        Q_OBJECT

    public:
        explicit NewProjectDialog(LanguageManager &i18n, QWidget *parent = nullptr,
                                  EditorSettings *settings = nullptr);

        ~NewProjectDialog() override;

        // MainWindow integration accessors (valid after exec() == Accepted; they
        // also reflect the current widget content before that).
        [[nodiscard]] QString projectDirectory() const;

        [[nodiscard]] QString projectPath() const;

        [[nodiscard]] QString projectName() const;

        [[nodiscard]] QString projectId() const;

        [[nodiscard]] bool vendorEngine() const;

        [[nodiscard]] int logicalWidth() const;

        [[nodiscard]] int logicalHeight() const;

        [[nodiscard]] QString templateId() const;

        [[nodiscard]] bool isValid() const;

    protected:
        void accept() override;

    private:
        void buildUi();

        void retranslateUi();

        void loadState();

        void saveState();

        void validate();

        void updatePreview();

        void updateTemplateNotes();

        void onTemplateChanged();

        void onNameEdited(const QString &text);

        void onProjectIdEdited(const QString &text);

        void onBrowseParentDirectory();

        [[nodiscard]] QString derivedProjectId(const QString &name) const;

        LanguageManager &i18n_;
        EditorSettings *settings_{nullptr};
        std::unique_ptr<dialogs::TranslationBinder> binder_;

        QLineEdit *nameEdit_{nullptr};
        QLineEdit *projectIdEdit_{nullptr};
        QLineEdit *parentDirectoryEdit_{nullptr};
        QPushButton *browseButton_{nullptr};
        OpenFolderButton *parentDirectoryOpenButton_{nullptr};
        QRadioButton *starterTemplateRadio_{nullptr};
        QRadioButton *emptyTemplateRadio_{nullptr};
        QLabel *templateHintLabel_{nullptr};
        QCheckBox *vendorEngineCheck_{nullptr};
        QComboBox *resolutionCombo_{nullptr};
        QLabel *previewLabel_{nullptr};
        QLabel *errorLabel_{nullptr};
        QLabel *templateNoteLabel_{nullptr};
        QPushButton *createButton_{nullptr};

        bool idEditedManually_{false};
        bool updatingId_{false};
        bool valid_{false};
    };
} // namespace vstg::designer

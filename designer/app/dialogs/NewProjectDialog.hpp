#pragma once

// =============================================================================
// NewProjectDialog — collects everything needed to create a fresh project.
//
// Fields: the project display name for each shipped locale (en, zh-CN, zh-TW,
// ja, ko), a parent directory with a browse button, an editable project id that
// is auto-derived from the English name until the user edits it, the
// "vendor engine" option (self-building project; default on), the initial
// logical resolution and a note about the generated template.
//
// IMPORTANT: this dialog does not create anything. MainWindow calls
// Project::create(projectPath(), projectName(), vendorEngine()) after
// exec() == QDialog::Accepted. projectDirectory() is the chosen PARENT
// directory; projectPath() is projectDirectory()/projectId().
//
// The OK button stays disabled while the input is invalid (missing name, invalid
// id, missing parent directory, or an existing target folder). Geometry and the
// last parent directory are remembered in EditorSettings module state
// "newProject" when `settings` is supplied.
// =============================================================================

#include <QDialog>
#include <QMap>
#include <QString>

#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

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

        [[nodiscard]] QMap<QString, QString> localizedNames() const;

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

        void onEnglishNameEdited(const QString &text);

        void onProjectIdEdited(const QString &text);

        void onBrowseParentDirectory();

        [[nodiscard]] QString derivedProjectId(const QString &englishName) const;

        [[nodiscard]] QString localizedName(const QString &locale) const;

        LanguageManager &i18n_;
        EditorSettings *settings_{nullptr};
        std::unique_ptr<dialogs::TranslationBinder> binder_;

        QLineEdit *englishNameEdit_{nullptr};
        QMap<QString, QLineEdit *> localizedNameEdits_;
        QLineEdit *projectIdEdit_{nullptr};
        QLineEdit *parentDirectoryEdit_{nullptr};
        QPushButton *browseButton_{nullptr};
        OpenFolderButton *parentDirectoryOpenButton_{nullptr};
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

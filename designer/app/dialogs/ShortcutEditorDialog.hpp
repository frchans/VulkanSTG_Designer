#pragma once

// =============================================================================
// ShortcutEditorDialog — full custom-shortcut editor backed by ShortcutManager.
//
// Layout: search box, a table (Command | Category | Shortcut | Default | Status)
// and reset actions. The Shortcut column is a QKeySequenceEdit per command; a
// recorded sequence is applied immediately through ShortcutManager (which
// persists overrides in EditorSettings) and is refused with a readable message
// when it collides with another command. Conflicting rows are highlighted in the
// error colour and summarised above the table.
//
// Reset buttons: Reset Action, Reset Category, Reset All (i.e. restore the
// default shortcuts; the same capability is exposed from SettingsDialog).
// Closing the dialog stores its geometry in EditorSettings module state
// "shortcutEditor".
//
// The dialog is modal. All dependencies are required references; construct it
// on the stack and call exec().
// =============================================================================

#include <QDialog>
#include <QHash>
#include <QKeySequence>
#include <QString>

#include <memory>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace vstg::designer
{
    class EditorSettings;
    class LanguageManager;
    class ShortcutManager;

    namespace dialogs
    {
        class TranslationBinder;
    }

    class ShortcutEditorDialog final : public QDialog
    {
        Q_OBJECT

    public:
        ShortcutEditorDialog(ShortcutManager &shortcuts, LanguageManager &i18n,
                             EditorSettings &settings, QWidget *parent = nullptr);

        ~ShortcutEditorDialog() override;

        signals:
        // Emitted after a shortcut assignment/reset was applied through the manager.


        void shortcutsEdited();

    private:
        void buildUi();

        void retranslateUi();

        void reloadTable();

        void refreshRows();

        void applyFilter();

        void updateButtons();

        void updateFeedback();

        void commitShortcut(const QString &id, const QKeySequence &sequence);

        void resetSelectedAction();

        void resetSelectedCategory();

        void resetAllWithConfirmation();

        void showError(const QString &message);

        void showInfo(const QString &message);

        void clearError();

        [[nodiscard]] QString selectedId() const;

        ShortcutManager &shortcuts_;
        LanguageManager &i18n_;
        EditorSettings &settings_;
        std::unique_ptr<dialogs::TranslationBinder> binder_;

        QLineEdit *searchEdit_{nullptr};
        QTableWidget *table_{nullptr};
        QLabel *feedbackLabel_{nullptr};
        QLabel *noteLabel_{nullptr};
        QPushButton *resetActionButton_{nullptr};
        QPushButton *resetCategoryButton_{nullptr};
        QPushButton *resetAllButton_{nullptr};

        QHash<QString, int> rowById_;
        QString lastError_;
        QString infoMessage_;
    };
} // namespace vstg::designer

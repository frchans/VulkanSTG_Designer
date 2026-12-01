#pragma once

// =============================================================================
// ShortcutCheatSheetDialog — read-only, printable keyboard-shortcut reference.
//
// Groups every command by category (translated), shows the effective native
// shortcut next to it, and offers a search box plus two outputs:
//   * Copy as Text — plain-text sheet on the clipboard,
//   * Save as PDF  — paginated PDF via QPdfWriter (printable with any PDF
//                    viewer; Qt PrintSupport is not linked into the Designer).
// A note explains how to customise the shortcuts (Tools > Shortcut Editor).
//
// Closing the dialog stores its geometry in EditorSettings module state
// "shortcutCheatSheet". `settings` may be nullptr (nothing is persisted then).
// =============================================================================

#include <QDialog>

#include <memory>

class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

namespace vstg::designer
{
    class EditorSettings;
    class LanguageManager;
    class ShortcutManager;

    namespace dialogs
    {
        class TranslationBinder;
    }

    class ShortcutCheatSheetDialog final : public QDialog
    {
        Q_OBJECT

    public:
        ShortcutCheatSheetDialog(ShortcutManager &shortcuts, LanguageManager &i18n,
                                 QWidget *parent = nullptr, EditorSettings *settings = nullptr);

        ~ShortcutCheatSheetDialog() override;

    private:
        void buildUi();

        void retranslateUi();

        void reloadTree();

        void applyFilter();

        void copyAsText();

        void saveAsPdf();

        void refreshStatus();

        [[nodiscard]] QString cheatSheetPlainText() const;

        [[nodiscard]] QString cheatSheetHtml() const;

        [[nodiscard]] int visibleCommandCount() const;

        ShortcutManager &shortcuts_;
        LanguageManager &i18n_;
        EditorSettings *settings_{nullptr};
        std::unique_ptr<dialogs::TranslationBinder> binder_;

        QLineEdit *filterEdit_{nullptr};
        QTreeWidget *tree_{nullptr};
        QLabel *noteLabel_{nullptr};
        QLabel *statusLabel_{nullptr};
        QPushButton *copyButton_{nullptr};
        QPushButton *pdfButton_{nullptr};
        QString statusOverride_;
        bool statusIsError_{false};
    };
} // namespace vstg::designer

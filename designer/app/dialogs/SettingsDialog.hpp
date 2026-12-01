#pragma once

// =============================================================================
// SettingsDialog — standalone Designer settings window (modal QDialog) that
// hosts the reusable SettingsPanel.
//
// The dialog is a thin wrapper around SettingsPanel: the five tabs, the live
// language/theme handling and the staged apply logic all live in the panel.
// The dialog only adds the OK / Cancel / Apply buttons:
//   * OK      applies the panel and closes (exec() returns QDialog::Accepted),
//   * Apply   applies the panel and keeps the dialog open,
//   * Cancel  closes without applying the staged tabs. Language and theme
//             changes are live (applied and saved immediately) and are NOT
//             undone by Cancel.
// Every apply write emits settingsApplied() (forwarded from the panel) so
// MainWindow can refresh dependent UI.
//
// The dialog persists its geometry in EditorSettings module state "settings";
// the remembered tab index is owned by SettingsPanel (same module state, key
// "tab"). It is modal and can be constructed on the stack.
// =============================================================================

#include <QDialog>

namespace vstg::designer
{
    class CanvasManager;
    class EditorSettings;
    class LanguageManager;
    class SettingsPanel;
    class ShortcutManager;
    class ThemeManager;

    class SettingsDialog final : public QDialog
    {
        Q_OBJECT

    public:
        SettingsDialog(EditorSettings &settings, LanguageManager &i18n, ThemeManager &theme,
                       CanvasManager *canvas, QWidget *parent = nullptr,
                       ShortcutManager *shortcuts = nullptr);

        ~SettingsDialog() override;

        signals:
        // Emitted after Apply/OK persisted settings or after a live appearance
        // change (language/theme). Mirrors SettingsPanel::settingsApplied().

        void settingsApplied();

    private:
        void buildUi(ThemeManager &theme, CanvasManager *canvas, ShortcutManager *shortcuts);

        void retranslateWindowTitle();

        void saveDialogState();

        EditorSettings &settings_;
        LanguageManager &i18n_;
        SettingsPanel *panel_{nullptr};
    };
} // namespace vstg::designer

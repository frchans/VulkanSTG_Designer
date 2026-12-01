#pragma once

// =============================================================================
// SettingsDialog — tabbed Designer settings (Appearance / Canvas / Build /
// Shortcuts / Startup).
//
// Apply / Cancel semantics (also documented for MainWindow integration):
//   * Language and theme are live-preview settings: changing the combo applies
//     immediately (LanguageManager::setLocale / ThemeManager::apply) and writes
//     EditorSettings + save(). Cancel does NOT undo them.
//   * Every other tab is staged: values are written to EditorSettings and saved
//     only when Apply or OK is pressed. Closing with Cancel discards the staged
//     values (nothing else was written).
//   * OK applies and closes (accept()); after exec() == QDialog::Accepted all
//     settings are persisted. Apply keeps the dialog open and emits
//     settingsApplied() after each write.
//   * The Canvas tab also pushes the new display settings to the live
//     CanvasManager when one is supplied (grid / safe area / FPS / vsync /
//     logical resolution / scaling).
//
// The dialog is modal, null-safe for `canvas` (Vulkan may be unavailable) and
// for `shortcuts` (the Shortcuts tab disables its buttons), and remembers its
// geometry and last tab in EditorSettings module state "settings".
// =============================================================================

#include <QDialog>

#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTabWidget;

namespace vstg::designer
{
    class CanvasManager;
    class EditorSettings;
    class LanguageManager;
    class OpenFolderButton;
    class ShortcutManager;
    class ThemeManager;

    namespace dialogs
    {
        class TranslationBinder;
    }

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
        // change (language/theme). MainWindow may use it to refresh dependent UI.


        void settingsApplied();

    private:
        void buildUi();

        QWidget *buildAppearanceTab();

        QWidget *buildCanvasTab();

        QWidget *buildBuildTab();

        QWidget *buildShortcutsTab();

        QWidget *buildStartupTab();

        void loadFromSettings();

        void retranslateUi();

        void onApply();

        void onLanguageActivated(int index);

        void onThemeActivated(int index);

        void onScreenshot();

        void onBrowseEngineDirectory();

        void onCustomizeShortcuts();

        void onRestoreDefaultShortcuts();

        void updateCanvasStatus();

        void applyCanvasSettingsToManager();

        void showFeedback(const QString &message, bool error);

        void saveDialogState();

        [[nodiscard]] QString scalingSetting() const;

        EditorSettings &settings_;
        LanguageManager &i18n_;
        ThemeManager &theme_;
        CanvasManager *canvas_{nullptr};
        ShortcutManager *shortcuts_{nullptr};
        std::unique_ptr<dialogs::TranslationBinder> binder_;

        QTabWidget *tabs_{nullptr};
        QComboBox *languageCombo_{nullptr};
        QComboBox *themeCombo_{nullptr};

        QCheckBox *gridCheck_{nullptr};
        QCheckBox *safeAreaCheck_{nullptr};
        QCheckBox *fpsCheck_{nullptr};
        QCheckBox *vsyncCheck_{nullptr};
        QSpinBox *logicalWidthSpin_{nullptr};
        QSpinBox *logicalHeightSpin_{nullptr};
        QComboBox *scalingCombo_{nullptr};
        QPushButton *screenshotButton_{nullptr};
        QLabel *canvasStatusLabel_{nullptr};
        QLabel *screenshotStatusLabel_{nullptr};

        QComboBox *presetCombo_{nullptr};
        QSpinBox *jobsSpin_{nullptr};
        QCheckBox *validateCheck_{nullptr};
        QLineEdit *engineDirEdit_{nullptr};
        QPushButton *engineDirBrowseButton_{nullptr};
        OpenFolderButton *engineDirOpenButton_{nullptr};

        QLabel *shortcutsNoteLabel_{nullptr};
        QPushButton *customizeShortcutsButton_{nullptr};
        QPushButton *restoreShortcutsButton_{nullptr};

        QCheckBox *openLastProjectCheck_{nullptr};
        QCheckBox *showWelcomeCheck_{nullptr};

        QLabel *statusLabel_{nullptr};
        bool loading_{false};
    };
} // namespace vstg::designer

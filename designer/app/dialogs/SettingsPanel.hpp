#pragma once

// =============================================================================
// SettingsPanel — reusable Designer settings editor (Appearance / Canvas /
// Build / Shortcuts / Startup).
//
// The panel is the tabbed settings content extracted from SettingsDialog so the
// standalone settings window and the launcher's Settings tab share one
// implementation. It deliberately contains no dialog buttons: the host owns
// OK / Cancel / Apply and calls apply() when the user commits.
//
// Apply / Cancel semantics (identical to the former dialog):
//   * Language and theme are live-preview settings: changing the combo applies
//     immediately (LanguageManager::setLocale / ThemeManager::apply) and writes
//     EditorSettings + save(). Cancel does NOT undo them.
//   * Every other tab is staged: values are written to EditorSettings and saved
//     only when apply() is called. Discarding the panel without calling apply()
//     throws the staged values away (nothing else was written).
//   * apply() pushes the Canvas tab's display settings to the live CanvasManager
//     when one was supplied (grid / safe area / FPS / vsync / logical resolution
//     / scaling) and emits settingsApplied() after the write.
//   * settingsApplied() is also emitted after a live appearance (language/theme)
//     or shortcut edit, so the host can refresh dependent UI.
//
// The panel is null-safe for `canvas` (Vulkan may be unavailable; the Canvas tab
// disables its buttons and reports why) and for `shortcuts` (the Shortcuts tab
// disables its buttons). reload() restores the remembered tab index from
// EditorSettings module state "settings" (key "tab"); the destructor stores the
// current tab there so the next launch reopens it.
// =============================================================================

#include <QWidget>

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

    class SettingsPanel final : public QWidget
    {
        Q_OBJECT

    public:
        SettingsPanel(EditorSettings &settings, LanguageManager &i18n, ThemeManager &theme,
                      CanvasManager *canvas, QWidget *parent = nullptr,
                      ShortcutManager *shortcuts = nullptr);

        ~SettingsPanel() override;

        // Loads every control from EditorSettings (including the remembered tab).
        // No staged value is written and no live setting is applied.
        void reload();

        // Writes every staged value to EditorSettings, saves, pushes the Canvas
        // display settings to the live CanvasManager and emits settingsApplied().
        void apply();

        // Retranslates every tab, label and combo (live locale switch).
        void retranslate();

        signals:
        // Emitted after apply() persisted settings or after a live appearance
        // change (language/theme) or shortcut edit.

        void settingsApplied();

    private:
        void buildUi();

        QWidget *buildAppearanceTab();

        QWidget *buildCanvasTab();

        QWidget *buildBuildTab();

        QWidget *buildShortcutsTab();

        QWidget *buildStartupTab();

        void onLanguageActivated(int index);

        void onThemeActivated(int index);

        void onScreenshot();

        void onBrowseEngineDirectory();

        void onCustomizeShortcuts();

        void onRestoreDefaultShortcuts();

        void updateCanvasStatus();

        void applyCanvasSettingsToManager();

        void showFeedback(const QString &message, bool error);

        void saveTabState();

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

        QComboBox *startupBehaviorCombo_{nullptr};

        QLabel *statusLabel_{nullptr};
        bool loading_{false};
    };
} // namespace vstg::designer

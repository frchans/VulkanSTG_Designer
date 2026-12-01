#pragma once

// =============================================================================
// DesignerApplication — owns every editor service, the launcher and the main
// editor window.
//
// Startup (JetBrains-IDE style launcher + main program)
//   1. Vulkan environment (QT_VULKAN_LIB on macOS)
//   2. persisted EditorSettings
//   3. LanguageManager / ThemeManager / ShortcutManager
//   4. MainWindow (menus, docks, single Vulkan Canvas) — created hidden, shown
//      when a project session starts
//   5. LauncherWindow (project welcome screen) — shown when no project session
//   6. ModuleRegistry: built-in modules initialized with the EditorContext
//   7. start(): restore the project that was open at the previous exit, or show
//      the launcher.
//
// Session rule: exiting the application with a project open makes the next launch
// open that project directly; closing the project first (which shows the launcher
// again) makes the next launch start in the launcher.
// =============================================================================

#include <QObject>
#include <QString>

#include <memory>

#include "framework/module/EditorModule.hpp"

class QApplication;
class QWidget;

namespace vstg::designer
{
    class AssetDatabase;
    class BuildRunner;
    class CanvasManager;
    class DocumentManager;
    class EditorSettings;
    class LauncherWindow;
    class LanguageManager;
    class MainWindow;
    class ModuleRegistry;
    class Project;
    class ShortcutManager;
    class ThemeManager;
    class ValidationService;

    class DesignerApplication : public QObject
    {
        Q_OBJECT

    public:
        explicit DesignerApplication(QApplication &app, QObject *parent = nullptr);

        ~DesignerApplication() override;

        // Builds every service, the main window and the launcher. Returns false only
        // for fatal startup problems (the window may still open with a diagnostic
        // canvas).
        bool initialize(QString *error = nullptr);

        // Shows the launcher, or opens the project that was open at the previous
        // exit (see the session rule above).
        void start();

        // Ordered teardown: persists the session, detaches the canvas scene, shuts
        // the modules down, then destroys the windows and the Vulkan instance.
        // Call before QApplication exits.
        void shutdown();

        [[nodiscard]] MainWindow *window() const { return window_; }

        [[nodiscard]] LauncherWindow *launcher() const { return launcher_; }

        // ---- Project lifecycle (shared by the launcher and the main window) -----
        // New Project: unsaved-changes prompt, NewProjectDialog, generation, then
        // opens the generated project and switches to the main window.
        void newProject(QWidget *dialogParent = nullptr);

        // Open Project: folder picker, then openProject().
        bool openProjectDialog(QWidget *dialogParent = nullptr);

        // Opens a project folder (or its project.vstg.json) and shows the main
        // window. Errors are reported with a message box on `dialogParent`.
        bool openProject(const QString &path, QWidget *dialogParent = nullptr);

        // Close Project: prompt for unsaved changes, close the project and return to
        // the launcher (the main window is hidden).
        void closeProjectToLauncher();

        // True when the application may exit (unsaved changes confirmed); quits the
        // event loop when it may.
        bool requestQuit(QWidget *dialogParent = nullptr);

        void showLauncher();

        void showMainWindow();

        // True while start() restores the previous session (used to suppress the
        // first-run launcher page from stealing focus / dialogs).
        [[nodiscard]] bool restoringSession() const { return restoringSession_; }

        [[nodiscard]] EditorSettings &settings() { return *settings_; }
        [[nodiscard]] LanguageManager &i18n() { return *i18n_; }
        [[nodiscard]] ThemeManager &theme() { return *theme_; }
        [[nodiscard]] ShortcutManager &shortcuts() { return *shortcuts_; }
        [[nodiscard]] CanvasManager &canvas() { return *canvas_; }
        [[nodiscard]] Project &project() { return *project_; }
        [[nodiscard]] AssetDatabase &assets() { return *assets_; }
        [[nodiscard]] DocumentManager &documents() { return *documents_; }
        [[nodiscard]] ModuleRegistry &modules() { return *modules_; }
        [[nodiscard]] BuildRunner &builder() { return *builder_; }
        [[nodiscard]] ValidationService &validation() { return *validation_; }
        [[nodiscard]] EditorContext &context() { return context_; }

        // Ensures Qt can find the Vulkan loader on platforms where Qt does not ship
        // one (notably macOS + Homebrew/MoltenVK). Safe to call repeatedly.
        static void prepareVulkanEnvironment();

        // Canonical paths used by Help/Welcome flows.
        [[nodiscard]] static QString documentationDirectory();

        [[nodiscard]] static QString manualPath();

        // Optional, fully editable About page (docs/ABOUT.md). Empty when the file
        // is absent: the dialog then falls back to its built-in text.
        [[nodiscard]] static QString aboutPath();

        signals:


        void languageChanged(const QString &locale);

    public
        slots:


        void retranslate();

    private:
        // Restores the project that was open when the Designer last exited (only
        // when the startup preference asks for it and the folder still exists).
        bool shouldRestoreLastProject() const;

        // Writes the current session (project that is open right now) so the next
        // launch knows whether to restore it or show the launcher.
        void persistSession();

        QApplication &app_;
        std::unique_ptr<EditorSettings> settings_;
        std::unique_ptr<LanguageManager> i18n_;
        std::unique_ptr<ThemeManager> theme_;
        std::unique_ptr<ShortcutManager> shortcuts_;
        std::unique_ptr<CanvasManager> canvas_;
        std::unique_ptr<Project> project_;
        std::unique_ptr<AssetDatabase> assets_;
        std::unique_ptr<DocumentManager> documents_;
        std::unique_ptr<ModuleRegistry> modules_;
        std::unique_ptr<BuildRunner> builder_;
        std::unique_ptr<ValidationService> validation_;
        MainWindow *window_{nullptr};
        LauncherWindow *launcher_{nullptr};
        EditorContext context_{};
        bool initialized_{false};
        bool shuttingDown_{false};
        bool quitting_{false};
        bool restoringSession_{false};
    };
} // namespace vstg::designer

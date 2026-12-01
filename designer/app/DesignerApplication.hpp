#pragma once

// =============================================================================
// DesignerApplication — owns every editor service and the main window.
//
// Startup order
//   1. Vulkan environment (QT_VULKAN_LIB on macOS)
//   2. persisted EditorSettings
//   3. LanguageManager / ThemeManager / ShortcutManager
//   4. MainWindow (menus, docks, single Vulkan Canvas)
//   5. ModuleRegistry: built-in modules initialized with the EditorContext
//   6. last project re-opened (or the welcome/new-project flow)
// =============================================================================

#include <QObject>
#include <QString>

#include <memory>

#include "framework/module/EditorModule.hpp"

class QApplication;

namespace vstg::designer
{
    class AssetDatabase;
    class BuildRunner;
    class CanvasManager;
    class DocumentManager;
    class EditorSettings;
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

        // Builds every service and the main window. Returns false only for fatal
        // startup problems (the window may still open with a diagnostic canvas).
        bool initialize(QString *error = nullptr);

        // Opens the previous project (or leaves the welcome flow).
        void start();

        // Saves settings and shuts the modules down. Call before QApplication exits.
        void shutdown();

        [[nodiscard]] MainWindow *window() const { return window_; }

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

        signals:


        void languageChanged(const QString &locale);

    public
        slots:


        void retranslate();

    private:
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
        EditorContext context_{};
        bool initialized_{false};
    };
} // namespace vstg::designer

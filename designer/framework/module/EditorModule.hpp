#pragma once

// =============================================================================
// EditorModule — the plugin boundary of the unified Designer.
//
// Each feature editor (Stage, Danmaku, Screens, Story, Character, Audio, Fonts,
// Game Config, Bullet Designer, Resolution Lab) is an EditorModule. Modules are
// registered statically at startup (no dynamic ABI plugins yet): see
// ModuleRegistry::registerBuiltinModules().
//
// A module provides
//   * a PreviewScene drawn by the single central Vulkan canvas,
//   * inspector / timeline dock widgets,
//   * its own menu + toolbar actions (shortcut-managed),
//   * document routing (which content documents it edits).
// =============================================================================

#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <functional>

#include "vstg/data/ContentDatabase.hpp"

class QAction;
class QMainWindow;
class QWidget;

namespace vstg::designer
{
    class AssetDatabase;
    class BuildRunner;
    class CanvasManager;
    class DocumentManager;
    class EditorSettings;
    class LanguageManager;
    class ModuleRegistry;
    class Project;
    class PreviewScene;
    class ShortcutManager;
    class ThemeManager;
    class ValidationService;

    // Shared services handed to every module. Lifetime is owned by DesignerApplication.
    struct EditorContext
    {
        QMainWindow *window{nullptr};
        Project *project{nullptr};
        AssetDatabase *assets{nullptr};
        CanvasManager *canvas{nullptr};
        DocumentManager *documents{nullptr};
        ShortcutManager *shortcuts{nullptr};
        LanguageManager *i18n{nullptr};
        EditorSettings *settings{nullptr};
        ThemeManager *theme{nullptr};
        ModuleRegistry *modules{nullptr};
        BuildRunner *builder{nullptr};
        ValidationService *validation{nullptr};
        std::function<void(const QString &)> status;
        std::function<void(const QString & title, const QString & message)> error;
        std::function<void(const QString & actionId)> executeAction;
    };

    class EditorModule : public QObject
    {
        Q_OBJECT

    public:
        explicit EditorModule(QObject *parent = nullptr) : QObject(parent) {}

        ~EditorModule() override = default;

        // Identity
        [[nodiscard]] virtual QString id() const = 0; // "stage", "danmaku", ...
        [[nodiscard]] virtual QString titleKey() const = 0; // i18n key
        [[nodiscard]] virtual QString iconText() const { return {}; } // short glyph for the switcher
        [[nodiscard]] virtual int order() const { return 100; }

        // Lifecycle
        virtual void initialize(EditorContext &context) = 0;

        virtual void shutdown() {}

        virtual void retranslate() = 0;

        // Which content documents this module edits (used to route project-tree clicks).
        [[nodiscard]] virtual QList<vstg::data::DocumentType> documentTypes() const { return {}; }

        // Opens a document by id. Return true when handled. Modules usually select
        // it in their UI and activate themselves through EditorContext::executeAction.
        virtual bool openDocument(vstg::data::DocumentType type, const QString &id)
        {
            (void) type;
            (void) id;
            return false;
        }

        // Dock widgets (owned by the module; the main window reparents them).
        virtual QWidget *inspectorWidget() { return nullptr; }
        virtual QWidget *timelineWidget() { return nullptr; }
        virtual QWidget *extraPanelWidget() { return nullptr; }
        [[nodiscard]] virtual QString inspectorTitleKey() const { return titleKey(); }
        [[nodiscard]] virtual QString timelineTitleKey() const { return {}; }
        [[nodiscard]] virtual QString extraPanelTitleKey() const { return {}; }

        // Actions appended to the Tools menu / module toolbar.
        virtual QList<QAction *> moduleActions() { return {}; }

        // Canvas preview for this module (may be null: the canvas keeps the previous one).
        virtual PreviewScene *previewScene() { return nullptr; }

        // Activation
        virtual void onActivated() {}
        virtual void onDeactivated() {}
        virtual void onProjectOpened() {}
        virtual void onProjectClosed() {}
        virtual void onProjectSaved() {}

        // Document state (used by File > Save / Save All / close prompts)
        [[nodiscard]] virtual bool hasUnsavedChanges() const { return false; }

        virtual bool saveCurrentDocument(QString *error = nullptr)
        {
            (void) error;
            return true;
        }

        [[nodiscard]] virtual QString currentDocumentName() const { return {}; }

    protected:
        [[nodiscard]] EditorContext &context() { return *context_; }
        [[nodiscard]] const EditorContext &context() const { return *context_; }

    private:
        friend class ModuleRegistry;
        EditorContext *context_{nullptr};
    };
} // namespace vstg::designer

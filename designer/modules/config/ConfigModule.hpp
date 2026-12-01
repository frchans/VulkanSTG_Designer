#pragma once

// =============================================================================
// ConfigModule — the Game Config editor.
//
// Owns the project's GameConfig documents (normally `default`) and edits every
// group the runtime reads: display/resolution presets, audio volumes + BGM style
// switching rules, key bindings, gameplay values and the startup flow. The
// canvas shows ConfigPreviewScene, a summary board of what the game will read.
//
// "Generate runtime config" persists the GameConfig document, syncs the startup
// entry points into Content/game.json (the runtime manifest) and writes a
// human-readable <Content>/config/runtime_summary.json so creators can verify
// the generated game's inputs. No parallel config format is introduced: the
// GameConfig JSON remains the single source of truth.
//
// Factory: createConfigModule() (wired into modules/BuiltinModules.cpp by the
// lead; this file does not touch it).
// =============================================================================

#include <QList>
#include <QObject>
#include <QString>

#include <memory>

#include "framework/module/EditorModule.hpp"
#include "vstg/data/Types.hpp"

class QAction;

namespace vstg::designer
{
    class ConfigInspector;
    class ConfigPreviewScene;

    class ConfigModule final : public EditorModule
    {
        Q_OBJECT

    public:
        explicit ConfigModule(QObject *parent = nullptr);

        ~ConfigModule() override;

        // ---- EditorModule ------------------------------------------------------
        [[nodiscard]] QString id() const override { return QStringLiteral("config"); }
        [[nodiscard]] QString titleKey() const override { return QStringLiteral("module.config.title"); }
        [[nodiscard]] QString iconText() const override { return QStringLiteral("CFG"); }
        [[nodiscard]] int order() const override { return 80; }

        void initialize(EditorContext &context) override;

        void shutdown() override;

        void retranslate() override;

        [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const override;

        bool openDocument(vstg::data::DocumentType type, const QString &id) override;

        QWidget *inspectorWidget() override;

        [[nodiscard]] QString inspectorTitleKey() const override { return QStringLiteral("module.config.inspector"); }

        [[nodiscard]] QList<QAction *> moduleActions() override;

        PreviewScene *previewScene() override;

        void onActivated() override;

        void onProjectOpened() override;

        void onProjectClosed() override;

        void onProjectSaved() override;

        [[nodiscard]] bool hasUnsavedChanges() const override;

        bool saveCurrentDocument(QString *error = nullptr) override;

        [[nodiscard]] QString currentDocumentName() const override;

    private:
        void createActions();

        void refreshActionTexts();

        void updateActionStates();

        void ensureWidgets();

        [[nodiscard]] vstg::data::ContentDatabase *mutableContent();

        [[nodiscard]] const vstg::data::ContentDatabase *content() const;

        [[nodiscard]] vstg::data::GameConfig *currentConfig();

        [[nodiscard]] const vstg::data::GameConfig *currentConfig() const;

        void registerDocument(const QString &id);

        void selectDefaultDocument();

        void updatePreview();

        void onDocumentSelected(const QString &id);

        void onDocumentEdited(const QString &id);

        void createConfiguration();

        void resetKeybindings();

        void generateRuntimeConfig();

        // Copies the startup entry points into Content/game.json and points its
        // gameConfig field at the edited document.
        bool syncGameManifest(QString *error);

        bool writeRuntimeSummary(QString *error);

        void setStatus(const QString &text);

        void showError(const QString &title, const QString &message);

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        ConfigInspector *inspector_{nullptr};
        std::unique_ptr<ConfigPreviewScene> scene_{};
        QAction *generateAction_{nullptr};
        QAction *resetBindingsAction_{nullptr};
        QString currentId_{};
        bool currentDirty_{false};
    };

    std::unique_ptr<EditorModule> createConfigModule();
} // namespace vstg::designer

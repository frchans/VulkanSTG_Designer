#pragma once

// =============================================================================
// BackgroundModule — the scrolling-background editor.
//
// Backgrounds are standalone content documents (Content/backgrounds/*.json) used
// by stages, screens, story scenes and endings. Before this module existed the
// project tree listed them but no editor claimed the document type, so
// double-clicking a background reported "No module can edit this document type".
//
// The module owns
//   * BackgroundInspector — library + property grid (sky gradient, star field and
//     the ordered scroll-layer list),
//   * BackgroundPreviewScene — a runtime-accurate live preview on the single
//     Vulkan canvas (vstg::render::drawStageBackground with the real assets),
//   * New/Delete document commands wired into Tools > Editor Tools.
//
// Factory: createBackgroundModule(), registered by modules/BuiltinModules.cpp.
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
    class BackgroundInspector;
    class BackgroundPreviewScene;

    class BackgroundModule final : public EditorModule
    {
        Q_OBJECT

    public:
        explicit BackgroundModule(QObject *parent = nullptr);

        ~BackgroundModule() override;

        // ---- EditorModule ------------------------------------------------------
        [[nodiscard]] QString id() const override { return QStringLiteral("background"); }
        [[nodiscard]] QString titleKey() const override { return QStringLiteral("module.background.title"); }
        [[nodiscard]] QString iconText() const override { return QStringLiteral("BG"); }
        [[nodiscard]] int order() const override { return 55; }

        void initialize(EditorContext &context) override;

        void shutdown() override;

        void retranslate() override;

        [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const override;

        bool openDocument(vstg::data::DocumentType type, const QString &id) override;

        QWidget *inspectorWidget() override;

        [[nodiscard]] QString inspectorTitleKey() const override
        {
            return QStringLiteral("module.background.inspector");
        }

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

        [[nodiscard]] vstg::data::Background *currentBackground();

        [[nodiscard]] const vstg::data::Background *currentBackground() const;

        void registerDocument(const QString &id);

        void selectFirstDocument();

        void updatePreview();

        void onDocumentSelected(const QString &id);

        void onDocumentEdited(const QString &id);

        void createBackground();

        void deleteCurrent();

        void setStatus(const QString &text);

        void showError(const QString &title, const QString &message);

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        BackgroundInspector *inspector_{nullptr};
        std::unique_ptr<BackgroundPreviewScene> scene_{};
        QAction *createAction_{nullptr};
        QAction *deleteAction_{nullptr};
        QString currentId_{};
        bool currentDirty_{false};
    };

    std::unique_ptr<EditorModule> createBackgroundModule();
} // namespace vstg::designer

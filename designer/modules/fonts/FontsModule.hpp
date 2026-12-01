#pragma once

// =============================================================================
// FontsModule — the in-game font editor (TTF/OTF library + live specimen).
//
// Edits FontSpec documents of the open project:
//   * import TTF/OTF/TTC files through Project::importFont and auto-create one
//     FontSpec per copied file (name/family seeded from the file name, file path
//     pointed at fonts/<name>, all five locales covered, "ui" usage),
//   * library list + inspector (FontsInspector),
//   * a live specimen on the canvas (FontPreviewScene) rendered through the
//     engine FontLibrary/GameFont in all five locales, with metrics and the
//     pixelArt rasterization difference; missing files fall back to embedded text,
//   * "Set as default UI font" writes the active GameConfig.defaultFont and
//     persists it together with Content/game.json (the manifest entry point).
//
// Factory: createFontsModule() (wired into modules/BuiltinModules.cpp by the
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
    class FontsInspector;
    class FontPreviewScene;

    class FontsModule final : public EditorModule
    {
        Q_OBJECT

    public:
        explicit FontsModule(QObject *parent = nullptr);

        ~FontsModule() override;

        // ---- EditorModule ------------------------------------------------------
        [[nodiscard]] QString id() const override { return QStringLiteral("fonts"); }
        [[nodiscard]] QString titleKey() const override { return QStringLiteral("module.fonts.title"); }
        [[nodiscard]] QString iconText() const override { return QStringLiteral("FNT"); }
        [[nodiscard]] int order() const override { return 70; }

        void initialize(EditorContext &context) override;

        void shutdown() override;

        void retranslate() override;

        [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const override;

        bool openDocument(vstg::data::DocumentType type, const QString &id) override;

        QWidget *inspectorWidget() override;

        [[nodiscard]] QString inspectorTitleKey() const override { return QStringLiteral("module.fonts.inspector"); }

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

        [[nodiscard]] vstg::data::FontSpec *currentFont();

        [[nodiscard]] const vstg::data::FontSpec *currentFont() const;

        void registerDocument(const QString &id);

        void selectFirstDocument();

        void updatePreview();

        void onDocumentSelected(const QString &id);

        void onDocumentEdited(const QString &id);

        void createFont();

        void importFonts();

        void deleteCurrent();

        void setAsDefaultUiFont();

        void setStatus(const QString &text);

        void showError(const QString &title, const QString &message);

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        FontsInspector *inspector_{nullptr};
        std::unique_ptr<FontPreviewScene> scene_{};
        QAction *importAction_{nullptr};
        QAction *setDefaultAction_{nullptr};
        QString currentId_{};
        bool currentDirty_{false};
    };

    std::unique_ptr<EditorModule> createFontsModule();
} // namespace vstg::designer

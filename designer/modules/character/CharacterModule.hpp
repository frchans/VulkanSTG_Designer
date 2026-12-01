#pragma once

// =============================================================================
// CharacterModule — "character" feature editor (order 50).
//
// Edits vstg::data::Character documents: localized name (5 locales), role,
// sprite / focus sprite textures, speed / focus speed / hitbox / lives / bombs,
// default font, HUD name colour, and the portraits with their per-expression
// texture / frames animation / scale / offset / anchor.
//
// Docks
//   inspector   : character selector + character document properties
//   module panel: portrait list, expression inspector and frame animation editor
//   preview     : CharacterPreviewScene (custom Renderer2D portrait preview
//                 drawn inside the central Canvas; no engine preview class)
// =============================================================================

#include <QList>
#include <QMetaObject>
#include <QSet>
#include <QSize>
#include <QString>

#include <memory>

#include "framework/module/EditorModule.hpp"
#include "vstg/data/Types.hpp"

class QAction;
class QTimer;
class QUndoStack;
class QWidget;

namespace vstg::designer
{
    class CharacterInspector;
    class CharacterPreviewScene;
    class PortraitEditor;
    class Project;

    [[nodiscard]] std::unique_ptr<EditorModule> createCharacterModule();

    class CharacterModule final : public EditorModule
    {
        Q_OBJECT

    public:
        explicit CharacterModule(QObject *parent = nullptr);

        ~CharacterModule() override;

        // Identity
        [[nodiscard]] QString id() const override;

        [[nodiscard]] QString titleKey() const override;

        [[nodiscard]] QString iconText() const override;

        [[nodiscard]] int order() const override;

        [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const override;

        // Lifecycle
        void initialize(EditorContext &context) override;

        void retranslate() override;

        // Documents
        bool openDocument(vstg::data::DocumentType type, const QString &id) override;

        // Docks
        QWidget *inspectorWidget() override;

        QWidget *extraPanelWidget() override;

        [[nodiscard]] QString inspectorTitleKey() const override;

        [[nodiscard]] QString extraPanelTitleKey() const override;

        // Actions / preview
        QList<QAction *> moduleActions() override;

        PreviewScene *previewScene() override;

        // Activation / project
        void onActivated() override;

        void onDeactivated() override;

        void onProjectOpened() override;

        void onProjectClosed() override;

        // Dirty state
        [[nodiscard]] bool hasUnsavedChanges() const override;

        bool saveCurrentDocument(QString *error = nullptr) override;

        [[nodiscard]] QString currentDocumentName() const override;

    private:
        void ensureWidgets();

        void wireWidgets();

        void defineActions();

        [[nodiscard]] bool ensureActiveForEdit();

        void refreshProjectState();

        void openCharacter(const QString &id);

        void importPortraitTexture();

        void markDirty(bool structural);

        void syncPreview();

        // Canvas direct manipulation.
        void onCanvasExpressionPicked(int index);

        void onCanvasExpressionDoubleClicked(int index);

        void onCanvasOffsetCommitted(int index, const vstg::Vec2f &beforeOffset);

        void bindUndoActions();

        void unbindUndoActions();

        void applyCharacterSnapshot(const QString &id, const vstg::data::Character &snapshot);

        void pushCharacterSnapshot(const QString &text,
                                   const vstg::data::Character &before,
                                   const vstg::data::Character &after);

        [[nodiscard]] vstg::data::Character *currentCharacterDoc();

        void clearCurrent();

        void applyLogicalSize();

        [[nodiscard]] QSize logicalSize() const;

        [[nodiscard]] QString preferredCharacterId() const;

        [[nodiscard]] QString resolveBackdrop() const;

        void registerOpenDocument(const QString &id);

        void loadSettings();

        void saveSettings();

        void updateStatus(const QString &message);

        Project *project_{nullptr};
        QString characterId_{};
        QString backdropId_{};
        int expressionIndex_{0};
        QSet<QString> dirtyIds_{};
        QList<QAction *> actions_{};

        CharacterInspector *inspector_{nullptr};
        PortraitEditor *portraitEditor_{nullptr};
        std::unique_ptr<CharacterPreviewScene> preview_;
        QUndoStack *undoStack_{nullptr};
        QMetaObject::Connection undoConnection_{};
        QMetaObject::Connection redoConnection_{};
        bool active_{false};
        bool initialized_{false};
        bool actionsDefined_{false};
    };
} // namespace vstg::designer

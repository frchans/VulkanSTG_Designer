#pragma once

// =============================================================================
// BulletModule — the Bullet Designer feature module.
//
// Owns the five bullet content document types (shape, motion, laser, advanced
// bullet, spell card), a left-hand document browser, the type-specific editors
// stacked beside it and the canvas preview scene. All document reads/writes go
// through the project's ContentDatabase; the shell's DocumentManager tracks
// dirty state so File > Save / Save All work.
//
//   BulletModule
//     ├─ BulletDocumentPanel      type + document browser, new/clone/delete
//     ├─ ShapeEditor              BulletShape        (texture import, hull)
//     ├─ MathMotionEditor         BulletMotion       (math + LaTeX authoring)
//     ├─ LaserEditor              LaserSpec          (lifecycle strip)
//     ├─ AdvancedBulletEditor     AdvancedBulletSpec (own preview simulation)
//     ├─ SpellCardEditor          SpellCard          (effect parameters)
//     └─ BulletPreviewScene       the single canvas preview surface
// =============================================================================

#include <QList>
#include <QString>

#include <functional>
#include <memory>

#include "framework/module/EditorModule.hpp"
#include "modules/bullet/BulletEditorSupport.hpp"

class QCheckBox;
class QGroupBox;
class QLabel;
class QStackedWidget;

namespace vstg::designer
{
    class Vector2Edit;

    namespace bullet
    {
        class AdvancedBulletEditor;
        class BulletDocumentPanel;
        class BulletPreviewScene;
        class BulletUi;
        class LaserEditor;
        class MathMotionEditor;
        class ShapeEditor;
        class SpellCardEditor;

        class BulletModule final : public EditorModule
        {
            Q_OBJECT

        public:
            explicit BulletModule(QObject *parent = nullptr);

            ~BulletModule() override;

            // ---- EditorModule identity -------------------------------------------
            [[nodiscard]] QString id() const override { return QStringLiteral("bullet"); }
            [[nodiscard]] QString titleKey() const override { return QStringLiteral("module.bullet.title"); }
            [[nodiscard]] QString iconText() const override { return QStringLiteral("BUL"); }
            [[nodiscard]] int order() const override { return 20; }

            // ---- Lifecycle --------------------------------------------------------
            void initialize(EditorContext &context) override;

            void retranslate() override;

            [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const override;

            bool openDocument(vstg::data::DocumentType type, const QString &id) override;

            QWidget *inspectorWidget() override;

            QWidget *timelineWidget() override { return nullptr; }
            QWidget *extraPanelWidget() override { return nullptr; }

            [[nodiscard]] QString inspectorTitleKey() const override
            {
                return QStringLiteral("module.bullet.inspector");
            }

            QList<QAction *> moduleActions() override;

            PreviewScene *previewScene() override;

            void onActivated() override;

            void onDeactivated() override;

            void onProjectOpened() override;

            void onProjectClosed() override;

            [[nodiscard]] bool hasUnsavedChanges() const override;

            bool saveCurrentDocument(QString *error) override;

            [[nodiscard]] QString currentDocumentName() const override;

        private:
            using DocumentType = vstg::data::DocumentType;

            void buildInspector();

            void buildPreviewOptions(QWidget *parent);

            void buildActions();

            void refreshDocumentList();

            void showEditorPage(DocumentType type);

            void selectFirstDocument();

            void activateInternal(DocumentType type, const QString &id, bool registerWithDocuments);

            void clearCurrentDocument();

            void refreshPreview();

            void documentEdited();

            void registerOpenDocument(DocumentType type, const QString &id);

            bool saveDocument(DocumentType type, const QString &id, QString *error);

            void createDocument(DocumentType type);

            void cloneCurrentDocument();

            void deleteCurrentDocument();

            void runMathSelfTest();

            void resetSandboxPositions();

            // Current-document accessors handed to the editors. They re-fetch from the
            // ContentDatabase on every call, so no editor can hold a dangling pointer.
            [[nodiscard]] vstg::data::BulletShape *currentShape();

            [[nodiscard]] vstg::data::BulletMotion *currentMotion();

            [[nodiscard]] vstg::data::LaserSpec *currentLaser();

            [[nodiscard]] vstg::data::AdvancedBulletSpec *currentAdvanced();

            [[nodiscard]] vstg::data::SpellCard *currentSpellCard();

            [[nodiscard]] bool documentExists(DocumentType type, const QString &id) const;

            [[nodiscard]] bool projectOpen() const;

            [[nodiscard]] int editorIndexFor(DocumentType type) const;

            void syncSandboxControls();

            EditorContext *ctx_{nullptr};
            BulletEditorHost host_{};
            std::unique_ptr<BulletUi> ui_;
            std::unique_ptr<BulletPreviewScene> scene_;

            QWidget *inspector_{nullptr};
            BulletDocumentPanel *browser_{nullptr};
            QStackedWidget *editorStack_{nullptr};
            QLabel *emptyLabel_{nullptr};
            ShapeEditor *shapeEditor_{nullptr};
            MathMotionEditor *motionEditor_{nullptr};
            LaserEditor *laserEditor_{nullptr};
            AdvancedBulletEditor *advancedEditor_{nullptr};
            SpellCardEditor *spellCardEditor_{nullptr};

            QGroupBox *sandboxGroup_{nullptr};
            QCheckBox *targetEnabledCheck_{nullptr};
            QCheckBox *movingTargetCheck_{nullptr};
            QCheckBox *gridCheck_{nullptr};
            QCheckBox *trailsCheck_{nullptr};
            Vector2Edit *targetPositionEdit_{nullptr};
            Vector2Edit *sourcePositionEdit_{nullptr};

            QList<QAction *> actions_{};
            DocumentType currentType_{vstg::data::DocumentType::BulletShape};
            QString currentId_{};
            bool building_{false};
        };
    } // namespace bullet
} // namespace vstg::designer

// Factory wired into designer/modules/BuiltinModules.cpp by the shell.
std::unique_ptr<vstg::designer::EditorModule> createBulletModule();

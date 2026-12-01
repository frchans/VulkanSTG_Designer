#include "modules/bullet/BulletModule.hpp"

#include <QAction>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QLabel>
#include <QMessageBox>
#include <QPointF>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <string>
#include <vector>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "framework/widgets/Vector2Edit.hpp"
#include "modules/bullet/AdvancedBulletEditor.hpp"
#include "modules/bullet/BulletDocumentPanel.hpp"
#include "modules/bullet/BulletPreviewScene.hpp"
#include "modules/bullet/LaserEditor.hpp"
#include "modules/bullet/MathMotionEditor.hpp"
#include "modules/bullet/ShapeEditor.hpp"
#include "modules/bullet/SpellCardEditor.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        using vstg::data::AdvancedBulletSpec;
        using vstg::data::BulletMotion;
        using vstg::data::BulletShape;
        using vstg::data::ContentDatabase;
        using vstg::data::DocumentType;
        using vstg::data::LaserSpec;
        using vstg::data::SpellCard;

        constexpr int kEmptyPageIndex = 5;

        template<typename Document>
        bool replaceDocument(ContentDatabase &content, const Document &source, const std::string &id)
        {
            Document copy = source;
            copy.id = id;
            return content.insert(copy);
        }
    } // namespace

    BulletModule::BulletModule(QObject *parent) : EditorModule(parent) {}

    BulletModule::~BulletModule() = default;

    // -----------------------------------------------------------------------------
    // Identity / document routing
    // -----------------------------------------------------------------------------

    QList<vstg::data::DocumentType> BulletModule::documentTypes() const
    {
        return {
            DocumentType::BulletShape, DocumentType::BulletMotion, DocumentType::Laser,
            DocumentType::AdvancedBullet, DocumentType::SpellCard
        };
    }

    bool BulletModule::projectOpen() const
    {
        return ctx_ != nullptr && ctx_->project != nullptr && ctx_->project->isOpen();
    }

    bool BulletModule::documentExists(DocumentType type, const QString &id) const
    {
        if (id.isEmpty() || !projectOpen()) return false;
        const std::string key = id.toStdString();
        const ContentDatabase &content = ctx_->project->content();
        switch (type)
        {
            case DocumentType::BulletShape: return content.findShape(key) != nullptr;
            case DocumentType::BulletMotion: return content.findMotion(key) != nullptr;
            case DocumentType::Laser: return content.findLaser(key) != nullptr;
            case DocumentType::AdvancedBullet: return content.findAdvanced(key) != nullptr;
            case DocumentType::SpellCard: return content.findSpellCard(key) != nullptr;
            default: return false;
        }
    }

    int BulletModule::editorIndexFor(DocumentType type) const
    {
        switch (type)
        {
            case DocumentType::BulletShape: return 0;
            case DocumentType::BulletMotion: return 1;
            case DocumentType::Laser: return 2;
            case DocumentType::AdvancedBullet: return 3;
            case DocumentType::SpellCard: return 4;
            default: return kEmptyPageIndex;
        }
    }

    // -----------------------------------------------------------------------------
    // Init / i18n
    // -----------------------------------------------------------------------------

    void BulletModule::initialize(EditorContext &context)
    {
        ctx_ = &context;
        host_.i18n = context.i18n;
        host_.project = context.project;
        host_.assets = context.assets;
        host_.canvas = context.canvas;
        host_.theme = context.theme;
        host_.documentEdited = [this]() { documentEdited(); };
        host_.status = [this](const QString &message) { if (ctx_ != nullptr && ctx_->status) ctx_->status(message); };
        host_.error = [this](const QString &title, const QString &message)
        {
            if (ctx_ != nullptr && ctx_->error) ctx_->error(title, message);
        };

        ui_ = std::make_unique<BulletUi>(context.i18n);
        scene_ = std::make_unique<BulletPreviewScene>();
        scene_->setLanguageManager(context.i18n);
        buildActions();

        // The shell currently only retranslates shortcut-managed actions and dock
        // titles, so the module retranslates itself when the language changes.
        if (context.i18n != nullptr)
        {
            connect(context.i18n, &LanguageManager::localeChanged, this,
                    [this](const QString &) { retranslate(); });
        }
    }

    void BulletModule::retranslate()
    {
        if (ui_ != nullptr) ui_->retranslate();
        if (browser_ != nullptr) browser_->retranslate();
        if (shapeEditor_ != nullptr) shapeEditor_->retranslate();
        if (motionEditor_ != nullptr) motionEditor_->retranslate();
        if (laserEditor_ != nullptr) laserEditor_->retranslate();
        if (advancedEditor_ != nullptr) advancedEditor_->retranslate();
        if (spellCardEditor_ != nullptr) spellCardEditor_->retranslate();
    }

    // -----------------------------------------------------------------------------
    // Inspector UI
    // -----------------------------------------------------------------------------

    QWidget *BulletModule::inspectorWidget()
    {
        buildInspector();
        return inspector_;
    }

    void BulletModule::buildInspector()
    {
        if (inspector_ != nullptr || ctx_ == nullptr) return;
        building_ = true;
        QWidget *parent = ctx_->window;
        inspector_ = new QWidget(parent);
        inspector_->setObjectName(QStringLiteral("bulletInspector"));
        auto *root = new QVBoxLayout(inspector_);
        root->setContentsMargins(4, 4, 4, 4);
        root->setSpacing(4);

        auto *splitter = new QSplitter(Qt::Horizontal, inspector_);
        splitter->setChildrenCollapsible(false);
        browser_ = new BulletDocumentPanel(host_, splitter);
        splitter->addWidget(browser_);

        auto *right = new QWidget(splitter);
        auto *rightLayout = new QVBoxLayout(right);
        rightLayout->setContentsMargins(0, 0, 0, 0);
        rightLayout->setSpacing(4);

        editorStack_ = new QStackedWidget(right);
        shapeEditor_ = new ShapeEditor(host_, [this]() { return currentShape(); }, editorStack_);
        motionEditor_ = new MathMotionEditor(host_, [this]() { return currentMotion(); }, editorStack_);
        laserEditor_ = new LaserEditor(host_, [this]() { return currentLaser(); }, editorStack_);
        advancedEditor_ =
                new AdvancedBulletEditor(host_, [this]() { return currentAdvanced(); }, editorStack_);
        spellCardEditor_ =
                new SpellCardEditor(host_, [this]() { return currentSpellCard(); }, editorStack_);
        editorStack_->addWidget(shapeEditor_);
        editorStack_->addWidget(motionEditor_);
        editorStack_->addWidget(laserEditor_);
        editorStack_->addWidget(advancedEditor_);
        editorStack_->addWidget(spellCardEditor_);
        emptyLabel_ = new QLabel(editorStack_);
        emptyLabel_->setAlignment(Qt::AlignCenter);
        emptyLabel_->setWordWrap(true);
        ui_->bind(emptyLabel_, "bullet.inspector.empty",
                  "Select or create a bullet document to start designing.");
        editorStack_->addWidget(emptyLabel_);
        editorStack_->setCurrentIndex(kEmptyPageIndex);
        rightLayout->addWidget(editorStack_, 1);

        buildPreviewOptions(right);
        rightLayout->addWidget(sandboxGroup_);

        splitter->addWidget(right);
        splitter->setStretchFactor(0, 0);
        splitter->setStretchFactor(1, 1);
        splitter->setSizes({190, 560});
        root->addWidget(splitter);

        connect(browser_, &BulletDocumentPanel::documentActivated, this,
                [this](DocumentType type, const QString &id) { activateInternal(type, id, true); });
        connect(browser_, &BulletDocumentPanel::noDocumentActive, this,
                [this](DocumentType type)
                {
                    currentType_ = type;
                    clearCurrentDocument();
                });
        connect(browser_, &BulletDocumentPanel::createRequested, this,
                [this](DocumentType type) { createDocument(type); });
        connect(browser_, &BulletDocumentPanel::cloneRequested, this,
                [this](DocumentType, const QString &) { cloneCurrentDocument(); });
        connect(browser_, &BulletDocumentPanel::deleteRequested, this,
                [this](DocumentType, const QString &) { deleteCurrentDocument(); });

        // Keep the browser label in sync when a document is renamed.
        connect(shapeEditor_, &ShapeEditor::documentChanged, this, [this]()
        {
            if (browser_ != nullptr) browser_->updateCurrentItemLabel();
        });
        connect(motionEditor_, &MathMotionEditor::documentChanged, this, [this]()
        {
            if (browser_ != nullptr) browser_->updateCurrentItemLabel();
        });
        connect(laserEditor_, &LaserEditor::documentChanged, this, [this]()
        {
            if (browser_ != nullptr) browser_->updateCurrentItemLabel();
        });
        connect(advancedEditor_, &AdvancedBulletEditor::documentChanged, this, [this]()
        {
            if (browser_ != nullptr) browser_->updateCurrentItemLabel();
        });
        connect(spellCardEditor_, &SpellCardEditor::documentChanged, this, [this]()
        {
            if (browser_ != nullptr) browser_->updateCurrentItemLabel();
        });

        syncSandboxControls();
        building_ = false;
        if (projectOpen()) { browser_->refresh(); }
    }

    void BulletModule::buildPreviewOptions(QWidget *parent)
    {
        sandboxGroup_ = new QGroupBox(parent);
        sandboxGroup_->setObjectName(QStringLiteral("bulletSandbox"));
        ui_->bind(sandboxGroup_, "bullet.preview.sandbox",
                  "Preview sandbox");
        auto *form = new QFormLayout(sandboxGroup_);
        form->setContentsMargins(6, 6, 6, 6);
        form->setHorizontalSpacing(8);
        form->setVerticalSpacing(4);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

        const auto makeLabel = [this](const char *key, const char *fallback)
        {
            auto *label = new QLabel(sandboxGroup_);
            ui_->bind(label, QString::fromLatin1(key), QString::fromUtf8(fallback));
            return label;
        };

        targetEnabledCheck_ = new QCheckBox(sandboxGroup_);
        ui_->bind(targetEnabledCheck_, "bullet.preview.targetEnabled",
                  "Target enabled");
        targetEnabledCheck_->setChecked(true);
        form->addRow(targetEnabledCheck_);

        movingTargetCheck_ = new QCheckBox(sandboxGroup_);
        ui_->bind(movingTargetCheck_, "bullet.preview.movingTarget",
                  "Moving target (shows PlayerLead)");
        form->addRow(movingTargetCheck_);

        gridCheck_ = new QCheckBox(sandboxGroup_);
        ui_->bind(gridCheck_, "bullet.preview.grid", "Show grid");
        form->addRow(gridCheck_);

        trailsCheck_ = new QCheckBox(sandboxGroup_);
        ui_->bind(trailsCheck_, "bullet.preview.trails",
                  "Show motion trails");
        trailsCheck_->setChecked(true);
        form->addRow(trailsCheck_);

        targetPositionEdit_ = new Vector2Edit(QPointF(480.0, 600.0), 0.0, 960.0, 1, sandboxGroup_);
        targetPositionEdit_->ySpinBox()->setMaximum(720.0);
        form->addRow(makeLabel("bullet.preview.playerPosition", "Player position (target)"),
                     targetPositionEdit_);

        sourcePositionEdit_ = new Vector2Edit(QPointF(480.0, 160.0), 0.0, 960.0, 1, sandboxGroup_);
        sourcePositionEdit_->ySpinBox()->setMaximum(720.0);
        form->addRow(makeLabel("bullet.preview.enemyPosition", "Enemy position (source)"),
                     sourcePositionEdit_);

        auto *resetButton = new QPushButton(sandboxGroup_);
        ui_->bind(resetButton, "bullet.preview.resetPositions",
                  "Reset positions");
        form->addRow(QString(), resetButton);

        connect(targetEnabledCheck_, &QCheckBox::toggled, this, [this](bool checked)
        {
            if (scene_) scene_->setTargetEnabled(checked);
        });
        connect(movingTargetCheck_, &QCheckBox::toggled, this, [this](bool checked)
        {
            if (scene_) scene_->setMovingTarget(checked);
        });
        connect(gridCheck_, &QCheckBox::toggled, this, [this](bool checked)
        {
            if (scene_) scene_->setShowGrid(checked);
        });
        connect(trailsCheck_, &QCheckBox::toggled, this, [this](bool checked)
        {
            if (scene_) scene_->setShowTrails(checked);
        });
        connect(targetPositionEdit_, &Vector2Edit::valueChanged, this, [this](const QPointF &point)
        {
            if (scene_)
                scene_->setTargetPosition(vstg::Vec2f{
                    static_cast<float>(point.x()),
                    static_cast<float>(point.y())
                });
        });
        connect(sourcePositionEdit_, &Vector2Edit::valueChanged, this, [this](const QPointF &point)
        {
            if (scene_)
                scene_->setSourcePosition(vstg::Vec2f{
                    static_cast<float>(point.x()),
                    static_cast<float>(point.y())
                });
        });
        connect(resetButton, &QPushButton::clicked, this,
                [this]() { resetSandboxPositions(); });
    }

    void BulletModule::syncSandboxControls()
    {
        if (scene_ == nullptr) return;
        const QSignalBlocker targetBlocker(targetEnabledCheck_);
        const QSignalBlocker movingBlocker(movingTargetCheck_);
        const QSignalBlocker gridBlocker(gridCheck_);
        const QSignalBlocker trailsBlocker(trailsCheck_);
        if (targetEnabledCheck_ != nullptr) targetEnabledCheck_->setChecked(scene_->targetEnabled());
        if (movingTargetCheck_ != nullptr) movingTargetCheck_->setChecked(scene_->movingTarget());
        if (gridCheck_ != nullptr) gridCheck_->setChecked(scene_->showGrid());
        if (trailsCheck_ != nullptr) trailsCheck_->setChecked(scene_->showTrails());
        if (targetPositionEdit_ != nullptr)
        {
            targetPositionEdit_->setValue(QPointF(scene_->targetPosition().x,
                                                  scene_->targetPosition().y));
        }
        if (sourcePositionEdit_ != nullptr)
        {
            sourcePositionEdit_->setValue(QPointF(scene_->sourcePosition().x,
                                                  scene_->sourcePosition().y));
        }
    }

    void BulletModule::resetSandboxPositions()
    {
        if (scene_ != nullptr)
        {
            scene_->setTargetPosition(vstg::Vec2f{480.0f, 600.0f});
            scene_->setSourcePosition(vstg::Vec2f{480.0f, 160.0f});
        }
        syncSandboxControls();
    }

    // -----------------------------------------------------------------------------
    // Document selection
    // -----------------------------------------------------------------------------

    bool BulletModule::openDocument(DocumentType type, const QString &id)
    {
        if (!documentTypes().contains(type)) return false;
        if (!projectOpen() || !documentExists(type, id)) return false;
        activateInternal(type, id, true);
        return true;
    }

    void BulletModule::activateInternal(DocumentType type, const QString &id,
                                        bool registerWithDocuments)
    {
        if (!projectOpen() || !documentExists(type, id)) return;
        currentType_ = type;
        currentId_ = id;
        buildInspector();
        if (browser_ != nullptr) browser_->showDocument(type, id);
        showEditorPage(type);

        if (scene_ != nullptr)
        {
            switch (type)
            {
                case DocumentType::BulletShape: scene_->showShape(id);
                    break;
                case DocumentType::BulletMotion: scene_->showMotion(id);
                    break;
                case DocumentType::Laser: scene_->showLaser(id);
                    break;
                case DocumentType::AdvancedBullet: scene_->showAdvanced(id);
                    break;
                case DocumentType::SpellCard: scene_->showSpellCard(id);
                    break;
                default: break;
            }
        }
        if (registerWithDocuments) registerOpenDocument(type, id);
        // Force one frame so the preview shows the freshly loaded document even
        // when playback is paused.
        if (ctx_ != nullptr && ctx_->canvas != nullptr) { ctx_->canvas->seekToTick(ctx_->canvas->tick()); }
    }

    void BulletModule::showEditorPage(DocumentType type)
    {
        if (editorStack_ == nullptr) return;
        const int index = editorIndexFor(type);
        editorStack_->setCurrentIndex(index);
        switch (type)
        {
            case DocumentType::BulletShape:
                if (shapeEditor_ != nullptr) shapeEditor_->loadDocument();
                break;
            case DocumentType::BulletMotion:
                if (motionEditor_ != nullptr) motionEditor_->loadDocument();
                break;
            case DocumentType::Laser:
                if (laserEditor_ != nullptr) laserEditor_->loadDocument();
                break;
            case DocumentType::AdvancedBullet:
                if (advancedEditor_ != nullptr) advancedEditor_->loadDocument();
                break;
            case DocumentType::SpellCard:
                if (spellCardEditor_ != nullptr) spellCardEditor_->loadDocument();
                break;
            default: break;
        }
    }

    void BulletModule::clearCurrentDocument()
    {
        currentId_.clear();
        if (editorStack_ != nullptr) editorStack_->setCurrentIndex(kEmptyPageIndex);
        if (scene_ != nullptr) scene_->clearDocument();
        if (ctx_ != nullptr && ctx_->canvas != nullptr) ctx_->canvas->seekToTick(0);
    }

    void BulletModule::selectFirstDocument()
    {
        if (!projectOpen()) return;
        ContentDatabase &content = ctx_->project->content();
        const struct
        {
            DocumentType type;
            const std::vector<std::string> *ids;
        } candidates[] = {
            {DocumentType::BulletShape, &content.shapeIds()},
            {DocumentType::BulletMotion, &content.motionIds()},
            {DocumentType::Laser, &content.laserIds()},
            {DocumentType::AdvancedBullet, &content.advancedIds()},
            {DocumentType::SpellCard, &content.spellCardIds()},
        };
        for (const auto &candidate: candidates)
        {
            if (!candidate.ids->empty())
            {
                activateInternal(candidate.type,
                                 QString::fromStdString(candidate.ids->front()), true);
                return;
            }
        }
        clearCurrentDocument();
    }

    void BulletModule::refreshDocumentList() { if (browser_ != nullptr) browser_->refresh(); }

    void BulletModule::registerOpenDocument(DocumentType type, const QString &id)
    {
        if (ctx_ == nullptr || ctx_->documents == nullptr || !projectOpen()) return;
        const QString locale = ctx_->i18n != nullptr ? ctx_->i18n->locale() : QStringLiteral("en");
        const QString name = ctx_->project->localizedName(type, id, locale);
        if (ctx_->documents->find(type, id) == nullptr)
        {
            ctx_->documents->openDocument(
                type, id, name, this, [this, type, id](QString *error) { return saveDocument(type, id, error); });
        }
        ctx_->documents->setActive(type, id);
    }

    // -----------------------------------------------------------------------------
    // Document accessors for the editors
    // -----------------------------------------------------------------------------

    BulletShape *BulletModule::currentShape()
    {
        if (!projectOpen() || currentType_ != DocumentType::BulletShape) return nullptr;
        return ctx_->project->content().findShape(currentId_.toStdString());
    }

    BulletMotion *BulletModule::currentMotion()
    {
        if (!projectOpen() || currentType_ != DocumentType::BulletMotion) return nullptr;
        return ctx_->project->content().findMotion(currentId_.toStdString());
    }

    LaserSpec *BulletModule::currentLaser()
    {
        if (!projectOpen() || currentType_ != DocumentType::Laser) return nullptr;
        return ctx_->project->content().findLaser(currentId_.toStdString());
    }

    AdvancedBulletSpec *BulletModule::currentAdvanced()
    {
        if (!projectOpen() || currentType_ != DocumentType::AdvancedBullet) return nullptr;
        return ctx_->project->content().findAdvanced(currentId_.toStdString());
    }

    SpellCard *BulletModule::currentSpellCard()
    {
        if (!projectOpen() || currentType_ != DocumentType::SpellCard) return nullptr;
        return ctx_->project->content().findSpellCard(currentId_.toStdString());
    }

    // -----------------------------------------------------------------------------
    // Dirty state / saving
    // -----------------------------------------------------------------------------

    void BulletModule::documentEdited()
    {
        if (building_) return;
        if (ctx_ != nullptr && ctx_->documents != nullptr && !currentId_.isEmpty())
        {
            ctx_->documents->markDirty(currentType_, currentId_, true);
        }
        if (scene_ != nullptr) scene_->reload();
        if (ctx_ != nullptr && ctx_->canvas != nullptr) { ctx_->canvas->seekToTick(ctx_->canvas->tick()); }
        if (browser_ != nullptr) browser_->updateCurrentItemLabel();
    }

    bool BulletModule::saveDocument(DocumentType type, const QString &id, QString *error)
    {
        if (!projectOpen())
        {
            if (error != nullptr) *error = QStringLiteral("No project is open.");
            return false;
        }
        if (!documentExists(type, id)) return true;
        if (!ctx_->project->saveContentDocument(type, id, error)) return false;
        if (ctx_->documents != nullptr) ctx_->documents->markDirty(type, id, false);
        host_.showStatus(ui_ != nullptr
                             ? ui_->tr("bullet.saved", "Saved %1.").arg(id)
                             : QStringLiteral("Saved %1.").arg(id));
        return true;
    }

    bool BulletModule::saveCurrentDocument(QString *error)
    {
        if (currentId_.isEmpty()) return true;
        return saveDocument(currentType_, currentId_, error);
    }

    bool BulletModule::hasUnsavedChanges() const
    {
        if (ctx_ == nullptr || ctx_->documents == nullptr) return false;
        const QList<OpenDocument> documents = ctx_->documents->documents();
        for (const OpenDocument &document: documents)
        {
            if (document.owner == const_cast<BulletModule *>(this) && document.dirty) return true;
        }
        return false;
    }

    QString BulletModule::currentDocumentName() const
    {
        if (currentId_.isEmpty() || ctx_ == nullptr || ctx_->project == nullptr) return {};
        const QString locale = ctx_->i18n != nullptr ? ctx_->i18n->locale() : QStringLiteral("en");
        const QString name = ctx_->project->localizedName(currentType_, currentId_, locale);
        return name.isEmpty() ? currentId_ : name;
    }

    // -----------------------------------------------------------------------------
    // Create / clone / delete
    // -----------------------------------------------------------------------------

    void BulletModule::createDocument(DocumentType type)
    {
        if (!projectOpen())
        {
            host_.showStatus(ui_ != nullptr
                                 ? ui_->tr("bullet.noProject",
                                           "Open a project before creating documents.")
                                 : QStringLiteral("Open a project before creating documents."));
            return;
        }
        buildInspector();
        QString error;
        const QString id = ctx_->assets != nullptr
                               ? ctx_->assets->suggestNewId(type)
                               : QStringLiteral("bullet_01");
        if (!ctx_->project->createContentDocument(type, id, &error))
        {
            host_.showError(ui_ != nullptr
                                ? ui_->tr("bullet.createFailed", "Create failed")
                                : QStringLiteral("Create failed"),
                            error);
            return;
        }
        if (ctx_->canvas != nullptr) ctx_->canvas->refreshProject();
        refreshDocumentList();
        activateInternal(type, id, true);
        host_.showStatus(ui_ != nullptr
                             ? ui_->tr("bullet.created", "Created %1.").arg(id)
                             : QStringLiteral("Created %1.").arg(id));
    }

    void BulletModule::cloneCurrentDocument()
    {
        if (!projectOpen() || currentId_.isEmpty()) return;
        buildInspector();
        const DocumentType type = currentType_;
        const QString sourceId = currentId_;
        QString error;
        const QString newId = ctx_->assets != nullptr
                                  ? ctx_->assets->suggestNewId(type)
                                  : sourceId + QStringLiteral("_copy");
        // Create the document through the project first (so the shell gets its
        // contentChanged/documentCreated signals), then replace the default body
        // with a copy of the source document.
        if (!ctx_->project->createContentDocument(type, newId, &error))
        {
            host_.showError(ui_ != nullptr
                                ? ui_->tr("bullet.cloneFailed", "Clone failed")
                                : QStringLiteral("Clone failed"),
                            error);
            return;
        }
        ContentDatabase &content = ctx_->project->content();
        const std::string key = sourceId.toStdString();
        const std::string targetKey = newId.toStdString();
        bool copied = false;
        switch (type)
        {
            case DocumentType::BulletShape:
                if (const auto *source = content.findShape(key))
                {
                    copied = replaceDocument(content, *source, targetKey);
                }
                break;
            case DocumentType::BulletMotion:
                if (const auto *source = content.findMotion(key))
                {
                    copied = replaceDocument(content, *source, targetKey);
                }
                break;
            case DocumentType::Laser:
                if (const auto *source = content.findLaser(key))
                {
                    copied = replaceDocument(content, *source, targetKey);
                }
                break;
            case DocumentType::AdvancedBullet:
                if (const auto *source = content.findAdvanced(key))
                {
                    copied = replaceDocument(content, *source, targetKey);
                }
                break;
            case DocumentType::SpellCard:
                if (const auto *source = content.findSpellCard(key))
                {
                    copied = replaceDocument(content, *source, targetKey);
                }
                break;
            default: break;
        }
        content.refreshIdLists();
        if (!copied)
        {
            host_.showError(QStringLiteral("Clone failed"), QStringLiteral("Source document is missing."));
            return;
        }
        if (!ctx_->project->saveContentDocument(type, newId, &error))
        {
            host_.showError(QStringLiteral("Clone failed"), error);
            return;
        }
        if (ctx_->assets != nullptr) ctx_->assets->rebuild();
        if (ctx_->canvas != nullptr) ctx_->canvas->refreshProject();
        refreshDocumentList();
        activateInternal(type, newId, true);
        host_.showStatus(ui_ != nullptr
                             ? ui_->tr("bullet.cloned", "Cloned %1 → %2.")
                             .arg(sourceId, newId)
                             : QStringLiteral("Cloned %1 → %2.").arg(sourceId, newId));
    }

    void BulletModule::deleteCurrentDocument()
    {
        if (!projectOpen() || currentId_.isEmpty()) return;
        buildInspector();
        const DocumentType type = currentType_;
        const QString id = currentId_;
        QString detail;
        if (ctx_->assets != nullptr)
        {
            const QStringList usages = ctx_->assets->usagesOf(type, id);
            if (!usages.isEmpty())
            {
                detail = ui_ != nullptr
                             ? ui_->tr("bullet.delete.usedBy",
                                       "\n\nIt is referenced by:\n%1")
                             .arg(usages.join(QLatin1Char('\n')))
                             : QStringLiteral("\n\nIt is referenced by:\n%1")
                             .arg(usages.join(QLatin1Char('\n')));
            }
        }
        const QString message =
                ui_ != nullptr
                    ? ui_->tr("bullet.delete.confirm",
                              "Delete \"%1\"?\n\nThe document file is removed from the "
                              "project.%2")
                    .arg(id, detail)
                    : QStringLiteral("Delete \"%1\"?%2").arg(id, detail);
        const auto answer = QMessageBox::question(
            inspector_, ui_ != nullptr
                            ? ui_->tr("bullet.delete.title", "Delete document")
                            : QStringLiteral("Delete document"),
            message);
        if (answer != QMessageBox::Yes) return;

        QString error;
        if (!ctx_->project->deleteContentDocument(type, id, &error))
        {
            host_.showError(ui_ != nullptr
                                ? ui_->tr("bullet.deleteFailed", "Delete failed")
                                : QStringLiteral("Delete failed"),
                            error);
            return;
        }
        if (ctx_->documents != nullptr) ctx_->documents->closeDocument(type, id);
        if (ctx_->assets != nullptr) ctx_->assets->rebuild();
        if (ctx_->canvas != nullptr) ctx_->canvas->refreshProject();
        refreshDocumentList();
        if (browser_ != nullptr && !browser_->currentId().isEmpty())
        {
            activateInternal(type, browser_->currentId(), true);
        } else { clearCurrentDocument(); }
        host_.showStatus(ui_ != nullptr
                             ? ui_->tr("bullet.deleted", "Deleted %1.").arg(id)
                             : QStringLiteral("Deleted %1.").arg(id));
    }

    // -----------------------------------------------------------------------------
    // Actions
    // -----------------------------------------------------------------------------

    void BulletModule::buildActions()
    {
        if (ctx_ == nullptr || ctx_->shortcuts == nullptr) return;
        ShortcutManager &shortcuts = *ctx_->shortcuts;
        const auto ensure = [this, &shortcuts](const char *id, const char *titleKey,
                                               const char *descriptionKey) -> QAction *
        {
            shortcuts.defineAction(QString::fromLatin1(id), QStringLiteral("tools"),
                                   QString::fromLatin1(titleKey), QStringList(),
                                   QString::fromLatin1(descriptionKey));
            return shortcuts.ensureAction(QString::fromLatin1(id), this);
        };

        QAction *newAction = ensure("bullet.newDocument", "action.bullet.newDocument",
                                    "action.bullet.newDocument.desc");
        if (newAction != nullptr)
        {
            connect(newAction, &QAction::triggered, this, [this]()
            {
                buildInspector();
                createDocument(browser_ != nullptr ? browser_->currentType() : currentType_);
            });
            actions_.append(newAction);
        }
        QAction *cloneAction = ensure("bullet.cloneDocument", "action.bullet.cloneDocument",
                                      "action.bullet.cloneDocument.desc");
        if (cloneAction != nullptr)
        {
            connect(cloneAction, &QAction::triggered, this, [this]() { cloneCurrentDocument(); });
            actions_.append(cloneAction);
        }
        QAction *deleteAction = ensure("bullet.deleteDocument", "action.bullet.deleteDocument",
                                       "action.bullet.deleteDocument.desc");
        if (deleteAction != nullptr)
        {
            connect(deleteAction, &QAction::triggered, this, [this]() { deleteCurrentDocument(); });
            actions_.append(deleteAction);
        }
        QAction *saveAction =
                ensure("bullet.saveDocument", "action.bullet.saveDocument", "action.bullet.saveDocument.desc");
        if (saveAction != nullptr)
        {
            connect(saveAction, &QAction::triggered, this, [this]()
            {
                QString error;
                if (!saveCurrentDocument(&error)) { host_.showError(QStringLiteral("Save failed"), error); }
            });
            actions_.append(saveAction);
        }
        QAction *selfTestAction = ensure("bullet.mathSelfTest", "action.bullet.mathSelfTest",
                                         "action.bullet.mathSelfTest.desc");
        if (selfTestAction != nullptr)
        {
            connect(selfTestAction, &QAction::triggered, this, [this]() { runMathSelfTest(); });
            actions_.append(selfTestAction);
        }
        QAction *refreshAction = ensure("bullet.refreshPreview", "action.bullet.refreshPreview",
                                        "action.bullet.refreshPreview.desc");
        if (refreshAction != nullptr)
        {
            connect(refreshAction, &QAction::triggered, this, [this]()
            {
                refreshPreview();
                if (ctx_ != nullptr && ctx_->canvas != nullptr) ctx_->canvas->refreshProject();
            });
            actions_.append(refreshAction);
        }
    }

    QList<QAction *> BulletModule::moduleActions() { return actions_; }

    void BulletModule::runMathSelfTest()
    {
        buildInspector();
        if (motionEditor_ != nullptr) { motionEditor_->runSelfTest(); }
    }

    void BulletModule::refreshPreview()
    {
        if (scene_ == nullptr) return;
        if (currentId_.isEmpty())
        {
            scene_->clearDocument();
            return;
        }
        scene_->reload();
    }

    // -----------------------------------------------------------------------------
    // Lifecycle
    // -----------------------------------------------------------------------------

    void BulletModule::onActivated()
    {
        buildInspector();
        if (!projectOpen())
        {
            if (scene_ != nullptr) scene_->clearDocument();
            return;
        }
        if (currentId_.isEmpty() || !documentExists(currentType_, currentId_)) { selectFirstDocument(); } else
        {
            // The shell clears DocumentManager after project open, so re-register the
            // current document whenever the module is activated.
            activateInternal(currentType_, currentId_, true);
        }
        syncSandboxControls();
    }

    void BulletModule::onDeactivated() {}

    void BulletModule::onProjectOpened()
    {
        if (!projectOpen()) return;
        buildInspector();
        refreshDocumentList();
        if (currentId_.isEmpty() || !documentExists(currentType_, currentId_)) { selectFirstDocument(); } else
        {
            activateInternal(currentType_, currentId_, true);
        }
        syncSandboxControls();
    }

    void BulletModule::onProjectClosed()
    {
        if (editorStack_ != nullptr) editorStack_->setCurrentIndex(kEmptyPageIndex);
        currentId_.clear();
        if (scene_ != nullptr) scene_->clearDocument();
        refreshDocumentList();
    }

    PreviewScene *BulletModule::previewScene() { return scene_.get(); }
} // namespace vstg::designer::bullet

std::unique_ptr<vstg::designer::EditorModule> createBulletModule()
{
    return std::make_unique<vstg::designer::bullet::BulletModule>();
}

#include "modules/character/CharacterModule.hpp"

#include <QAction>
#include <QFileDialog>
#include <QMainWindow>
#include <QRandomGenerator>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QWidget>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "framework/settings/EditorSettings.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "modules/character/CharacterInspector.hpp"
#include "modules/character/CharacterPreviewScene.hpp"
#include "modules/character/PortraitEditor.hpp"
#include "modules/screens/NarrativeWidgets.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    std::unique_ptr<EditorModule> createCharacterModule() { return std::make_unique<CharacterModule>(); }

    CharacterModule::CharacterModule(QObject *parent) : EditorModule(parent)
    {
        preview_ = std::make_unique<CharacterPreviewScene>();
        undoStack_ = new QUndoStack(this);
    }

    CharacterModule::~CharacterModule() = default;

    QString CharacterModule::id() const { return QStringLiteral("character"); }

    QString CharacterModule::titleKey() const { return QStringLiteral("module.character.title"); }

    QString CharacterModule::iconText() const { return QStringLiteral("CHR"); }

    int CharacterModule::order() const { return 50; }

    QList<vstg::data::DocumentType> CharacterModule::documentTypes() const
    {
        return {vstg::data::DocumentType::Character};
    }

    void CharacterModule::initialize(EditorContext &context)
    {
        if (initialized_) { return; }
        initialized_ = true;
        project_ = context.project;
        defineActions();
        if (preview_ != nullptr)
        {
            preview_->setLanguageManager(context.i18n);
            preview_->setExpressionPickedCallback(
                [this](int index) { onCanvasExpressionPicked(index); });
            preview_->setExpressionDoubleClickCallback(
                [this](int index) { onCanvasExpressionDoubleClicked(index); });
            preview_->setOffsetCommittedCallback(
                [this](int index, const vstg::Vec2f &before) { onCanvasOffsetCommitted(index, before); });
        }
        if (context.i18n != nullptr)
        {
            connect(context.i18n, &LanguageManager::localeChanged, this,
                    [this](const QString &) { retranslate(); });
        }
        loadSettings();
    }

    void CharacterModule::defineActions()
    {
        ShortcutManager *shortcuts = context().shortcuts;
        if (shortcuts == nullptr || actionsDefined_) { return; }
        struct ActionSpec
        {
            const char *id;
            const char *titleKey;
            const char *fallback;
            const char *key;
        };
        const ActionSpec specs[] = {
            {
                "character.addPortrait", "action.character.addPortrait", "Add portrait expression",
                "Ctrl+Alt+Shift+P"
            },
            {"character.addFrame", "action.character.addFrame", "Add portrait frame", "Ctrl+Alt+F"},
            {
                "character.importPortraitTexture", "action.character.importPortraitTexture",
                "Import portrait texture", "Ctrl+Alt+I"
            },
        };
        for (const ActionSpec &spec: specs)
        {
            shortcuts->defineAction(QString::fromLatin1(spec.id), QStringLiteral("tools"),
                                    QString::fromLatin1(spec.titleKey),
                                    QStringList{QString::fromLatin1(spec.key)});
            QAction *action = shortcuts->ensureAction(QString::fromLatin1(spec.id), this);
            if (action != nullptr) { actions_.append(action); }
        }
        actionsDefined_ = true;
        auto bind = [this](const char *id, auto &&handler)
        {
            QAction *action = context().shortcuts->action(QString::fromLatin1(id));
            if (action != nullptr) { connect(action, &QAction::triggered, this, handler); }
        };
        bind("character.addPortrait", [this]() { if (ensureActiveForEdit()) portraitEditor_->addPortrait(); });
        bind("character.addFrame", [this]() { if (ensureActiveForEdit()) portraitEditor_->addFrame(); });
        bind("character.importPortraitTexture", [this]() { if (ensureActiveForEdit()) importPortraitTexture(); });
    }

    bool CharacterModule::ensureActiveForEdit()
    {
        if (project_ == nullptr || !project_->isOpen())
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("character.noProject", "Open a project first.")
                             : QStringLiteral("Open a project first."));
            return false;
        }
        ensureWidgets();
        if (!active_)
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("character.activateFirst",
                                                         "Activate the Character editor first.")
                             : QStringLiteral("Activate the Character editor first."));
            return false;
        }
        if (characterId_.isEmpty() || portraitEditor_ == nullptr)
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("character.noCharacter", "Select a character first.")
                             : QStringLiteral("Select a character first."));
            return false;
        }
        return true;
    }

    QList<QAction *> CharacterModule::moduleActions()
    {
        if (!actionsDefined_) { defineActions(); }
        return actions_;
    }

    PreviewScene *CharacterModule::previewScene() { return preview_.get(); }

    QWidget *CharacterModule::inspectorWidget()
    {
        ensureWidgets();
        return inspector_;
    }

    QWidget *CharacterModule::extraPanelWidget()
    {
        ensureWidgets();
        return portraitEditor_;
    }

    QString CharacterModule::inspectorTitleKey() const { return QStringLiteral("module.character.inspector"); }

    QString CharacterModule::extraPanelTitleKey() const { return QStringLiteral("module.character.portraits"); }

    void CharacterModule::ensureWidgets()
    {
        if (inspector_ != nullptr || context().window == nullptr) { return; }
        inspector_ = new CharacterInspector(context(), context().window);
        portraitEditor_ = new PortraitEditor(context(), context().window);
        wireWidgets();
        refreshProjectState();
    }

    void CharacterModule::wireWidgets()
    {
        if (inspector_ != nullptr)
        {
            connect(inspector_, &CharacterInspector::edited, this, [this]() { markDirty(false); });
            connect(inspector_, &CharacterInspector::characterActivated, this,
                    [this](const QString &id) { if (!id.isEmpty()) { openCharacter(id); } });
        }
        if (portraitEditor_ != nullptr)
        {
            connect(portraitEditor_, &PortraitEditor::edited, this, [this]() { markDirty(false); });
            connect(portraitEditor_, &PortraitEditor::structureChanged, this,
                    [this]() { markDirty(true); });
            connect(portraitEditor_, &PortraitEditor::portraitSelected, this, [this](int index)
            {
                expressionIndex_ = index;
                syncPreview();
                saveSettings();
            });
            connect(portraitEditor_, &PortraitEditor::previewBackdropChanged, this,
                    [this](const QString &backgroundId)
                    {
                        backdropId_ = backgroundId;
                        syncPreview();
                        saveSettings();
                    });
            connect(portraitEditor_, &PortraitEditor::importTextureRequested, this,
                    [this]() { importPortraitTexture(); });
        }
    }

    void CharacterModule::retranslate()
    {
        if (!initialized_) { return; }
        if (inspector_ != nullptr) { inspector_->retranslate(); }
        if (portraitEditor_ != nullptr) { portraitEditor_->retranslate(); }
        if (preview_ != nullptr && context().i18n != nullptr) { preview_->setContentLocale(context().i18n->locale()); }
    }

    void CharacterModule::refreshProjectState()
    {
        project_ = context().project;
        ensureWidgets();
        if (project_ == nullptr || !project_->isOpen())
        {
            dirtyIds_.clear();
            clearCurrent();
            return;
        }
        if (inspector_ != nullptr) { inspector_->setProject(project_); }
        if (portraitEditor_ != nullptr) { portraitEditor_->setProject(project_); }
        if (preview_ != nullptr)
        {
            preview_->setSource(project_, QString());
            if (context().i18n != nullptr) { preview_->setContentLocale(context().i18n->locale()); }
        }
        applyLogicalSize();
        const bool currentExists =
                !characterId_.isEmpty() &&
                project_->content().findCharacter(characterId_.toStdString()) != nullptr;
        const QString preferred = currentExists ? characterId_ : preferredCharacterId();
        if (!preferred.isEmpty()) { openCharacter(preferred); } else { clearCurrent(); }
    }

    QString CharacterModule::preferredCharacterId() const
    {
        if (project_ == nullptr || !project_->isOpen()) { return {}; }
        const vstg::data::ContentDatabase &content = project_->content();
        for (const std::string &id: content.manifest().characters)
        {
            const QString candidate = QString::fromStdString(id);
            if (content.findCharacter(id) != nullptr) { return candidate; }
        }
        QString first;
        for (const std::string &id: content.characterIds())
        {
            const QString candidate = QString::fromStdString(id);
            if (first.isEmpty() || candidate < first) { first = candidate; }
        }
        return first;
    }

    QString CharacterModule::resolveBackdrop() const
    {
        if (project_ == nullptr || !project_->isOpen()) { return backdropId_; }
        const vstg::data::ContentDatabase &content = project_->content();
        if (!backdropId_.isEmpty() && content.findBackground(backdropId_.toStdString()) != nullptr)
        {
            return backdropId_;
        }
        // Prefer the first story scene background (that is where portraits appear),
        // then the first authored background.
        if (const vstg::data::Story *story = content.findStory(content.manifest().story))
        {
            for (const vstg::data::StoryScene &scene: story->scenes)
            {
                if (!scene.backgroundId.empty() &&
                    content.findBackground(scene.backgroundId) != nullptr)
                {
                    return QString::fromStdString(scene.backgroundId);
                }
            }
        }
        QString first;
        for (const std::string &id: content.backgroundIds())
        {
            const QString candidate = QString::fromStdString(id);
            if (first.isEmpty() || candidate < first) { first = candidate; }
        }
        return first;
    }

    bool CharacterModule::openDocument(vstg::data::DocumentType type, const QString &id)
    {
        if (type != vstg::data::DocumentType::Character) { return false; }
        if (project_ == nullptr || !project_->isOpen()) { return false; }
        if (project_->content().findCharacter(id.toStdString()) == nullptr) { return false; }
        ensureWidgets();
        openCharacter(id);
        return true;
    }

    void CharacterModule::openCharacter(const QString &id)
    {
        if (project_ == nullptr || !project_->isOpen()) { return; }
        if (project_->content().findCharacter(id.toStdString()) == nullptr)
        {
            clearCurrent();
            return;
        }
        const bool sameCharacter = characterId_ == id;
        const int desiredExpression = sameCharacter ? expressionIndex_ : 0;
        characterId_ = id;
        applyLogicalSize();
        if (inspector_ != nullptr)
        {
            // setCharacter() rebuilds the combo and the properties grid.
            inspector_->setCharacter(id);
        }
        if (portraitEditor_ != nullptr)
        {
            portraitEditor_->setCharacter(id);
            if (!sameCharacter || desiredExpression != portraitEditor_->currentIndex())
            {
                portraitEditor_->setPortrait(desiredExpression);
            }
            expressionIndex_ = portraitEditor_->currentIndex();
            backdropId_ = resolveBackdrop();
            portraitEditor_->setPreviewBackdrop(backdropId_);
        }
        syncPreview();
        registerOpenDocument(id);
        if (context().canvas != nullptr) { context().canvas->refreshProject(); }
    }

    void CharacterModule::syncPreview()
    {
        if (preview_ == nullptr) { return; }
        preview_->setSource(project_, characterId_);
        preview_->setExpressionIndex(std::max(0, expressionIndex_));
        preview_->setBackdrop(backdropId_);
        if (context().i18n != nullptr) { preview_->setContentLocale(context().i18n->locale()); }
    }

    void CharacterModule::importPortraitTexture()
    {
        if (project_ == nullptr || !project_->isOpen()) { return; }
        const QString directory =
                project_->contentRootPath().isEmpty()
                    ? QString()
                    : project_->contentRootPath() + QStringLiteral("/textures");
        const QStringList files = QFileDialog::getOpenFileNames(
            context().window,
            context().i18n != nullptr
                ? context().i18n->translate("character.import.title", "Import portrait texture")
                : QStringLiteral("Import portrait texture"),
            directory,
            context().i18n != nullptr
                ? context().i18n->translate("character.import.filter",
                                            "Images (*.png *.jpg *.jpeg *.bmp *.tga)")
                : QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.tga)"));
        if (files.isEmpty()) { return; }
        QStringList imported;
        QString error;
        if (!project_->importTexture(files, &imported, &error))
        {
            if (context().error)
            {
                (context().error)(
                    context().i18n != nullptr
                        ? context().i18n->translate("character.import.failed", "Import failed")
                        : QStringLiteral("Import failed"),
                    error);
            }
            return;
        }
        if (imported.isEmpty()) { return; }
        if (portraitEditor_ != nullptr)
        {
            portraitEditor_->setCurrentTexture(imported.first());
            portraitEditor_->refresh();
        }
        markDirty(false);
        updateStatus(context().i18n != nullptr
                         ? context().i18n->translate("character.import.done", "Imported %1")
                         .arg(imported.first())
                         : QStringLiteral("Imported %1").arg(imported.first()));
    }

    void CharacterModule::markDirty(bool structural)
    {
        if (project_ == nullptr || !project_->isOpen() || characterId_.isEmpty()) { return; }
        dirtyIds_.insert(characterId_);
        if (context().documents != nullptr)
        {
            context().documents->markDirty(vstg::data::DocumentType::Character, characterId_, true);
        }
        if (structural && context().canvas != nullptr) { context().canvas->refreshProject(); }
    }

    void CharacterModule::clearCurrent()
    {
        characterId_.clear();
        expressionIndex_ = 0;
        if (preview_ != nullptr) { preview_->setSource(project_, QString()); }
        if (inspector_ != nullptr) { inspector_->setCharacter(QString()); }
        if (portraitEditor_ != nullptr) { portraitEditor_->setCharacter(QString()); }
    }

    void CharacterModule::applyLogicalSize()
    {
        const QSize size = logicalSize();
        if (preview_ != nullptr) { preview_->setLogicalSize(size); }
        if (context().canvas != nullptr) { context().canvas->setContentResolution(size.width(), size.height()); }
    }

    QSize CharacterModule::logicalSize() const
    {
        if (project_ == nullptr || !project_->isOpen()) { return QSize(960, 720); }
        return playfieldCanvasSize(*project_);
    }

    void CharacterModule::registerOpenDocument(const QString &id)
    {
        if (context().documents == nullptr || project_ == nullptr || !project_->isOpen()) { return; }
        QString name = id;
        if (context().assets != nullptr && context().i18n != nullptr)
        {
            name = context().assets->displayName(vstg::data::DocumentType::Character, id,
                                                 context().i18n->locale());
        }
        context().documents->openDocument(vstg::data::DocumentType::Character, id, name, this,
                                          [this](QString *error) { return saveCurrentDocument(error); });
    }

    void CharacterModule::onActivated()
    {
        active_ = true;
        ensureWidgets();
        bindUndoActions();
        if (project_ == nullptr || !project_->isOpen()) { return; }
        if (characterId_.isEmpty())
        {
            const QString preferred = preferredCharacterId();
            if (!preferred.isEmpty()) { openCharacter(preferred); }
        } else { syncPreview(); }
    }

    void CharacterModule::onDeactivated()
    {
        active_ = false;
        unbindUndoActions();
        saveSettings();
    }

    void CharacterModule::onProjectOpened()
    {
        project_ = context().project;
        loadSettings();
        refreshProjectState();
    }

    void CharacterModule::onProjectClosed()
    {
        project_ = nullptr;
        dirtyIds_.clear();
        unbindUndoActions();
        if (undoStack_ != nullptr) { undoStack_->clear(); }
        clearCurrent();
        if (inspector_ != nullptr) { inspector_->setProject(nullptr); }
        if (portraitEditor_ != nullptr) { portraitEditor_->setProject(nullptr); }
    }

    vstg::data::Character *CharacterModule::currentCharacterDoc()
    {
        if (project_ == nullptr || !project_->isOpen() || characterId_.isEmpty()) { return nullptr; }
        return project_->content().findCharacter(characterId_.toStdString());
    }

    void CharacterModule::onCanvasExpressionPicked(int index)
    {
        ensureWidgets();
        if (portraitEditor_ == nullptr || index < 0) { return; }
        expressionIndex_ = index;
        portraitEditor_->setPortrait(index);
        syncPreview();
        const vstg::data::Character *doc = currentCharacterDoc();
        QString expressionId = QString::number(index);
        if (doc != nullptr && index < static_cast<int>(doc->portraits.size()))
        {
            expressionId = QString::fromStdString(doc->portraits[static_cast<std::size_t>(index)].id);
        }
        updateStatus(context().i18n != nullptr
                         ? context().i18n->translate("character.canvas.selected",
                                                     "Selected portrait expression \"%1\".")
                         .arg(expressionId)
                         : QString());
    }

    void CharacterModule::onCanvasExpressionDoubleClicked(int index)
    {
        onCanvasExpressionPicked(index);
        if (portraitEditor_ != nullptr) { portraitEditor_->focusExpression(); }
    }

    void CharacterModule::onCanvasOffsetCommitted(int index, const vstg::Vec2f &beforeOffset)
    {
        vstg::data::Character *doc = currentCharacterDoc();
        if (doc == nullptr || index < 0 ||
            index >= static_cast<int>(doc->portraits.size())) { return; }
        vstg::data::Character after = *doc;
        vstg::data::Character before = after;
        before.portraits[static_cast<std::size_t>(index)].offset = beforeOffset;
        const vstg::Vec2f &afterOffset = after.portraits[static_cast<std::size_t>(index)].offset;
        if (std::fabs(beforeOffset.x - afterOffset.x) < 0.01f &&
            std::fabs(beforeOffset.y - afterOffset.y) < 0.01f) { return; }
        const QString undoText = context().i18n != nullptr
                                     ? context().i18n->translate("character.undo.movePortrait",
                                                                 "Move portrait offset")
                                     : QStringLiteral("Move portrait offset");
        pushCharacterSnapshot(undoText, before, after);
        updateStatus(context().i18n != nullptr
                         ? context().i18n->translate("character.canvas.moved",
                                                     "Portrait offset (%1, %2).")
                         .arg(static_cast<int>(std::lround(afterOffset.x)))
                         .arg(static_cast<int>(std::lround(afterOffset.y)))
                         : QString());
    }

    void CharacterModule::bindUndoActions()
    {
        if (context().shortcuts == nullptr || undoStack_ == nullptr) { return; }
        unbindUndoActions();
        if (QAction *undo = context().shortcuts->action(QStringLiteral("edit.undo")))
        {
            undoConnection_ = connect(undo, &QAction::triggered, this, [this]()
            {
                if (undoStack_ == nullptr || isTextEditingFocus()) { return; }
                undoStack_->undo();
            });
        }
        if (QAction *redo = context().shortcuts->action(QStringLiteral("edit.redo")))
        {
            redoConnection_ = connect(redo, &QAction::triggered, this, [this]()
            {
                if (undoStack_ == nullptr || isTextEditingFocus()) { return; }
                undoStack_->redo();
            });
        }
    }

    void CharacterModule::unbindUndoActions()
    {
        if (undoConnection_)
        {
            disconnect(undoConnection_);
            undoConnection_ = QMetaObject::Connection{};
        }
        if (redoConnection_)
        {
            disconnect(redoConnection_);
            redoConnection_ = QMetaObject::Connection{};
        }
    }

    void CharacterModule::applyCharacterSnapshot(const QString &id,
                                                 const vstg::data::Character &snapshot)
    {
        if (project_ == nullptr || !project_->isOpen()) { return; }
        vstg::data::Character *doc = project_->content().findCharacter(id.toStdString());
        if (doc == nullptr) { return; }
        *doc = snapshot;
        dirtyIds_.insert(id);
        if (context().documents != nullptr)
        {
            context().documents->markDirty(vstg::data::DocumentType::Character, id, true);
        }
        if (portraitEditor_ != nullptr && id == characterId_) { portraitEditor_->refresh(); }
        if (inspector_ != nullptr && id == characterId_) { inspector_->refresh(); }
        syncPreview();
    }

    void CharacterModule::pushCharacterSnapshot(const QString &text,
                                                const vstg::data::Character &before,
                                                const vstg::data::Character &after)
    {
        const QString id = characterId_;
        if (undoStack_ == nullptr)
        {
            applyCharacterSnapshot(id, after);
            return;
        }
        undoStack_->push(new SnapshotCommand(
            text, [this, id, before]() { applyCharacterSnapshot(id, before); },
            [this, id, after]() { applyCharacterSnapshot(id, after); }));
    }

    bool CharacterModule::hasUnsavedChanges() const { return !dirtyIds_.isEmpty(); }

    bool CharacterModule::saveCurrentDocument(QString *error)
    {
        if (project_ == nullptr || !project_->isOpen()) { return true; }
        QSet<QString> toSave = dirtyIds_;
        if (!characterId_.isEmpty()) { toSave.insert(characterId_); }
        bool ok = true;
        for (const QString &id: toSave)
        {
            if (project_->content().findCharacter(id.toStdString()) == nullptr) { continue; }
            QString saveError;
            if (!project_->saveContentDocument(vstg::data::DocumentType::Character, id, &saveError))
            {
                if (error != nullptr) { *error = saveError; }
                ok = false;
                continue;
            }
            dirtyIds_.remove(id);
            if (context().documents != nullptr)
            {
                context().documents->markDirty(vstg::data::DocumentType::Character, id, false);
            }
        }
        return ok;
    }

    QString CharacterModule::currentDocumentName() const { return characterId_; }

    void CharacterModule::loadSettings()
    {
        if (context().settings == nullptr) { return; }
        const QJsonObject state = context().settings->moduleState(QStringLiteral("character"));
        const QString last = state.value(QStringLiteral("lastCharacter")).toString();
        if (!last.isEmpty()) { characterId_ = last; }
        const QString backdrop = state.value(QStringLiteral("previewBackdrop")).toString();
        if (!backdrop.isEmpty()) { backdropId_ = backdrop; }
        expressionIndex_ = state.value(QStringLiteral("lastExpression")).toInt(0);
    }

    void CharacterModule::saveSettings()
    {
        if (context().settings == nullptr) { return; }
        QJsonObject state = context().settings->moduleState(QStringLiteral("character"));
        state.insert(QStringLiteral("lastCharacter"), characterId_);
        state.insert(QStringLiteral("previewBackdrop"), backdropId_);
        state.insert(QStringLiteral("lastExpression"), expressionIndex_);
        context().settings->setModuleState(QStringLiteral("character"), state);
    }

    void CharacterModule::updateStatus(const QString &message)
    {
        if (!message.isEmpty() && context().status) { (context().status)(message); }
    }
} // namespace vstg::designer

#include "modules/screens/ScreensModule.hpp"

#include <QAction>
#include <QMainWindow>
#include <QSplitter>
#include <QTimer>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "framework/settings/EditorSettings.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "modules/screens/NarrativeWidgets.hpp"
#include "modules/screens/ScreenElementPanel.hpp"
#include "modules/screens/ScreenPreviewScene.hpp"
#include "modules/screens/ScreensInspector.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    std::unique_ptr<EditorModule> createScreensModule() { return std::make_unique<ScreensModule>(); }

    ScreensModule::ScreensModule(QObject *parent) : EditorModule(parent)
    {
        preview_ = std::make_unique<ScreenPreviewScene>();
        undoStack_ = new QUndoStack(this);
    }

    ScreensModule::~ScreensModule() = default;

    QString ScreensModule::id() const { return QStringLiteral("screens"); }

    QString ScreensModule::titleKey() const { return QStringLiteral("module.screens.title"); }

    QString ScreensModule::iconText() const { return QStringLiteral("UI"); }

    int ScreensModule::order() const { return 30; }

    QList<vstg::data::DocumentType> ScreensModule::documentTypes() const { return {vstg::data::DocumentType::Screen}; }

    void ScreensModule::initialize(EditorContext &context)
    {
        if (initialized_) { return; }
        initialized_ = true;
        project_ = context.project;
        defineActions();
        if (preview_ != nullptr)
        {
            preview_->setLanguageManager(context.i18n);
            preview_->setElementPickedCallback(
                [this](int index) { onCanvasElementPicked(index); });
            preview_->setElementDoubleClickCallback(
                [this](int index) { onCanvasElementDoubleClicked(index); });
            preview_->setElementDragCommittedCallback(
                [this](int index, const vstg::Rect &before) { onCanvasElementDragCommitted(index, before); });
        }
        if (context.i18n != nullptr)
        {
            connect(context.i18n, &LanguageManager::localeChanged, this,
                    [this](const QString &) { retranslate(); });
        }
        loadSettings();
    }

    void ScreensModule::defineActions()
    {
        ShortcutManager *shortcuts = context().shortcuts;
        if (shortcuts == nullptr || !actions_.isEmpty()) { return; }
        struct ActionSpec
        {
            const char *id;
            const char *titleKey;
            const char *fallback;
            const char *key;
        };
        const ActionSpec specs[] = {
            {"screens.addElement", "action.screens.addElement", "Add UI element", "Ctrl+Alt+A"},
            {
                "screens.deleteElement", "action.screens.deleteElement", "Delete UI element",
                "Ctrl+Shift+Backspace"
            },
            {
                "screens.duplicateElement", "action.screens.duplicateElement", "Duplicate UI element",
                "Ctrl+Alt+D"
            },
            {"screens.moveUp", "action.screens.moveUp", "Move element up", "Ctrl+Alt+Up"},
            {"screens.moveDown", "action.screens.moveDown", "Move element down", "Ctrl+Alt+Down"},
        };
        for (const ActionSpec &spec: specs)
        {
            shortcuts->defineAction(QString::fromLatin1(spec.id), QStringLiteral("tools"),
                                    QString::fromLatin1(spec.titleKey),
                                    QStringList{QString::fromLatin1(spec.key)});
            QAction *action = shortcuts->ensureAction(QString::fromLatin1(spec.id), this);
            if (action == nullptr) { continue; }
            actions_.append(action);
        }
        auto connectAction = [this](const char *id, auto &&handler)
        {
            QAction *action = context().shortcuts->action(QString::fromLatin1(id));
            if (action != nullptr) { connect(action, &QAction::triggered, this, handler); }
        };
        connectAction("screens.addElement", [this]() { if (ensureActiveForEdit()) elementPanel_->addElement(); });
        connectAction("screens.deleteElement", [this]()
        {
            if (ensureActiveForEdit()) elementPanel_->deleteSelected();
        });
        connectAction("screens.duplicateElement", [this]()
        {
            if (ensureActiveForEdit()) elementPanel_->duplicateSelected();
        });
        connectAction("screens.moveUp", [this]() { if (ensureActiveForEdit()) elementPanel_->moveSelectedUp(); });
        connectAction("screens.moveDown", [this]() { if (ensureActiveForEdit()) elementPanel_->moveSelectedDown(); });
    }

    bool ScreensModule::ensureActiveForEdit()
    {
        if (project_ == nullptr || !project_->isOpen())
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("screens.noProject", "Open a project first.")
                             : QStringLiteral("Open a project first."));
            return false;
        }
        ensureWidgets();
        if (!active_)
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("screens.activateFirst",
                                                         "Activate the Screens editor first.")
                             : QStringLiteral("Activate the Screens editor first."));
            return false;
        }
        if (currentId_.isEmpty() || elementPanel_ == nullptr)
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("screens.noScreen", "Select a screen first.")
                             : QStringLiteral("Select a screen first."));
            return false;
        }
        return true;
    }

    QList<QAction *> ScreensModule::moduleActions()
    {
        if (actions_.isEmpty()) { defineActions(); }
        return actions_;
    }

    PreviewScene *ScreensModule::previewScene() { return preview_.get(); }

    QWidget *ScreensModule::inspectorWidget()
    {
        ensureWidgets();
        return inspectorPage_;
    }

    QWidget *ScreensModule::extraPanelWidget()
    {
        ensureWidgets();
        return elementPanel_;
    }

    QString ScreensModule::inspectorTitleKey() const { return QStringLiteral("module.screens.inspector"); }

    QString ScreensModule::extraPanelTitleKey() const { return QStringLiteral("module.screens.elements"); }

    void ScreensModule::ensureWidgets()
    {
        if (inspectorPage_ != nullptr || context().window == nullptr) { return; }
        inspectorPage_ = new QSplitter(Qt::Vertical, context().window);
        inspectorPage_->setObjectName(QStringLiteral("screensInspector"));
        listPanel_ = new ScreenListPanel(context(), inspectorPage_);
        propertiesPanel_ = new ScreenPropertiesPanel(context(), inspectorPage_);
        inspectorPage_->addWidget(listPanel_);
        inspectorPage_->addWidget(propertiesPanel_);
        inspectorPage_->setStretchFactor(0, 1);
        inspectorPage_->setStretchFactor(1, 2);

        elementPanel_ = new ScreenElementPanel(context(), context().window);
        elementPanel_->setObjectName(QStringLiteral("screensElementPanel"));

        labelRefreshTimer_ = new QTimer(this);
        labelRefreshTimer_->setSingleShot(true);
        labelRefreshTimer_->setInterval(180);
        connect(labelRefreshTimer_, &QTimer::timeout, this, [this]()
        {
            if (listPanel_ != nullptr && project_ != nullptr && project_->isOpen()) { listPanel_->refresh(); }
        });

        wireWidgets();
        refreshProjectState();
    }

    void ScreensModule::wireWidgets()
    {
        if (listPanel_ != nullptr)
        {
            connect(listPanel_, &ScreenListPanel::screenActivated, this, [this](const QString &id)
            {
                if (id.isEmpty())
                {
                    clearCurrent();
                    return;
                }
                openScreen(id);
            });
            connect(listPanel_, &ScreenListPanel::screensChanged, this, [this]()
            {
                const QString id = listPanel_->currentScreenId();
                if (!id.isEmpty()) { openScreen(id); } else { clearCurrent(); }
            });
        }
        if (propertiesPanel_ != nullptr)
        {
            connect(propertiesPanel_, &ScreenPropertiesPanel::edited, this,
                    [this]() { markDirty(false); });
            connect(propertiesPanel_, &ScreenPropertiesPanel::kindChanged, this, [this]()
            {
                markDirty(true);
                if (listPanel_ != nullptr) { listPanel_->refresh(); }
            });
        }
        if (elementPanel_ != nullptr)
        {
            connect(elementPanel_, &ScreenElementPanel::edited, this, [this]() { markDirty(false); });
            connect(elementPanel_, &ScreenElementPanel::structureChanged, this, [this]()
            {
                markDirty(true);
                if (preview_ != nullptr) { preview_->setSelectedElement(elementPanel_->currentIndex()); }
                if (listPanel_ != nullptr) { listPanel_->refresh(); }
            });
            connect(elementPanel_, &ScreenElementPanel::elementSelected, this, [this](int index)
            {
                if (preview_ != nullptr) { preview_->setSelectedElement(index); }
            });
        }
    }

    void ScreensModule::retranslate()
    {
        if (!initialized_) { return; }
        if (listPanel_ != nullptr) { listPanel_->retranslate(); }
        if (propertiesPanel_ != nullptr) { propertiesPanel_->retranslate(); }
        if (elementPanel_ != nullptr) { elementPanel_->retranslate(); }
        if (preview_ != nullptr && context().i18n != nullptr) { preview_->setContentLocale(context().i18n->locale()); }
    }

    void ScreensModule::refreshProjectState()
    {
        project_ = context().project;
        ensureWidgets();
        const bool open = project_ != nullptr && project_->isOpen();
        if (!open)
        {
            dirtyIds_.clear();
            clearCurrent();
            return;
        }
        if (listPanel_ != nullptr) { listPanel_->setProject(project_); }
        if (propertiesPanel_ != nullptr) { propertiesPanel_->setProject(project_); }
        if (elementPanel_ != nullptr) { elementPanel_->setProject(project_); }
        if (preview_ != nullptr)
        {
            preview_->setSource(project_, QString());
            if (context().i18n != nullptr) { preview_->setContentLocale(context().i18n->locale()); }
        }
        applyLogicalSize();
        // Keep the current selection when it still exists, else open the preferred
        // entry point (splash -> title -> first screen).
        if (!currentId_.isEmpty() && project_->content().findScreen(currentId_.toStdString()) != nullptr)
        {
            openScreen(currentId_);
            return;
        }
        const QString preferred = preferredScreenId();
        if (!preferred.isEmpty())
        {
            if (listPanel_ != nullptr) { listPanel_->selectScreen(preferred); }
            openScreen(preferred);
        } else { clearCurrent(); }
    }

    QString ScreensModule::preferredScreenId() const
    {
        if (project_ == nullptr || !project_->isOpen()) { return {}; }
        const vstg::data::ContentDatabase &content = project_->content();
        if (!content.manifest().splashScreen.empty())
        {
            const QString id = QString::fromStdString(content.manifest().splashScreen);
            if (content.findScreen(id.toStdString()) != nullptr) { return id; }
        }
        if (!content.manifest().titleScreen.empty())
        {
            const QString id = QString::fromStdString(content.manifest().titleScreen);
            if (content.findScreen(id.toStdString()) != nullptr) { return id; }
        }
        QString first;
        for (const std::string &id: content.screenIds())
        {
            if (first.isEmpty() || QString::fromStdString(id) < first) { first = QString::fromStdString(id); }
        }
        return first;
    }

    bool ScreensModule::openDocument(vstg::data::DocumentType type, const QString &id)
    {
        if (type != vstg::data::DocumentType::Screen) { return false; }
        if (project_ == nullptr || !project_->isOpen()) { return false; }
        if (project_->content().findScreen(id.toStdString()) == nullptr) { return false; }
        ensureWidgets();
        if (listPanel_ != nullptr) { listPanel_->selectScreen(id); }
        openScreen(id);
        return true;
    }

    void ScreensModule::openScreen(const QString &id)
    {
        if (project_ == nullptr || !project_->isOpen()) { return; }
        const vstg::data::ScreenSpec *doc = project_->content().findScreen(id.toStdString());
        if (doc == nullptr)
        {
            clearCurrent();
            return;
        }
        currentId_ = id;
        applyLogicalSize();
        if (preview_ != nullptr)
        {
            if (project_ != nullptr && project_->isOpen()) { preview_->setLayout(activeScreenLayout(*project_)); }
            preview_->setSource(project_, id);
            if (context().i18n != nullptr) { preview_->setContentLocale(context().i18n->locale()); }
        }
        if (propertiesPanel_ != nullptr) { propertiesPanel_->setScreen(id); }
        if (elementPanel_ != nullptr)
        {
            elementPanel_->setLogicalSize(logicalSize());
            elementPanel_->setScreen(id);
            if (preview_ != nullptr) { preview_->setSelectedElement(elementPanel_->currentIndex()); }
        }
        registerOpenDocument(id);
        if (context().canvas != nullptr) { context().canvas->refreshProject(); }
        updateStatus(QString());
    }

    void ScreensModule::clearCurrent()
    {
        currentId_.clear();
        if (preview_ != nullptr)
        {
            preview_->setSource(project_, QString());
            preview_->setSelectedElement(-1);
        }
        if (propertiesPanel_ != nullptr) { propertiesPanel_->setScreen(QString()); }
        if (elementPanel_ != nullptr) { elementPanel_->setScreen(QString()); }
    }

    void ScreensModule::registerOpenDocument(const QString &id)
    {
        DocumentManager *documents = context().documents;
        if (documents == nullptr || project_ == nullptr || !project_->isOpen()) { return; }
        QString name = id;
        if (context().assets != nullptr && context().i18n != nullptr)
        {
            name = context().assets->displayName(vstg::data::DocumentType::Screen, id,
                                                 context().i18n->locale());
        }
        documents->openDocument(vstg::data::DocumentType::Screen, id, name, this,
                                [this](QString *error) { return saveCurrentDocument(error); });
    }

    void ScreensModule::markDirty(bool structural)
    {
        if (project_ == nullptr || !project_->isOpen() || currentId_.isEmpty()) { return; }
        dirtyIds_.insert(currentId_);
        if (context().documents != nullptr)
        {
            context().documents->markDirty(vstg::data::DocumentType::Screen, currentId_, true);
        }
        // The engine preview reads the live ContentDatabase document every frame, so
        // value edits need no preview rebuild; structural changes follow the module
        // guide and reload the canvas (textures/asset index may have changed).
        if (structural && context().canvas != nullptr) { context().canvas->refreshProject(); }
        scheduleListLabelRefresh();
    }

    void ScreensModule::scheduleListLabelRefresh()
    {
        if (labelRefreshTimer_ != nullptr) { labelRefreshTimer_->start(); }
    }

    void ScreensModule::applyLogicalSize()
    {
        const QSize size = logicalSize();
        if (preview_ != nullptr)
        {
            preview_->setLogicalSize(size);
            if (project_ != nullptr && project_->isOpen()) { preview_->setLayout(activeScreenLayout(*project_)); }
        }
        if (elementPanel_ != nullptr) { elementPanel_->setLogicalSize(size); }
        if (context().canvas != nullptr) { context().canvas->setLogicalResolution(size.width(), size.height()); }
    }

    QSize ScreensModule::logicalSize() const
    {
        if (project_ == nullptr || !project_->isOpen()) { return QSize(960, 720); }
        return canvasSize(*project_);
    }

    void ScreensModule::onActivated()
    {
        active_ = true;
        ensureWidgets();
        bindUndoActions();
        if (project_ == nullptr || !project_->isOpen()) { return; }
        if (currentId_.isEmpty())
        {
            const QString preferred = preferredScreenId();
            if (!preferred.isEmpty())
            {
                if (listPanel_ != nullptr) { listPanel_->selectScreen(preferred); }
                openScreen(preferred);
            }
        } else if (preview_ != nullptr) { preview_->setSource(project_, currentId_); }
    }

    void ScreensModule::onDeactivated()
    {
        active_ = false;
        unbindUndoActions();
        saveSettings();
    }

    void ScreensModule::onProjectOpened()
    {
        project_ = context().project;
        loadSettings();
        refreshProjectState();
    }

    void ScreensModule::onProjectClosed()
    {
        project_ = nullptr;
        dirtyIds_.clear();
        unbindUndoActions();
        if (undoStack_ != nullptr) { undoStack_->clear(); }
        clearCurrent();
        if (listPanel_ != nullptr) { listPanel_->setProject(nullptr); }
        if (propertiesPanel_ != nullptr) { propertiesPanel_->setProject(nullptr); }
        if (elementPanel_ != nullptr) { elementPanel_->setProject(nullptr); }
    }

    vstg::data::ScreenSpec *ScreensModule::currentScreenDoc()
    {
        if (project_ == nullptr || !project_->isOpen() || currentId_.isEmpty()) { return nullptr; }
        return project_->content().findScreen(currentId_.toStdString());
    }

    void ScreensModule::onCanvasElementPicked(int index)
    {
        ensureWidgets();
        if (elementPanel_ == nullptr) { return; }
        elementPanel_->selectElement(index);
        if (preview_ != nullptr) { preview_->setSelectedElement(index); }
        if (index >= 0)
        {
            vstg::data::ScreenSpec *doc = currentScreenDoc();
            QString name = QString::number(index);
            if (doc != nullptr && index < static_cast<int>(doc->elements.size()))
            {
                const vstg::data::UiElement &element = doc->elements[static_cast<std::size_t>(index)];
                name = element.name.empty()
                           ? QString::fromStdString(element.id)
                           : QString::fromStdString(element.name);
            }
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("screens.canvas.selected",
                                                         "Selected element \"%1\".")
                             .arg(name)
                             : QStringLiteral("Selected element \"%1\".").arg(name));
        }
    }

    void ScreensModule::onCanvasElementDoubleClicked(int index)
    {
        onCanvasElementPicked(index);
        if (elementPanel_ != nullptr && index >= 0) { elementPanel_->focusInspector(); }
    }

    void ScreensModule::onCanvasElementDragCommitted(int index, const vstg::Rect &beforeRect)
    {
        vstg::data::ScreenSpec *doc = currentScreenDoc();
        if (doc == nullptr || index < 0 || index >= static_cast<int>(doc->elements.size())) { return; }
        vstg::data::ScreenSpec after = *doc;
        vstg::data::ScreenSpec before = after;
        before.elements[static_cast<std::size_t>(index)].rect = beforeRect;
        if (before.elements[static_cast<std::size_t>(index)].rect.x ==
            after.elements[static_cast<std::size_t>(index)].rect.x &&
            before.elements[static_cast<std::size_t>(index)].rect.y ==
            after.elements[static_cast<std::size_t>(index)].rect.y) { return; }
        const QString undoText = context().i18n != nullptr
                                     ? context().i18n->translate("screens.undo.moveElement",
                                                                 "Move UI element")
                                     : QStringLiteral("Move UI element");
        pushScreenSnapshot(undoText, before, after);
        updateStatus(context().i18n != nullptr
                         ? context().i18n->translate("screens.canvas.moved",
                                                     "Element moved (%1, %2).")
                         .arg(static_cast<int>(after.elements[static_cast<std::size_t>(index)].rect.x))
                         .arg(static_cast<int>(after.elements[static_cast<std::size_t>(index)].rect.y))
                         : QString());
    }

    void ScreensModule::bindUndoActions()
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

    void ScreensModule::unbindUndoActions()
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

    void ScreensModule::applyScreenSnapshot(const QString &id,
                                            const vstg::data::ScreenSpec &snapshot)
    {
        if (project_ == nullptr || !project_->isOpen()) { return; }
        vstg::data::ScreenSpec *doc = project_->content().findScreen(id.toStdString());
        if (doc == nullptr) { return; }
        *doc = snapshot;
        dirtyIds_.insert(id);
        if (context().documents != nullptr)
        {
            context().documents->markDirty(vstg::data::DocumentType::Screen, id, true);
        }
        if (preview_ != nullptr) { preview_->refresh(); }
        if (elementPanel_ != nullptr && id == currentId_)
        {
            elementPanel_->refresh();
            if (preview_ != nullptr) { preview_->setSelectedElement(elementPanel_->currentIndex()); }
        }
        if (propertiesPanel_ != nullptr && id == currentId_) { propertiesPanel_->refresh(); }
        if (listPanel_ != nullptr) { listPanel_->refresh(); }
    }

    void ScreensModule::pushScreenSnapshot(const QString &text,
                                           const vstg::data::ScreenSpec &before,
                                           const vstg::data::ScreenSpec &after)
    {
        const QString id = currentId_;
        if (undoStack_ == nullptr)
        {
            applyScreenSnapshot(id, after);
            return;
        }
        undoStack_->push(new SnapshotCommand(
            text, [this, id, before]() { applyScreenSnapshot(id, before); },
            [this, id, after]() { applyScreenSnapshot(id, after); }));
    }

    bool ScreensModule::hasUnsavedChanges() const { return !dirtyIds_.isEmpty(); }

    bool ScreensModule::saveCurrentDocument(QString *error)
    {
        if (project_ == nullptr || !project_->isOpen()) { return true; }
        QSet<QString> toSave = dirtyIds_;
        if (!currentId_.isEmpty()) { toSave.insert(currentId_); }
        bool ok = true;
        for (const QString &id: toSave)
        {
            if (project_->content().findScreen(id.toStdString()) == nullptr) { continue; }
            QString saveError;
            if (!project_->saveContentDocument(vstg::data::DocumentType::Screen, id, &saveError))
            {
                if (error != nullptr) { *error = saveError; }
                ok = false;
                continue;
            }
            dirtyIds_.remove(id);
            if (context().documents != nullptr)
            {
                context().documents->markDirty(vstg::data::DocumentType::Screen, id, false);
            }
        }
        if (ok && !currentId_.isEmpty())
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("screens.saved", "Screen saved.")
                             : QStringLiteral("Screen saved."));
        }
        return ok;
    }

    QString ScreensModule::currentDocumentName() const { return currentId_; }

    void ScreensModule::loadSettings()
    {
        if (context().settings == nullptr) { return; }
        const QJsonObject state =
                context().settings->moduleState(QStringLiteral("screens"));
        const QString last = state.value(QStringLiteral("lastScreen")).toString();
        if (!last.isEmpty()) { currentId_ = last; }
    }

    void ScreensModule::saveSettings()
    {
        if (context().settings == nullptr) { return; }
        QJsonObject state = context().settings->moduleState(QStringLiteral("screens"));
        state.insert(QStringLiteral("lastScreen"), currentId_);
        context().settings->setModuleState(QStringLiteral("screens"), state);
    }

    void ScreensModule::updateStatus(const QString &message)
    {
        if (!message.isEmpty() && context().status) { (context().status)(message); }
    }
} // namespace vstg::designer

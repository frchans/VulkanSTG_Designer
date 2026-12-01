#include "modules/story/StoryModule.hpp"

#include <QAction>
#include <QLabel>
#include <QMainWindow>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "framework/settings/EditorSettings.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "modules/screens/NarrativeWidgets.hpp"
#include "modules/story/StoryEndingsEditor.hpp"
#include "modules/story/StoryFlowWidget.hpp"
#include "modules/story/StoryNodeInspector.hpp"
#include "modules/story/StoryPreviewScene.hpp"
#include "modules/story/StoryStructurePanel.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    std::unique_ptr<EditorModule> createStoryModule() { return std::make_unique<StoryModule>(); }

    StoryModule::StoryModule(QObject *parent) : EditorModule(parent)
    {
        preview_ = std::make_unique<StoryPreviewScene>();
    }

    StoryModule::~StoryModule() = default;

    QString StoryModule::id() const { return QStringLiteral("story"); }

    QString StoryModule::titleKey() const { return QStringLiteral("module.story.title"); }

    QString StoryModule::iconText() const { return QStringLiteral("TXT"); }

    int StoryModule::order() const { return 40; }

    QList<vstg::data::DocumentType> StoryModule::documentTypes() const { return {vstg::data::DocumentType::Story}; }

    void StoryModule::initialize(EditorContext &context)
    {
        if (initialized_) { return; }
        initialized_ = true;
        project_ = context.project;
        defineActions();
        if (preview_ != nullptr)
        {
            preview_->setLanguageManager(context.i18n);
            preview_->setNodePickedCallback([this](int nodeIndex, int choiceIndex)
            {
                onCanvasNodePicked(nodeIndex, choiceIndex);
            });
            preview_->setNodeDoubleClickCallback(
                [this](int nodeIndex) { onCanvasNodeDoubleClicked(nodeIndex); });
        }
        if (context.i18n != nullptr)
        {
            connect(context.i18n, &LanguageManager::localeChanged, this,
                    [this](const QString &) { retranslate(); });
        }
        loadSettings();
    }

    void StoryModule::defineActions()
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
            {"story.addScene", "action.story.addScene", "Add story scene", "Ctrl+Alt+N"},
            {"story.addLine", "action.story.addLine", "Add story line", "Ctrl+Alt+L"},
            {"story.addChoice", "action.story.addChoice", "Add story choice", "Ctrl+Alt+Shift+C"},
            {
                "story.deleteNode", "action.story.deleteNode", "Delete story node",
                "Ctrl+Alt+Backspace"
            },
            {"story.playStory", "action.story.playStory", "Play story from start", "Ctrl+Alt+P"},
            {"story.addEnding", "action.story.addEnding", "Add ending", "Ctrl+Alt+E"},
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
        actionsDefined_ = true;
        auto bind = [this](const char *id, auto &&handler)
        {
            QAction *action = context().shortcuts->action(QString::fromLatin1(id));
            if (action != nullptr) { connect(action, &QAction::triggered, this, handler); }
        };
        bind("story.addScene", [this]() { if (ensureActiveForEdit()) structurePanel_->addScene(); });
        bind("story.addLine", [this]() { if (ensureActiveForEdit()) structurePanel_->addLine(); });
        bind("story.addChoice", [this]() { if (ensureActiveForEdit()) structurePanel_->addChoice(); });
        bind("story.deleteNode", [this]() { if (ensureActiveForEdit()) structurePanel_->deleteNode(); });
        bind("story.playStory", [this]() { if (ensureActiveForEdit()) playFromStart(); });
        bind("story.addEnding", [this]()
        {
            if (!ensureActiveForEdit()) { return; }
            if (extraTabs_ != nullptr && endingsEditor_ != nullptr) { extraTabs_->setCurrentWidget(endingsEditor_); }
            endingsEditor_->addEnding();
        });
    }

    bool StoryModule::ensureActiveForEdit()
    {
        if (project_ == nullptr || !project_->isOpen())
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("story.noProject", "Open a project first.")
                             : QStringLiteral("Open a project first."));
            return false;
        }
        ensureWidgets();
        if (!active_)
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("story.activateFirst",
                                                         "Activate the Story editor first.")
                             : QStringLiteral("Activate the Story editor first."));
            return false;
        }
        if (storyId_.isEmpty() || structurePanel_ == nullptr)
        {
            updateStatus(context().i18n != nullptr
                             ? context().i18n->translate("story.noStory", "Select a story first.")
                             : QStringLiteral("Select a story first."));
            return false;
        }
        return true;
    }

    QList<QAction *> StoryModule::moduleActions()
    {
        if (!actionsDefined_) { defineActions(); }
        return actions_;
    }

    PreviewScene *StoryModule::previewScene() { return preview_.get(); }

    QWidget *StoryModule::inspectorWidget()
    {
        ensureWidgets();
        return structurePanel_;
    }

    QWidget *StoryModule::timelineWidget()
    {
        ensureWidgets();
        return flowWidget_;
    }

    QWidget *StoryModule::extraPanelWidget()
    {
        ensureWidgets();
        return extraTabs_;
    }

    QString StoryModule::inspectorTitleKey() const { return QStringLiteral("module.story.inspector"); }

    QString StoryModule::timelineTitleKey() const { return QStringLiteral("module.story.flow"); }

    QString StoryModule::extraPanelTitleKey() const { return QStringLiteral("module.story.node"); }

    void StoryModule::ensureWidgets()
    {
        if (structurePanel_ != nullptr || context().window == nullptr) { return; }
        structurePanel_ = new StoryStructurePanel(context(), context().window);
        nodeInspector_ = new StoryNodeInspector(context(), context().window);
        endingsEditor_ = new StoryEndingsEditor(context(), context().window);
        flowWidget_ = new StoryFlowWidget(context(), context().window);

        extraTabs_ = new QTabWidget(context().window);
        extraTabs_->setObjectName(QStringLiteral("storyExtraTabs"));
        extraTabs_->setDocumentMode(true);
        extraTabs_->addTab(nodeInspector_, QString());
        extraTabs_->addTab(endingsEditor_, QString());
        retranslateTabs();

        refreshTimer_ = new QTimer(this);
        refreshTimer_->setSingleShot(true);
        refreshTimer_->setInterval(180);
        connect(refreshTimer_, &QTimer::timeout, this, [this]()
        {
            if (structurePanel_ != nullptr && project_ != nullptr && project_->isOpen())
            {
                structurePanel_->refresh();
            }
        });

        wireWidgets();
        refreshProjectState();
    }

    void StoryModule::retranslateTabs()
    {
        if (extraTabs_ == nullptr || context().i18n == nullptr) { return; }
        if (extraTabs_->count() >= 2)
        {
            extraTabs_->setTabText(0, context().i18n->translate("module.story.node", "Node"));
            extraTabs_->setTabText(1, context().i18n->translate("module.story.endings", "Endings"));
        }
    }

    void StoryModule::wireWidgets()
    {
        if (structurePanel_ != nullptr)
        {
            connect(structurePanel_, &StoryStructurePanel::storyActivated, this,
                    [this](const QString &id)
                    {
                        if (id.isEmpty())
                        {
                            clearCurrent();
                            return;
                        }
                        openStory(id);
                    });
            connect(structurePanel_, &StoryStructurePanel::sceneSelected, this,
                    [this](const QString &id) { activateScene(id); });
            connect(structurePanel_, &StoryStructurePanel::nodeSelected, this,
                    [this](int index) { activateNode(index); });
            connect(structurePanel_, &StoryStructurePanel::structureChanged, this, [this]()
            {
                markDirty(true);
                if (flowWidget_ != nullptr) { flowWidget_->refresh(); }
            });
        }
        if (nodeInspector_ != nullptr)
        {
            connect(nodeInspector_, &StoryNodeInspector::edited, this, [this]() { markDirty(false); });
            connect(nodeInspector_, &StoryNodeInspector::structureChanged, this, [this]()
            {
                markDirty(true);
                if (flowWidget_ != nullptr) { flowWidget_->refresh(); }
                syncPreviewToNode();
            });
        }
        if (endingsEditor_ != nullptr)
        {
            connect(endingsEditor_, &StoryEndingsEditor::edited, this, [this]() { markDirty(false); });
            connect(endingsEditor_, &StoryEndingsEditor::structureChanged, this,
                    [this]() { markDirty(true); });
            connect(endingsEditor_, &StoryEndingsEditor::endingSelected, this,
                    [this](const QString &endingId)
                    {
                        if (preview_ == nullptr || project_ == nullptr) { return; }
                        if (!endingId.isEmpty()) { preview_->setEnding(project_, storyId_, endingId); } else
                        {
                            syncPreviewToNode();
                        }
                    });
        }
        if (flowWidget_ != nullptr)
        {
            connect(flowWidget_, &StoryFlowWidget::sceneActivated, this, [this](const QString &id)
            {
                activateScene(id);
                if (structurePanel_ != nullptr) { structurePanel_->selectScene(id); }
            });
        }
    }

    void StoryModule::retranslate()
    {
        if (!initialized_) { return; }
        retranslateTabs();
        if (structurePanel_ != nullptr) { structurePanel_->retranslate(); }
        if (nodeInspector_ != nullptr) { nodeInspector_->retranslate(); }
        if (endingsEditor_ != nullptr) { endingsEditor_->retranslate(); }
        if (flowWidget_ != nullptr) { flowWidget_->retranslate(); }
        if (preview_ != nullptr && context().i18n != nullptr) { preview_->setContentLocale(context().i18n->locale()); }
    }

    void StoryModule::refreshProjectState()
    {
        project_ = context().project;
        ensureWidgets();
        if (project_ == nullptr || !project_->isOpen())
        {
            dirtyIds_.clear();
            clearCurrent();
            return;
        }
        if (structurePanel_ != nullptr) { structurePanel_->setProject(project_); }
        if (nodeInspector_ != nullptr) { nodeInspector_->setProject(project_); }
        if (endingsEditor_ != nullptr) { endingsEditor_->setProject(project_); }
        if (flowWidget_ != nullptr) { flowWidget_->setProject(project_); }
        if (preview_ != nullptr)
        {
            preview_->setSource(project_, QString(), QString());
            if (context().i18n != nullptr) { preview_->setContentLocale(context().i18n->locale()); }
        }
        applyLogicalSize();
        const bool currentExists =
                !storyId_.isEmpty() &&
                project_->content().findStory(storyId_.toStdString()) != nullptr;
        const QString preferred = currentExists ? storyId_ : preferredStoryId();
        if (!preferred.isEmpty()) { openStory(preferred); } else { clearCurrent(); }
    }

    QString StoryModule::preferredStoryId() const
    {
        if (project_ == nullptr || !project_->isOpen()) { return {}; }
        const vstg::data::ContentDatabase &content = project_->content();
        if (!content.manifest().story.empty())
        {
            const QString id = QString::fromStdString(content.manifest().story);
            if (content.findStory(id.toStdString()) != nullptr) { return id; }
        }
        QString first;
        for (const std::string &id: content.storyIds())
        {
            const QString candidate = QString::fromStdString(id);
            if (first.isEmpty() || candidate < first) { first = candidate; }
        }
        return first;
    }

    bool StoryModule::openDocument(vstg::data::DocumentType type, const QString &id)
    {
        if (type != vstg::data::DocumentType::Story) { return false; }
        if (project_ == nullptr || !project_->isOpen()) { return false; }
        if (project_->content().findStory(id.toStdString()) == nullptr) { return false; }
        ensureWidgets();
        openStory(id);
        return true;
    }

    void StoryModule::openStory(const QString &id)
    {
        if (project_ == nullptr || !project_->isOpen()) { return; }
        const vstg::data::Story *document = project_->content().findStory(id.toStdString());
        if (document == nullptr)
        {
            clearCurrent();
            return;
        }
        storyId_ = id;
        applyLogicalSize();
        if (structurePanel_ != nullptr) { structurePanel_->setStory(id); }
        if (nodeInspector_ != nullptr) { nodeInspector_->setStory(id); }
        if (endingsEditor_ != nullptr) { endingsEditor_->setStory(id); }
        if (flowWidget_ != nullptr) { flowWidget_->setStory(id); }
        if (structurePanel_ != nullptr)
        {
            sceneId_ = structurePanel_->currentSceneId();
            nodeIndex_ = structurePanel_->currentNodeIndex();
        } else
        {
            sceneId_ = document->startScene.empty()
                           ? (document->scenes.empty()
                                  ? QString()
                                  : QString::fromStdString(document->scenes.front().id))
                           : QString::fromStdString(document->startScene);
            nodeIndex_ = -1;
        }
        if (nodeInspector_ != nullptr)
        {
            nodeInspector_->setScene(sceneId_);
            nodeInspector_->setNode(nodeIndex_);
        }
        syncPreviewToNode();
        registerOpenDocument(id);
        if (context().canvas != nullptr) { context().canvas->refreshProject(); }
    }

    void StoryModule::activateScene(const QString &sceneId)
    {
        sceneId_ = sceneId;
        nodeIndex_ = structurePanel_ != nullptr ? structurePanel_->currentNodeIndex() : -1;
        if (nodeInspector_ != nullptr)
        {
            nodeInspector_->setScene(sceneId);
            nodeInspector_->setNode(nodeIndex_);
        }
        if (flowWidget_ != nullptr) { flowWidget_->selectScene(sceneId); }
        syncPreviewToNode();
    }

    void StoryModule::activateNode(int index)
    {
        nodeIndex_ = index;
        if (nodeInspector_ != nullptr) { nodeInspector_->setNode(index); }
        syncPreviewToNode();
    }

    void StoryModule::syncPreviewToNode()
    {
        if (preview_ == nullptr || project_ == nullptr || !project_->isOpen()) { return; }
        const vstg::data::Story *document = project_->content().findStory(storyId_.toStdString());
        const vstg::data::StoryScene *scene = nullptr;
        if (document != nullptr)
        {
            for (const vstg::data::StoryScene &candidate: document->scenes)
            {
                if (candidate.id == sceneId_.toStdString())
                {
                    scene = &candidate;
                    break;
                }
            }
        }
        const vstg::data::StoryNode *node = nullptr;
        if (scene != nullptr && nodeIndex_ >= 0 &&
            nodeIndex_ < static_cast<int>(scene->nodes.size()))
        {
            node = &scene->nodes[static_cast<std::size_t>(nodeIndex_)];
        }
        if (node != nullptr && node->kind == vstg::data::StoryNodeKind::Ending &&
            !node->endingId.empty())
        {
            preview_->setEnding(project_, storyId_, QString::fromStdString(node->endingId));
            return;
        }
        preview_->setSource(project_, storyId_, sceneId_);
        preview_->setNodeIndex(nodeIndex_);
        preview_->setContentLocale(context().i18n != nullptr
                                       ? context().i18n->locale()
                                       : QStringLiteral("en"));
    }

    void StoryModule::playFromStart()
    {
        if (structurePanel_ == nullptr || project_ == nullptr) { return; }
        if (!sceneId_.isEmpty()) { activateScene(sceneId_); }
        if (structurePanel_ != nullptr) { structurePanel_->selectNode(0); }
        activateNode(0);
        if (preview_ != nullptr) { preview_->seek(0); }
        if (QAction *playPause = context().shortcuts != nullptr
                                     ? context().shortcuts->action(
                                         QStringLiteral("playback.playPause"))
                                     : nullptr)
        {
            const QSignalBlocker blocker(playPause);
            playPause->setChecked(true);
        }
        if (context().canvas != nullptr)
        {
            context().canvas->setPaused(false);
            context().canvas->restart();
        }
        updateStatus(context().i18n != nullptr
                         ? context().i18n->translate("story.playing", "Playing story from the first node.")
                         : QStringLiteral("Playing story from the first node."));
    }

    void StoryModule::onCanvasNodePicked(int nodeIndex, int choiceIndex)
    {
        ensureWidgets();
        if (structurePanel_ == nullptr || nodeIndex < 0) { return; }
        structurePanel_->selectNode(nodeIndex);
        activateNode(nodeIndex);
        if (choiceIndex >= 0 && nodeInspector_ != nullptr) { nodeInspector_->focusChoice(choiceIndex); }
        updateStatus(context().i18n != nullptr
                         ? context().i18n->translate("story.canvas.selected",
                                                     "Selected story node %1.")
                         .arg(nodeIndex + 1)
                         : QString());
    }

    void StoryModule::onCanvasNodeDoubleClicked(int nodeIndex)
    {
        onCanvasNodePicked(nodeIndex, -1);
        if (nodeInspector_ != nullptr) { nodeInspector_->focusTextEditor(); }
    }

    void StoryModule::markDirty(bool structural)
    {
        if (project_ == nullptr || !project_->isOpen() || storyId_.isEmpty()) { return; }
        dirtyIds_.insert(storyId_);
        if (context().documents != nullptr)
        {
            context().documents->markDirty(vstg::data::DocumentType::Story, storyId_, true);
        }
        if (structural && context().canvas != nullptr) { context().canvas->refreshProject(); }
        scheduleRefresh();
    }

    void StoryModule::scheduleRefresh() { if (refreshTimer_ != nullptr) { refreshTimer_->start(); } }

    void StoryModule::clearCurrent()
    {
        storyId_.clear();
        sceneId_.clear();
        nodeIndex_ = -1;
        if (preview_ != nullptr) { preview_->setSource(project_, QString(), QString()); }
        if (structurePanel_ != nullptr) { structurePanel_->setStory(QString()); }
        if (nodeInspector_ != nullptr)
        {
            nodeInspector_->setStory(QString());
            nodeInspector_->setScene(QString());
            nodeInspector_->setNode(-1);
        }
        if (endingsEditor_ != nullptr) { endingsEditor_->setStory(QString()); }
        if (flowWidget_ != nullptr) { flowWidget_->setStory(QString()); }
    }

    void StoryModule::applyLogicalSize()
    {
        if (preview_ != nullptr) { preview_->setLogicalSize(logicalSize()); }
        if (context().canvas != nullptr)
        {
            const QSize size = logicalSize();
            context().canvas->setLogicalResolution(size.width(), size.height());
        }
    }

    QSize StoryModule::logicalSize() const
    {
        if (project_ == nullptr || !project_->isOpen()) { return QSize(960, 720); }
        return playfieldCanvasSize(*project_);
    }

    void StoryModule::registerOpenDocument(const QString &id)
    {
        if (context().documents == nullptr || project_ == nullptr || !project_->isOpen()) { return; }
        QString name = id;
        if (context().assets != nullptr && context().i18n != nullptr)
        {
            name = context().assets->displayName(vstg::data::DocumentType::Story, id,
                                                 context().i18n->locale());
        }
        context().documents->openDocument(vstg::data::DocumentType::Story, id, name, this,
                                          [this](QString *error) { return saveCurrentDocument(error); });
    }

    void StoryModule::onActivated()
    {
        active_ = true;
        ensureWidgets();
        if (project_ == nullptr || !project_->isOpen()) { return; }
        if (storyId_.isEmpty())
        {
            const QString preferred = preferredStoryId();
            if (!preferred.isEmpty()) { openStory(preferred); }
        } else { syncPreviewToNode(); }
    }

    void StoryModule::onDeactivated()
    {
        active_ = false;
        saveSettings();
    }

    void StoryModule::onProjectOpened()
    {
        project_ = context().project;
        loadSettings();
        refreshProjectState();
    }

    void StoryModule::onProjectClosed()
    {
        project_ = nullptr;
        dirtyIds_.clear();
        clearCurrent();
        if (structurePanel_ != nullptr) { structurePanel_->setProject(nullptr); }
        if (nodeInspector_ != nullptr) { nodeInspector_->setProject(nullptr); }
        if (endingsEditor_ != nullptr) { endingsEditor_->setProject(nullptr); }
        if (flowWidget_ != nullptr) { flowWidget_->setProject(nullptr); }
    }

    bool StoryModule::hasUnsavedChanges() const { return !dirtyIds_.isEmpty(); }

    bool StoryModule::saveCurrentDocument(QString *error)
    {
        if (project_ == nullptr || !project_->isOpen()) { return true; }
        QSet<QString> toSave = dirtyIds_;
        if (!storyId_.isEmpty()) { toSave.insert(storyId_); }
        bool ok = true;
        for (const QString &id: toSave)
        {
            if (project_->content().findStory(id.toStdString()) == nullptr) { continue; }
            QString saveError;
            if (!project_->saveContentDocument(vstg::data::DocumentType::Story, id, &saveError))
            {
                if (error != nullptr) { *error = saveError; }
                ok = false;
                continue;
            }
            dirtyIds_.remove(id);
            if (context().documents != nullptr)
            {
                context().documents->markDirty(vstg::data::DocumentType::Story, id, false);
            }
        }
        return ok;
    }

    QString StoryModule::currentDocumentName() const { return storyId_; }

    void StoryModule::loadSettings()
    {
        if (context().settings == nullptr) { return; }
        const QJsonObject state = context().settings->moduleState(QStringLiteral("story"));
        const QString last = state.value(QStringLiteral("lastStory")).toString();
        if (!last.isEmpty()) { storyId_ = last; }
    }

    void StoryModule::saveSettings()
    {
        if (context().settings == nullptr) { return; }
        QJsonObject state = context().settings->moduleState(QStringLiteral("story"));
        state.insert(QStringLiteral("lastStory"), storyId_);
        context().settings->setModuleState(QStringLiteral("story"), state);
    }

    void StoryModule::updateStatus(const QString &message)
    {
        if (!message.isEmpty() && context().status) { (context().status)(message); }
    }
} // namespace vstg::designer

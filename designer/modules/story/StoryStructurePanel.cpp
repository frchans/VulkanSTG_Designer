#include "modules/story/StoryStructurePanel.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <set>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "modules/screens/NarrativeWidgets.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        constexpr std::array<const char *, 9> kNodeKindEnglish{
            "Line", "Choice", "Jump", "End", "Ending", "Music change", "Background change", "Effect",
            "Wait"
        };

        QString shortText(const QString &text, int limit = 30)
        {
            QString single = text;
            single.replace(QLatin1Char('\n'), QLatin1Char(' '));
            single = single.simplified();
            if (single.size() > limit) { single = single.left(limit - 1) + QChar(0x2026); }
            return single;
        }

        QString speakerName(const vstg::data::ContentDatabase *content, const std::string &speakerId,
                            const QString &locale)
        {
            if (content != nullptr && !speakerId.empty())
            {
                if (const vstg::data::Character *character = content->findCharacter(speakerId))
                {
                    const QString name = localizedText(character->name, locale);
                    if (!name.isEmpty()) { return name; }
                }
            }
            return QString::fromStdString(speakerId);
        }
    } // namespace

    QStringList storyNodeKindLabels(LanguageManager &i18n)
    {
        return {
            i18n.translate("story.node.kind.line", "Line"),
            i18n.translate("story.node.kind.choice", "Choice"),
            i18n.translate("story.node.kind.jump", "Jump"),
            i18n.translate("story.node.kind.end", "End"),
            i18n.translate("story.node.kind.ending", "Ending"),
            i18n.translate("story.node.kind.music_change", "Music change"),
            i18n.translate("story.node.kind.background_change", "Background change"),
            i18n.translate("story.node.kind.effect", "Effect"),
            i18n.translate("story.node.kind.wait", "Wait"),
        };
    }

    QString storyNodeKindEnglishName(vstg::data::StoryNodeKind kind)
    {
        const auto index = static_cast<std::size_t>(kind);
        if (index < kNodeKindEnglish.size()) { return QString::fromLatin1(kNodeKindEnglish[index]); }
        return QStringLiteral("Line");
    }

    StoryStructurePanel::StoryStructurePanel(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(&context)
    {
        setObjectName(QStringLiteral("storyStructurePanel"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(6);

        storyCombo_ = new QComboBox(this);
        storyCombo_->setObjectName(QStringLiteral("storyCombo"));
        layout->addWidget(storyCombo_);

        sceneList_ = new QListWidget(this);
        sceneList_->setObjectName(QStringLiteral("storySceneList"));
        sceneList_->setMinimumHeight(90);
        layout->addWidget(sceneList_, 1);

        auto *sceneButtons = new QHBoxLayout();
        sceneButtons->setSpacing(2);
        addSceneButton_ = new QPushButton(this);
        duplicateSceneButton_ = new QPushButton(this);
        removeSceneButton_ = new QPushButton(this);
        sceneButtons->addWidget(addSceneButton_);
        sceneButtons->addWidget(duplicateSceneButton_);
        sceneButtons->addStretch(1);
        sceneButtons->addWidget(removeSceneButton_);
        layout->addLayout(sceneButtons);

        auto *addNodeRow = new QHBoxLayout();
        addNodeRow->setSpacing(2);
        newNodeKind_ = new QComboBox(this);
        newNodeKind_->setObjectName(QStringLiteral("newStoryNodeKind"));
        addNodeButton_ = new QPushButton(this);
        addNodeRow->addWidget(newNodeKind_, 1);
        addNodeRow->addWidget(addNodeButton_);
        layout->addLayout(addNodeRow);

        nodeList_ = new QListWidget(this);
        nodeList_->setObjectName(QStringLiteral("storyNodeList"));
        nodeList_->setMinimumHeight(150);
        layout->addWidget(nodeList_, 2);

        auto *nodeButtons = new QHBoxLayout();
        nodeButtons->setSpacing(2);
        deleteNodeButton_ = new QPushButton(this);
        upButton_ = new QPushButton(this);
        downButton_ = new QPushButton(this);
        nodeButtons->addWidget(deleteNodeButton_);
        nodeButtons->addStretch(1);
        nodeButtons->addWidget(upButton_);
        nodeButtons->addWidget(downButton_);
        layout->addLayout(nodeButtons);

        connect(storyCombo_, &QComboBox::currentIndexChanged, this, [this](int)
        {
            if (updating_) { return; }
            const QString id = storyCombo_->currentData().toString();
            if (id.isEmpty()) { return; }
            storyId_ = id;
            sceneId_.clear();
            nodeIndex_ = -1;
            rebuildSceneList();
            rebuildNodeList();
            emit storyActivated(id);
        });
        connect(sceneList_, &QListWidget::currentRowChanged, this, [this](int row)
        {
            if (updating_ || row < 0) { return; }
            const QString id = sceneList_->item(row)->data(Qt::UserRole).toString();
            if (id.isEmpty()) { return; }
            sceneId_ = id;
            nodeIndex_ = firstNodeIndex();
            rebuildNodeList();
            emit sceneSelected(id);
        });
        connect(nodeList_, &QListWidget::currentRowChanged, this, [this](int row)
        {
            if (updating_) { return; }
            nodeIndex_ = row;
            updateButtons();
            emit nodeSelected(row);
        });
        connect(addSceneButton_, &QPushButton::clicked, this, &StoryStructurePanel::addScene);
        connect(duplicateSceneButton_, &QPushButton::clicked, this,
                &StoryStructurePanel::duplicateScene);
        connect(removeSceneButton_, &QPushButton::clicked, this, &StoryStructurePanel::removeScene);
        connect(addNodeButton_, &QPushButton::clicked, this, [this]() { addNode(newNodeKind_->currentIndex()); });
        connect(deleteNodeButton_, &QPushButton::clicked, this, &StoryStructurePanel::deleteNode);
        connect(upButton_, &QPushButton::clicked, this, &StoryStructurePanel::moveNodeUp);
        connect(downButton_, &QPushButton::clicked, this, &StoryStructurePanel::moveNodeDown);

        retranslate();
        refresh();
    }

    StoryStructurePanel::~StoryStructurePanel() = default;

    void StoryStructurePanel::setProject(Project *project)
    {
        project_ = project;
        if (project_ == nullptr || !project_->isOpen())
        {
            storyId_.clear();
            sceneId_.clear();
            nodeIndex_ = -1;
        }
        refresh();
    }

    void StoryStructurePanel::setStory(const QString &storyId)
    {
        storyId_ = storyId;
        sceneId_.clear();
        nodeIndex_ = -1;
        vstg::data::Story *document = story();
        if (document != nullptr)
        {
            const std::string startScene = document->startScene;
            const bool hasStart =
                    !startScene.empty() &&
                    std::any_of(document->scenes.begin(), document->scenes.end(),
                                [&startScene](const vstg::data::StoryScene &candidate)
                                {
                                    return candidate.id == startScene;
                                });
            if (hasStart) { sceneId_ = QString::fromStdString(startScene); }
            if (sceneId_.isEmpty() && !document->scenes.empty())
            {
                sceneId_ = QString::fromStdString(document->scenes.front().id);
            }
            if (!sceneId_.isEmpty())
            {
                vstg::data::StoryScene *current = scene();
                nodeIndex_ = (current != nullptr && !current->nodes.empty()) ? 0 : -1;
            }
        }
        refresh();
    }

    void StoryStructurePanel::refresh()
    {
        rebuildStoryCombo();
        rebuildSceneList();
        rebuildNodeList();
        updateButtons();
    }

    void StoryStructurePanel::retranslate()
    {
        if (newNodeKind_ != nullptr)
        {
            const int current = newNodeKind_->currentIndex();
            newNodeKind_->blockSignals(true);
            newNodeKind_->clear();
            newNodeKind_->addItems(storyNodeKindLabels(*context_->i18n));
            newNodeKind_->blockSignals(false);
            if (current >= 0 && current < newNodeKind_->count()) { newNodeKind_->setCurrentIndex(current); }
        }
        auto setText = [this](QPushButton *button, const char *key, const char *fallback)
        {
            if (button != nullptr)
            {
                button->setText(context_->i18n->translate(QString::fromLatin1(key),
                                                          QString::fromUtf8(fallback)));
            }
        };
        setText(addSceneButton_, "story.scene.add", "Add scene");
        setText(duplicateSceneButton_, "story.scene.duplicate", "Duplicate");
        setText(removeSceneButton_, "story.scene.remove", "Remove scene");
        setText(addNodeButton_, "story.node.add", "Add node");
        setText(deleteNodeButton_, "story.node.delete", "Delete node");
        if (upButton_ != nullptr)
        {
            upButton_->setText(QStringLiteral("↑"));
            upButton_->setToolTip(
                context_->i18n->translate("story.node.up", "Move node up"));
        }
        if (downButton_ != nullptr)
        {
            downButton_->setText(QStringLiteral("↓"));
            downButton_->setToolTip(
                context_->i18n->translate("story.node.down", "Move node down"));
        }
        if (storyCombo_ != nullptr)
        {
            storyCombo_->setToolTip(
                context_->i18n->translate("story.choose", "Story document to edit."));
        }
        refresh();
    }

    vstg::data::Story *StoryStructurePanel::story() const
    {
        if (project_ == nullptr || !project_->isOpen() || storyId_.isEmpty()) { return nullptr; }
        return project_->content().findStory(storyId_.toStdString());
    }

    vstg::data::StoryScene *StoryStructurePanel::scene() const
    {
        vstg::data::Story *document = story();
        if (document == nullptr || sceneId_.isEmpty()) { return nullptr; }
        for (vstg::data::StoryScene &candidate: document->scenes)
        {
            if (candidate.id == sceneId_.toStdString()) { return &candidate; }
        }
        return nullptr;
    }

    int StoryStructurePanel::firstNodeIndex() const
    {
        vstg::data::StoryScene *current = scene();
        return (current != nullptr && !current->nodes.empty()) ? 0 : -1;
    }

    void StoryStructurePanel::rebuildStoryCombo()
    {
        if (storyCombo_ == nullptr) { return; }
        updating_ = true;
        storyCombo_->clear();
        if (project_ != nullptr && project_->isOpen())
        {
            const QString locale = context_->i18n->locale();
            for (const RefEntry &entry: storyEntries(*project_, locale))
            {
                storyCombo_->addItem(entry.label, entry.id);
            }
        }
        if (storyId_.isEmpty())
        {
            storyId_ = storyCombo_->count() > 0 ? storyCombo_->itemData(0).toString() : QString();
        }
        const int index = storyCombo_->findData(storyId_);
        if (index >= 0) { storyCombo_->setCurrentIndex(index); }
        updating_ = false;
    }

    void StoryStructurePanel::rebuildSceneList()
    {
        if (sceneList_ == nullptr) { return; }
        updating_ = true;
        sceneList_->clear();
        vstg::data::Story *document = story();
        if (document != nullptr)
        {
            const QString locale = context_->i18n->locale();
            for (const vstg::data::StoryScene &candidate: document->scenes)
            {
                const QString name = localizedText(candidate.name, locale);
                QString label = QStringLiteral("%1")
                        .arg(name.isEmpty() ? QString::fromStdString(candidate.id) : name);
                label += QStringLiteral("  (%1)").arg(static_cast<int>(candidate.nodes.size()));
                auto *item = new QListWidgetItem(label, sceneList_);
                item->setData(Qt::UserRole, QString::fromStdString(candidate.id));
                item->setToolTip(QString::fromStdString(candidate.id));
            }
        }
        int row = -1;
        for (int index = 0; index < sceneList_->count(); ++index)
        {
            if (sceneList_->item(index)->data(Qt::UserRole).toString() == sceneId_)
            {
                row = index;
                break;
            }
        }
        if (row < 0 && sceneList_->count() > 0)
        {
            row = 0;
            sceneId_ = sceneList_->item(0)->data(Qt::UserRole).toString();
        }
        if (row >= 0) { sceneList_->setCurrentRow(row); }
        updating_ = false;
    }

    void StoryStructurePanel::rebuildNodeList()
    {
        if (nodeList_ == nullptr) { return; }
        updating_ = true;
        nodeList_->clear();
        vstg::data::StoryScene *current = scene();
        if (current != nullptr)
        {
            const QString locale = context_->i18n->locale();
            const vstg::data::ContentDatabase *content =
                    project_ != nullptr ? &project_->content() : nullptr;
            const QStringList kindLabels = storyNodeKindLabels(*context_->i18n);
            for (const vstg::data::StoryNode &node: current->nodes)
            {
                const int kindIndex = static_cast<int>(node.kind);
                const QString kind = (kindIndex >= 0 && kindIndex < kindLabels.size())
                                         ? kindLabels.at(kindIndex)
                                         : QStringLiteral("?");
                QString label = QStringLiteral("[%1] ").arg(kind);
                if (!node.speakerId.empty())
                {
                    label += speakerName(content, node.speakerId, locale) + QStringLiteral(": ");
                } else if (node.kind == vstg::data::StoryNodeKind::Choice)
                {
                    label += QStringLiteral("%1 choices  ").arg(static_cast<int>(node.choices.size()));
                } else if (node.kind == vstg::data::StoryNodeKind::Jump &&
                           !node.targetScene.empty())
                {
                    label += QStringLiteral("→ %1  ").arg(QString::fromStdString(node.targetScene));
                }
                const QString text = localizedText(node.text, locale);
                if (!text.isEmpty()) { label += shortText(text); }
                nodeList_->addItem(label);
            }
        }
        if (nodeIndex_ >= nodeList_->count()) { nodeIndex_ = nodeList_->count() - 1; }
        if (nodeIndex_ >= 0) { nodeList_->setCurrentRow(nodeIndex_); }
        updating_ = false;
    }

    void StoryStructurePanel::updateButtons()
    {
        const bool hasStory = story() != nullptr;
        const bool hasScene = scene() != nullptr;
        const bool hasNode = hasScene && nodeIndex_ >= 0;
        addSceneButton_->setEnabled(hasStory);
        duplicateSceneButton_->setEnabled(hasScene);
        removeSceneButton_->setEnabled(hasScene);
        addNodeButton_->setEnabled(hasScene);
        newNodeKind_->setEnabled(hasScene);
        deleteNodeButton_->setEnabled(hasNode);
        upButton_->setEnabled(hasNode && nodeIndex_ > 0);
        downButton_->setEnabled(hasNode && scene() != nullptr &&
                                nodeIndex_ + 1 < static_cast<int>(scene()->nodes.size()));
    }

    void StoryStructurePanel::selectScene(const QString &sceneId)
    {
        sceneId_ = sceneId;
        nodeIndex_ = firstNodeIndex();
        rebuildSceneList();
        rebuildNodeList();
        updateButtons();
    }

    void StoryStructurePanel::selectNode(int index)
    {
        nodeIndex_ = index;
        updating_ = true;
        if (index >= 0 && index < nodeList_->count()) { nodeList_->setCurrentRow(index); }
        updating_ = false;
        updateButtons();
    }

    QString StoryStructurePanel::uniqueSceneId() const
    {
        vstg::data::Story *document = story();
        std::set<std::string> ids;
        if (document != nullptr)
        {
            for (const vstg::data::StoryScene &candidate: document->scenes) { ids.insert(candidate.id); }
        }
        for (int index = 1; index < 1000; ++index)
        {
            const QString candidate = QStringLiteral("scene_%1").arg(index, 2, 10, QLatin1Char('0'));
            if (ids.count(candidate.toStdString()) == 0) { return candidate; }
        }
        return QStringLiteral("scene");
    }

    void StoryStructurePanel::addScene()
    {
        vstg::data::Story *document = story();
        if (document == nullptr) { return; }
        vstg::data::StoryScene scene;
        scene.id = uniqueSceneId().toStdString();
        const int number = static_cast<int>(document->scenes.size()) + 1;
        scene.name.set("en", (QStringLiteral("Scene %1").arg(number)).toStdString());
        document->scenes.push_back(scene);
        sceneId_ = QString::fromStdString(document->scenes.back().id);
        nodeIndex_ = -1;
        refresh();
        emit structureChanged();
        emit sceneSelected(sceneId_);
    }

    void StoryStructurePanel::duplicateScene()
    {
        vstg::data::Story *document = story();
        vstg::data::StoryScene *source = scene();
        if (document == nullptr || source == nullptr) { return; }
        vstg::data::StoryScene copy = *source;
        copy.id = uniqueSceneId().toStdString();
        const QString english = QString::fromStdString(source->name.get("en"));
        copy.name.set("en", (english.isEmpty() ? QString::fromStdString(source->id) : english).toStdString() +
                            std::string(" Copy"));
        const auto position = std::find_if(document->scenes.begin(), document->scenes.end(),
                                           [source](const vstg::data::StoryScene &candidate)
                                           {
                                               return &candidate == source;
                                           });
        document->scenes.insert(position == document->scenes.end()
                                    ? document->scenes.end()
                                    : position + 1,
                                copy);
        sceneId_ = QString::fromStdString(copy.id);
        nodeIndex_ = -1;
        refresh();
        emit structureChanged();
        emit sceneSelected(sceneId_);
    }

    void StoryStructurePanel::removeScene()
    {
        vstg::data::Story *document = story();
        vstg::data::StoryScene *target = scene();
        if (document == nullptr || target == nullptr) { return; }
        const QString message = context_->i18n->translate("story.scene.remove.confirm", "Delete scene \"%1\"?")
                .arg(QString::fromStdString(target->id));
        if (QMessageBox::question(context_->window,
                                  context_->i18n->translate("story.scene.remove", "Remove scene"), message,
                                  QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) { return; }
        const QString removedId = QString::fromStdString(target->id);
        document->scenes.erase(std::remove_if(document->scenes.begin(), document->scenes.end(),
                                              [&removedId](const vstg::data::StoryScene &candidate)
                                              {
                                                  return candidate.id == removedId.toStdString();
                                              }),
                               document->scenes.end());
        sceneId_ = document->scenes.empty()
                       ? QString()
                       : QString::fromStdString(document->scenes.front().id);
        vstg::data::StoryScene *next = scene();
        nodeIndex_ = (next != nullptr && !next->nodes.empty()) ? 0 : -1;
        refresh();
        emit structureChanged();
        emit sceneSelected(sceneId_);
    }

    void StoryStructurePanel::addNode(int kind)
    {
        vstg::data::StoryScene *current = scene();
        if (current == nullptr) { return; }
        if (kind < 0) { kind = static_cast<int>(vstg::data::StoryNodeKind::Line); }
        vstg::data::StoryNode node;
        node.kind = static_cast<vstg::data::StoryNodeKind>(kind);
        switch (node.kind)
        {
            case vstg::data::StoryNodeKind::Line:
                node.text.set("en", std::string("New line"));
                if (project_ != nullptr && !project_->content().characterIds().empty())
                {
                    node.speakerId = project_->content().characterIds().front();
                }
                break;
            case vstg::data::StoryNodeKind::Choice:
            {
                node.text.set("en", std::string("What will you do?"));
                vstg::data::StoryChoice first;
                first.text.set("en", std::string("Choice 1"));
                vstg::data::StoryChoice second;
                second.text.set("en", std::string("Choice 2"));
                node.choices.push_back(first);
                node.choices.push_back(second);
                break;
            }
            case vstg::data::StoryNodeKind::Jump:
            case vstg::data::StoryNodeKind::End:
            case vstg::data::StoryNodeKind::Ending:
            case vstg::data::StoryNodeKind::MusicChange:
            case vstg::data::StoryNodeKind::BackgroundChange:
            case vstg::data::StoryNodeKind::Effect:
            case vstg::data::StoryNodeKind::Wait:
                break;
        }
        const int insertAt = nodeIndex_ >= 0
                                 ? nodeIndex_ + 1
                                 : static_cast<int>(current->nodes.size());
        current->nodes.insert(current->nodes.begin() + insertAt, node);
        nodeIndex_ = insertAt;
        rebuildNodeList();
        updateButtons();
        emit structureChanged();
        emit nodeSelected(nodeIndex_);
    }

    void StoryStructurePanel::addLine() { addNode(static_cast<int>(vstg::data::StoryNodeKind::Line)); }

    void StoryStructurePanel::addChoice() { addNode(static_cast<int>(vstg::data::StoryNodeKind::Choice)); }

    void StoryStructurePanel::deleteNode()
    {
        vstg::data::StoryScene *current = scene();
        if (current == nullptr || nodeIndex_ < 0 ||
            nodeIndex_ >= static_cast<int>(current->nodes.size())) { return; }
        current->nodes.erase(current->nodes.begin() + nodeIndex_);
        nodeIndex_ = std::min(nodeIndex_, static_cast<int>(current->nodes.size()) - 1);
        rebuildNodeList();
        updateButtons();
        emit structureChanged();
        emit nodeSelected(nodeIndex_);
    }

    void StoryStructurePanel::moveNodeUp()
    {
        vstg::data::StoryScene *current = scene();
        if (current == nullptr || nodeIndex_ <= 0 ||
            nodeIndex_ >= static_cast<int>(current->nodes.size())) { return; }
        std::swap(current->nodes[static_cast<std::size_t>(nodeIndex_)],
                  current->nodes[static_cast<std::size_t>(nodeIndex_ - 1)]);
        --nodeIndex_;
        rebuildNodeList();
        updateButtons();
        emit structureChanged();
        emit nodeSelected(nodeIndex_);
    }

    void StoryStructurePanel::moveNodeDown()
    {
        vstg::data::StoryScene *current = scene();
        if (current == nullptr || nodeIndex_ < 0 ||
            nodeIndex_ + 1 >= static_cast<int>(current->nodes.size())) { return; }
        std::swap(current->nodes[static_cast<std::size_t>(nodeIndex_)],
                  current->nodes[static_cast<std::size_t>(nodeIndex_ + 1)]);
        ++nodeIndex_;
        rebuildNodeList();
        updateButtons();
        emit structureChanged();
        emit nodeSelected(nodeIndex_);
    }
} // namespace vstg::designer

#include "modules/story/StoryNodeInspector.hpp"

#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <array>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/screens/NarrativeWidgets.hpp"
#include "modules/story/StoryStructurePanel.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        QStringList sideLabels(LanguageManager &i18n)
        {
            return {
                i18n.translate("story.side.left", "Left"),
                i18n.translate("story.side.right", "Right"),
                i18n.translate("story.side.center", "Center"),
            };
        }

        QList<RefEntry> sceneEntries(const vstg::data::Story *story, const QString &locale)
        {
            QList<RefEntry> entries;
            if (story == nullptr) { return entries; }
            for (const vstg::data::StoryScene &scene: story->scenes)
            {
                const QString id = QString::fromStdString(scene.id);
                const QString name = localizedText(scene.name, locale);
                entries.append(RefEntry{id, name.isEmpty() ? id : QStringLiteral("%1 — %2").arg(id, name)});
            }
            return entries;
        }

        QList<RefEntry> endingEntries(const vstg::data::Story *story, const QString &locale)
        {
            QList<RefEntry> entries;
            if (story == nullptr) { return entries; }
            for (const vstg::data::EndingSpec &ending: story->endings)
            {
                const QString id = QString::fromStdString(ending.id);
                const QString title = localizedText(ending.title, locale);
                entries.append(
                    RefEntry{id, title.isEmpty() ? id : QStringLiteral("%1 — %2").arg(id, title)});
            }
            return entries;
        }

        QList<RefEntry> expressionEntries(const vstg::data::Character *character, const QString &locale)
        {
            QList<RefEntry> entries;
            if (character == nullptr) { return entries; }
            for (const vstg::data::PortraitExpression &portrait: character->portraits)
            {
                const QString id = QString::fromStdString(portrait.id);
                const QString label = localizedText(portrait.label, locale);
                entries.append(RefEntry{id, label.isEmpty() ? id : QStringLiteral("%1 — %2").arg(id, label)});
            }
            return entries;
        }
    } // namespace

    StoryNodeInspector::StoryNodeInspector(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(&context)
    {
        setObjectName(QStringLiteral("storyNodeInspector"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        grid_ = new PropertyGrid(this);
        layout->addWidget(grid_);
        rebuild();
    }

    StoryNodeInspector::~StoryNodeInspector() = default;

    void StoryNodeInspector::setProject(Project *project)
    {
        project_ = project;
        if (project_ == nullptr || !project_->isOpen())
        {
            storyId_.clear();
            sceneId_.clear();
            nodeIndex_ = -1;
        }
        rebuild();
    }

    void StoryNodeInspector::setStory(const QString &storyId)
    {
        if (storyId_ == storyId) { return; }
        storyId_ = storyId;
        sceneId_.clear();
        nodeIndex_ = -1;
        rebuild();
    }

    void StoryNodeInspector::setScene(const QString &sceneId)
    {
        if (sceneId_ == sceneId) { return; }
        sceneId_ = sceneId;
        nodeIndex_ = -1;
        rebuild();
    }

    void StoryNodeInspector::setNode(int index)
    {
        if (nodeIndex_ == index) { return; }
        nodeIndex_ = index;
        rebuild();
    }

    void StoryNodeInspector::refresh() { rebuild(); }

    void StoryNodeInspector::retranslate() { rebuild(); }

    vstg::data::Story *StoryNodeInspector::story() const
    {
        if (project_ == nullptr || !project_->isOpen() || storyId_.isEmpty()) { return nullptr; }
        return project_->content().findStory(storyId_.toStdString());
    }

    vstg::data::StoryScene *StoryNodeInspector::scene() const
    {
        vstg::data::Story *document = story();
        if (document == nullptr || sceneId_.isEmpty()) { return nullptr; }
        for (vstg::data::StoryScene &candidate: document->scenes)
        {
            if (candidate.id == sceneId_.toStdString()) { return &candidate; }
        }
        return nullptr;
    }

    vstg::data::StoryNode *StoryNodeInspector::node() const
    {
        vstg::data::StoryScene *current = scene();
        if (current == nullptr || nodeIndex_ < 0 ||
            nodeIndex_ >= static_cast<int>(current->nodes.size())) { return nullptr; }
        return &current->nodes[static_cast<std::size_t>(nodeIndex_)];
    }

    void StoryNodeInspector::mutateNode(

    const std::function<void(vstg::data::StoryNode &)> &mutate
    )
 {
    vstg::data::StoryNode* target = node();
    if (target == nullptr) {
        return;
    }
    mutate(*target);
    emit edited();
}

    void StoryNodeInspector::mutateScene(

    const std::function<void(vstg::data::StoryScene &)> &mutate
    )
 {
    vstg::data::StoryScene* target = scene();
    if (target == nullptr) {
        return;
    }
    mutate(*target);
    emit edited();
}

    void StoryNodeInspector::rebuild()
    {
        if (grid_ == nullptr || rebuilding_) { return; }
        rebuilding_ = true;
        grid_->clear();
        textEditor_ = nullptr;
        choiceEditors_.clear();
        choiceCount_ = 0;
        LanguageManager &i18n = *context_->i18n;
        vstg::data::StoryScene *currentScene = scene();
        if (currentScene == nullptr)
        {
            grid_->addLabelRow(i18n.translate("story.noScene.title", "Story"),
                               i18n.translate("story.noScene", "Select a scene in the story tree."));
            grid_->addStretch();
            rebuilding_ = false;
            return;
        }

        grid_->addSection(i18n.translate("story.section.scene", "Scene"));
        grid_->addLabelRow(i18n.translate("story.scene.id", "Id"),
                           QString::fromStdString(currentScene->id));
        auto *sceneName =
                new LocalizedTextEditor(i18n, LocalizedTextEditor::Mode::SingleLine, grid_);
        sceneName->setValue(currentScene->name);
        connect(sceneName, &LocalizedTextEditor::edited, this, [this, sceneName]()
        {
            mutateScene([sceneName](vstg::data::StoryScene &target) { target.name = sceneName->value(); });
        });
        grid_->addWidgetRow(i18n.translate("story.scene.name", "Name"), sceneName);

        QComboBox *sceneBackground = makeReferenceCombo(
            grid_, backgroundEntries(*project_, i18n.locale()),
            QString::fromStdString(currentScene->backgroundId), i18n.translate("story.none", "(none)"));
        connect(sceneBackground, &QComboBox::currentIndexChanged, this,
                [this, sceneBackground](int)
                {
                    mutateScene([sceneBackground](vstg::data::StoryScene &target)
                    {
                        target.backgroundId = referenceComboId(sceneBackground).toStdString();
                    });
                });
        grid_->addWidgetRow(i18n.translate("story.scene.background", "Background"), sceneBackground);

        QComboBox *sceneMusic = makeReferenceCombo(
            grid_,
            audioEntries(*project_, i18n.locale(), {vstg::data::AudioCategory::Music}, true),
            QString::fromStdString(currentScene->musicId), i18n.translate("story.none", "(none)"));
        connect(sceneMusic, &QComboBox::currentIndexChanged, this, [this, sceneMusic](int)
        {
            mutateScene([sceneMusic](vstg::data::StoryScene &target)
            {
                target.musicId = referenceComboId(sceneMusic).toStdString();
            });
        });
        grid_->addWidgetRow(i18n.translate("story.scene.music", "Music"), sceneMusic);

        vstg::data::StoryNode *currentNode = node();
        if (currentNode == nullptr)
        {
            grid_->addSection(i18n.translate("story.section.node", "Node"));
            grid_->addLabelRow(i18n.translate("story.node.none", "Node"),
                               i18n.translate("story.node.none.hint", "Add or select a node to edit it."));
            grid_->addStretch();
            rebuilding_ = false;
            return;
        }
        addNodeRows(*grid_, *currentNode);
        grid_->addStretch();
        rebuilding_ = false;
    }

    void StoryNodeInspector::addNodeRows(PropertyGrid &grid, vstg::data::StoryNode &nodeRef)
    {
        LanguageManager &i18n = *context_->i18n;
        const QString locale = i18n.locale();
        grid.addSection(i18n.translate("story.section.node", "Node"));

        grid.addComboBox(i18n.translate("story.node.kind", "Kind"), storyNodeKindLabels(i18n),
                         static_cast<int>(nodeRef.kind), [this](int index)
                         {
                             mutateNode([index](vstg::data::StoryNode &target)
                             {
                                 target.kind = static_cast<vstg::data::StoryNodeKind>(index);
                             });
                             rebuild();
                             emit structureChanged();
                         });

        // Speaker + expression + side.
        vstg::data::Character *speaker = nullptr;
        if (!nodeRef.speakerId.empty()) { speaker = project_->content().findCharacter(nodeRef.speakerId); }
        QComboBox *speakerCombo = makeReferenceCombo(&grid, characterEntries(*project_, locale),
                                                     QString::fromStdString(nodeRef.speakerId),
                                                     i18n.translate("story.narrator", "(narrator)"));
        connect(speakerCombo, &QComboBox::currentIndexChanged, this, [this, speakerCombo](int)
        {
            const QString speakerId = referenceComboId(speakerCombo);
            mutateNode([&speakerId](vstg::data::StoryNode &target) { target.speakerId = speakerId.toStdString(); });
            rebuild();
        });
        grid.addWidgetRow(i18n.translate("story.node.speaker", "Speaker"), speakerCombo);

        QComboBox *expression = makeReferenceCombo(&grid, expressionEntries(speaker, locale),
                                                   QString::fromStdString(nodeRef.expression),
                                                   i18n.translate("story.node.expression.none", "(default)"));
        expression->setEnabled(speaker != nullptr && !speaker->portraits.empty());
        connect(expression, &QComboBox::currentIndexChanged, this, [this, expression](int)
        {
            mutateNode([expression](vstg::data::StoryNode &target)
            {
                target.expression = referenceComboId(expression).toStdString();
            });
        });
        grid.addWidgetRow(i18n.translate("story.node.expression", "Expression"), expression);

        grid.addComboBox(i18n.translate("story.node.side", "Side"), sideLabels(i18n),
                         static_cast<int>(nodeRef.side), [this](int index)
                         {
                             mutateNode([index](vstg::data::StoryNode &target)
                             {
                                 target.side = static_cast<vstg::data::Side>(index);
                             });
                         });

        QComboBox *font = makeReferenceCombo(&grid, fontEntries(*project_, locale),
                                             QString::fromStdString(nodeRef.fontId),
                                             i18n.translate("story.fontDefault", "(default font)"));
        connect(font, &QComboBox::currentIndexChanged, this, [this, font](int)
        {
            mutateNode([font](vstg::data::StoryNode &target)
            {
                target.fontId = referenceComboId(font).toStdString();
            });
        });
        grid.addWidgetRow(i18n.translate("story.node.font", "Font"), font);

        grid.addSpinBox(i18n.translate("story.node.autoAdvance", "Auto advance"),
                        nodeRef.autoAdvanceTicks, 0, 36000, [this](int value)
                        {
                            mutateNode([value](vstg::data::StoryNode &target) { target.autoAdvanceTicks = value; });
                        },
                        i18n.translate("story.unit.ticks", " ticks"));

        QComboBox *voice = makeReferenceCombo(
            &grid, audioEntries(*project_, locale, {vstg::data::AudioCategory::Voice}, true),
            QString::fromStdString(nodeRef.voiceId), i18n.translate("story.none", "(none)"));
        connect(voice, &QComboBox::currentIndexChanged, this, [this, voice](int)
        {
            mutateNode([voice](vstg::data::StoryNode &target)
            {
                target.voiceId = referenceComboId(voice).toStdString();
            });
        });
        grid.addWidgetRow(i18n.translate("story.node.voice", "Voice"), voice);

        auto *textEditor = new LocalizedTextEditor(i18n, LocalizedTextEditor::Mode::MultiLine, grid_);
        textEditor->setEditorHeight(170);
        textEditor->setValue(nodeRef.text);
        textEditor->setActiveLocale(locale);
        connect(textEditor, &LocalizedTextEditor::edited, this, [this, textEditor]()
        {
            mutateNode([textEditor](vstg::data::StoryNode &target) { target.text = textEditor->value(); });
        });
        textEditor_ = textEditor;
        grid.addWidgetRow(i18n.translate("story.node.text", "Text"), textEditor);

        // Node-kind specific fields.
        switch (nodeRef.kind)
        {
            case vstg::data::StoryNodeKind::Jump:
            {
                QComboBox *targetScene = makeReferenceCombo(&grid, sceneEntries(story(), locale),
                                                            QString::fromStdString(nodeRef.targetScene),
                                                            i18n.translate("story.none", "(none)"));
                connect(targetScene, &QComboBox::currentIndexChanged, this, [this, targetScene](int)
                {
                    mutateNode([targetScene](vstg::data::StoryNode &target)
                    {
                        target.targetScene = referenceComboId(targetScene).toStdString();
                    });
                });
                grid.addWidgetRow(i18n.translate("story.node.jumpTarget", "Jump to scene"), targetScene);
                break;
            }
            case vstg::data::StoryNodeKind::MusicChange:
            {
                QComboBox *music = makeReferenceCombo(
                    &grid, audioEntries(*project_, locale, {vstg::data::AudioCategory::Music}, true),
                    QString::fromStdString(nodeRef.musicId), i18n.translate("story.none", "(none)"));
                connect(music, &QComboBox::currentIndexChanged, this, [this, music](int)
                {
                    mutateNode([music](vstg::data::StoryNode &target)
                    {
                        target.musicId = referenceComboId(music).toStdString();
                    });
                });
                grid.addWidgetRow(i18n.translate("story.node.music", "Music"), music);
                break;
            }
            case vstg::data::StoryNodeKind::BackgroundChange:
            {
                QComboBox *background = makeReferenceCombo(&grid, backgroundEntries(*project_, locale),
                                                           QString::fromStdString(nodeRef.backgroundId),
                                                           i18n.translate("story.none", "(none)"));
                connect(background, &QComboBox::currentIndexChanged, this, [this, background](int)
                {
                    mutateNode([background](vstg::data::StoryNode &target)
                    {
                        target.backgroundId = referenceComboId(background).toStdString();
                    });
                });
                grid.addWidgetRow(i18n.translate("story.node.background", "Background"), background);
                break;
            }
            case vstg::data::StoryNodeKind::Effect:
            {
                grid.addLineEdit(i18n.translate("story.node.effect", "Effect id"),
                                 QString::fromStdString(nodeRef.effectId), [this](const QString &value)
                                 {
                                     mutateNode([&value](vstg::data::StoryNode &target)
                                     {
                                         target.effectId = value.toStdString();
                                     });
                                 });
                break;
            }
            case vstg::data::StoryNodeKind::Ending:
            {
                QComboBox *ending = makeReferenceCombo(&grid, endingEntries(story(), locale),
                                                       QString::fromStdString(nodeRef.endingId),
                                                       i18n.translate("story.none", "(none)"));
                connect(ending, &QComboBox::currentIndexChanged, this, [this, ending](int)
                {
                    mutateNode([ending](vstg::data::StoryNode &target)
                    {
                        target.endingId = referenceComboId(ending).toStdString();
                    });
                });
                grid.addWidgetRow(i18n.translate("story.node.ending", "Ending"), ending);
                break;
            }
            case vstg::data::StoryNodeKind::Wait:
            case vstg::data::StoryNodeKind::Line:
            case vstg::data::StoryNodeKind::Choice:
            case vstg::data::StoryNodeKind::End:
            default:
                break;
        }
        if (nodeRef.kind == vstg::data::StoryNodeKind::Effect ||
            nodeRef.kind == vstg::data::StoryNodeKind::Wait)
        {
            grid.addSpinBox(i18n.translate("story.node.waitTicks", "Wait ticks"), nodeRef.waitTicks, 0, 36000,
                            [this](int value)
                            {
                                mutateNode([value](vstg::data::StoryNode &target) { target.waitTicks = value; });
                            },
                            i18n.translate("story.unit.ticks", " ticks"));
        }

        grid.addSection(i18n.translate("story.section.flags", "Flags"));
        grid.addLineEdit(i18n.translate("story.node.setFlag", "Set flag"),
                         QString::fromStdString(nodeRef.setFlag), [this](const QString &value)
                         {
                             mutateNode([&value](vstg::data::StoryNode &target)
                             {
                                 target.setFlag = value.toStdString();
                             });
                         });
        grid.addLineEdit(i18n.translate("story.node.requireFlag", "Require flag"),
                         QString::fromStdString(nodeRef.requireFlag), [this](const QString &value)
                         {
                             mutateNode([&value](vstg::data::StoryNode &target)
                             {
                                 target.requireFlag = value.toStdString();
                             });
                         });

        if (nodeRef.kind == vstg::data::StoryNodeKind::Choice)
        {
            grid.addSection(i18n.translate("story.section.choices", "Choices"));
            grid.addButtonRow(i18n.translate("story.choice.add.label", "Choices"),
                              i18n.translate("story.choice.add", "Add choice"), [this]() { addChoice(); });
            for (int index = 0; index < static_cast<int>(nodeRef.choices.size()); ++index)
            {
                grid.addWidgetRow(
                    QString(), buildChoiceEditor(index, nodeRef.choices[static_cast<std::size_t>(index)]));
            }
        }
    }

    QWidget *StoryNodeInspector::buildChoiceEditor(int index, vstg::data::StoryChoice &choice)
    {
        LanguageManager &i18n = *context_->i18n;
        const QString locale = i18n.locale();
        auto *box = new QGroupBox(i18n.translate("story.choice.title", "Choice %1").arg(index + 1), grid_);
        auto *boxLayout = new QVBoxLayout(box);
        boxLayout->setContentsMargins(6, 6, 6, 6);
        boxLayout->setSpacing(4);

        auto *textEditor =
                new LocalizedTextEditor(i18n, LocalizedTextEditor::Mode::SingleLine, box);
        textEditor->setValue(choice.text);
        connect(textEditor, &LocalizedTextEditor::edited, this, [this, textEditor, index]()
        {
            vstg::data::StoryNode *target = node();
            if (target == nullptr || index < 0 ||
                index >= static_cast<int>(target->choices.size())) { return; }
            target->choices[static_cast<std::size_t>(index)].text = textEditor->value();
            emit edited();
        });
        boxLayout->addWidget(textEditor);
        ++choiceCount_;
        choiceEditors_.append(QPointer<QWidget>(textEditor));

        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        form->setHorizontalSpacing(8);
        form->setVerticalSpacing(3);
        QComboBox *targetScene = makeReferenceCombo(
            box, sceneEntries(story(), locale), QString::fromStdString(choice.targetScene),
            i18n.translate("story.none", "(none)"));
        connect(targetScene, &QComboBox::currentIndexChanged, this, [this, targetScene, index](int)
        {
            vstg::data::StoryNode *nodeTarget = node();
            if (nodeTarget == nullptr || index < 0 ||
                index >= static_cast<int>(nodeTarget->choices.size())) { return; }
            nodeTarget->choices[static_cast<std::size_t>(index)].targetScene =
                    referenceComboId(targetScene).toStdString();
            emit edited();
        });
        form->addRow(i18n.translate("story.choice.targetScene", "Target scene"), targetScene);

        auto *setFlag = new QLineEdit(QString::fromStdString(choice.setFlag), box);
        connect(setFlag, &QLineEdit::textEdited, this, [this, index](const QString &value)
        {
            vstg::data::StoryNode *nodeTarget = node();
            if (nodeTarget == nullptr || index < 0 ||
                index >= static_cast<int>(nodeTarget->choices.size())) { return; }
            nodeTarget->choices[static_cast<std::size_t>(index)].setFlag = value.toStdString();
            emit edited();
        });
        form->addRow(i18n.translate("story.choice.setFlag", "Set flag"), setFlag);

        auto *requireFlag = new QLineEdit(QString::fromStdString(choice.requireFlag), box);
        connect(requireFlag, &QLineEdit::textEdited, this,
                [this, index](const QString &value)
                {
                    vstg::data::StoryNode *nodeTarget = node();
                    if (nodeTarget == nullptr || index < 0 ||
                        index >= static_cast<int>(nodeTarget->choices.size())) { return; }
                    nodeTarget->choices[static_cast<std::size_t>(index)].requireFlag =
                            value.toStdString();
                    emit edited();
                });
        form->addRow(i18n.translate("story.choice.requireFlag", "Require flag"), requireFlag);
        boxLayout->addLayout(form);

        auto *removeButton = new QPushButton(i18n.translate("story.choice.remove", "Remove choice"), box);
        connect(removeButton, &QPushButton::clicked, this, [this, index]() { removeChoice(index); });
        boxLayout->addWidget(removeButton);
        return box;
    }

    void StoryNodeInspector::focusTextEditor()
    {
        raiseDockFor(this);
        if (textEditor_ != nullptr)
        {
            textEditor_->setActiveLocale(context_->i18n->locale());
            textEditor_->focusEditor();
        } else { grid_->setFocus(Qt::OtherFocusReason); }
    }

    void StoryNodeInspector::focusChoice(int index)
    {
        raiseDockFor(this);
        if (index >= 0 && index < choiceEditors_.size() && choiceEditors_.at(index) != nullptr)
        {
            choiceEditors_.at(index)->setFocus(Qt::OtherFocusReason);
            return;
        }
        grid_->setFocus(Qt::OtherFocusReason);
    }

    void StoryNodeInspector::addChoice()
    {
        vstg::data::StoryNode *target = node();
        if (target == nullptr) { return; }
        vstg::data::StoryChoice choice;
        choice.text.set("en", (QStringLiteral("Choice %1").arg(target->choices.size() + 1)).toStdString());
        target->choices.push_back(choice);
        rebuild();
        emit structureChanged();
    }

    void StoryNodeInspector::removeChoice(int index)
    {
        vstg::data::StoryNode *target = node();
        if (target == nullptr || index < 0 ||
            index >= static_cast<int>(target->choices.size())) { return; }
        target->choices.erase(target->choices.begin() + index);
        rebuild();
        emit structureChanged();
    }
} // namespace vstg::designer

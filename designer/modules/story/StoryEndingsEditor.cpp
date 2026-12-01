#include "modules/story/StoryEndingsEditor.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <set>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/screens/NarrativeWidgets.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        QList<RefEntry> storySceneEntries(const vstg::data::Story *story, const QString &locale)
        {
            QList<RefEntry> entries;
            if (story == nullptr) { return entries; }
            for (const vstg::data::StoryScene &scene: story->scenes)
            {
                const QString id = QString::fromStdString(scene.id);
                const QString name = localizedText(scene.name, locale);
                entries.append(
                    RefEntry{id, name.isEmpty() ? id : QStringLiteral("%1 — %2").arg(id, name)});
            }
            return entries;
        }
    } // namespace

    StoryEndingsEditor::StoryEndingsEditor(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(&context)
    {
        setObjectName(QStringLiteral("storyEndingsEditor"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(4);

        list_ = new QListWidget(this);
        list_->setObjectName(QStringLiteral("storyEndingList"));
        list_->setMinimumHeight(90);
        list_->setMaximumHeight(170);
        layout->addWidget(list_);

        auto *buttonRow = new QHBoxLayout();
        buttonRow->setSpacing(2);
        addButton_ = new QPushButton(this);
        removeButton_ = new QPushButton(this);
        upButton_ = new QPushButton(this);
        downButton_ = new QPushButton(this);
        buttonRow->addWidget(addButton_);
        buttonRow->addStretch(1);
        buttonRow->addWidget(removeButton_);
        buttonRow->addWidget(upButton_);
        buttonRow->addWidget(downButton_);
        layout->addLayout(buttonRow);

        grid_ = new PropertyGrid(this);
        layout->addWidget(grid_, 1);

        connect(list_, &QListWidget::currentRowChanged, this, [this](int row)
        {
            if (updating_) { return; }
            endingIndex_ = row;
            rebuildGrid();
            updateButtons();
            if (ending() != nullptr) { emit endingSelected(QString::fromStdString(ending()->id)); }
        });
        connect(addButton_, &QPushButton::clicked, this, &StoryEndingsEditor::addEnding);
        connect(removeButton_, &QPushButton::clicked, this, &StoryEndingsEditor::removeEnding);
        connect(upButton_, &QPushButton::clicked, this, &StoryEndingsEditor::moveEndingUp);
        connect(downButton_, &QPushButton::clicked, this, &StoryEndingsEditor::moveEndingDown);

        retranslate();
    }

    StoryEndingsEditor::~StoryEndingsEditor() = default;

    void StoryEndingsEditor::setProject(Project *project)
    {
        project_ = project;
        if (project_ == nullptr || !project_->isOpen())
        {
            storyId_.clear();
            endingIndex_ = -1;
        }
        refresh();
    }

    void StoryEndingsEditor::setStory(const QString &storyId)
    {
        storyId_ = storyId;
        vstg::data::Story *document = story();
        endingIndex_ = (document != nullptr && !document->endings.empty()) ? 0 : -1;
        refresh();
    }

    void StoryEndingsEditor::setEnding(int index)
    {
        endingIndex_ = index;
        updating_ = true;
        if (index >= 0 && index < list_->count()) { list_->setCurrentRow(index); }
        updating_ = false;
        rebuildGrid();
        updateButtons();
    }

    void StoryEndingsEditor::refresh()
    {
        rebuildList();
        rebuildGrid();
        updateButtons();
    }

    void StoryEndingsEditor::retranslate()
    {
        if (addButton_ != nullptr) { addButton_->setText(context_->i18n->translate("story.ending.add", "Add ending")); }
        if (removeButton_ != nullptr)
        {
            removeButton_->setText(context_->i18n->translate("story.ending.remove", "Remove"));
        }
        if (upButton_ != nullptr)
        {
            upButton_->setText(QStringLiteral("↑"));
            upButton_->setToolTip(context_->i18n->translate("story.ending.up", "Move ending up"));
        }
        if (downButton_ != nullptr)
        {
            downButton_->setText(QStringLiteral("↓"));
            downButton_->setToolTip(context_->i18n->translate("story.ending.down", "Move ending down"));
        }
        refresh();
    }

    vstg::data::Story *StoryEndingsEditor::story() const
    {
        if (project_ == nullptr || !project_->isOpen() || storyId_.isEmpty()) { return nullptr; }
        return project_->content().findStory(storyId_.toStdString());
    }

    vstg::data::EndingSpec *StoryEndingsEditor::ending() const
    {
        vstg::data::Story *document = story();
        if (document == nullptr || endingIndex_ < 0 ||
            endingIndex_ >= static_cast<int>(document->endings.size())) { return nullptr; }
        return &document->endings[static_cast<std::size_t>(endingIndex_)];
    }

    void StoryEndingsEditor::rebuildList()
    {
        if (list_ == nullptr) { return; }
        updating_ = true;
        list_->clear();
        vstg::data::Story *document = story();
        if (document != nullptr)
        {
            const QString locale = context_->i18n->locale();
            for (const vstg::data::EndingSpec &candidate: document->endings)
            {
                const QString title = localizedText(candidate.title, locale);
                QString label = title.isEmpty() ? QString::fromStdString(candidate.id) : title;
                if (candidate.trueEnding) { label = QStringLiteral("★ ") + label; }
                auto *item = new QListWidgetItem(label, list_);
                item->setData(Qt::UserRole, QString::fromStdString(candidate.id));
                item->setToolTip(QString::fromStdString(candidate.id));
            }
        }
        if (endingIndex_ >= list_->count()) { endingIndex_ = list_->count() - 1; }
        if (endingIndex_ >= 0) { list_->setCurrentRow(endingIndex_); }
        updating_ = false;
    }

    void StoryEndingsEditor::updateButtons()
    {
        const bool hasStory = story() != nullptr;
        const bool hasEnding = ending() != nullptr;
        addButton_->setEnabled(hasStory);
        removeButton_->setEnabled(hasEnding);
        upButton_->setEnabled(hasEnding && endingIndex_ > 0);
        downButton_->setEnabled(hasEnding && story() != nullptr &&
                                endingIndex_ + 1 < static_cast<int>(story()->endings.size()));
    }

    void StoryEndingsEditor::rebuildGrid()
    {
        if (grid_ == nullptr) { return; }
        grid_->clear();
        LanguageManager &i18n = *context_->i18n;
        vstg::data::EndingSpec *target = ending();
        if (target == nullptr)
        {
            grid_->addLabelRow(i18n.translate("story.ending.none.title", "Endings"),
                               i18n.translate("story.ending.none",
                                              "Select an ending, or add one to this story."));
            grid_->addStretch();
            return;
        }
        const QString locale = i18n.locale();

        grid_->addSection(i18n.translate("story.ending.section.identity", "Ending"));
        grid_->addLabelRow(i18n.translate("story.ending.id", "Id"), QString::fromStdString(target->id));
        auto *title = new LocalizedTextEditor(i18n, LocalizedTextEditor::Mode::SingleLine, grid_);
        title->setValue(target->title);
        connect(title, &LocalizedTextEditor::edited, this, [this, title]()
        {
            vstg::data::EndingSpec *current = ending();
            if (current == nullptr) { return; }
            current->title = title->value();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("story.ending.title", "Title"), title);

        auto *description =
                new LocalizedTextEditor(i18n, LocalizedTextEditor::Mode::MultiLine, grid_);
        description->setEditorHeight(100);
        description->setValue(target->description);
        connect(description, &LocalizedTextEditor::edited, this, [this, description]()
        {
            vstg::data::EndingSpec *current = ending();
            if (current == nullptr) { return; }
            current->description = description->value();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("story.ending.description", "Description"), description);

        grid_->addLineEdit(i18n.translate("story.ending.condition", "Condition expression"),
                           QString::fromStdString(target->condition), [this](const QString &value)
                           {
                               vstg::data::EndingSpec *current = ending();
                               if (current == nullptr) { return; }
                               current->condition = value.toStdString();
                               emit edited();
                           });

        grid_->addSection(i18n.translate("story.ending.section.flow", "Flow"));
        QComboBox *sceneCombo = makeReferenceCombo(
            grid_, storySceneEntries(story(), locale), QString::fromStdString(target->sceneId),
            i18n.translate("story.none", "(none)"));
        connect(sceneCombo, &QComboBox::currentIndexChanged, this, [this, sceneCombo](int)
        {
            vstg::data::EndingSpec *current = ending();
            if (current == nullptr) { return; }
            current->sceneId = referenceComboId(sceneCombo).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("story.ending.scene", "Story scene"), sceneCombo);

        QComboBox *screenCombo = makeReferenceCombo(
            grid_, screenEntries(*project_, locale), QString::fromStdString(target->screenId),
            i18n.translate("story.none", "(none)"));
        connect(screenCombo, &QComboBox::currentIndexChanged, this, [this, screenCombo](int)
        {
            vstg::data::EndingSpec *current = ending();
            if (current == nullptr) { return; }
            current->screenId = referenceComboId(screenCombo).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("story.ending.screen", "Ending screen"), screenCombo);

        QComboBox *music = makeReferenceCombo(
            grid_,
            audioEntries(*project_, locale, {vstg::data::AudioCategory::Music}, true),
            QString::fromStdString(target->musicId), i18n.translate("story.none", "(none)"));
        connect(music, &QComboBox::currentIndexChanged, this, [this, music](int)
        {
            vstg::data::EndingSpec *current = ending();
            if (current == nullptr) { return; }
            current->musicId = referenceComboId(music).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("story.ending.music", "Music"), music);

        QComboBox *background = makeReferenceCombo(
            grid_, backgroundEntries(*project_, locale), QString::fromStdString(target->backgroundId),
            i18n.translate("story.none", "(none)"));
        connect(background, &QComboBox::currentIndexChanged, this, [this, background](int)
        {
            vstg::data::EndingSpec *current = ending();
            if (current == nullptr) { return; }
            current->backgroundId = referenceComboId(background).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("story.ending.background", "Background"), background);

        QComboBox *image = makeReferenceCombo(
            grid_,
            context_->assets != nullptr ? textureEntries(*context_->assets) : QList<RefEntry>{},
            QString::fromStdString(target->imageTexture), i18n.translate("story.none", "(none)"));
        image->setEditable(true);
        const auto imageValue = [image]()
        {
            const int index = image->currentIndex();
            const QString text = image->currentText();
            if (index >= 0 && image->itemText(index) == text) { return image->itemData(index).toString(); }
            return text;
        };
        connect(image, &QComboBox::currentIndexChanged, this, [this, imageValue](int)
        {
            vstg::data::EndingSpec *current = ending();
            if (current == nullptr) { return; }
            current->imageTexture = imageValue().toStdString();
            emit edited();
        });
        connect(image, &QComboBox::editTextChanged, this, [this, imageValue](const QString &)
        {
            vstg::data::EndingSpec *current = ending();
            if (current == nullptr) { return; }
            current->imageTexture = imageValue().toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("story.ending.image", "Image texture"), image);

        grid_->addCheckBox(i18n.translate("story.ending.trueEnding", "True ending"),
                           target->trueEnding, [this](bool value)
                           {
                               vstg::data::EndingSpec *current = ending();
                               if (current == nullptr) { return; }
                               current->trueEnding = value;
                               emit edited();
                               rebuildList();
                           });
        grid_->addSpinBox(i18n.translate("story.ending.sortOrder", "Sort order"), target->sortOrder, -1000,
                          1000, [this](int value)
                          {
                              vstg::data::EndingSpec *current = ending();
                              if (current == nullptr) { return; }
                              current->sortOrder = value;
                              emit edited();
                          });
        grid_->addStretch();
    }

    QString StoryEndingsEditor::uniqueEndingId() const
    {
        vstg::data::Story *document = story();
        std::set<std::string> ids;
        if (document != nullptr)
        {
            for (const vstg::data::EndingSpec &candidate: document->endings) { ids.insert(candidate.id); }
        }
        for (int index = 1; index < 1000; ++index)
        {
            const QString candidate = QStringLiteral("ending_%1").arg(index, 2, 10, QLatin1Char('0'));
            if (ids.count(candidate.toStdString()) == 0) { return candidate; }
        }
        return QStringLiteral("ending");
    }

    void StoryEndingsEditor::addEnding()
    {
        vstg::data::Story *document = story();
        if (document == nullptr) { return; }
        vstg::data::EndingSpec endingSpec;
        endingSpec.id = uniqueEndingId().toStdString();
        const int number = static_cast<int>(document->endings.size()) + 1;
        endingSpec.title.set("en", (QStringLiteral("Ending %1").arg(number)).toStdString());
        int maxOrder = 0;
        for (const vstg::data::EndingSpec &candidate: document->endings)
        {
            maxOrder = std::max(maxOrder, candidate.sortOrder);
        }
        endingSpec.sortOrder = maxOrder + 1;
        document->endings.push_back(endingSpec);
        endingIndex_ = static_cast<int>(document->endings.size()) - 1;
        refresh();
        emit structureChanged();
        if (ending() != nullptr) { emit endingSelected(QString::fromStdString(ending()->id)); }
    }

    void StoryEndingsEditor::removeEnding()
    {
        vstg::data::Story *document = story();
        if (document == nullptr || endingIndex_ < 0 ||
            endingIndex_ >= static_cast<int>(document->endings.size())) { return; }
        document->endings.erase(document->endings.begin() + endingIndex_);
        endingIndex_ = std::min(endingIndex_, static_cast<int>(document->endings.size()) - 1);
        refresh();
        emit structureChanged();
        if (ending() != nullptr) { emit endingSelected(QString::fromStdString(ending()->id)); } else
        {
            emit endingSelected(QString());
        }
    }

    void StoryEndingsEditor::moveEndingUp()
    {
        vstg::data::Story *document = story();
        if (document == nullptr || endingIndex_ <= 0 ||
            endingIndex_ >= static_cast<int>(document->endings.size())) { return; }
        std::swap(document->endings[static_cast<std::size_t>(endingIndex_)],
                  document->endings[static_cast<std::size_t>(endingIndex_ - 1)]);
        std::swap(document->endings[static_cast<std::size_t>(endingIndex_)].sortOrder,
                  document->endings[static_cast<std::size_t>(endingIndex_ - 1)].sortOrder);
        --endingIndex_;
        refresh();
        emit structureChanged();
        emit endingSelected(QString::fromStdString(ending()->id));
    }

    void StoryEndingsEditor::moveEndingDown()
    {
        vstg::data::Story *document = story();
        if (document == nullptr || endingIndex_ < 0 ||
            endingIndex_ + 1 >= static_cast<int>(document->endings.size())) { return; }
        std::swap(document->endings[static_cast<std::size_t>(endingIndex_)],
                  document->endings[static_cast<std::size_t>(endingIndex_ + 1)]);
        std::swap(document->endings[static_cast<std::size_t>(endingIndex_)].sortOrder,
                  document->endings[static_cast<std::size_t>(endingIndex_ + 1)].sortOrder);
        ++endingIndex_;
        refresh();
        emit structureChanged();
        emit endingSelected(QString::fromStdString(ending()->id));
    }
} // namespace vstg::designer

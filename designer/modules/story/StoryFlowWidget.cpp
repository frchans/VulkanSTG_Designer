#include "modules/story/StoryFlowWidget.hpp"

#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>

#include <set>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "modules/screens/NarrativeWidgets.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    StoryFlowWidget::StoryFlowWidget(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(&context)
    {
        setObjectName(QStringLiteral("storyFlowWidget"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(4);

        auto *hint = new QLabel(this);
        hint->setObjectName(QStringLiteral("storyFlowHint"));
        layout->addWidget(hint);
        hint->setText(context_->i18n->translate(
            "story.flow.hint",
            "Story flow: scenes, node counts and jump / choice targets. Click a scene to open it."));

        list_ = new QListWidget(this);
        list_->setObjectName(QStringLiteral("storyFlowList"));
        layout->addWidget(list_, 1);

        connect(list_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item)
        {
            if (item != nullptr)
            {
                const QString id = item->data(Qt::UserRole).toString();
                if (!id.isEmpty()) { emit sceneActivated(id); }
            }
        });
        connect(list_, &QListWidget::currentRowChanged, this, [this](int row)
        {
            if (updating_ || row < 0 || list_->item(row) == nullptr) { return; }
            const QString id = list_->item(row)->data(Qt::UserRole).toString();
            if (!id.isEmpty()) { emit sceneActivated(id); }
        });
        refresh();
    }

    StoryFlowWidget::~StoryFlowWidget() = default;

    void StoryFlowWidget::setProject(Project *project)
    {
        project_ = project;
        if (project_ == nullptr || !project_->isOpen()) { storyId_.clear(); }
        refresh();
    }

    void StoryFlowWidget::setStory(const QString &storyId)
    {
        storyId_ = storyId;
        refresh();
    }

    void StoryFlowWidget::selectScene(const QString &sceneId)
    {
        if (list_ == nullptr) { return; }
        updating_ = true;
        for (int row = 0; row < list_->count(); ++row)
        {
            if (list_->item(row)->data(Qt::UserRole).toString() == sceneId)
            {
                list_->setCurrentRow(row);
                break;
            }
        }
        updating_ = false;
    }

    void StoryFlowWidget::retranslate()
    {
        QLabel *hint = findChild<QLabel *>(QStringLiteral("storyFlowHint"));
        if (hint != nullptr)
        {
            hint->setText(context_->i18n->translate(
                "story.flow.hint",
                "Story flow: scenes, node counts and jump / choice targets. Click a scene to open it."));
        }
        refresh();
    }

    vstg::data::Story *StoryFlowWidget::story() const
    {
        if (project_ == nullptr || !project_->isOpen() || storyId_.isEmpty()) { return nullptr; }
        return project_->content().findStory(storyId_.toStdString());
    }

    void StoryFlowWidget::refresh()
    {
        if (list_ == nullptr) { return; }
        updating_ = true;
        list_->clear();
        vstg::data::Story *document = story();
        if (document == nullptr)
        {
            updating_ = false;
            return;
        }
        const QString locale = context_->i18n->locale();
        for (const vstg::data::StoryScene &scene: document->scenes)
        {
            const QString id = QString::fromStdString(scene.id);
            const QString name = localizedText(scene.name, locale);
            std::set<QString> targets;
            std::set<QString> endings;
            QStringList detail;
            int lineCount = 0;
            for (const vstg::data::StoryNode &node: scene.nodes)
            {
                if (node.kind == vstg::data::StoryNodeKind::Line) { ++lineCount; }
                if (!node.targetScene.empty())
                {
                    targets.insert(QString::fromStdString(node.targetScene));
                    detail.append(QStringLiteral("→ %1").arg(QString::fromStdString(node.targetScene)));
                }
                for (const vstg::data::StoryChoice &choice: node.choices)
                {
                    if (!choice.targetScene.empty())
                    {
                        targets.insert(QString::fromStdString(choice.targetScene));
                        detail.append(QStringLiteral("choice → %1")
                            .arg(QString::fromStdString(choice.targetScene)));
                    }
                }
                if (!node.endingId.empty()) { endings.insert(QString::fromStdString(node.endingId)); }
            }
            QStringList targetList(targets.begin(), targets.end());
            QString label = QStringLiteral("%1  ·  %2 nodes (%3 lines)")
                    .arg(name.isEmpty() ? id : name)
                    .arg(static_cast<int>(scene.nodes.size()))
                    .arg(lineCount);
            if (!targetList.isEmpty()) { label += QStringLiteral("  ·  → ") + targetList.join(QStringLiteral(", ")); }
            if (!endings.empty())
            {
                label += QStringLiteral("  ·  endings: ") +
                        QStringList(endings.begin(), endings.end()).join(QStringLiteral(", "));
            }
            auto *item = new QListWidgetItem(label, list_);
            item->setData(Qt::UserRole, id);
            QStringList tooltip;
            tooltip.append(id);
            tooltip.append(context_->i18n->translate("story.flow.nodes", "Nodes: %1")
                .arg(static_cast<int>(scene.nodes.size())));
            tooltip.append(detail);
            item->setToolTip(tooltip.join(QLatin1Char('\n')));
        }
        updating_ = false;
    }
} // namespace vstg::designer

#include "modules/screens/ScreensInspector.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <map>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/documents/DocumentManager.hpp"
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
        constexpr std::array<const char *, 10> kScreenKindEnglish{
            "Splash", "Title", "Main menu", "Stage select", "HUD",
            "Pause", "Game over", "Story", "Ending", "Custom"
        };
    } // namespace

    QStringList screenKindLabels(LanguageManager &i18n)
    {
        return {
            i18n.translate("screens.kind.splash", "Splash"),
            i18n.translate("screens.kind.title", "Title"),
            i18n.translate("screens.kind.main_menu", "Main menu"),
            i18n.translate("screens.kind.stage_select", "Stage select"),
            i18n.translate("screens.kind.hud", "HUD"),
            i18n.translate("screens.kind.pause", "Pause"),
            i18n.translate("screens.kind.game_over", "Game over"),
            i18n.translate("screens.kind.story", "Story"),
            i18n.translate("screens.kind.ending", "Ending"),
            i18n.translate("screens.kind.custom", "Custom"),
        };
    }

    QStringList uiElementKindLabels(LanguageManager &i18n)
    {
        return {
            i18n.translate("screens.element.kind.label", "Label"),
            i18n.translate("screens.element.kind.button", "Button"),
            i18n.translate("screens.element.kind.image", "Image"),
            i18n.translate("screens.element.kind.bar", "Bar"),
            i18n.translate("screens.element.kind.panel", "Panel"),
            i18n.translate("screens.element.kind.spacer", "Spacer"),
        };
    }

    QStringList uiActionLabels(LanguageManager &i18n)
    {
        return {
            i18n.translate("screens.action.none", "None"),
            i18n.translate("screens.action.start_game", "Start game"),
            i18n.translate("screens.action.continue", "Continue"),
            i18n.translate("screens.action.resume", "Resume"),
            i18n.translate("screens.action.restart", "Restart"),
            i18n.translate("screens.action.quit", "Quit"),
            i18n.translate("screens.action.goto_screen", "Go to screen"),
            i18n.translate("screens.action.show_story", "Show story"),
            i18n.translate("screens.action.open_settings", "Open settings"),
            i18n.translate("screens.action.back", "Back"),
        };
    }

    QString screenKindEnglishName(vstg::data::ScreenKind kind)
    {
        const auto index = static_cast<std::size_t>(kind);
        if (index < kScreenKindEnglish.size()) { return QString::fromLatin1(kScreenKindEnglish[index]); }
        return QStringLiteral("Custom");
    }

    // =============================================================================
    // ScreenListPanel
    // =============================================================================

    ScreenListPanel::ScreenListPanel(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(&context)
    {
        setObjectName(QStringLiteral("screenListPanel"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(6);

        auto *createRow = new QHBoxLayout();
        createRow->setSpacing(4);
        newKind_ = new QComboBox(this);
        newKind_->setObjectName(QStringLiteral("newScreenKind"));
        newKind_->setToolTip(context.i18n->translate("screens.new.kind.tooltip",
                                                     "Kind of the screen created by the Add button."));
        createRow->addWidget(newKind_, 1);
        addButton_ = new QPushButton(this);
        addButton_->setObjectName(QStringLiteral("addScreenButton"));
        addButton_->setToolTip(context.i18n->translate("screens.new.tooltip", "Create a new screen."));
        createRow->addWidget(addButton_);
        layout->addLayout(createRow);

        tree_ = new QTreeWidget(this);
        tree_->setObjectName(QStringLiteral("screenTree"));
        tree_->setHeaderHidden(true);
        tree_->setRootIsDecorated(true);
        tree_->setUniformRowHeights(true);
        tree_->setSelectionMode(QAbstractItemView::SingleSelection);
        tree_->setContextMenuPolicy(Qt::CustomContextMenu);
        layout->addWidget(tree_, 1);

        auto *buttonRow = new QHBoxLayout();
        buttonRow->setSpacing(4);
        cloneButton_ = new QPushButton(this);
        deleteButton_ = new QPushButton(this);
        buttonRow->addWidget(cloneButton_);
        buttonRow->addWidget(deleteButton_);
        layout->addLayout(buttonRow);

        connect(addButton_, &QPushButton::clicked, this, &ScreenListPanel::createScreen);
        connect(cloneButton_, &QPushButton::clicked, this, &ScreenListPanel::cloneCurrentScreen);
        connect(deleteButton_, &QPushButton::clicked, this, &ScreenListPanel::deleteCurrentScreen);
        connect(tree_, &QTreeWidget::currentItemChanged, this,
                [this](QTreeWidgetItem *current, QTreeWidgetItem *)
                {
                    if (updating_ || current == nullptr) { return; }
                    const QString id = current->data(0, Qt::UserRole).toString();
                    if (id.isEmpty()) { return; }
                    currentId_ = id;
                    cloneButton_->setEnabled(true);
                    deleteButton_->setEnabled(true);
                    emit screenActivated(id);
                });
        connect(tree_, &QTreeWidget::customContextMenuRequested, this,
                &ScreenListPanel::showContextMenu);

        retranslate();
        refresh();
    }

    ScreenListPanel::~ScreenListPanel() = default;

    Project *ScreenListPanel::project() const { return project_; }

    void ScreenListPanel::setProject(Project *project)
    {
        project_ = project;
        if (project_ == nullptr || !project_->isOpen()) { currentId_.clear(); } else if (!currentId_.isEmpty() &&
            project_->content().findScreen(currentId_.toStdString()) == nullptr) { currentId_.clear(); }
        refresh();
    }

    void ScreenListPanel::refresh()
    {
        rebuildTree();
        const bool hasProject = project_ != nullptr && project_->isOpen();
        const bool hasSelection = hasProject && !selectedId().isEmpty();
        cloneButton_->setEnabled(hasSelection);
        deleteButton_->setEnabled(hasSelection);
        addButton_->setEnabled(hasProject);
        newKind_->setEnabled(hasProject);
    }

    QString ScreenListPanel::selectedId() const
    {
        if (tree_ == nullptr || tree_->currentItem() == nullptr) { return {}; }
        return tree_->currentItem()->data(0, Qt::UserRole).toString();
    }

    void ScreenListPanel::selectScreen(const QString &id)
    {
        currentId_ = id;
        rebuildTree();
    }

    QString ScreenListPanel::currentScreenId() const
    {
        const QString id = selectedId();
        return id.isEmpty() ? currentId_ : id;
    }

    void ScreenListPanel::rebuildTree()
    {
        if (tree_ == nullptr) { return; }
        updating_ = true;
        tree_->clear();
        if (project_ == nullptr || !project_->isOpen())
        {
            updating_ = false;
            return;
        }
        const vstg::data::ContentDatabase &content = project_->content();
        const QString locale = context_->i18n->locale();
        const QStringList kindLabels = screenKindLabels(*context_->i18n);

        std::map<int, QList<QString> > grouped;
        QStringList ids;
        ids.reserve(static_cast<qsizetype>(content.screens().size()));
        for (const auto &entry: content.screens()) { ids.append(QString::fromStdString(entry.first)); }
        ids.sort(Qt::CaseInsensitive);
        for (const QString &id: ids)
        {
            const auto it = content.screens().find(id.toStdString());
            if (it == content.screens().end()) { continue; }
            grouped[static_cast<int>(it->second.kind)].append(id);
        }

        QTreeWidgetItem *itemToSelect = nullptr;
        for (const auto &group: grouped)
        {
            const int kindIndex = group.first;
            const QString kindLabel = (kindIndex >= 0 && kindIndex < kindLabels.size())
                                          ? kindLabels.at(kindIndex)
                                          : QString::number(kindIndex);
            auto *groupItem = new QTreeWidgetItem(tree_);
            groupItem->setText(0, QStringLiteral("%1 (%2)").arg(kindLabel).arg(static_cast<int>(group.second.size())));
            groupItem->setFlags(Qt::ItemIsEnabled);
            groupItem->setFirstColumnSpanned(true);
            for (const QString &id: group.second)
            {
                const auto it = content.screens().find(id.toStdString());
                if (it == content.screens().end()) { continue; }
                const QString title = localizedText(it->second.title, locale);
                auto *child = new QTreeWidgetItem(groupItem);
                child->setText(0, title.isEmpty()
                                      ? id
                                      : QStringLiteral("%1 — %2").arg(id, title));
                child->setData(0, Qt::UserRole, id);
                child->setToolTip(0, id);
                if (id == currentId_) { itemToSelect = child; }
            }
        }
        tree_->expandAll();
        if (itemToSelect != nullptr) { tree_->setCurrentItem(itemToSelect); } else if (!currentId_.isEmpty())
        {
            currentId_.clear();
        }
        updating_ = false;
    }

    void ScreenListPanel::createScreen()
    {
        Project *target = project();
        if (target == nullptr || !target->isOpen() || context_->assets == nullptr) { return; }
        const int kindIndex = newKind_->currentIndex();
        if (kindIndex < 0) { return; }
        const QString id =
                context_->assets->suggestNewId(vstg::data::DocumentType::Screen);
        QString error;
        if (!target->createContentDocument(vstg::data::DocumentType::Screen, id, &error))
        {
            if (context_->error)
            {
                (context_->error)(context_->i18n->translate("screens.new.failed", "Could not create screen"),
                                  error);
            }
            return;
        }
        auto *screen = target->content().findScreen(id.toStdString());
        if (screen != nullptr)
        {
            screen->kind = static_cast<vstg::data::ScreenKind>(kindIndex);
            vstg::data::LocalizedText title;
            title.set("en", (screenKindEnglishName(screen->kind) + QStringLiteral(" Screen"))
                      .toStdString());
            screen->title = title;
            target->saveContentDocument(vstg::data::DocumentType::Screen, id, &error);
        }
        currentId_ = id;
        refresh();
        emit screensChanged();
        emit screenActivated(id);
    }

    void ScreenListPanel::cloneCurrentScreen()
    {
        Project *target = project();
        const QString sourceId = selectedId();
        if (target == nullptr || !target->isOpen() || sourceId.isEmpty() ||
            context_->assets == nullptr) { return; }
        const vstg::data::ScreenSpec *source =
                target->content().findScreen(sourceId.toStdString());
        if (source == nullptr) { return; }
        const QString id = context_->assets->suggestNewId(vstg::data::DocumentType::Screen);
        QString error;
        if (!target->createContentDocument(vstg::data::DocumentType::Screen, id, &error))
        {
            if (context_->error)
            {
                (context_->error)(context_->i18n->translate("screens.clone.failed", "Could not clone screen"),
                                  error);
            }
            return;
        }
        vstg::data::ScreenSpec copy = *source;
        copy.id = id.toStdString();
        const QString english = QString::fromStdString(source->title.get("en"));
        copy.title.set("en", (english.isEmpty() ? sourceId : english).toStdString() +
                             std::string(" Copy"));
        target->content().screens()[id.toStdString()] = copy;
        target->saveContentDocument(vstg::data::DocumentType::Screen, id, &error);
        if (context_->assets != nullptr) { context_->assets->rebuild(); }
        currentId_ = id;
        refresh();
        emit screensChanged();
        emit screenActivated(id);
    }

    void ScreenListPanel::deleteCurrentScreen()
    {
        Project *target = project();
        const QString id = selectedId();
        if (target == nullptr || !target->isOpen() || id.isEmpty()) { return; }
        QString message =
                context_->i18n->translate("screens.delete.confirm", "Delete screen \"%1\"?").arg(id);
        const QStringList usages = context_->assets != nullptr
                                       ? context_->assets->usagesOf(vstg::data::DocumentType::Screen, id)
                                       : QStringList{};
        if (!usages.isEmpty())
        {
            message += QLatin1String("\n\n") +
                    context_->i18n->translate("screens.delete.usages", "Referenced by:") + QLatin1Char('\n') +
                    usages.join(QLatin1Char('\n'));
        }
        if (QMessageBox::question(context_->window,
                                  context_->i18n->translate("screens.delete.title", "Delete screen"), message,
                                  QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) { return; }
        QString error;
        if (!target->deleteContentDocument(vstg::data::DocumentType::Screen, id, &error))
        {
            if (context_->error)
            {
                (context_->error)(
                    context_->i18n->translate("screens.delete.failed", "Could not delete screen"), error);
            }
            return;
        }
        if (context_->documents != nullptr)
        {
            context_->documents->closeDocument(vstg::data::DocumentType::Screen, id);
        }
        currentId_.clear();
        refresh();
        emit screensChanged();
        bool selectedAny = false;
        // Select the first remaining screen so the preview keeps showing content.
        if (tree_ != nullptr)
        {
            for (int group = 0; group < tree_->topLevelItemCount() && currentId_.isEmpty(); ++group)
            {
                QTreeWidgetItem *groupItem = tree_->topLevelItem(group);
                for (int child = 0; child < groupItem->childCount(); ++child)
                {
                    const QString childId =
                            groupItem->child(child)->data(0, Qt::UserRole).toString();
                    if (!childId.isEmpty())
                    {
                        currentId_ = childId;
                        tree_->setCurrentItem(groupItem->child(child));
                        selectedAny = true;
                        break;
                    }
                }
            }
        }
        if (!selectedAny) { emit screenActivated(QString()); }
    }

    void ScreenListPanel::showContextMenu(const QPoint &position)
    {
        QTreeWidgetItem *item = tree_->itemAt(position);
        if (item == nullptr || item->data(0, Qt::UserRole).toString().isEmpty()) { return; }
        tree_->setCurrentItem(item);
        QMenu menu(this);
        QAction *clone = menu.addAction(context_->i18n->translate("screens.clone", "Clone screen"));
        QAction *remove = menu.addAction(context_->i18n->translate("screens.delete", "Delete screen"));
        connect(clone, &QAction::triggered, this, &ScreenListPanel::cloneCurrentScreen);
        connect(remove, &QAction::triggered, this, &ScreenListPanel::deleteCurrentScreen);
        menu.exec(tree_->viewport()->mapToGlobal(position));
    }

    void ScreenListPanel::retranslate()
    {
        if (newKind_ != nullptr)
        {
            const QString current = newKind_->currentText();
            newKind_->blockSignals(true);
            newKind_->clear();
            newKind_->addItems(screenKindLabels(*context_->i18n));
            newKind_->blockSignals(false);
            const int index = newKind_->findText(current);
            if (index >= 0) { newKind_->setCurrentIndex(index); }
        }
        if (addButton_ != nullptr)
        {
            addButton_->setText(context_->i18n->translate("screens.new", "Add"));
            addButton_->setToolTip(
                context_->i18n->translate("screens.new.tooltip", "Create a new screen."));
        }
        if (cloneButton_ != nullptr) { cloneButton_->setText(context_->i18n->translate("screens.clone", "Clone")); }
        if (deleteButton_ != nullptr) { deleteButton_->setText(context_->i18n->translate("screens.delete", "Delete")); }
        if (newKind_ != nullptr)
        {
            newKind_->setToolTip(context_->i18n->translate(
                "screens.new.kind.tooltip", "Kind of the screen created by the Add button."));
        }
        refresh();
    }

    // =============================================================================
    // ScreenPropertiesPanel
    // =============================================================================

    ScreenPropertiesPanel::ScreenPropertiesPanel(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(&context)
    {
        setObjectName(QStringLiteral("screenPropertiesPanel"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        grid_ = new PropertyGrid(this);
        layout->addWidget(grid_);
        rebuild();
    }

    ScreenPropertiesPanel::~ScreenPropertiesPanel() = default;

    void ScreenPropertiesPanel::setProject(Project *project)
    {
        project_ = project;
        if (project_ == nullptr || !project_->isOpen()) { screenId_.clear(); }
        rebuild();
    }

    void ScreenPropertiesPanel::setScreen(const QString &id)
    {
        screenId_ = id;
        rebuild();
    }

    void ScreenPropertiesPanel::refresh() { rebuild(); }

    void ScreenPropertiesPanel::retranslate() { rebuild(); }

    vstg::data::ScreenSpec *ScreenPropertiesPanel::screen() const
    {
        if (project_ == nullptr || !project_->isOpen() || screenId_.isEmpty()) { return nullptr; }
        return project_->content().findScreen(screenId_.toStdString());
    }

    void ScreenPropertiesPanel::rebuild()
    {
        if (grid_ == nullptr) { return; }
        grid_->clear();
        LanguageManager &i18n = *context_->i18n;
        vstg::data::ScreenSpec *doc = screen();
        if (doc == nullptr)
        {
            grid_->addLabelRow(i18n.translate("screens.noSelection.title", "Screen"),
                               i18n.translate("screens.noSelection", "Select a screen in the list above."));
            grid_->addStretch();
            return;
        }

        grid_->addSection(i18n.translate("screens.section.screen", "Screen"));
        grid_->addLabelRow(i18n.translate("screens.id", "Id"),
                           QString::fromStdString(doc->id));

        auto *titleEditor =
                new LocalizedTextEditor(i18n, LocalizedTextEditor::Mode::SingleLine, grid_);
        titleEditor->setValue(doc->title);
        connect(titleEditor, &LocalizedTextEditor::edited, this, [this, titleEditor]()
        {
            auto *target = screen();
            if (target == nullptr) { return; }
            target->title = titleEditor->value();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("screens.title", "Title"), titleEditor);

        grid_->addComboBox(i18n.translate("screens.kind", "Kind"), screenKindLabels(i18n),
                           static_cast<int>(doc->kind), [this](int index)
                           {
                               auto *target = screen();
                               if (target == nullptr) { return; }
                               target->kind = static_cast<vstg::data::ScreenKind>(index);
                               emit edited();
                               emit kindChanged();
                           });

        QComboBox *background = makeReferenceCombo(
            grid_, backgroundEntries(*project_, i18n.locale()),
            QString::fromStdString(doc->background), i18n.translate("screens.none", "(none)"));
        connect(background, &QComboBox::currentIndexChanged, this, [this, background](int)
        {
            auto *target = screen();
            if (target == nullptr) { return; }
            target->background = referenceComboId(background).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("screens.background", "Background"), background);

        QComboBox *music = makeReferenceCombo(
            grid_,
            audioEntries(*project_, i18n.locale(), {vstg::data::AudioCategory::Music}, true),
            QString::fromStdString(doc->music), i18n.translate("screens.none", "(none)"));
        connect(music, &QComboBox::currentIndexChanged, this, [this, music](int)
        {
            auto *target = screen();
            if (target == nullptr) { return; }
            target->music = referenceComboId(music).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("screens.music", "Music"), music);

        QComboBox *ambience = makeReferenceCombo(
            grid_,
            audioEntries(*project_, i18n.locale(), {vstg::data::AudioCategory::Ambience}, true),
            QString::fromStdString(doc->ambience), i18n.translate("screens.none", "(none)"));
        connect(ambience, &QComboBox::currentIndexChanged, this, [this, ambience](int)
        {
            auto *target = screen();
            if (target == nullptr) { return; }
            target->ambience = referenceComboId(ambience).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("screens.ambience", "Ambience"), ambience);

        grid_->addSection(i18n.translate("screens.section.flow", "Flow (splash / transitions)"));
        grid_->addSpinBox(i18n.translate("screens.autoAdvance", "Auto advance"), doc->autoAdvanceTicks, 0,
                          36000, [this](int value)
                          {
                              auto *target = screen();
                              if (target == nullptr) { return; }
                              target->autoAdvanceTicks = value;
                              emit edited();
                          },
                          i18n.translate("screens.unit.ticks", " ticks"));

        QComboBox *nextScreen = makeReferenceCombo(
            grid_, screenEntries(*project_, i18n.locale()),
            QString::fromStdString(doc->nextScreen), i18n.translate("screens.none", "(none)"));
        connect(nextScreen, &QComboBox::currentIndexChanged, this, [this, nextScreen](int)
        {
            auto *target = screen();
            if (target == nullptr) { return; }
            target->nextScreen = referenceComboId(nextScreen).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("screens.nextScreen", "Next screen"), nextScreen);

        grid_->addLineEdit(i18n.translate("screens.skipAction", "Skip action"),
                           QString::fromStdString(doc->skipAction), [this](const QString &value)
                           {
                               auto *target = screen();
                               if (target == nullptr) { return; }
                               target->skipAction = value.toStdString();
                               emit edited();
                           });

        grid_->addDoubleSpinBox(i18n.translate("screens.fadeIn", "Fade in"), doc->fadeInTicks, 0.0, 6000.0, 1,
                                [this](double value)
                                {
                                    auto *target = screen();
                                    if (target == nullptr) { return; }
                                    target->fadeInTicks = static_cast<float>(value);
                                    emit edited();
                                },
                                i18n.translate("screens.unit.ticks", " ticks"));
        grid_->addDoubleSpinBox(i18n.translate("screens.fadeOut", "Fade out"), doc->fadeOutTicks, 0.0, 6000.0,
                                1,
                                [this](double value)
                                {
                                    auto *target = screen();
                                    if (target == nullptr) { return; }
                                    target->fadeOutTicks = static_cast<float>(value);
                                    emit edited();
                                },
                                i18n.translate("screens.unit.ticks", " ticks"));
        grid_->addCheckBox(i18n.translate("screens.drawGameWorld", "Draw game world behind UI"),
                           doc->drawGameWorld, [this](bool value)
                           {
                               auto *target = screen();
                               if (target == nullptr) { return; }
                               target->drawGameWorld = value;
                               emit edited();
                           });

        if (context_->assets != nullptr)
        {
            const QStringList usages =
                    context_->assets->usagesOf(vstg::data::DocumentType::Screen, screenId_);
            grid_->addSection(i18n.translate("screens.section.usage", "Usage"));
            grid_->addLabelRow(
                i18n.translate("screens.referencedBy", "Referenced by"),
                usages.isEmpty()
                    ? i18n.translate("screens.notReferenced", "Not referenced")
                    : usages.join(QStringLiteral(", ")));
        }
        grid_->addStretch();
    }
} // namespace vstg::designer

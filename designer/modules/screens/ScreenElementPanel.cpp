#include "modules/screens/ScreenElementPanel.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <set>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/screens/NarrativeWidgets.hpp"
#include "modules/screens/ScreensInspector.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        constexpr std::array<const char *, 6> kElementKindEnglish{
            "Label", "Button", "Image",
            "Bar", "Panel", "Spacer"
        };

        QString elementKindLabel(LanguageManager &i18n, vstg::data::UiElementKind kind)
        {
            const auto index = static_cast<std::size_t>(kind);
            if (index >= kElementKindEnglish.size()) { return humanizeId(QStringLiteral("element")); }
            const QString name = QString::fromStdString(
                std::string(vstg::data::toString(kind)));
            return i18n.translate("screens.element.kind." + name,
                                  QString::fromLatin1(kElementKindEnglish[index]));
        }

        QString elementDisplayName(const vstg::data::UiElement &element, const QString &locale)
        {
            if (!element.name.empty()) { return QString::fromStdString(element.name); }
            if (!element.id.empty()) { return QString::fromStdString(element.id); }
            const QString text = localizedText(element.text, locale);
            return text.isEmpty() ? QStringLiteral("(element)") : text;
        }

        QString shortText(const QString &text, int limit = 24)
        {
            QString single = text;
            single.replace(QLatin1Char('\n'), QLatin1Char(' '));
            single = single.simplified();
            if (single.size() > limit) { single = single.left(limit - 1) + QChar(0x2026); }
            return single;
        }
    } // namespace

    ScreenElementPanel::ScreenElementPanel(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(&context)
    {
        setObjectName(QStringLiteral("screenElementPanel"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(4);

        header_ = new QLabel(this);
        header_->setObjectName(QStringLiteral("elementHeader"));
        layout->addWidget(header_);

        list_ = new QListWidget(this);
        list_->setObjectName(QStringLiteral("elementList"));
        list_->setSelectionMode(QAbstractItemView::SingleSelection);
        list_->setMinimumHeight(110);
        list_->setMaximumHeight(200);
        layout->addWidget(list_);

        auto *buttonRow = new QHBoxLayout();
        buttonRow->setSpacing(2);
        addButton_ = new QPushButton(this);
        duplicateButton_ = new QPushButton(this);
        deleteButton_ = new QPushButton(this);
        upButton_ = new QPushButton(this);
        downButton_ = new QPushButton(this);
        buttonRow->addWidget(addButton_);
        buttonRow->addWidget(duplicateButton_);
        buttonRow->addWidget(deleteButton_);
        buttonRow->addStretch(1);
        buttonRow->addWidget(upButton_);
        buttonRow->addWidget(downButton_);
        layout->addLayout(buttonRow);

        auto *alignRow = new QHBoxLayout();
        alignRow->setSpacing(2);
        centerHButton_ = new QPushButton(this);
        centerVButton_ = new QPushButton(this);
        alignRow->addWidget(centerHButton_);
        alignRow->addWidget(centerVButton_);
        alignRow->addStretch(1);
        layout->addLayout(alignRow);

        grid_ = new PropertyGrid(this);
        layout->addWidget(grid_, 1);

        connect(addButton_, &QPushButton::clicked, this, &ScreenElementPanel::addElement);
        connect(duplicateButton_, &QPushButton::clicked, this,
                &ScreenElementPanel::duplicateSelected);
        connect(deleteButton_, &QPushButton::clicked, this, &ScreenElementPanel::deleteSelected);
        connect(upButton_, &QPushButton::clicked, this, &ScreenElementPanel::moveSelectedUp);
        connect(downButton_, &QPushButton::clicked, this, &ScreenElementPanel::moveSelectedDown);
        connect(centerHButton_, &QPushButton::clicked, this,
                &ScreenElementPanel::centerSelectedHorizontally);
        connect(centerVButton_, &QPushButton::clicked, this,
                &ScreenElementPanel::centerSelectedVertically);
        connect(list_, &QListWidget::currentRowChanged, this, [this](int row)
        {
            if (updating_) { return; }
            selected_ = row;
            rebuildGrid();
            updateActionsEnabled();
            emit elementSelected(selected_);
        });

        retranslate();
        refresh();
    }

    ScreenElementPanel::~ScreenElementPanel() = default;

    void ScreenElementPanel::setProject(Project *project)
    {
        project_ = project;
        if (project_ == nullptr || !project_->isOpen())
        {
            screenId_.clear();
            selected_ = -1;
        }
        refresh();
    }

    void ScreenElementPanel::setScreen(const QString &screenId)
    {
        screenId_ = screenId;
        selected_ = -1;
        refresh();
        vstg::data::ScreenSpec *doc = screen();
        if (doc != nullptr && !doc->elements.empty())
        {
            selectElement(0);
            emit elementSelected(0);
        } else { emit elementSelected(-1); }
    }

    void ScreenElementPanel::setLogicalSize(const QSize &size)
    {
        if (size.isValid() && size.width() > 0 && size.height() > 0) { logical_ = size; }
    }

    void ScreenElementPanel::refresh()
    {
        vstg::data::ScreenSpec *doc = screen();
        if (doc == nullptr) { selected_ = -1; } else
        {
            selected_ = std::min(selected_, static_cast<int>(doc->elements.size()) - 1);
        }
        rebuildList();
        rebuildGrid();
        updateActionsEnabled();
    }

    void ScreenElementPanel::retranslate()
    {
        if (header_ != nullptr)
        {
            header_->setText(context_->i18n->translate("screens.elements.header", "UI elements"));
        }
        if (addButton_ != nullptr)
        {
            addButton_->setText(QStringLiteral("+"));
            addButton_->setToolTip(
                context_->i18n->translate("screens.elements.add", "Add element"));
        }
        if (duplicateButton_ != nullptr)
        {
            duplicateButton_->setText(context_->i18n->translate("screens.elements.duplicate", "Dup"));
            duplicateButton_->setToolTip(
                context_->i18n->translate("screens.elements.duplicate.tooltip", "Duplicate element"));
        }
        if (deleteButton_ != nullptr)
        {
            deleteButton_->setText(QStringLiteral("−"));
            deleteButton_->setToolTip(
                context_->i18n->translate("screens.elements.delete", "Delete element"));
        }
        if (upButton_ != nullptr)
        {
            upButton_->setText(QStringLiteral("↑"));
            upButton_->setToolTip(context_->i18n->translate("screens.elements.up", "Move up"));
        }
        if (downButton_ != nullptr)
        {
            downButton_->setText(QStringLiteral("↓"));
            downButton_->setToolTip(context_->i18n->translate("screens.elements.down", "Move down"));
        }
        if (centerHButton_ != nullptr)
        {
            centerHButton_->setText(
                context_->i18n->translate("screens.elements.centerH", "Center H"));
        }
        if (centerVButton_ != nullptr)
        {
            centerVButton_->setText(
                context_->i18n->translate("screens.elements.centerV", "Center V"));
        }
        refresh();
    }

    vstg::data::ScreenSpec *ScreenElementPanel::screen() const
    {
        if (project_ == nullptr || !project_->isOpen() || screenId_.isEmpty()) { return nullptr; }
        return project_->content().findScreen(screenId_.toStdString());
    }

    vstg::data::UiElement *ScreenElementPanel::currentElement() const
    {
        vstg::data::ScreenSpec *doc = screen();
        if (doc == nullptr || selected_ < 0 ||
            selected_ >= static_cast<int>(doc->elements.size())) { return nullptr; }
        return &doc->elements[static_cast<std::size_t>(selected_)];
    }

    void ScreenElementPanel::focusInspector()
    {
        raiseDockFor(this);
        if (currentElement() != nullptr) { grid_->setFocus(Qt::OtherFocusReason); } else
        {
            list_->setFocus(Qt::OtherFocusReason);
        }
    }

    void ScreenElementPanel::selectElement(int index)
    {
        vstg::data::ScreenSpec *doc = screen();
        if (doc == nullptr) { selected_ = -1; } else
        {
            selected_ = std::clamp(index, -1, static_cast<int>(doc->elements.size()) - 1);
        }
        updating_ = true;
        list_->setCurrentRow(selected_);
        updating_ = false;
        rebuildGrid();
        updateActionsEnabled();
    }

    void ScreenElementPanel::rebuildList()
    {
        if (list_ == nullptr) { return; }
        updating_ = true;
        list_->clear();
        vstg::data::ScreenSpec *doc = screen();
        if (doc != nullptr)
        {
            const QString locale = context_->i18n->locale();
            for (const vstg::data::UiElement &element: doc->elements)
            {
                const QString text = localizedText(element.text, locale);
                QString label = QStringLiteral("%1 · %2")
                        .arg(elementDisplayName(element, locale),
                             elementKindLabel(*context_->i18n, element.kind));
                if (!text.isEmpty()) { label += QStringLiteral("  \"%1\"").arg(shortText(text)); }
                if (element.zOrder != 0) { label += QStringLiteral("  z=%1").arg(element.zOrder); }
                list_->addItem(label);
            }
        }
        if (selected_ >= 0 && selected_ < list_->count()) { list_->setCurrentRow(selected_); }
        updating_ = false;
    }

    void ScreenElementPanel::updateCurrentItemText()
    {
        if (list_ == nullptr || selected_ < 0 || selected_ >= list_->count()) { return; }
        vstg::data::UiElement *element = currentElement();
        if (element == nullptr) { return; }
        const QString locale = context_->i18n->locale();
        const QString text = localizedText(element->text, locale);
        QString label = QStringLiteral("%1 · %2")
                .arg(elementDisplayName(*element, locale),
                     elementKindLabel(*context_->i18n, element->kind));
        if (!text.isEmpty()) { label += QStringLiteral("  \"%1\"").arg(shortText(text)); }
        if (element->zOrder != 0) { label += QStringLiteral("  z=%1").arg(element->zOrder); }
        const QSignalBlocker blocker(list_);
        list_->item(selected_)->setText(label);
    }

    void ScreenElementPanel::updateActionsEnabled()
    {
        const bool hasSelection = currentElement() != nullptr;
        duplicateButton_->setEnabled(hasSelection);
        deleteButton_->setEnabled(hasSelection);
        upButton_->setEnabled(hasSelection && selected_ > 0);
        downButton_->setEnabled(hasSelection && screen() != nullptr &&
                                selected_ + 1 < static_cast<int>(screen()->elements.size()));
        centerHButton_->setEnabled(hasSelection);
        centerVButton_->setEnabled(hasSelection);
        addButton_->setEnabled(screen() != nullptr);
    }

    void ScreenElementPanel::mutateElement(

    const std::function<void(vstg::data::UiElement &)> &mutate
    )
 {
    vstg::data::UiElement* element = currentElement();
    if (element == nullptr) {
        return;
    }
    mutate(*element);
    updateCurrentItemText();
    emit edited();
}

    void ScreenElementPanel::finishStructuralChange()
    {
        rebuildList();
        rebuildGrid();
        updateActionsEnabled();
        emit structureChanged();
    }

    QString ScreenElementPanel::uniqueElementId() const
    {
        vstg::data::ScreenSpec *doc = screen();
        std::set<std::string> ids;
        if (doc != nullptr) { for (const vstg::data::UiElement &element: doc->elements) { ids.insert(element.id); } }
        for (int index = 1; index < 1000; ++index)
        {
            const QString candidate = QStringLiteral("element_%1").arg(index, 2, 10, QLatin1Char('0'));
            if (ids.count(candidate.toStdString()) == 0) { return candidate; }
        }
        return QStringLiteral("element");
    }

    void ScreenElementPanel::addElement()
    {
        vstg::data::ScreenSpec *doc = screen();
        if (doc == nullptr) { return; }
        vstg::data::UiElement element;
        element.id = uniqueElementId().toStdString();
        element.kind = vstg::data::UiElementKind::Button;
        element.name = element.id;
        element.text.set("en", std::string("Button"));
        element.rect = vstg::Rect{
            static_cast<float>(logical_.width()) * 0.5f - 100.0f,
            static_cast<float>(logical_.height()) * 0.5f - 24.0f, 200.0f,
            48.0f
        };
        element.color = vstg::Color{0.2f, 0.16f, 0.3f, 0.9f};
        element.textColor = vstg::Color::White;
        int maxZ = 0;
        for (const vstg::data::UiElement &existing: doc->elements) { maxZ = std::max(maxZ, existing.zOrder); }
        element.zOrder = maxZ + 10;
        doc->elements.push_back(element);
        selected_ = static_cast<int>(doc->elements.size()) - 1;
        finishStructuralChange();
        emit elementSelected(selected_);
    }

    void ScreenElementPanel::duplicateSelected()
    {
        vstg::data::ScreenSpec *doc = screen();
        vstg::data::UiElement *source = currentElement();
        if (doc == nullptr || source == nullptr) { return; }
        vstg::data::UiElement copy = *source;
        copy.id = uniqueElementId().toStdString();
        copy.name = copy.id;
        copy.rect.x += 16.0f;
        copy.rect.y += 16.0f;
        copy.zOrder += 1;
        const int insertAt = selected_ + 1;
        doc->elements.insert(doc->elements.begin() + insertAt, copy);
        selected_ = insertAt;
        finishStructuralChange();
        emit elementSelected(selected_);
    }

    void ScreenElementPanel::deleteSelected()
    {
        vstg::data::ScreenSpec *doc = screen();
        if (doc == nullptr || selected_ < 0 ||
            selected_ >= static_cast<int>(doc->elements.size())) { return; }
        doc->elements.erase(doc->elements.begin() + selected_);
        selected_ = std::min(selected_, static_cast<int>(doc->elements.size()) - 1);
        finishStructuralChange();
        emit elementSelected(selected_);
    }

    void ScreenElementPanel::moveSelectedUp()
    {
        vstg::data::ScreenSpec *doc = screen();
        if (doc == nullptr || selected_ <= 0 ||
            selected_ >= static_cast<int>(doc->elements.size())) { return; }
        std::swap(doc->elements[static_cast<std::size_t>(selected_)],
                  doc->elements[static_cast<std::size_t>(selected_ - 1)]);
        std::swap(doc->elements[static_cast<std::size_t>(selected_)].zOrder,
                  doc->elements[static_cast<std::size_t>(selected_ - 1)].zOrder);
        --selected_;
        finishStructuralChange();
        emit elementSelected(selected_);
    }

    void ScreenElementPanel::moveSelectedDown()
    {
        vstg::data::ScreenSpec *doc = screen();
        if (doc == nullptr || selected_ < 0 ||
            selected_ + 1 >= static_cast<int>(doc->elements.size())) { return; }
        std::swap(doc->elements[static_cast<std::size_t>(selected_)],
                  doc->elements[static_cast<std::size_t>(selected_ + 1)]);
        std::swap(doc->elements[static_cast<std::size_t>(selected_)].zOrder,
                  doc->elements[static_cast<std::size_t>(selected_ + 1)].zOrder);
        ++selected_;
        finishStructuralChange();
        emit elementSelected(selected_);
    }

    void ScreenElementPanel::centerSelectedHorizontally()
    {
        mutateElement([this](vstg::data::UiElement &element)
        {
            element.rect.x = (static_cast<float>(logical_.width()) - element.rect.w) * 0.5f;
        });
    }

    void ScreenElementPanel::centerSelectedVertically()
    {
        mutateElement([this](vstg::data::UiElement &element)
        {
            element.rect.y = (static_cast<float>(logical_.height()) - element.rect.h) * 0.5f;
        });
    }

    void ScreenElementPanel::rebuildGrid()
    {
        if (grid_ == nullptr) { return; }
        grid_->clear();
        barValueEdit_ = nullptr;
        barColorEdit_ = nullptr;
        LanguageManager &i18n = *context_->i18n;
        vstg::data::UiElement *element = currentElement();
        if (element == nullptr)
        {
            grid_->addLabelRow(i18n.translate("screens.elements.header", "UI elements"),
                               i18n.translate("screens.elements.none", "No element selected."));
            grid_->addStretch();
            return;
        }

        grid_->addSection(i18n.translate("screens.element.section.element", "Element"));
        grid_->addLabelRow(i18n.translate("screens.element.id", "Id"),
                           QString::fromStdString(element->id));
        grid_->addLineEdit(i18n.translate("screens.element.name", "Name"),
                           QString::fromStdString(element->name), [this](const QString &value)
                           {
                               mutateElement([&value](vstg::data::UiElement &target)
                               {
                                   target.name = value.toStdString();
                               });
                           });
        grid_->addComboBox(i18n.translate("screens.element.kind", "Kind"),
                           uiElementKindLabels(i18n), static_cast<int>(element->kind),
                           [this](int index)
                           {
                               mutateElement([index](vstg::data::UiElement &target)
                               {
                                   target.kind = static_cast<vstg::data::UiElementKind>(index);
                               });
                               updateActionsEnabled();
                           });

        auto *textEditor =
                new LocalizedTextEditor(i18n, LocalizedTextEditor::Mode::Compact, grid_);
        textEditor->setValue(element->text);
        connect(textEditor, &LocalizedTextEditor::edited, this, [this, textEditor]()
        {
            mutateElement([textEditor](vstg::data::UiElement &target) { target.text = textEditor->value(); });
        });
        grid_->addWidgetRow(i18n.translate("screens.element.text", "Text"), textEditor);

        const bool hasProject = project_ != nullptr && project_->isOpen();
        QComboBox *texture = makeReferenceCombo(
            grid_,
            context_->assets != nullptr ? textureEntries(*context_->assets) : QList<RefEntry>{},
            QString::fromStdString(element->texture), i18n.translate("screens.none", "(none)"));
        texture->setEditable(true);
        // Editable so ids not yet indexed by the asset browser can be authored.
        const auto textureValue = [texture]()
        {
            const int index = texture->currentIndex();
            const QString text = texture->currentText();
            if (index >= 0 && texture->itemText(index) == text) { return texture->itemData(index).toString(); }
            return text;
        };
        connect(texture, &QComboBox::currentIndexChanged, this, [this, textureValue](int)
        {
            mutateElement([textureValue](vstg::data::UiElement &target)
            {
                target.texture = textureValue().toStdString();
            });
        });
        connect(texture, &QComboBox::editTextChanged, this, [this, textureValue](const QString &)
        {
            mutateElement([textureValue](vstg::data::UiElement &target)
            {
                target.texture = textureValue().toStdString();
            });
        });
        grid_->addWidgetRow(i18n.translate("screens.element.texture", "Texture"), texture);

        grid_->addVector2(i18n.translate("screens.element.position", "Position"),
                          QPointF(static_cast<double>(element->rect.x),
                                  static_cast<double>(element->rect.y)),
                          -8192.0, 8192.0, [this](const QPointF &point)
                          {
                              mutateElement([&point](vstg::data::UiElement &target)
                              {
                                  target.rect.x = static_cast<float>(point.x());
                                  target.rect.y = static_cast<float>(point.y());
                              });
                          });
        grid_->addVector2(i18n.translate("screens.element.size", "Size"),
                          QPointF(static_cast<double>(element->rect.w),
                                  static_cast<double>(element->rect.h)),
                          0.0, 8192.0, [this](const QPointF &point)
                          {
                              mutateElement([&point](vstg::data::UiElement &target)
                              {
                                  target.rect.w = static_cast<float>(point.x());
                                  target.rect.h = static_cast<float>(point.y());
                              });
                          });
        grid_->addDoubleSpinBox(i18n.translate("screens.element.rotation", "Rotation"),
                                static_cast<double>(element->rotation), -360.0, 360.0, 2,
                                [this](double value)
                                {
                                    mutateElement([value](vstg::data::UiElement &target)
                                    {
                                        target.rotation = static_cast<float>(value);
                                    });
                                },
                                QStringLiteral("°"));
        grid_->addSpinBox(i18n.translate("screens.element.zOrder", "Z order"), element->zOrder, -10000,
                          10000, [this](int value)
                          {
                              mutateElement([value](vstg::data::UiElement &target) { target.zOrder = value; });
                          });
        grid_->addCheckBox(i18n.translate("screens.element.visible", "Visible"), element->visible,
                           [this](bool value)
                           {
                               mutateElement([value](vstg::data::UiElement &target) { target.visible = value; });
                           });

        grid_->addSection(i18n.translate("screens.element.section.style", "Style"));
        grid_->addColor(i18n.translate("screens.element.tint", "Tint"), toQColor(element->color),
                        [this](const QColor &color)
                        {
                            mutateElement([&color](vstg::data::UiElement &target)
                            {
                                target.color = fromQColor(color);
                            });
                        });
        grid_->addColor(i18n.translate("screens.element.textColor", "Text colour"),
                        toQColor(element->textColor), [this](const QColor &color)
                        {
                            mutateElement([&color](vstg::data::UiElement &target)
                            {
                                target.textColor = fromQColor(color);
                            });
                        });
        QComboBox *font = makeReferenceCombo(
            grid_, hasProject ? fontEntries(*project_, i18n.locale()) : QList<RefEntry>{},
            QString::fromStdString(element->fontId), i18n.translate("screens.fontDefault", "(default font)"));
        connect(font, &QComboBox::currentIndexChanged, this, [this, font](int)
        {
            mutateElement([font](vstg::data::UiElement &target)
            {
                target.fontId = referenceComboId(font).toStdString();
            });
        });
        grid_->addWidgetRow(i18n.translate("screens.element.font", "Font"), font);
        grid_->addDoubleSpinBox(i18n.translate("screens.element.fontSize", "Font size"),
                                static_cast<double>(element->fontSize), 1.0, 512.0, 1,
                                [this](double value)
                                {
                                    mutateElement([value](vstg::data::UiElement &target)
                                    {
                                        target.fontSize = static_cast<float>(value);
                                    });
                                },
                                QStringLiteral(" px"));

        grid_->addSection(i18n.translate("screens.element.section.behaviour", "Behaviour"));
        grid_->addComboBox(i18n.translate("screens.element.action", "Action"), uiActionLabels(i18n),
                           static_cast<int>(element->action), [this](int index)
                           {
                               mutateElement([index](vstg::data::UiElement &target)
                               {
                                   target.action = static_cast<vstg::data::UiAction>(index);
                               });
                               rebuildGrid();
                           });

        const auto action = element->action;
        if (action == vstg::data::UiAction::GotoScreen)
        {
            QComboBox *target = makeReferenceCombo(
                grid_, hasProject ? screenEntries(*project_, i18n.locale()) : QList<RefEntry>{},
                QString::fromStdString(element->actionTarget), i18n.translate("screens.none", "(none)"));
            connect(target, &QComboBox::currentIndexChanged, this, [this, target](int)
            {
                mutateElement([target](vstg::data::UiElement &targetElement)
                {
                    targetElement.actionTarget = referenceComboId(target).toStdString();
                });
            });
            grid_->addWidgetRow(i18n.translate("screens.element.actionTarget", "Target screen"), target);
        } else if (action == vstg::data::UiAction::ShowStory)
        {
            QComboBox *target = makeReferenceCombo(
                grid_, hasProject ? storyEntries(*project_, i18n.locale()) : QList<RefEntry>{},
                QString::fromStdString(element->actionTarget), i18n.translate("screens.none", "(none)"));
            connect(target, &QComboBox::currentIndexChanged, this, [this, target](int)
            {
                mutateElement([target](vstg::data::UiElement &targetElement)
                {
                    targetElement.actionTarget = referenceComboId(target).toStdString();
                });
            });
            grid_->addWidgetRow(i18n.translate("screens.element.actionTarget", "Target story"), target);
        } else
        {
            grid_->addLineEdit(i18n.translate("screens.element.actionTarget", "Action target"),
                               QString::fromStdString(element->actionTarget),
                               [this](const QString &value)
                               {
                                   mutateElement([&value](vstg::data::UiElement &target)
                                   {
                                       target.actionTarget = value.toStdString();
                                   });
                               });
        }
        grid_->addLineEdit(i18n.translate("screens.element.visibleFlag", "Visible when flag"),
                           QString::fromStdString(element->visibleFlag),
                           [this](const QString &value)
                           {
                               mutateElement([&value](vstg::data::UiElement &target)
                               {
                                   target.visibleFlag = value.toStdString();
                               });
                           });

        grid_->addSection(i18n.translate("screens.element.section.bar", "Bar (Bar elements)"));
        barValueEdit_ = grid_->addDoubleSpinBox(
            i18n.translate("screens.element.barValue", "Value"), static_cast<double>(element->value), 0.0,
            1.0, 3,
            [this](double value)
            {
                mutateElement([value](vstg::data::UiElement &target) { target.value = static_cast<float>(value); });
            });
        barColorEdit_ = grid_->addColor(i18n.translate("screens.element.barColor", "Bar colour"),
                                        toQColor(element->barColor),
                                        [this](const QColor &color)
                                        {
                                            mutateElement([&color](vstg::data::UiElement &target)
                                            {
                                                target.barColor = fromQColor(color);
                                            });
                                        });
        const bool bar = element->kind == vstg::data::UiElementKind::Bar;
        grid_->setRowEnabled(barValueEdit_, bar);
        grid_->setRowEnabled(barColorEdit_, bar);
        grid_->addStretch();
    }
} // namespace vstg::designer

#include "modules/character/PortraitEditor.hpp"

#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QFont>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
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
        QString frameLabel(int index, const vstg::data::PortraitFrame &frame, const QString &emptyText)
        {
            QString texture = QString::fromStdString(frame.texture);
            if (texture.isEmpty()) { texture = emptyText; }
            return QStringLiteral("%1  ·  %2  ·  %3 ticks")
                    .arg(index)
                    .arg(texture)
                    .arg(frame.durationTicks);
        }
    } // namespace

    PortraitEditor::PortraitEditor(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(&context)
    {
        setObjectName(QStringLiteral("portraitEditor"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(4);

        portraitList_ = new QListWidget(this);
        portraitList_->setObjectName(QStringLiteral("portraitList"));
        portraitList_->setMinimumHeight(80);
        portraitList_->setMaximumHeight(140);
        layout->addWidget(portraitList_);

        auto *portraitButtons = new QHBoxLayout();
        portraitButtons->setSpacing(2);
        addPortraitButton_ = new QPushButton(QStringLiteral("+"), this);
        removePortraitButton_ = new QPushButton(QStringLiteral("-"), this);
        addPortraitButton_->setObjectName(QStringLiteral("addPortraitButton"));
        removePortraitButton_->setObjectName(QStringLiteral("removePortraitButton"));
        for (QPushButton *button: {addPortraitButton_, removePortraitButton_})
        {
            button->setFixedSize(30, 24);
            button->setAutoDefault(false);
            QFont symbolFont = button->font();
            symbolFont.setPixelSize(15);
            symbolFont.setBold(true);
            button->setFont(symbolFont);
        }
        portraitButtons->addWidget(addPortraitButton_);
        portraitButtons->addWidget(removePortraitButton_);
        portraitButtons->addStretch(1);
        layout->addLayout(portraitButtons);

        grid_ = new PropertyGrid(this);
        layout->addWidget(grid_, 1);

        framesGroup_ = new QGroupBox(this);
        framesGroup_->setObjectName(QStringLiteral("portraitFramesGroup"));
        auto *framesLayout = new QVBoxLayout(framesGroup_);
        framesLayout->setContentsMargins(6, 6, 6, 6);
        framesLayout->setSpacing(3);

        frameList_ = new QListWidget(framesGroup_);
        frameList_->setObjectName(QStringLiteral("portraitFrameList"));
        frameList_->setMinimumHeight(64);
        frameList_->setMaximumHeight(110);
        framesLayout->addWidget(frameList_);

        auto *frameButtons = new QHBoxLayout();
        frameButtons->setSpacing(2);
        addFrameButton_ = new QPushButton(framesGroup_);
        removeFrameButton_ = new QPushButton(framesGroup_);
        upButton_ = new QPushButton(framesGroup_);
        downButton_ = new QPushButton(framesGroup_);
        frameButtons->addWidget(addFrameButton_);
        frameButtons->addStretch(1);
        frameButtons->addWidget(removeFrameButton_);
        frameButtons->addWidget(upButton_);
        frameButtons->addWidget(downButton_);
        framesLayout->addLayout(frameButtons);

        auto *textureRow = new QHBoxLayout();
        textureRow->setSpacing(4);
        auto *textureLabel = new QLabel(framesGroup_);
        textureLabel->setObjectName(QStringLiteral("frameTextureLabel"));
        frameTexture_ = new QComboBox(framesGroup_);
        frameTexture_->setObjectName(QStringLiteral("frameTextureCombo"));
        frameTexture_->setEditable(true);
        frameTexture_->setMinimumContentsLength(10);
        textureRow->addWidget(textureLabel);
        textureRow->addWidget(frameTexture_, 1);
        framesLayout->addLayout(textureRow);

        auto *durationRow = new QHBoxLayout();
        durationRow->setSpacing(4);
        auto *durationLabel = new QLabel(framesGroup_);
        durationLabel->setObjectName(QStringLiteral("frameDurationLabel"));
        frameDuration_ = new QSpinBox(framesGroup_);
        frameDuration_->setObjectName(QStringLiteral("frameDurationSpin"));
        frameDuration_->setRange(1, 36000);
        frameDuration_->setValue(6);
        durationRow->addWidget(durationLabel);
        durationRow->addWidget(frameDuration_);
        durationRow->addStretch(1);
        framesLayout->addLayout(durationRow);
        layout->addWidget(framesGroup_);

        connect(portraitList_, &QListWidget::currentRowChanged, this, [this](int row)
        {
            if (updating_) { return; }
            portraitIndex_ = row;
            frameIndex_ = -1;
            rebuildGrid();
            rebuildFrames();
            updateButtons();
            if (expression() != nullptr) { emit portraitSelected(row); }
        });
        connect(addPortraitButton_, &QPushButton::clicked, this, &PortraitEditor::addPortrait);
        connect(removePortraitButton_, &QPushButton::clicked, this, &PortraitEditor::removePortrait);
        connect(addFrameButton_, &QPushButton::clicked, this, &PortraitEditor::addFrame);
        connect(removeFrameButton_, &QPushButton::clicked, this, &PortraitEditor::removeFrame);
        connect(upButton_, &QPushButton::clicked, this, &PortraitEditor::moveFrameUp);
        connect(downButton_, &QPushButton::clicked, this, &PortraitEditor::moveFrameDown);

        connect(frameList_, &QListWidget::currentRowChanged, this, [this](int row)
        {
            if (updating_) { return; }
            frameIndex_ = row;
            updateFrameEditor();
            updateButtons();
        });
        const auto applyFrameTexture = [this](const QString &texture)
        {
            if (updating_) { return; }
            vstg::data::PortraitFrame *current = frame();
            if (current == nullptr) { return; }
            current->texture = texture.toStdString();
            if (frameList_ != nullptr && frameIndex_ >= 0 && frameIndex_ < frameList_->count())
            {
                const QSignalBlocker blocker(frameList_);
                frameList_->item(frameIndex_)
                        ->setText(frameLabel(frameIndex_, *current,
                                             context_->i18n->translate("character.frame.noTexture",
                                                                       "(no texture)")));
            }
            emit edited();
        };
        connect(frameTexture_, &QComboBox::currentIndexChanged, this, [applyFrameTexture, this](int)
        {
            applyFrameTexture(textureComboValue(frameTexture_));
        });
        connect(frameTexture_, &QComboBox::editTextChanged, this,
                [applyFrameTexture](const QString &text) { applyFrameTexture(text); });

        connect(frameDuration_, &QSpinBox::valueChanged, this, [this](int value)
        {
            if (updating_) { return; }
            vstg::data::PortraitFrame *current = frame();
            if (current == nullptr) { return; }
            current->durationTicks = value;
            if (frameList_ != nullptr && frameIndex_ >= 0 && frameIndex_ < frameList_->count())
            {
                const QSignalBlocker blocker(frameList_);
                frameList_->item(frameIndex_)
                        ->setText(frameLabel(frameIndex_, *current,
                                             context_->i18n->translate("character.frame.noTexture", "(no texture)")));
            }
            emit edited();
        });

        retranslate();
        refresh();
    }

    PortraitEditor::~PortraitEditor() = default;

    void PortraitEditor::setProject(Project *project)
    {
        project_ = project;
        if (project_ == nullptr || !project_->isOpen())
        {
            characterId_.clear();
            portraitIndex_ = -1;
            frameIndex_ = -1;
        }
        refresh();
    }

    void PortraitEditor::setCharacter(const QString &characterId)
    {
        characterId_ = characterId;
        vstg::data::Character *doc = character();
        portraitIndex_ = (doc != nullptr && !doc->portraits.empty()) ? 0 : -1;
        frameIndex_ = -1;
        refresh();
        if (portraitIndex_ >= 0) { emit portraitSelected(portraitIndex_); }
    }

    void PortraitEditor::refresh()
    {
        rebuildPortraitList();
        rebuildGrid();
        rebuildFrames();
        updateButtons();
    }

    void PortraitEditor::retranslate()
    {
        // The portrait add/remove buttons are compact "+" / "-" controls; their
        // localized meaning is carried by the tooltip and accessible name.
        if (addPortraitButton_ != nullptr)
        {
            const QString tooltip =
                    context_->i18n->translate("character.portrait.add", "Add portrait");
            addPortraitButton_->setToolTip(tooltip);
            addPortraitButton_->setAccessibleName(tooltip);
        }
        if (removePortraitButton_ != nullptr)
        {
            const QString tooltip =
                    context_->i18n->translate("character.portrait.remove", "Remove");
            removePortraitButton_->setToolTip(tooltip);
            removePortraitButton_->setAccessibleName(tooltip);
        }
        if (addFrameButton_ != nullptr)
        {
            addFrameButton_->setText(context_->i18n->translate("character.frame.add", "Add frame"));
        }
        if (removeFrameButton_ != nullptr)
        {
            removeFrameButton_->setText(context_->i18n->translate("character.frame.remove", "Remove"));
        }
        if (upButton_ != nullptr)
        {
            upButton_->setText(QStringLiteral("↑"));
            upButton_->setToolTip(context_->i18n->translate("character.frame.up", "Move frame up"));
        }
        if (downButton_ != nullptr)
        {
            downButton_->setText(QStringLiteral("↓"));
            downButton_->setToolTip(context_->i18n->translate("character.frame.down", "Move frame down"));
        }
        if (frameTexture_ != nullptr)
        {
            frameTexture_->setToolTip(
                context_->i18n->translate("character.frame.texture.tooltip",
                                          "Texture shown by the selected frame."));
        }
        QLabel *textureLabel = framesGroup_ != nullptr
                                   ? framesGroup_->findChild<QLabel *>(QStringLiteral("frameTextureLabel"))
                                   : nullptr;
        if (textureLabel != nullptr)
        {
            textureLabel->setText(
                context_->i18n->translate("character.frame.texture", "Texture"));
        }
        if (framesGroup_ != nullptr)
        {
            framesGroup_->setTitle(
                context_->i18n->translate("character.frames.title", "Frames (animation)"));
        }
        QLabel *durationLabel = framesGroup_ != nullptr
                                    ? framesGroup_->findChild<QLabel *>(QStringLiteral("frameDurationLabel"))
                                    : nullptr;
        if (durationLabel != nullptr)
        {
            durationLabel->setText(context_->i18n->translate("character.frame.duration", "Duration"));
        }
        if (frameDuration_ != nullptr)
        {
            frameDuration_->setSuffix(context_->i18n->translate("character.unit.ticks", " ticks"));
        }
        refresh();
    }

    void PortraitEditor::setPortrait(int index)
    {
        vstg::data::Character *doc = character();
        if (doc == nullptr) { portraitIndex_ = -1; } else
        {
            portraitIndex_ = std::clamp(index, -1, static_cast<int>(doc->portraits.size()) - 1);
        }
        frameIndex_ = -1;
        updating_ = true;
        portraitList_->setCurrentRow(portraitIndex_);
        updating_ = false;
        rebuildGrid();
        rebuildFrames();
        updateButtons();
    }

    void PortraitEditor::focusExpression()
    {
        raiseDockFor(this);
        if (expression() != nullptr) { grid_->setFocus(Qt::OtherFocusReason); } else
        {
            portraitList_->setFocus(Qt::OtherFocusReason);
        }
    }

    void PortraitEditor::setPreviewBackdrop(const QString &backgroundId)
    {
        backdropId_ = backgroundId;
        rebuildGrid();
    }

    QString PortraitEditor::currentTexture() const
    {
        const vstg::data::PortraitExpression *ex = expression();
        return ex != nullptr ? QString::fromStdString(ex->texture) : QString();
    }

    void PortraitEditor::setCurrentTexture(const QString &texture)
    {
        vstg::data::PortraitExpression *ex = expression();
        if (ex == nullptr) { return; }
        ex->texture = texture.toStdString();
        rebuildGrid();
        emit edited();
    }

    vstg::data::Character *PortraitEditor::character() const
    {
        if (project_ == nullptr || !project_->isOpen() || characterId_.isEmpty()) { return nullptr; }
        return project_->content().findCharacter(characterId_.toStdString());
    }

    vstg::data::PortraitExpression *PortraitEditor::expression() const
    {
        vstg::data::Character *doc = character();
        if (doc == nullptr || portraitIndex_ < 0 ||
            portraitIndex_ >= static_cast<int>(doc->portraits.size())) { return nullptr; }
        return &doc->portraits[static_cast<std::size_t>(portraitIndex_)];
    }

    vstg::data::PortraitFrame *PortraitEditor::frame() const
    {
        vstg::data::PortraitExpression *ex = expression();
        if (ex == nullptr || frameIndex_ < 0 ||
            frameIndex_ >= static_cast<int>(ex->frames.size())) { return nullptr; }
        return &ex->frames[static_cast<std::size_t>(frameIndex_)];
    }

    void PortraitEditor::rebuildPortraitList()
    {
        if (portraitList_ == nullptr) { return; }
        updating_ = true;
        portraitList_->clear();
        vstg::data::Character *doc = character();
        if (doc != nullptr)
        {
            const QString locale = context_->i18n->locale();
            for (const vstg::data::PortraitExpression &ex: doc->portraits)
            {
                const QString label = localizedText(ex.label, locale);
                const QString text =
                        QStringLiteral("%1  ·  %2")
                        .arg(QString::fromStdString(ex.id),
                             label.isEmpty()
                                 ? context_->i18n->translate("character.portrait.none", "(no label)")
                                 : label);
                auto *item = new QListWidgetItem(text, portraitList_);
                item->setToolTip(QString::fromStdString(ex.id));
            }
        }
        if (portraitIndex_ >= portraitList_->count()) { portraitIndex_ = portraitList_->count() - 1; }
        if (portraitIndex_ >= 0) { portraitList_->setCurrentRow(portraitIndex_); }
        updating_ = false;
    }

    void PortraitEditor::rebuildGrid()
    {
        if (grid_ == nullptr) { return; }
        grid_->clear();
        LanguageManager &i18n = *context_->i18n;
        vstg::data::PortraitExpression *ex = expression();
        if (ex == nullptr)
        {
            grid_->addLabelRow(i18n.translate("character.portrait.none.title", "Portraits"),
                               i18n.translate("character.portrait.none.hint",
                                              "Select a portrait, or add one to this character."));
            grid_->addStretch();
            return;
        }
        const QString locale = i18n.locale();

        grid_->addSection(i18n.translate("character.portrait.section.preview", "Preview"));
        QComboBox *backdrop = makeReferenceCombo(
            grid_, project_ != nullptr ? backgroundEntries(*project_, locale) : QList<RefEntry>{},
            backdropId_, i18n.translate("character.backdrop.none", "(blank)"));
        connect(backdrop, &QComboBox::currentIndexChanged, this, [this, backdrop](int)
        {
            backdropId_ = referenceComboId(backdrop);
            emit previewBackdropChanged(backdropId_);
        });
        grid_->addWidgetRow(i18n.translate("character.backdrop", "Backdrop"), backdrop);

        grid_->addSection(i18n.translate("character.portrait.section.expression", "Expression"));
        grid_->addLabelRow(i18n.translate("character.portrait.id", "Id"),
                           QString::fromStdString(ex->id));
        auto *label = new LocalizedTextEditor(i18n, LocalizedTextEditor::Mode::SingleLine, grid_);
        label->setValue(ex->label);
        connect(label, &LocalizedTextEditor::edited, this, [this, label]()
        {
            vstg::data::PortraitExpression *current = expression();
            if (current == nullptr) { return; }
            current->label = label->value();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("character.portrait.label", "Label"), label);

        QComboBox *texture = makeTextureCombo(
            grid_,
            context_->assets != nullptr ? textureEntries(*context_->assets) : QList<RefEntry>{},
            QString::fromStdString(ex->texture), i18n.translate("character.none", "(none)"));
        connect(texture, &QComboBox::currentIndexChanged, this, [this, texture](int)
        {
            vstg::data::PortraitExpression *current = expression();
            if (current == nullptr) { return; }
            current->texture = textureComboValue(texture).toStdString();
            emit edited();
        });
        connect(texture, &QComboBox::editTextChanged, this, [this, texture](const QString &)
        {
            vstg::data::PortraitExpression *current = expression();
            if (current == nullptr) { return; }
            current->texture = textureComboValue(texture).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("character.portrait.texture", "Texture"), texture);

        grid_->addButtonRow(i18n.translate("character.portrait.import.label", "Texture"),
                            i18n.translate("character.portrait.import", "Import texture…"), [this]()
                            {
                                emit importTextureRequested();
                            });
        grid_->addCheckBox(i18n.translate("character.portrait.loop", "Loop animation"), ex->loop,
                           [this](bool value)
                           {
                               vstg::data::PortraitExpression *current = expression();
                               if (current == nullptr) { return; }
                               current->loop = value;
                               rebuildFrames();
                               emit edited();
                           });
        grid_->addDoubleSpinBox(i18n.translate("character.portrait.scale", "Scale"),
                                static_cast<double>(ex->scale), 0.05, 8.0, 3,
                                [this](double value)
                                {
                                    vstg::data::PortraitExpression *current = expression();
                                    if (current == nullptr) { return; }
                                    current->scale = static_cast<float>(value);
                                    emit edited();
                                });
        grid_->addVector2(i18n.translate("character.portrait.offset", "Offset"),
                          QPointF(static_cast<double>(ex->offset.x),
                                  static_cast<double>(ex->offset.y)),
                          -2048.0, 2048.0, [this](const QPointF &point)
                          {
                              vstg::data::PortraitExpression *current = expression();
                              if (current == nullptr) { return; }
                              current->offset = vstg::Vec2f{
                                  static_cast<float>(point.x()),
                                  static_cast<float>(point.y())
                              };
                              emit edited();
                          });
        grid_->addDoubleSpinBox(i18n.translate("character.portrait.anchorX", "Anchor X"),
                                static_cast<double>(ex->anchorX), 0.0, 1.0, 3,
                                [this](double value)
                                {
                                    vstg::data::PortraitExpression *current = expression();
                                    if (current == nullptr) { return; }
                                    current->anchorX = static_cast<float>(value);
                                    emit edited();
                                });
        grid_->addDoubleSpinBox(i18n.translate("character.portrait.anchorY", "Anchor Y"),
                                static_cast<double>(ex->anchorY), 0.0, 1.0, 3,
                                [this](double value)
                                {
                                    vstg::data::PortraitExpression *current = expression();
                                    if (current == nullptr) { return; }
                                    current->anchorY = static_cast<float>(value);
                                    emit edited();
                                });
        grid_->addLabelRow(
            i18n.translate("character.portrait.hint", "Hint"),
            i18n.translate("character.portrait.animationHint",
                           "Frames below override the base texture and animate on the canvas clock."));
        grid_->addStretch();
    }

    void PortraitEditor::rebuildFrames()
    {
        if (frameList_ == nullptr) { return; }
        updating_ = true;
        frameList_->clear();
        vstg::data::PortraitExpression *ex = expression();
        if (ex != nullptr)
        {
            for (int index = 0; index < static_cast<int>(ex->frames.size()); ++index)
            {
                frameList_->addItem(frameLabel(
                    index, ex->frames[static_cast<std::size_t>(index)],
                    context_->i18n->translate("character.frame.noTexture", "(no texture)")));
            }
        }
        if (ex != nullptr && !ex->frames.empty())
        {
            if (frameIndex_ < 0 || frameIndex_ >= static_cast<int>(ex->frames.size())) { frameIndex_ = 0; }
            frameList_->setCurrentRow(frameIndex_);
        } else { frameIndex_ = -1; }
        updating_ = false;
        updateFrameEditor();
        updateButtons();
    }

    void PortraitEditor::updateFrameEditor()
    {
        if (frameDuration_ == nullptr) { return; }
        rebuildFrameTextureCombo();
        const vstg::data::PortraitFrame *current = frame();
        const QSignalBlocker blocker(frameDuration_);
        if (current == nullptr)
        {
            frameDuration_->setEnabled(false);
            frameDuration_->setValue(6);
        } else
        {
            frameDuration_->setEnabled(true);
            frameDuration_->setValue(std::max(1, current->durationTicks));
        }
    }

    void PortraitEditor::rebuildFrameTextureCombo()
    {
        if (frameTexture_ == nullptr) { return; }
        const QSignalBlocker blocker(frameTexture_);
        frameTexture_->clear();
        frameTexture_->addItem(context_->i18n->translate("character.none", "(none)"),
                               QString());
        if (context_->assets != nullptr)
        {
            for (const RefEntry &entry: textureEntries(*context_->assets))
            {
                frameTexture_->addItem(entry.label, entry.id);
            }
        }
        const vstg::data::PortraitFrame *current = frame();
        const QString texture = current != nullptr ? QString::fromStdString(current->texture) : QString();
        int index = frameTexture_->findData(texture);
        if (index < 0 && !texture.isEmpty())
        {
            frameTexture_->addItem(texture, texture);
            index = frameTexture_->count() - 1;
        }
        frameTexture_->setCurrentIndex(index >= 0 ? index : 0);
        frameTexture_->setEnabled(current != nullptr);
    }

    void PortraitEditor::updateButtons()
    {
        vstg::data::PortraitExpression *ex = expression();
        addPortraitButton_->setEnabled(character() != nullptr);
        removePortraitButton_->setEnabled(ex != nullptr);
        addFrameButton_->setEnabled(ex != nullptr);
        removeFrameButton_->setEnabled(frame() != nullptr);
        upButton_->setEnabled(frame() != nullptr && frameIndex_ > 0);
        downButton_->setEnabled(ex != nullptr && frameIndex_ >= 0 &&
                                frameIndex_ + 1 < static_cast<int>(ex->frames.size()));
        framesGroup_->setEnabled(ex != nullptr);
    }

    void PortraitEditor::addPortrait()
    {
        vstg::data::Character *doc = character();
        if (doc == nullptr) { return; }
        vstg::data::PortraitExpression expressionSpec;
        std::set<std::string> ids;
        for (const vstg::data::PortraitExpression &candidate: doc->portraits) { ids.insert(candidate.id); }
        QString id;
        for (int index = 1; index < 1000; ++index)
        {
            const QString candidate = QStringLiteral("expression_%1").arg(index, 2, 10, QLatin1Char('0'));
            if (ids.count(candidate.toStdString()) == 0)
            {
                id = candidate;
                break;
            }
        }
        if (id.isEmpty()) { id = QStringLiteral("expression"); }
        expressionSpec.id = id.toStdString();
        expressionSpec.label.set("en", id.toStdString());
        vstg::data::PortraitExpression *previous = expression();
        if (previous != nullptr)
        {
            expressionSpec.texture = previous->texture;
            expressionSpec.scale = previous->scale;
            expressionSpec.offset = previous->offset;
            expressionSpec.anchorX = previous->anchorX;
            expressionSpec.anchorY = previous->anchorY;
        }
        doc->portraits.push_back(expressionSpec);
        portraitIndex_ = static_cast<int>(doc->portraits.size()) - 1;
        frameIndex_ = -1;
        refresh();
        emit structureChanged();
        emit portraitSelected(portraitIndex_);
    }

    void PortraitEditor::removePortrait()
    {
        vstg::data::Character *doc = character();
        if (doc == nullptr || portraitIndex_ < 0 ||
            portraitIndex_ >= static_cast<int>(doc->portraits.size())) { return; }
        doc->portraits.erase(doc->portraits.begin() + portraitIndex_);
        portraitIndex_ = std::min(portraitIndex_, static_cast<int>(doc->portraits.size()) - 1);
        frameIndex_ = -1;
        refresh();
        emit structureChanged();
        if (portraitIndex_ >= 0) { emit portraitSelected(portraitIndex_); }
    }

    void PortraitEditor::addFrame()
    {
        vstg::data::PortraitExpression *ex = expression();
        if (ex == nullptr) { return; }
        vstg::data::PortraitFrame newFrame;
        if (!ex->frames.empty())
        {
            const int source = (frameIndex_ >= 0 && frameIndex_ < static_cast<int>(ex->frames.size()))
                                   ? frameIndex_
                                   : static_cast<int>(ex->frames.size()) - 1;
            newFrame = ex->frames[static_cast<std::size_t>(source)];
        } else
        {
            newFrame.texture = ex->texture;
            newFrame.durationTicks = frameDuration_ != nullptr ? frameDuration_->value() : 6;
        }
        const int insertAt = (frameIndex_ >= 0 && frameIndex_ < static_cast<int>(ex->frames.size()))
                                 ? frameIndex_ + 1
                                 : static_cast<int>(ex->frames.size());
        ex->frames.insert(ex->frames.begin() + insertAt, newFrame);
        frameIndex_ = insertAt;
        rebuildFrames();
        emit structureChanged();
    }

    void PortraitEditor::removeFrame()
    {
        vstg::data::PortraitExpression *ex = expression();
        if (ex == nullptr || frameIndex_ < 0 ||
            frameIndex_ >= static_cast<int>(ex->frames.size())) { return; }
        ex->frames.erase(ex->frames.begin() + frameIndex_);
        frameIndex_ = std::min(frameIndex_, static_cast<int>(ex->frames.size()) - 1);
        rebuildFrames();
        emit structureChanged();
    }

    void PortraitEditor::moveFrameUp()
    {
        vstg::data::PortraitExpression *ex = expression();
        if (ex == nullptr || frameIndex_ <= 0 ||
            frameIndex_ >= static_cast<int>(ex->frames.size())) { return; }
        std::swap(ex->frames[static_cast<std::size_t>(frameIndex_)],
                  ex->frames[static_cast<std::size_t>(frameIndex_ - 1)]);
        --frameIndex_;
        rebuildFrames();
        emit structureChanged();
    }

    void PortraitEditor::moveFrameDown()
    {
        vstg::data::PortraitExpression *ex = expression();
        if (ex == nullptr || frameIndex_ < 0 ||
            frameIndex_ + 1 >= static_cast<int>(ex->frames.size())) { return; }
        std::swap(ex->frames[static_cast<std::size_t>(frameIndex_)],
                  ex->frames[static_cast<std::size_t>(frameIndex_ + 1)]);
        ++frameIndex_;
        rebuildFrames();
        emit structureChanged();
    }
} // namespace vstg::designer

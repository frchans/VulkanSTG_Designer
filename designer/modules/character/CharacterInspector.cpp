#include "modules/character/CharacterInspector.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include <array>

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
        QStringList roleLabels(LanguageManager &i18n)
        {
            return {
                i18n.translate("character.role.player", "Player"),
                i18n.translate("character.role.boss", "Boss"),
                i18n.translate("character.role.midboss", "Midboss"),
                i18n.translate("character.role.enemy", "Enemy"),
                i18n.translate("character.role.narrator", "Narrator"),
                i18n.translate("character.role.extra", "Extra"),
            };
        }
    } // namespace

    CharacterInspector::CharacterInspector(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(&context)
    {
        setObjectName(QStringLiteral("characterInspector"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(6);

        characterCombo_ = new QComboBox(this);
        characterCombo_->setObjectName(QStringLiteral("characterCombo"));
        layout->addWidget(characterCombo_);

        grid_ = new PropertyGrid(this);
        layout->addWidget(grid_, 1);

        connect(characterCombo_, &QComboBox::currentIndexChanged, this, [this](int)
        {
            if (updating_) { return; }
            const QString id = characterCombo_->currentData().toString();
            if (!id.isEmpty() && id != characterId_)
            {
                characterId_ = id;
                rebuild();
                emit characterActivated(id);
            }
        });
        retranslate();
    }

    CharacterInspector::~CharacterInspector() = default;

    void CharacterInspector::setProject(Project *project)
    {
        project_ = project;
        if (project_ == nullptr || !project_->isOpen()) { characterId_.clear(); }
        refresh();
    }

    void CharacterInspector::setCharacter(const QString &characterId)
    {
        characterId_ = characterId;
        rebuild();
    }

    void CharacterInspector::refresh()
    {
        if (characterCombo_ != nullptr)
        {
            updating_ = true;
            characterCombo_->clear();
            if (project_ != nullptr && project_->isOpen())
            {
                for (const RefEntry &entry: characterEntries(*project_, context_->i18n->locale()))
                {
                    characterCombo_->addItem(entry.label, entry.id);
                }
            }
            if (characterId_.isEmpty() && characterCombo_->count() > 0)
            {
                characterId_ = characterCombo_->itemData(0).toString();
            }
            const int index = characterCombo_->findData(characterId_);
            if (index >= 0) { characterCombo_->setCurrentIndex(index); }
            updating_ = false;
        }
        rebuild();
    }

    void CharacterInspector::retranslate()
    {
        if (characterCombo_ != nullptr)
        {
            characterCombo_->setToolTip(
                context_->i18n->translate("character.choose", "Character document to edit."));
        }
        refresh();
    }

    vstg::data::Character *CharacterInspector::character() const
    {
        if (project_ == nullptr || !project_->isOpen() || characterId_.isEmpty()) { return nullptr; }
        return project_->content().findCharacter(characterId_.toStdString());
    }

    void CharacterInspector::rebuild()
    {
        if (grid_ == nullptr) { return; }
        grid_->clear();
        LanguageManager &i18n = *context_->i18n;
        vstg::data::Character *doc = character();
        if (doc == nullptr)
        {
            grid_->addLabelRow(i18n.translate("character.noSelection.title", "Character"),
                               i18n.translate("character.noSelection", "Select a character to edit."));
            grid_->addStretch();
            return;
        }
        const QString locale = i18n.locale();

        grid_->addSection(i18n.translate("character.section.identity", "Character"));
        grid_->addLabelRow(i18n.translate("character.id", "Id"), QString::fromStdString(doc->id));
        auto *name = new LocalizedTextEditor(i18n, LocalizedTextEditor::Mode::SingleLine, grid_);
        name->setValue(doc->name);
        connect(name, &LocalizedTextEditor::edited, this, [this, name]()
        {
            vstg::data::Character *current = character();
            if (current == nullptr) { return; }
            current->name = name->value();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("character.name", "Name"), name);
        grid_->addComboBox(i18n.translate("character.role", "Role"), roleLabels(i18n),
                           static_cast<int>(doc->role), [this](int index)
                           {
                               vstg::data::Character *current = character();
                               if (current == nullptr) { return; }
                               current->role = static_cast<vstg::data::CharacterRole>(index);
                               emit edited();
                           });

        grid_->addSection(i18n.translate("character.section.gameplay", "Gameplay"));
        QComboBox *sprite = makeTextureCombo(
            grid_,
            context_->assets != nullptr ? textureEntries(*context_->assets) : QList<RefEntry>{},
            QString::fromStdString(doc->sprite), i18n.translate("character.none", "(none)"));
        connect(sprite, &QComboBox::currentIndexChanged, this, [this, sprite](int)
        {
            vstg::data::Character *current = character();
            if (current == nullptr) { return; }
            current->sprite = textureComboValue(sprite).toStdString();
            emit edited();
        });
        connect(sprite, &QComboBox::editTextChanged, this, [this, sprite](const QString &)
        {
            vstg::data::Character *current = character();
            if (current == nullptr) { return; }
            current->sprite = textureComboValue(sprite).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("character.sprite", "Sprite"), sprite);

        QComboBox *focusSprite = makeTextureCombo(
            grid_,
            context_->assets != nullptr ? textureEntries(*context_->assets) : QList<RefEntry>{},
            QString::fromStdString(doc->focusSprite), i18n.translate("character.none", "(none)"));
        connect(focusSprite, &QComboBox::currentIndexChanged, this, [this, focusSprite](int)
        {
            vstg::data::Character *current = character();
            if (current == nullptr) { return; }
            current->focusSprite = textureComboValue(focusSprite).toStdString();
            emit edited();
        });
        connect(focusSprite, &QComboBox::editTextChanged, this, [this, focusSprite](const QString &)
        {
            vstg::data::Character *current = character();
            if (current == nullptr) { return; }
            current->focusSprite = textureComboValue(focusSprite).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("character.focusSprite", "Focus sprite"), focusSprite);

        grid_->addDoubleSpinBox(i18n.translate("character.speed", "Speed"),
                                static_cast<double>(doc->speed), 0.0, 30.0, 2,
                                [this](double value)
                                {
                                    vstg::data::Character *current = character();
                                    if (current == nullptr) { return; }
                                    current->speed = static_cast<float>(value);
                                    emit edited();
                                },
                                i18n.translate("character.unit.pxPerTick", " px/tick"));
        grid_->addDoubleSpinBox(i18n.translate("character.focusSpeed", "Focus speed"),
                                static_cast<double>(doc->focusSpeed), 0.0, 30.0, 2,
                                [this](double value)
                                {
                                    vstg::data::Character *current = character();
                                    if (current == nullptr) { return; }
                                    current->focusSpeed = static_cast<float>(value);
                                    emit edited();
                                },
                                i18n.translate("character.unit.pxPerTick", " px/tick"));
        grid_->addDoubleSpinBox(i18n.translate("character.hitbox", "Hitbox"),
                                static_cast<double>(doc->hitbox), 0.0, 64.0, 2,
                                [this](double value)
                                {
                                    vstg::data::Character *current = character();
                                    if (current == nullptr) { return; }
                                    current->hitbox = static_cast<float>(value);
                                    emit edited();
                                },
                                i18n.translate("character.unit.px", " px"));
        grid_->addSpinBox(i18n.translate("character.lives", "Lives"), doc->lives, 0, 99,
                          [this](int value)
                          {
                              vstg::data::Character *current = character();
                              if (current == nullptr) { return; }
                              current->lives = value;
                              emit edited();
                          });
        grid_->addSpinBox(i18n.translate("character.bombs", "Bombs"), doc->bombs, 0, 99,
                          [this](int value)
                          {
                              vstg::data::Character *current = character();
                              if (current == nullptr) { return; }
                              current->bombs = value;
                              emit edited();
                          });

        grid_->addSection(i18n.translate("character.section.presentation", "Presentation"));
        QComboBox *font = makeReferenceCombo(
            grid_, fontEntries(*project_, locale), QString::fromStdString(doc->defaultFont),
            i18n.translate("character.fontDefault", "(default font)"));
        connect(font, &QComboBox::currentIndexChanged, this, [this, font](int)
        {
            vstg::data::Character *current = character();
            if (current == nullptr) { return; }
            current->defaultFont = referenceComboId(font).toStdString();
            emit edited();
        });
        grid_->addWidgetRow(i18n.translate("character.defaultFont", "Default font"), font);
        grid_->addColor(i18n.translate("character.nameColor", "Name colour"), toQColor(doc->nameColor),
                        [this](const QColor &color)
                        {
                            vstg::data::Character *current = character();
                            if (current == nullptr) { return; }
                            current->nameColor = fromQColor(color);
                            emit edited();
                        });

        grid_->addSection(i18n.translate("character.section.portraits", "Portraits"));
        grid_->addLabelRow(
            i18n.translate("character.portraitCount", "Expressions"),
            i18n.translate("character.portraitCount.hint",
                           "%1 expressions — edit them in the Portraits panel.")
            .arg(static_cast<int>(doc->portraits.size())));
        grid_->addStretch();
    }
} // namespace vstg::designer

#include "modules/bullet/SpellCardEditor.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "framework/widgets/PropertyGrid.hpp"
#include "modules/bullet/BulletEditorSupport.hpp"
#include "modules/bullet/LocalizedTextEdit.hpp"
#include "modules/bullet/TexturePicker.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        using vstg::data::AudioAsset;
        using vstg::data::DocumentType;
        using vstg::data::SpellCard;
        using vstg::data::SpellEffectKind;

        struct EffectInfo
        {
            SpellEffectKind kind;
            const char *key;
            const char *fallback;
        };

        constexpr std::array<EffectInfo, 7> kEffects{
            {
                {SpellEffectKind::None, "bullet.spell.effect.none", "None"},
                {SpellEffectKind::Flash, "bullet.spell.effect.flash", "Flash"},
                {SpellEffectKind::Shake, "bullet.spell.effect.shake", "Shake"},
                {SpellEffectKind::Tint, "bullet.spell.effect.tint", "Tint"},
                {SpellEffectKind::Slowdown, "bullet.spell.effect.slowdown", "Slowdown"},
                {SpellEffectKind::Overlay, "bullet.spell.effect.overlay", "Overlay"},
                {SpellEffectKind::Combined, "bullet.spell.effect.combined", "Combined"},
            }
        };

        int effectIndex(SpellEffectKind kind)
        {
            for (size_t i = 0; i < kEffects.size(); ++i) { if (kEffects[i].kind == kind) return static_cast<int>(i); }
            return 0;
        }

        // Ids of audio documents in one category (for SFX / voice pickers).
        std::vector<std::string> audioIdsOf(const vstg::data::ContentDatabase *content,
                                            vstg::data::AudioCategory category)
        {
            std::vector<std::string> ids;
            if (content == nullptr) return ids;
            for (const std::string &id: content->audioIds())
            {
                const AudioAsset *asset = content->findAudio(id);
                if (asset != nullptr && asset->category == category) ids.push_back(id);
            }
            return ids;
        }

        // Portrait expression ids of the spell card's character.
        std::vector<std::string> portraitIdsOf(const vstg::data::ContentDatabase *content,
                                               const std::string &characterId)
        {
            std::vector<std::string> ids;
            if (content == nullptr || characterId.empty()) return ids;
            if (const auto *character = content->findCharacter(characterId))
            {
                for (const auto &portrait: character->portraits) { ids.push_back(portrait.id); }
            }
            return ids;
        }
    } // namespace

    SpellCardEditor::SpellCardEditor(BulletEditorHost &host, DocumentAccessor document,
                                     QWidget *parent)
        : QWidget(parent), host_(&host), document_(std::move(document)),
          ui_(std::make_unique<BulletUi>(host.i18n))
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        grid_ = new PropertyGrid(this);
        layout->addWidget(grid_);
        rebuild();
    }

    SpellCardEditor::~SpellCardEditor() = default;

    void SpellCardEditor::loadDocument() { rebuild(); }

    void SpellCardEditor::retranslate()
    {
        if (ui_ != nullptr) ui_->retranslate();
        rebuild();
    }

    void SpellCardEditor::rebuild()
    {
        if (grid_ == nullptr) return;
        grid_->clear();
        SpellCard *spell = document_();
        grid_->setEnabledIf([this]() { return document_() != nullptr; });
        if (spell == nullptr)
        {
            grid_->addLabelRow(
                ui_->tr("bullet.common.document", "Document"),
                ui_->tr("bullet.common.noDocument", "(no document selected)"));
            grid_->addStretch();
            return;
        }
        const QString id = QString::fromStdString(spell->id);
        const vstg::data::ContentDatabase *content = host_->content();
        const std::vector<std::string> emptyIds{};

        grid_->addSection(ui_->tr("bullet.common.sectionDocument", "Document"));
        auto *nameEdit = new LocalizedTextEdit(host_->i18n, grid_->contentWidget());
        nameEdit->setText(spell->name);
        connect(nameEdit, &LocalizedTextEdit::edited, this, [this, nameEdit]()
        {
            if (auto *target = document_())
            {
                target->name = nameEdit->text();
                host_->notifyEdited();
                emit documentChanged();
            }
        });
        grid_->addWidgetRow(ui_->tr("bullet.spell.name", "Spell card name"),
                            nameEdit);
        auto *ownerEdit = new LocalizedTextEdit(host_->i18n, grid_->contentWidget());
        ownerEdit->setText(spell->owner);
        connect(ownerEdit, &LocalizedTextEdit::edited, this, [this, ownerEdit]()
        {
            if (auto *target = document_())
            {
                target->owner = ownerEdit->text();
                host_->notifyEdited();
                emit documentChanged();
            }
        });
        grid_->addWidgetRow(ui_->tr("bullet.spell.owner", "Owner"), ownerEdit);
        grid_->addLabelRow(ui_->tr("bullet.common.id", "Id"), id);
        grid_->addLabelRow(ui_->tr("bullet.common.usedBy", "Referenced by"),
                           usageSummary(*host_, DocumentType::SpellCard, id));

        // ---- Card ------------------------------------------------------------
        grid_->addSection(ui_->tr("bullet.spell.sectionCard", "Card"));
        auto *characterCombo = grid_->addComboBox(
            ui_->tr("bullet.spell.character", "Character"), QStringList(), 0,
            std::function < void(int) > {});
        fillDocumentCombo(characterCombo, DocumentType::Character,
                          content != nullptr ? content->characterIds() : emptyIds,
                          QString::fromStdString(spell->characterId), *host_, true,
                          ui_->tr("bullet.common.none", "(none)"));
        connect(characterCombo, &QComboBox::currentIndexChanged, this,
                [this, characterCombo](int)
                {
                    if (auto *target = document_())
                    {
                        target->characterId = comboDocumentId(characterCombo).toStdString();
                        rebuild();
                        host_->notifyEdited();
                    }
                });
        auto *patternCombo = grid_->addComboBox(
            ui_->tr("bullet.spell.pattern", "Danmaku pattern"), QStringList(), 0,
            std::function < void(int) > {});
        fillDocumentCombo(patternCombo, DocumentType::Pattern,
                          content != nullptr ? content->patternIds() : emptyIds,
                          QString::fromStdString(spell->patternId), *host_, true,
                          ui_->tr("bullet.common.none", "(none)"));
        connect(patternCombo, &QComboBox::currentIndexChanged, this, [this, patternCombo](int)
        {
            if (auto *target = document_())
            {
                target->patternId = comboDocumentId(patternCombo).toStdString();
                host_->notifyEdited();
            }
        });
        grid_->addSpinBox(ui_->tr("bullet.spell.duration", "Duration"),
                          spell->durationTicks, 1, 100000, [this](int value)
                          {
                              if (auto *target = document_())
                              {
                                  target->durationTicks = value;
                                  host_->notifyEdited();
                              }
                          }, ui_->tr("bullet.common.ticksSuffix", " ticks"));
        grid_->addSpinBox(ui_->tr("bullet.spell.hp", "HP"), spell->hp, 1, 999999999,
                          [this](int value)
                          {
                              if (auto *target = document_())
                              {
                                  target->hp = value;
                                  host_->notifyEdited();
                              }
                          });
        grid_->addSpinBox(ui_->tr("bullet.spell.bonus", "Bonus"), spell->bonus, 0,
                          999999999, [this](int value)
                          {
                              if (auto *target = document_())
                              {
                                  target->bonus = value;
                                  host_->notifyEdited();
                              }
                          });
        grid_->addCheckBox(ui_->tr("bullet.spell.timeOut", "Timeout card"),
                           spell->timeOut, [this](bool checked)
                           {
                               if (auto *target = document_())
                               {
                                   target->timeOut = checked;
                                   host_->notifyEdited();
                               }
                           });

        // ---- Presentation ----------------------------------------------------
        grid_->addSection(ui_->tr("bullet.spell.sectionPresentation",
                                  "Background & portrait"));
        auto *backgroundPicker = new TexturePicker(*host_, grid_->contentWidget());
        backgroundPicker->setTexture(QString::fromStdString(spell->backgroundTexture));
        connect(backgroundPicker, &TexturePicker::textureChanged, this,
                [this](const QString &texture)
                {
                    if (auto *target = document_())
                    {
                        target->backgroundTexture = texture.toStdString();
                        host_->notifyEdited();
                    }
                });
        grid_->addWidgetRow(ui_->tr("bullet.spell.background", "Background texture"),
                            backgroundPicker);
        grid_->addColor(ui_->tr("bullet.spell.backgroundTint", "Background tint"),
                        toQColor(spell->backgroundTint), [this](const QColor &color)
                        {
                            if (auto *target = document_())
                            {
                                target->backgroundTint = fromQColor(color);
                                host_->notifyEdited();
                            }
                        });
        auto *portraitCombo = grid_->addComboBox(
            ui_->tr("bullet.spell.portrait", "Portrait expression"), QStringList(), 0,
            std::function < void(int) > {});
        fillDocumentCombo(portraitCombo, DocumentType::Character,
                          portraitIdsOf(content, spell->characterId),
                          QString::fromStdString(spell->portraitExpression), *host_, true,
                          ui_->tr("bullet.common.none", "(none)"));
        connect(portraitCombo, &QComboBox::currentIndexChanged, this, [this, portraitCombo](int)
        {
            if (auto *target = document_())
            {
                target->portraitExpression = comboDocumentId(portraitCombo).toStdString();
                host_->notifyEdited();
            }
        });

        // ---- Effect ----------------------------------------------------------
        grid_->addSection(ui_->tr("bullet.spell.sectionEffect", "Spell effect"));
        QStringList effectLabels;
        for (const EffectInfo &info: kEffects)
        {
            effectLabels << ui_->tr(QString::fromLatin1(info.key), QString::fromLatin1(info.fallback));
        }
        grid_->addComboBox(
            ui_->tr("bullet.spell.effect", "Effect"), effectLabels,
            effectIndex(spell->effectKind), [this](int index)
            {
                if (auto *target = document_())
                {
                    target->effectKind = kEffects[static_cast<size_t>(
                        std::clamp(index, 0, static_cast<int>(kEffects.size()) - 1))].kind;
                    rebuild();
                    host_->notifyEdited();
                }
            });
        const SpellEffectKind effect = spell->effectKind;
        const bool flash = effect == SpellEffectKind::Flash || effect == SpellEffectKind::Combined;
        const bool shake = effect == SpellEffectKind::Shake || effect == SpellEffectKind::Combined;
        const bool tint = effect == SpellEffectKind::Tint || effect == SpellEffectKind::Combined;
        const bool slowdown = effect == SpellEffectKind::Slowdown || effect == SpellEffectKind::Combined;
        const bool overlay = effect == SpellEffectKind::Overlay || effect == SpellEffectKind::Combined;

        auto *flashStrengthSpin = grid_->addDoubleSpinBox(
            ui_->tr("bullet.spell.flashStrength", "Flash strength"),
            spell->flashStrength, 0.0, 4.0, 3, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->flashStrength = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->setRowVisible(flashStrengthSpin, flash);
        auto *flashTicksSpin = grid_->addSpinBox(
            ui_->tr("bullet.spell.flashTicks", "Flash ticks"), spell->flashTicks, 0,
            3600, [this](int value)
            {
                if (auto *target = document_())
                {
                    target->flashTicks = value;
                    host_->notifyEdited();
                }
            }, ui_->tr("bullet.common.ticksSuffix", " ticks"));
        grid_->setRowVisible(flashTicksSpin, flash);
        auto *shakeStrengthSpin = grid_->addDoubleSpinBox(
            ui_->tr("bullet.spell.shakeStrength", "Shake strength"),
            spell->shakeStrength, 0.0, 128.0, 2, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->shakeStrength = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->setRowVisible(shakeStrengthSpin, shake);
        auto *shakeTicksSpin = grid_->addSpinBox(
            ui_->tr("bullet.spell.shakeTicks", "Shake ticks"), spell->shakeTicks, 0,
            3600, [this](int value)
            {
                if (auto *target = document_())
                {
                    target->shakeTicks = value;
                    host_->notifyEdited();
                }
            }, ui_->tr("bullet.common.ticksSuffix", " ticks"));
        grid_->setRowVisible(shakeTicksSpin, shake);
        auto *tintColor = grid_->addColor(ui_->tr("bullet.spell.tint", "Tint"),
                                          toQColor(spell->tint), [this](const QColor &color)
                                          {
                                              if (auto *target = document_())
                                              {
                                                  target->tint = fromQColor(color);
                                                  host_->notifyEdited();
                                              }
                                          });
        grid_->setRowVisible(tintColor, tint);
        auto *tintAlphaSpin = grid_->addDoubleSpinBox(
            ui_->tr("bullet.spell.tintAlpha", "Tint alpha"), spell->tintAlpha, 0.0,
            1.0, 3, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->tintAlpha = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->setRowVisible(tintAlphaSpin, tint);
        auto *slowdownSpin = grid_->addSpinBox(
            ui_->tr("bullet.spell.slowdown", "Slowdown ticks"), spell->slowdownTicks,
            0, 3600, [this](int value)
            {
                if (auto *target = document_())
                {
                    target->slowdownTicks = value;
                    host_->notifyEdited();
                }
            }, ui_->tr("bullet.common.ticksSuffix", " ticks"));
        grid_->setRowVisible(slowdownSpin, slowdown);
        auto *overlayPicker = new TexturePicker(*host_, grid_->contentWidget());
        overlayPicker->setTexture(QString::fromStdString(spell->overlayTexture));
        connect(overlayPicker, &TexturePicker::textureChanged, this,
                [this](const QString &texture)
                {
                    if (auto *target = document_())
                    {
                        target->overlayTexture = texture.toStdString();
                        host_->notifyEdited();
                    }
                });
        grid_->addWidgetRow(ui_->tr("bullet.spell.overlay", "Overlay texture"),
                            overlayPicker);
        grid_->setRowVisible(overlayPicker, overlay);

        // ---- Audio -----------------------------------------------------------
        grid_->addSection(ui_->tr("bullet.spell.sectionAudio", "Audio"));
        auto *startSfxCombo = grid_->addComboBox(
            ui_->tr("bullet.spell.startSfx", "Start SFX"), QStringList(), 0,
            std::function < void(int) > {});
        fillDocumentCombo(startSfxCombo, DocumentType::Audio,
                          content != nullptr
                              ? audioIdsOf(content, vstg::data::AudioCategory::Sfx)
                              : emptyIds,
                          QString::fromStdString(spell->startSfx), *host_, true,
                          ui_->tr("bullet.common.none", "(none)"));
        connect(startSfxCombo, &QComboBox::currentIndexChanged, this, [this, startSfxCombo](int)
        {
            if (auto *target = document_())
            {
                target->startSfx = comboDocumentId(startSfxCombo).toStdString();
                host_->notifyEdited();
            }
        });
        auto *declareVoiceCombo = grid_->addComboBox(
            ui_->tr("bullet.spell.declareVoice", "Declare voice"), QStringList(), 0,
            std::function < void(int) > {});
        fillDocumentCombo(declareVoiceCombo, DocumentType::Audio,
                          content != nullptr
                              ? audioIdsOf(content, vstg::data::AudioCategory::Voice)
                              : emptyIds,
                          QString::fromStdString(spell->declareVoice), *host_, true,
                          ui_->tr("bullet.common.none", "(none)"));
        connect(declareVoiceCombo, &QComboBox::currentIndexChanged, this,
                [this, declareVoiceCombo](int)
                {
                    if (auto *target = document_())
                    {
                        target->declareVoice = comboDocumentId(declareVoiceCombo).toStdString();
                        host_->notifyEdited();
                    }
                });
        auto *bgmStyleCombo = new QComboBox(grid_->contentWidget());
        bgmStyleCombo->setObjectName(QStringLiteral("bulletSpellBgmStyle"));
        bgmStyleCombo->setEditable(true);
        bgmStyleCombo->addItems({
            QStringLiteral("calm"), QStringLiteral("battle"),
            QStringLiteral("boss"), QStringLiteral("spell")
        });
        bgmStyleCombo->setCurrentText(QString::fromStdString(spell->bgmStyle));
        grid_->addWidgetRow(ui_->tr("bullet.spell.bgmStyle", "BGM style"), bgmStyleCombo);
        connect(bgmStyleCombo, &QComboBox::currentTextChanged, this, [this](const QString &text)
        {
            if (auto *target = document_())
            {
                target->bgmStyle = text.toStdString();
                host_->notifyEdited();
            }
        });

        auto *note = new QLabel(
            ui_->tr("bullet.spell.previewNote",
                    "Preview: BulletPreview renders the referenced pattern with the "
                    "spell effect overlay and a name plate. Combined applies every "
                    "effect parameter at once."),
            grid_->contentWidget());
        note->setWordWrap(true);
        note->setStyleSheet(QStringLiteral("color: #8a8f9c;"));
        grid_->addWidgetRow(QString(), note);
        grid_->addStretch();
    }
} // namespace vstg::designer::bullet

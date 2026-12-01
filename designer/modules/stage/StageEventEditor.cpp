// StageEventEditor.cpp — the per-event-type inspector rows of the Stage editor.
//
// This file is a continuation of StageInspector.cpp: it implements the
// buildXxxEditor() methods declared in StageInspector.hpp. Splitting the event
// editors out keeps each translation unit readable (wave, boss + phase list,
// dialogue, spell card, music, effect, wait).
//
// Every mutation goes through StageModule::editStage(), which pushes the undo
// snapshot and refreshes the timeline/preview. Structural changes (adding or
// removing boss phases) pass structural=true so the inspector is rebuilt.

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cstddef>
#include <utility>

#include "framework/i18n/LanguageManager.hpp"
#include "modules/stage/StageInspector.hpp"
#include "modules/stage/StageModule.hpp"
#include "modules/stage/StageSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    using stageditor::LocaleFields;

    namespace
    {
        using vstg::data::BossPhaseSpec;
        using vstg::data::Stage;
        using vstg::data::StageEvent;

        [[nodiscard]] QList<stageditor::ComboEntry> patternEntries(const StageModule &module)
        {
            QList<stageditor::ComboEntry> entries;
            for (const QString &id: module.patternIds())
            {
                entries.append(stageditor::ComboEntry{
                    id, id + QStringLiteral(" · ") +
                        module.localizedPatternName(id)
                });
            }
            return entries;
        }

        [[nodiscard]] QList<stageditor::ComboEntry> audioEntries(const StageModule &module,
                                                                 bool musicOnly)
        {
            QList<stageditor::ComboEntry> entries;
            for (const QString &id: module.audioIds(musicOnly))
            {
                entries.append(stageditor::ComboEntry{
                    id, id + QStringLiteral(" · ") +
                        module.localizedAudioName(id)
                });
            }
            return entries;
        }

        [[nodiscard]] QList<stageditor::ComboEntry> dialogueEntries(const StageModule &module)
        {
            QList<stageditor::ComboEntry> entries;
            for (const QString &id: module.dialogueIds())
            {
                entries.append(stageditor::ComboEntry{
                    id, id + QStringLiteral(" · ") +
                        module.localizedDialogueName(id)
                });
            }
            return entries;
        }

        [[nodiscard]] QList<stageditor::ComboEntry> spellCardEntries(const StageModule &module)
        {
            QList<stageditor::ComboEntry> entries;
            for (const QString &id: module.spellCardIds())
            {
                entries.append(stageditor::ComboEntry{
                    id, id + QStringLiteral(" · ") +
                        module.localizedSpellCardName(id)
                });
            }
            return entries;
        }

        [[nodiscard]] QList<stageditor::ComboEntry> characterEntries(const StageModule &module)
        {
            QList<stageditor::ComboEntry> entries;
            for (const QString &id: module.characterIds())
            {
                entries.append(stageditor::ComboEntry{
                    id, id + QStringLiteral(" · ") +
                        module.localizedCharacterName(id)
                });
            }
            return entries;
        }
    } // namespace

    // =============================================================================
    // Wave
    // =============================================================================

    void StageInspector::buildWaveEditor(int eventIndex, const vstg::data::WaveSpec &wave)
    {
        addSection(trText("stage.inspector.section.wave", "Wave"));
        const auto none = trText("stage.inspector.none", "— none —");
        const auto mutate = [this, eventIndex](const std::function<void(StageEvent &)> &change)
        {
            module_->editStage([eventIndex, change](Stage &doc)
            {
                if (eventIndex >= 0 && eventIndex < static_cast<int>(doc.events.size()))
                {
                    change(doc.events[static_cast<std::size_t>(eventIndex)]);
                }
            });
        };

        addWidgetRow(trText("stage.inspector.wave.sprite", "Enemy sprite"),
                     stageditor::makeTextureCombo(
                         this, module_->textureIds(), stageditor::qs(wave.sprite),
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.wave.sprite = value.toStdString(); });
                         }));
        addWidgetRow(trText("stage.inspector.wave.pattern", "Danmaku pattern"),
                     stageditor::makeIdCombo(
                         this, patternEntries(*module_), stageditor::qs(wave.pattern), none,
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.wave.pattern = value.toStdString(); });
                         }));
        addSpinBox(trText("stage.inspector.wave.count", "Enemy count"), wave.count, 0, 500,
                   [mutate](int value) { mutate([value](StageEvent &event) { event.wave.count = value; }); });
        addSpinBox(trText("stage.inspector.wave.spawnInterval", "Spawn interval"), wave.spawnInterval, 1,
                   3600,
                   [mutate](int value) { mutate([value](StageEvent &event) { event.wave.spawnInterval = value; }); },
                   trText("stage.inspector.ticksSuffix", " ticks"));
        addSpinBox(trText("stage.inspector.wave.hp", "Enemy HP"), wave.hp, 0, 10000000,
                   [mutate](int value) { mutate([value](StageEvent &event) { event.wave.hp = value; }); });

        QStringList pathItems;
        for (int index = 0; index < 6; ++index)
        {
            pathItems.append(stageditor::enemyPathName(
                *module_->i18n(), static_cast<vstg::data::EnemyPath>(index)));
        }
        addComboBox(trText("stage.inspector.wave.path", "Enemy path"), pathItems,
                    static_cast<int>(wave.path), [mutate](int index)
                    {
                        mutate([index](StageEvent &event)
                        {
                            event.wave.path = static_cast<vstg::data::EnemyPath>(index);
                        });
                    });
        addVector2(trText("stage.inspector.wave.start", "Start"), QPointF(wave.start.x, wave.start.y), 0.0,
                   4096.0, [mutate](const QPointF &value)
                   {
                       mutate([value](StageEvent &event)
                       {
                           event.wave.start = vstg::Vec2f{
                               static_cast<float>(value.x()),
                               static_cast<float>(value.y())
                           };
                       });
                   });
        addVector2(trText("stage.inspector.wave.end", "End"), QPointF(wave.end.x, wave.end.y), 0.0, 4096.0,
                   [mutate](const QPointF &value)
                   {
                       mutate([value](StageEvent &event)
                       {
                           event.wave.end = vstg::Vec2f{
                               static_cast<float>(value.x()),
                               static_cast<float>(value.y())
                           };
                       });
                   });
        addDoubleSpinBox(trText("stage.inspector.wave.speed", "Speed"), wave.speed, 0.0, 100.0, 2,
                         [mutate](double value)
                         {
                             mutate([value](StageEvent &event) { event.wave.speed = static_cast<float>(value); });
                         });
        addWidgetRow(trText("stage.inspector.wave.dropItem", "Drop item"),
                     stageditor::makeLineEdit(
                         this, stageditor::qs(wave.dropItem),
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.wave.dropItem = value.toStdString(); });
                         },
                         trText("stage.inspector.wave.dropItemHint", "e.g. point, power, bomb")));
        addWidgetRow(trText("stage.inspector.wave.music", "Music"),
                     stageditor::makeIdCombo(
                         this, audioEntries(*module_, true), stageditor::qs(wave.music), none,
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.wave.music = value.toStdString(); });
                         }));
        addWidgetRow(trText("stage.inspector.wave.sfx", "SFX"),
                     stageditor::makeIdCombo(
                         this, audioEntries(*module_, false), stageditor::qs(wave.sfx), none,
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.wave.sfx = value.toStdString(); });
                         }));
    }

    // =============================================================================
    // Boss + phases
    // =============================================================================

    void StageInspector::buildBossEditor(int eventIndex, const vstg::data::BossSpec &boss)
    {
        addSection(trText("stage.inspector.section.boss", "Boss"));
        const auto none = trText("stage.inspector.none", "— none —");
        const auto mutate = [this, eventIndex](const std::function<void(StageEvent &)> &change)
        {
            module_->editStage([eventIndex, change](Stage &doc)
            {
                if (eventIndex >= 0 && eventIndex < static_cast<int>(doc.events.size()))
                {
                    change(doc.events[static_cast<std::size_t>(eventIndex)]);
                }
            });
        };

        addWidgetRow(trText("stage.inspector.boss.character", "Character"),
                     stageditor::makeIdCombo(
                         this, characterEntries(*module_), stageditor::qs(boss.characterId), none,
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.boss.characterId = value.toStdString(); });
                         }));
        auto *nameFields = new LocaleFields(boss.name, this);
        nameFields->setOnChanged([mutate, nameFields]()
        {
            mutate([nameFields](StageEvent &event) { event.boss.name = nameFields->value(); });
        });
        addWidgetRow(trText("stage.inspector.boss.name", "Name"), nameFields);
        addWidgetRow(trText("stage.inspector.boss.sprite", "Boss sprite"),
                     stageditor::makeTextureCombo(
                         this, module_->textureIds(), stageditor::qs(boss.sprite),
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.boss.sprite = value.toStdString(); });
                         }));
        addSpinBox(trText("stage.inspector.boss.hp", "Boss HP"), boss.hp, 0, 10000000,
                   [mutate](int value) { mutate([value](StageEvent &event) { event.boss.hp = value; }); });
        addVector2(trText("stage.inspector.boss.enter", "Entrance position"),
                   QPointF(boss.enter.x, boss.enter.y), 0.0, 4096.0,
                   [mutate](const QPointF &value)
                   {
                       mutate([value](StageEvent &event)
                       {
                           event.boss.enter = vstg::Vec2f{
                               static_cast<float>(value.x()),
                               static_cast<float>(value.y())
                           };
                       });
                   });
        addWidgetRow(trText("stage.inspector.boss.dialogue", "Intro dialogue"),
                     stageditor::makeIdCombo(
                         this, dialogueEntries(*module_), stageditor::qs(boss.dialogue), none,
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.boss.dialogue = value.toStdString(); });
                         }));
        addWidgetRow(trText("stage.inspector.boss.music", "Boss music"),
                     stageditor::makeIdCombo(
                         this, audioEntries(*module_, true), stageditor::qs(boss.music), none,
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.boss.music = value.toStdString(); });
                         }));
        addWidgetRow(trText("stage.inspector.boss.bgmStyle", "BGM style"),
                     stageditor::makeEditableCombo(
                         this,
                         {
                             QStringLiteral("calm"), QStringLiteral("battle"), QStringLiteral("boss"),
                             QStringLiteral("spell")
                         },
                         stageditor::qs(boss.bgmStyle), [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.boss.bgmStyle = value.toStdString(); });
                         }));

        buildBossPhaseList(eventIndex);
    }

    void StageInspector::buildBossPhaseList(int eventIndex)
    {
        const Stage *doc = module_ != nullptr ? module_->stage() : nullptr;
        if (doc == nullptr || eventIndex < 0 || eventIndex >= static_cast<int>(doc->events.size())) { return; }
        const vstg::data::BossSpec &boss =
                doc->events[static_cast<std::size_t>(eventIndex)].boss;
        clampPhaseIndex(boss);
        addSection(trText("stage.inspector.section.bossPhases", "Boss phases"));

        auto *panel = new QWidget(this);
        auto *layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);
        auto *list = new QListWidget(panel);
        list->setMaximumHeight(140);
        for (std::size_t index = 0; index < boss.phases.size(); ++index)
        {
            const BossPhaseSpec &phase = boss.phases[index];
            QString detail = phase.pattern.empty()
                                 ? trText("stage.inspector.none", "—")
                                 : module_->localizedPatternName(
                                     stageditor::qs(phase.pattern));
            if (!phase.spellCard.empty()) { detail = module_->localizedSpellCardName(stageditor::qs(phase.spellCard)); }
            list->addItem(trText("stage.inspector.boss.phaseItem", "%1 · HP %2 · %3")
                .arg(static_cast<int>(index) + 1)
                .arg(phase.hp)
                .arg(detail));
        }
        if (!boss.phases.empty()) { list->setCurrentRow(phaseIndex_); }
        layout->addWidget(list);

        auto *buttons = new QHBoxLayout();
        buttons->setContentsMargins(0, 0, 0, 0);
        buttons->setSpacing(4);
        auto *addPhase = new QPushButton(trText("stage.inspector.boss.addPhase", "Add phase"), panel);
        auto *removePhase = new QPushButton(trText("stage.inspector.boss.removePhase", "Remove"), panel);
        auto *upPhase = new QPushButton(trText("stage.inspector.boss.moveUp", "Up"), panel);
        auto *downPhase = new QPushButton(trText("stage.inspector.boss.moveDown", "Down"), panel);
        buttons->addWidget(addPhase);
        buttons->addWidget(removePhase);
        buttons->addWidget(upPhase);
        buttons->addWidget(downPhase);
        buttons->addStretch(1);
        layout->addLayout(buttons);
        addWidgetRow(QString(), panel);

        QObject::connect(list, &QListWidget::currentRowChanged, this, [this](int row)
        {
            if (row < 0 || row == phaseIndex_) { return; }
            phaseIndex_ = row;
            module_->refreshInspector();
        });
        QObject::connect(addPhase, &QPushButton::clicked, this, [this, eventIndex]()
        {
            const Stage *current = module_->stage();
            if (current == nullptr) { return; }
            const int count = static_cast<int>(
                current->events[static_cast<std::size_t>(eventIndex)].boss.phases.size());
            phaseIndex_ = count;
            module_->editStage(
                [eventIndex](Stage &doc)
                {
                    auto &phases = doc.events[static_cast<std::size_t>(eventIndex)].boss.phases;
                    BossPhaseSpec phase;
                    phase.hp = 800;
                    phase.duration = 900;
                    phase.label = vstg::data::LocalizedText("Phase");
                    phases.push_back(phase);
                },
                true);
        });
        QObject::connect(removePhase, &QPushButton::clicked, this, [this, eventIndex]()
        {
            const int removed = phaseIndex_;
            phaseIndex_ = std::max(0, removed - 1);
            module_->editStage(
                [eventIndex, removed](Stage &doc)
                {
                    auto &phases = doc.events[static_cast<std::size_t>(eventIndex)].boss.phases;
                    if (removed >= 0 && removed < static_cast<int>(phases.size()))
                    {
                        phases.erase(phases.begin() + removed);
                    }
                },
                true);
        });
        QObject::connect(upPhase, &QPushButton::clicked, this, [this, eventIndex]()
        {
            const int index = phaseIndex_;
            if (index <= 0) { return; }
            module_->editStage(
                [eventIndex, index](Stage &doc)
                {
                    auto &phases = doc.events[static_cast<std::size_t>(eventIndex)].boss.phases;
                    if (index < static_cast<int>(phases.size()))
                    {
                        std::swap(phases[static_cast<std::size_t>(index)],
                                  phases[static_cast<std::size_t>(index - 1)]);
                    }
                },
                false);
            phaseIndex_ = index - 1;
            module_->refreshInspector();
        });
        QObject::connect(downPhase, &QPushButton::clicked, this, [this, eventIndex]()
        {
            const int index = phaseIndex_;
            const Stage *current = module_->stage();
            if (current == nullptr) { return; }
            const int count = static_cast<int>(
                current->events[static_cast<std::size_t>(eventIndex)].boss.phases.size());
            if (index < 0 || index + 1 >= count) { return; }
            module_->editStage(
                [eventIndex, index](Stage &doc)
                {
                    auto &phases = doc.events[static_cast<std::size_t>(eventIndex)].boss.phases;
                    if (index + 1 < static_cast<int>(phases.size()))
                    {
                        std::swap(phases[static_cast<std::size_t>(index)],
                                  phases[static_cast<std::size_t>(index + 1)]);
                    }
                },
                false);
            phaseIndex_ = index + 1;
            module_->refreshInspector();
        });

        if (boss.phases.empty())
        {
            addLabelRow(QString(), trText("stage.inspector.boss.noPhases",
                                          "No phases yet. Add one to give the boss a pattern."));
            return;
        }
        const BossPhaseSpec &phase = boss.phases[static_cast<std::size_t>(phaseIndex_)];
        addSpinBox(trText("stage.inspector.boss.phaseHp", "Phase HP"), phase.hp, 0, 10000000,
                   [this, eventIndex](int value)
                   {
                       mutatePhase(eventIndex, [value](BossPhaseSpec &spec) { spec.hp = value; });
                   });
        addSpinBox(trText("stage.inspector.boss.phaseDuration", "Phase duration"), phase.duration, 0,
                   360000,
                   [this, eventIndex](int value)
                   {
                       mutatePhase(eventIndex,
                                   [value](BossPhaseSpec &spec) { spec.duration = value; });
                   },
                   trText("stage.inspector.ticksSuffix", " ticks"));
        addWidgetRow(trText("stage.inspector.boss.phasePattern", "Phase pattern"),
                     stageditor::makeIdCombo(
                         this, patternEntries(*module_), stageditor::qs(phase.pattern),
                         trText("stage.inspector.none", "— none —"),
                         [this, eventIndex](const QString &value)
                         {
                             mutatePhase(eventIndex, [value](BossPhaseSpec &spec)
                             {
                                 spec.pattern = value.toStdString();
                             });
                         }));
        addWidgetRow(trText("stage.inspector.boss.phaseSpell", "Spell card"),
                     stageditor::makeIdCombo(
                         this, spellCardEntries(*module_), stageditor::qs(phase.spellCard),
                         trText("stage.inspector.none", "— none —"),
                         [this, eventIndex](const QString &value)
                         {
                             mutatePhase(eventIndex, [value](BossPhaseSpec &spec)
                             {
                                 spec.spellCard = value.toStdString();
                             });
                         }));
        auto *phaseLabel = new LocaleFields(phase.label, this);
        phaseLabel->setOnChanged([this, eventIndex, phaseLabel]()
        {
            const vstg::data::LocalizedText value = phaseLabel->value();
            mutatePhase(eventIndex, [value](BossPhaseSpec &spec) { spec.label = value; });
            // Rebuild so the phase list row shows the localized label immediately.
            module_->refreshInspector();
        });
        addWidgetRow(trText("stage.inspector.boss.phaseLabel", "Phase label"), phaseLabel);
    }

    // =============================================================================
    // Dialogue / spell card / music / effect / wait
    // =============================================================================

    void StageInspector::buildDialogueEditor(int eventIndex, const QString &dialogueId)
    {
        addSection(trText("stage.inspector.section.dialogue", "Dialogue"));
        const auto mutate = [this, eventIndex](const std::function<void(StageEvent &)> &change)
        {
            module_->editStage([eventIndex, change](Stage &doc)
            {
                if (eventIndex >= 0 && eventIndex < static_cast<int>(doc.events.size()))
                {
                    change(doc.events[static_cast<std::size_t>(eventIndex)]);
                }
            });
        };
        addWidgetRow(trText("stage.inspector.dialogue.document", "Dialogue document"),
                     stageditor::makeIdCombo(
                         this, dialogueEntries(*module_), dialogueId,
                         trText("stage.inspector.none", "— none —"),
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.dialogue = value.toStdString(); });
                         }));
    }

    void StageInspector::buildSpellCardEditor(int eventIndex, const QString &spellCardId)
    {
        addSection(trText("stage.inspector.section.spellCard", "Spell card"));
        const auto mutate = [this, eventIndex](const std::function<void(StageEvent &)> &change)
        {
            module_->editStage([eventIndex, change](Stage &doc)
            {
                if (eventIndex >= 0 && eventIndex < static_cast<int>(doc.events.size()))
                {
                    change(doc.events[static_cast<std::size_t>(eventIndex)]);
                }
            });
        };
        addWidgetRow(trText("stage.inspector.spellCard.document", "Spell card"),
                     stageditor::makeIdCombo(
                         this, spellCardEntries(*module_), spellCardId,
                         trText("stage.inspector.none", "— none —"),
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.spellCard = value.toStdString(); });
                         }));
    }

    void StageInspector::buildMusicEditor(int eventIndex, const QString &musicId)
    {
        addSection(trText("stage.inspector.section.music", "Music"));
        const auto mutate = [this, eventIndex](const std::function<void(StageEvent &)> &change)
        {
            module_->editStage([eventIndex, change](Stage &doc)
            {
                if (eventIndex >= 0 && eventIndex < static_cast<int>(doc.events.size()))
                {
                    change(doc.events[static_cast<std::size_t>(eventIndex)]);
                }
            });
        };
        addWidgetRow(trText("stage.inspector.music.document", "Music track"),
                     stageditor::makeIdCombo(
                         this, audioEntries(*module_, true), musicId,
                         trText("stage.inspector.none", "— none —"),
                         [mutate](const QString &value)
                         {
                             mutate([value](StageEvent &event) { event.music = value.toStdString(); });
                         }));
    }

    void StageInspector::buildEffectEditor(int eventIndex, const QString &effectId)
    {
        addSection(trText("stage.inspector.section.effect", "Effect"));
        const auto mutate = [this, eventIndex](const std::function<void(StageEvent &)> &change)
        {
            module_->editStage([eventIndex, change](Stage &doc)
            {
                if (eventIndex >= 0 && eventIndex < static_cast<int>(doc.events.size()))
                {
                    change(doc.events[static_cast<std::size_t>(eventIndex)]);
                }
            });
        };
        addWidgetRow(trText("stage.inspector.effect.id", "Effect id"),
                     stageditor::makeLineEdit(this, effectId, [mutate](const QString &value)
                     {
                         mutate([value](StageEvent &event)
                         {
                             event.effect = value.toStdString();
                         });
                     }));
    }

    void StageInspector::buildWaitEditor(int eventIndex, int duration)
    {
        addSection(trText("stage.inspector.section.wait", "Wait"));
        const auto mutate = [this, eventIndex](const std::function<void(StageEvent &)> &change)
        {
            module_->editStage([eventIndex, change](Stage &doc)
            {
                if (eventIndex >= 0 && eventIndex < static_cast<int>(doc.events.size()))
                {
                    change(doc.events[static_cast<std::size_t>(eventIndex)]);
                }
            });
        };
        addSpinBox(trText("stage.inspector.wait.duration", "Wait duration"), duration, 0, 360000,
                   [mutate](int value) { mutate([value](StageEvent &event) { event.duration = value; }); },
                   trText("stage.inspector.ticksSuffix", " ticks"));
    }
} // namespace vstg::designer

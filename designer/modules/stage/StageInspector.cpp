#include "modules/stage/StageInspector.hpp"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <climits>
#include <cstddef>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/stage/StageModule.hpp"
#include "modules/stage/StageSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    using stageditor::LocaleFields;

    namespace
    {
        using vstg::data::ContentDatabase;
        using vstg::data::Stage;
        using vstg::data::StageEventType;

        [[nodiscard]] QColor warningColor(const StageModule &module)
        {
            const ThemeManager *theme = module.theme();
            if (theme != nullptr) { return theme->color(ThemeColorRole::Warning); }
            return QColor(QStringLiteral("#e0a030"));
        }
    } // namespace

    StageInspector::StageInspector(StageModule *module, QWidget *parent)
        : PropertyGrid(parent), module_(module)
    {
        setObjectName(QStringLiteral("stageInspector"));
        rebuild();
    }

    QString StageInspector::trText(const char *key, const char *fallback) const
    {
        if (module_ != nullptr && module_->i18n() != nullptr)
        {
            return stageditor::tr(*module_->i18n(), key, fallback);
        }
        return QString::fromUtf8(fallback);
    }

    QString StageInspector::eventTypeLabel(StageEventType type) const
    {
        if (module_ == nullptr || module_->i18n() == nullptr) { return QStringLiteral("Event"); }
        return stageditor::eventTypeName(*module_->i18n(), type);
    }

    QString StageInspector::audioLabel(const QString &id) const
    {
        if (id.isEmpty()) { return QString(); }
        if (module_ == nullptr) { return id; }
        return id + QStringLiteral(" · ") + module_->localizedAudioName(id);
    }

    void StageInspector::rebuild()
    {
        clear();
        if (module_ == nullptr || module_->i18n() == nullptr) { return; }
        const Stage *doc = module_->stage();
        if (doc == nullptr)
        {
            addSection(trText("stage.inspector.stage", "Stage"));
            addLabelRow(QString(), trText("stage.inspector.noStage",
                                          "No stage is open. Select a stage in the Project panel."));
            addStretch();
            return;
        }
        buildStageSection(*doc);
        buildStageWarnings();
        const int eventIndex = module_->selectedEvent();
        if (eventIndex < 0 || eventIndex >= static_cast<int>(doc->events.size()))
        {
            addSection(trText("stage.inspector.section.event", "Event"));
            addLabelRow(QString(), trText("stage.inspector.noEvent",
                                          "Select an event in the timeline to edit it."));
        } else { buildEventSection(*doc, eventIndex); }
        addStretch();
    }

    // =============================================================================
    // Stage properties
    // =============================================================================

    void StageInspector::buildStageSection(const Stage &doc)
    {
        addSection(trText("stage.inspector.section.stage", "Stage properties"));

        auto *nameFields = new LocaleFields(doc.name, this);
        nameFields->setOnChanged([this, nameFields]()
        {
            module_->editStage([nameFields](Stage &stage) { stage.name = nameFields->value(); });
        });
        addWidgetRow(trText("stage.inspector.name", "Name"), nameFields);
        addLabelRow(trText("stage.inspector.id", "Id"), stageditor::qs(doc.id));

        // Background -----------------------------------------------------------
        QList<stageditor::ComboEntry> backgrounds;
        if (const ContentDatabase *db = module_->content(); db != nullptr)
        {
            for (const std::string &id: db->backgroundIds())
            {
                const QString key = stageditor::qs(id);
                backgrounds.append(stageditor::ComboEntry{
                    key, key + QStringLiteral(" · ") + module_->localizedBackgroundName(key)
                });
            }
        }
        addWidgetRow(trText("stage.inspector.background", "Background"),
                     stageditor::makeIdCombo(
                         this, backgrounds, stageditor::qs(doc.background),
                         trText("stage.inspector.none", "— none —"),
                         [this](const QString &value)
                         {
                             module_->editStage(
                                 [value](Stage &stage) { stage.background = value.toStdString(); });
                         }));

        // Music / boss music ---------------------------------------------------
        QList<stageditor::ComboEntry> tracks;
        for (const QString &id: module_->audioIds(true)) { tracks.append(stageditor::ComboEntry{id, audioLabel(id)}); }
        const QString none = trText("stage.inspector.none", "— none —");
        addWidgetRow(trText("stage.inspector.music", "Music"),
                     stageditor::makeIdCombo(
                         this, tracks, stageditor::qs(doc.music), none,
                         [this](const QString &value)
                         {
                             module_->editStage(
                                 [value](Stage &stage) { stage.music = value.toStdString(); });
                         }));
        addWidgetRow(trText("stage.inspector.bossMusic", "Boss music"),
                     stageditor::makeIdCombo(
                         this, tracks, stageditor::qs(doc.bossMusic), none,
                         [this](const QString &value)
                         {
                             module_->editStage(
                                 [value](Stage &stage) { stage.bossMusic = value.toStdString(); });
                         }));

        // BGM style (authorable style tag; the config module owns the rule list).
        addWidgetRow(trText("stage.inspector.bgmStyle", "BGM style"),
                     stageditor::makeEditableCombo(
                         this, {
                             QStringLiteral("calm"), QStringLiteral("battle"),
                             QStringLiteral("boss"), QStringLiteral("spell")
                         },
                         stageditor::qs(doc.bgmStyle), [this](const QString &value)
                         {
                             module_->editStage(
                                 [value](Stage &stage) { stage.bgmStyle = value.toStdString(); });
                         }));

        // Length ---------------------------------------------------------------
        auto *secondsLabel = new QLabel(this);
        secondsLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        const auto updateSeconds = [this, secondsLabel](int ticks)
        {
            const int rate = std::max(1, module_->tickRate());
            secondsLabel->setText(trText("stage.inspector.seconds", "%1 s")
                .arg(QString::number(static_cast<double>(ticks) / rate, 'f', 2)));
        };
        addWidgetRow(trText("stage.inspector.length", "Length"),
                     stageditor::makeSpin(
                         this, doc.length, 0, 360000,
                         [this, updateSeconds](int value)
                         {
                             module_->editStage(
                                 [value](Stage &stage) { stage.length = value; });
                             updateSeconds(value);
                         },
                         trText("stage.inspector.ticksSuffix", " ticks")));
        addWidgetRow(trText("stage.inspector.duration", "Duration"), secondsLabel);
        updateSeconds(doc.length);

        // Player spawn ---------------------------------------------------------
        addVector2(trText("stage.inspector.playerSpawn", "Player spawn"),
                   QPointF(doc.playerSpawn.x, doc.playerSpawn.y), 0.0, 4096.0,
                   [this](const QPointF &value)
                   {
                       module_->editStage([value](Stage &stage)
                       {
                           stage.playerSpawn = vstg::Vec2f{
                               static_cast<float>(value.x()),
                               static_cast<float>(value.y())
                           };
                       });
                   });

        // Story scene (pre-boss dialogue) -------------------------------------
        QList<stageditor::ComboEntry> scenes;
        QList<stageditor::ComboEntry> endings;
        if (const ContentDatabase *db = module_->content(); db != nullptr)
        {
            for (const std::string &storyId: db->storyIds())
            {
                const vstg::data::Story *story = db->findStory(storyId);
                if (story == nullptr) { continue; }
                for (const vstg::data::StoryScene &scene: story->scenes)
                {
                    const QString key = stageditor::qs(scene.id);
                    scenes.append(stageditor::ComboEntry{
                        key, key + QStringLiteral(" · ") + stageditor::qs(storyId)
                    });
                }
                for (const vstg::data::EndingSpec &ending: story->endings)
                {
                    const QString key = stageditor::qs(ending.id);
                    const QString title = module_->localized(ending.title);
                    endings.append(stageditor::ComboEntry{
                        key, title.isEmpty() ? key : title + QStringLiteral(" · ") + key
                    });
                }
            }
        }
        addWidgetRow(trText("stage.inspector.storyScene", "Pre-boss story scene"),
                     stageditor::makeIdCombo(
                         this, scenes, stageditor::qs(doc.storyScene), none,
                         [this](const QString &value)
                         {
                             module_->editStage(
                                 [value](Stage &stage) { stage.storyScene = value.toStdString(); });
                         }));
        addWidgetRow(trText("stage.inspector.ending", "Ending"),
                     stageditor::makeIdCombo(
                         this, endings, stageditor::qs(doc.endingId), none,
                         [this](const QString &value)
                         {
                             module_->editStage(
                                 [value](Stage &stage) { stage.endingId = value.toStdString(); });
                         }));

        // Preview-only settings ------------------------------------------------
        addSection(trText("stage.inspector.section.preview", "Preview settings"));
        QStringList difficultyItems;
        for (int index = 0; index < 4; ++index)
        {
            difficultyItems.append(stageditor::difficultyName(
                *module_->i18n(), static_cast<vstg::data::Difficulty>(index)));
        }
        addComboBox(trText("stage.inspector.difficulty", "Difficulty"), difficultyItems,
                    module_->previewDifficulty(), [this](int index) { module_->setPreviewDifficulty(index); });
        addWidgetRow(trText("stage.inspector.seed", "Random seed"),
                     stageditor::makeSpin(this, module_->previewSeed(), 0, INT_MAX,
                                          [this](int value) { module_->setPreviewSeed(value); }));
        addButtonRow(trText("stage.inspector.validate", "Reference check"),
                     trText("stage.inspector.validateNow", "Validate references now"),
                     [this]() { module_->validateReferences(); });
    }

    void StageInspector::buildStageWarnings()
    {
        if (module_ == nullptr) { return; }
        QStringList messages;
        for (const StageReferenceIssue &issue: module_->issues())
        {
            if (issue.eventIndex < 0) { messages.append(issue.message); }
        }
        if (messages.isEmpty()) { return; }
        QLabel *label = addLabelRow(trText("stage.inspector.warnings", "Warnings"),
                                    messages.join(QLatin1Char('\n')));
        label->setWordWrap(true);
        label->setStyleSheet(QStringLiteral("color: %1;").arg(warningColor(*module_).name()));
    }

    // =============================================================================
    // Selected event
    // =============================================================================

    void StageInspector::buildEventSection(const Stage &doc, int eventIndex)
    {
        const vstg::data::StageEvent &event = doc.events[static_cast<std::size_t>(eventIndex)];
        addSection(trText("stage.inspector.section.event", "Selected event"));
        addLabelRow(trText("stage.inspector.eventType", "Type"), eventTypeLabel(event.type));

        // Reference warnings first: they explain why an event may not play.
        buildEventWarnings(eventIndex);

        addWidgetRow(
            trText("stage.inspector.eventTick", "Tick"),
            stageditor::makeSpin(
                this, event.tick, 0, std::max(3600, doc.length * 2),
                [this, eventIndex](int value) { module_->moveEventToTick(eventIndex, value); },
                trText("stage.inspector.ticksSuffix", " ticks"), false));

        switch (event.type)
        {
            case StageEventType::Wave: buildWaveEditor(eventIndex, event.wave);
                break;
            case StageEventType::Boss: buildBossEditor(eventIndex, event.boss);
                break;
            case StageEventType::Dialogue: buildDialogueEditor(eventIndex, stageditor::qs(event.dialogue));
                break;
            case StageEventType::SpellCard:
                buildSpellCardEditor(eventIndex, stageditor::qs(event.spellCard));
                break;
            case StageEventType::Music: buildMusicEditor(eventIndex, stageditor::qs(event.music));
                break;
            case StageEventType::Effect: buildEffectEditor(eventIndex, stageditor::qs(event.effect));
                break;
            case StageEventType::Wait: buildWaitEditor(eventIndex, event.duration);
                break;
            case StageEventType::Clear:
                addLabelRow(QString(),
                            trText("stage.inspector.clearNote",
                                   "Marks the end of the stage: the runtime switches to the clear state."));
                break;
        }
        buildEventActions(eventIndex);
    }

    void StageInspector::buildEventWarnings(int eventIndex)
    {
        if (module_ == nullptr) { return; }
        const QStringList messages = module_->eventIssueMessages(eventIndex);
        if (messages.isEmpty()) { return; }
        QLabel *label = addLabelRow(trText("stage.inspector.eventWarnings", "Warnings"),
                                    messages.join(QLatin1Char('\n')));
        label->setWordWrap(true);
        label->setStyleSheet(QStringLiteral("color: %1;").arg(warningColor(*module_).name()));
    }

    void StageInspector::buildEventActions(int eventIndex)
    {
        (void) eventIndex;
        auto *panel = new QWidget(this);
        auto *row = new QHBoxLayout(panel);
        row->setContentsMargins(0, 4, 0, 0);
        row->setSpacing(6);
        auto *duplicate = new QPushButton(trText("stage.timeline.duplicate", "Duplicate"), panel);
        auto *remove = new QPushButton(trText("stage.timeline.delete", "Delete"), panel);
        auto *jump = new QPushButton(trText("stage.timeline.jumpTo", "Jump to"), panel);
        auto *play = new QPushButton(trText("stage.timeline.playFrom", "Play from"), panel);
        row->addWidget(duplicate);
        row->addWidget(remove);
        row->addWidget(jump);
        row->addWidget(play);
        row->addStretch(1);
        addWidgetRow(QString(), panel);

        QObject::connect(duplicate, &QPushButton::clicked, this,
                         [this]() { module_->duplicateSelectedEvent(); });
        QObject::connect(remove, &QPushButton::clicked, this,
                         [this]() { module_->deleteSelectedEvent(); });
        QObject::connect(jump, &QPushButton::clicked, this,
                         [this]() { module_->jumpToSelectedEvent(); });
        QObject::connect(play, &QPushButton::clicked, this,
                         [this]() { module_->playFromSelectedEvent(); });
    }

    // =============================================================================
    // Boss phase helpers
    // =============================================================================

    void StageInspector::clampPhaseIndex(const vstg::data::BossSpec &boss)
    {
        const int count = static_cast<int>(boss.phases.size());
        if (count == 0) { phaseIndex_ = 0; } else if (phaseIndex_ < 0) { phaseIndex_ = 0; } else if (
            phaseIndex_ >= count) { phaseIndex_ = count - 1; }
    }

    void StageInspector::mutatePhase(int eventIndex,
                                     const std::function<void(vstg::data::BossPhaseSpec &)> &mutate,
                                     bool structural)
    {
        if (module_ == nullptr || !mutate) { return; }
        const int phase = phaseIndex_;
        module_->editStage(
            [eventIndex, phase, mutate](Stage &doc)
            {
                if (eventIndex < 0 || eventIndex >= static_cast<int>(doc.events.size())) { return; }
                auto &phases = doc.events[static_cast<std::size_t>(eventIndex)].boss.phases;
                if (phase < 0 || phase >= static_cast<int>(phases.size())) { return; }
                mutate(phases[static_cast<std::size_t>(phase)]);
            },
            structural);
    }
} // namespace vstg::designer

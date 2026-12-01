#include "modules/stage/StageTimeline.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "framework/widgets/TimelineWidget.hpp"
#include "modules/stage/StageModule.hpp"
#include "modules/stage/StageSupport.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::Stage;
        using vstg::data::StageEvent;
        using vstg::data::StageEventType;

        // Displayed duration of an event block. StageEvent has no generic duration, so
        // the block shows the authored extent that matters for that event type.
        [[nodiscard]] int blockLength(const StageEvent &event)
        {
            switch (event.type)
            {
                case StageEventType::Wave:
                {
                    const int count = std::max(1, event.wave.count);
                    return std::max(30, count * std::max(1, event.wave.spawnInterval));
                }
                case StageEventType::Boss:
                {
                    int total = 0;
                    for (const vstg::data::BossPhaseSpec &phase: event.boss.phases)
                    {
                        total += std::max(60, phase.duration);
                    }
                    return total > 0 ? total : 600;
                }
                case StageEventType::Dialogue: return 180;
                case StageEventType::Music: return 240;
                case StageEventType::Effect: return 60;
                case StageEventType::SpellCard: return 300;
                case StageEventType::Wait: return std::max(1, event.duration);
                case StageEventType::Clear: return 60;
            }
            return 60;
        }
    } // namespace

    StageTimelinePanel::StageTimelinePanel(StageModule *module, ThemeManager *theme, QWidget *parent)
        : QWidget(parent), module_(module), theme_(theme) { createUi(); }

    void StageTimelinePanel::createUi()
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(2, 2, 2, 2);
        layout->setSpacing(4);

        auto *commandBar = new QHBoxLayout();
        commandBar->setContentsMargins(0, 0, 0, 0);
        commandBar->setSpacing(4);

        addTypeCombo_ = new QComboBox(this);
        addTypeCombo_->setMinimumContentsLength(10);
        addButton_ = new QPushButton(this);
        duplicateButton_ = new QPushButton(this);
        deleteButton_ = new QPushButton(this);
        jumpButton_ = new QPushButton(this);
        playButton_ = new QPushButton(this);

        commandBar->addWidget(addTypeCombo_);
        commandBar->addWidget(addButton_);
        commandBar->addSpacing(8);
        commandBar->addWidget(duplicateButton_);
        commandBar->addWidget(deleteButton_);
        commandBar->addSpacing(8);
        commandBar->addWidget(jumpButton_);
        commandBar->addWidget(playButton_);
        commandBar->addStretch(1);
        layout->addLayout(commandBar);

        view_ = new TimelineWidget(&model_, theme_, this);
        view_->setSnapTicks(1);
        view_->setFollowPlayhead(true);
        layout->addWidget(view_, 1);

        QObject::connect(addButton_, &QPushButton::clicked, this, [this]()
        {
            if (module_ == nullptr) { return; }
            const int index = std::max(0, addTypeCombo_->currentIndex());
            module_->insertEventOfType(static_cast<StageEventType>(index));
        });
        QObject::connect(duplicateButton_, &QPushButton::clicked, this, [this]()
        {
            if (module_ != nullptr) { module_->duplicateSelectedEvent(); }
        });
        QObject::connect(deleteButton_, &QPushButton::clicked, this, [this]()
        {
            if (module_ != nullptr) { module_->deleteSelectedEvent(); }
        });
        QObject::connect(jumpButton_, &QPushButton::clicked, this, [this]()
        {
            if (module_ != nullptr) { module_->jumpToSelectedEvent(); }
        });
        QObject::connect(playButton_, &QPushButton::clicked, this, [this]()
        {
            if (module_ != nullptr) { module_->playFromSelectedEvent(); }
        });

        QObject::connect(view_, &TimelineWidget::playheadMoved, this, [this](int tick)
        {
            if (module_ != nullptr) { module_->seekCanvas(tick); }
        });
        QObject::connect(view_, &TimelineWidget::playheadReleased, this, [this](int tick)
        {
            if (module_ != nullptr) { module_->seekCanvas(tick); }
        });
        QObject::connect(view_, &TimelineWidget::eventSelected, this, [this](int eventId)
        {
            if (module_ != nullptr) { module_->selectEvent(eventId - 1); }
        });
        QObject::connect(view_, &TimelineWidget::selectionChanged, this,
                         [this](const QList<int> &eventIds)
                         {
                             if (module_ != nullptr && eventIds.isEmpty() &&
                                 module_->selectedEvent() >= 0) { module_->selectEvent(-1); }
                         });
        QObject::connect(view_, &TimelineWidget::eventDoubleClicked, this, [this](int eventId)
        {
            if (module_ != nullptr)
            {
                module_->selectEvent(eventId - 1);
                module_->jumpToSelectedEvent();
            }
        });
        QObject::connect(view_, &TimelineWidget::eventMoved, this,
                         [this](int eventId, int /*newTrack*/, int newStartTick)
                         {
                             if (module_ != nullptr) { module_->moveEventToTick(eventId - 1, newStartTick); }
                         });
        QObject::connect(view_, &TimelineWidget::deleteRequested, this,
                         [this](const QList<int> &eventIds)
                         {
                             if (module_ == nullptr || eventIds.isEmpty()) { return; }
                             module_->selectEvent(eventIds.first() - 1);
                             module_->deleteSelectedEvent();
                         });
        QObject::connect(view_, &TimelineWidget::contextMenuRequested, this,
                         &StageTimelinePanel::showContextMenu);

        retranslate();
    }

    void StageTimelinePanel::retranslate()
    {
        LanguageManager *i18n = module_ != nullptr ? module_->i18n() : nullptr;
        if (i18n != nullptr)
        {
            const auto tr = [i18n](const char *key, const char *fallback)
            {
                return stageditor::tr(*i18n, key, fallback);
            };
            const int previous = addTypeCombo_->currentIndex();
            addTypeCombo_->clear();
            for (int index = 0; index < 8; ++index)
            {
                addTypeCombo_->addItem(
                    stageditor::eventTypeName(*i18n, static_cast<StageEventType>(index)));
            }
            addTypeCombo_->setCurrentIndex(std::max(0, previous));
            addButton_->setText(tr("stage.timeline.add", "Add"));
            duplicateButton_->setText(tr("stage.timeline.duplicate", "Duplicate"));
            deleteButton_->setText(tr("stage.timeline.delete", "Delete"));
            jumpButton_->setText(tr("stage.timeline.jumpTo", "Jump to"));
            playButton_->setText(tr("stage.timeline.playFrom", "Play from"));
            view_->setToolTip(tr("stage.timeline.tooltip",
                                 "Drag events to move them; drag the ruler to scrub the canvas."));
        }
        rebuild();
    }

    void StageTimelinePanel::rebuild()
    {
        if (view_ == nullptr) { return; }
        const Stage *doc = module_ != nullptr ? module_->stage() : nullptr;
        LanguageManager *i18n = module_ != nullptr ? module_->i18n() : nullptr;
        model_.clear();
        model_.setTickRate(module_ != nullptr ? module_->tickRate() : 60);
        model_.setLengthTicks(doc != nullptr ? std::max(60, doc->length) : 3600);
        if (i18n != nullptr)
        {
            for (int index = 0; index < 8; ++index)
            {
                model_.addTrack(stageditor::eventTypeName(*i18n, static_cast<StageEventType>(index)),
                                QColor());
            }
        }
        const int selected = module_ != nullptr ? module_->selectedEvent() : -1;
        const QColor warning = theme_ != nullptr
                                   ? theme_->color(ThemeColorRole::Warning)
                                   : QColor(QStringLiteral("#e0a030"));
        if (doc != nullptr && module_ != nullptr && i18n != nullptr)
        {
            for (int index = 0; index < static_cast<int>(doc->events.size()); ++index)
            {
                const StageEvent &event = doc->events[static_cast<std::size_t>(index)];
                TimelineEvent timelineEvent;
                timelineEvent.id = index + 1;
                timelineEvent.startTick = std::max(0, event.tick);
                timelineEvent.lengthTicks = blockLength(event);
                timelineEvent.label = [&]() -> QString
                {
                    switch (event.type)
                    {
                        case StageEventType::Wave:
                            return event.wave.pattern.empty()
                                       ? stageditor::tr(*i18n, "stage.event.emptyWave", "Wave")
                                       : module_->localizedPatternName(
                                           stageditor::qs(event.wave.pattern));
                        case StageEventType::Boss:
                        {
                            const QString name = module_->localized(event.boss.name);
                            if (!name.isEmpty()) { return name; }
                            return event.boss.characterId.empty()
                                       ? stageditor::tr(*i18n, "stage.event.boss", "Boss")
                                       : module_->localizedCharacterName(
                                           stageditor::qs(event.boss.characterId));
                        }
                        case StageEventType::Dialogue:
                            return event.dialogue.empty()
                                       ? stageditor::tr(*i18n, "stage.event.emptyDialogue", "Dialogue")
                                       : module_->localizedDialogueName(
                                           stageditor::qs(event.dialogue));
                        case StageEventType::Clear:
                            return stageditor::tr(*i18n, "stage.event.clear", "Stage clear");
                        case StageEventType::Music:
                            return event.music.empty()
                                       ? stageditor::tr(*i18n, "stage.event.emptyMusic", "Music")
                                       : module_->localizedAudioName(stageditor::qs(event.music));
                        case StageEventType::Effect:
                            return event.effect.empty()
                                       ? stageditor::tr(*i18n, "stage.event.emptyEffect", "Effect")
                                       : stageditor::qs(event.effect);
                        case StageEventType::SpellCard:
                            return event.spellCard.empty()
                                       ? stageditor::tr(*i18n, "stage.event.emptySpellCard",
                                                        "Spell card")
                                       : module_->localizedSpellCardName(
                                           stageditor::qs(event.spellCard));
                        case StageEventType::Wait:
                            return stageditor::tr(*i18n, "stage.event.waitFor", "Wait %1 ticks")
                                    .arg(event.duration);
                    }
                    return QString();
                }();
                if (module_->eventHasIssue(index)) { timelineEvent.color = warning; }
                timelineEvent.selected = index == selected;
                model_.addEvent(static_cast<int>(event.type), timelineEvent);
            }
        }
        view_->refresh();
        view_->setSelection(selected >= 0 ? QList<int>{selected + 1} : QList<int>());
        view_->setPlayhead(module_ != nullptr ? module_->canvasTick() : 0);
        updateCommandEnabled();
    }

    void StageTimelinePanel::setPlayhead(int tick, double fraction)
    {
        if (view_ != nullptr) { view_->setPlayhead(tick, fraction); }
    }

    void StageTimelinePanel::updateCommandEnabled()
    {
        const bool hasSelection = module_ != nullptr && module_->selectedEvent() >= 0;
        duplicateButton_->setEnabled(hasSelection);
        deleteButton_->setEnabled(hasSelection);
        jumpButton_->setEnabled(hasSelection);
        playButton_->setEnabled(hasSelection);
    }

    void StageTimelinePanel::showContextMenu(int eventId, const QPoint &globalPos)
    {
        if (module_ == nullptr) { return; }
        LanguageManager *i18n = module_->i18n();
        if (i18n == nullptr) { return; }
        const auto tr = [i18n](const char *key, const char *fallback) { return stageditor::tr(*i18n, key, fallback); };
        QMenu menu(this);
        if (eventId > 0)
        {
            module_->selectEvent(eventId - 1);
            QAction *duplicate = menu.addAction(tr("stage.timeline.duplicate", "Duplicate"));
            QAction *remove = menu.addAction(tr("stage.timeline.delete", "Delete"));
            menu.addSeparator();
            QAction *jump = menu.addAction(tr("stage.timeline.jumpTo", "Jump to"));
            QAction *play = menu.addAction(tr("stage.timeline.playFrom", "Play from"));
            const QAction *chosen = menu.exec(globalPos);
            if (chosen == duplicate) { module_->duplicateSelectedEvent(); } else if (
                chosen == remove) { module_->deleteSelectedEvent(); } else if (chosen == jump)
            {
                module_->jumpToSelectedEvent();
            } else if (chosen == play) { module_->playFromSelectedEvent(); }
            return;
        }
        QAction *addWave = menu.addAction(
            stageditor::tr(*i18n, "stage.timeline.insertWave", "Insert wave at playhead"));
        QAction *addBoss = menu.addAction(
            stageditor::tr(*i18n, "stage.timeline.insertBoss", "Insert boss at playhead"));
        const QAction *chosen = menu.exec(globalPos);
        if (chosen == addWave) { module_->insertWave(); } else if (chosen == addBoss) { module_->insertBoss(); }
    }
} // namespace vstg::designer

// StageCommands.cpp — stage event commands and canvas direct manipulation.
//
// Continuation of StageModule.cpp: the event insert/delete/duplicate/move
// commands shared by the actions, the timeline toolbar and the canvas pointer
// gestures, plus the canvas drag transaction (begin/update/end) that commits a
// single undo snapshot on release.
//
// All functions are declared in StageModule.hpp and act on the module's
// document through editStage()/pushSnapshot(), so dirty state, validation,
// timeline/inspector refresh and the preview stay consistent.

#include <algorithm>
#include <cstddef>
#include <utility>

#include <QWidget>

#include "framework/canvas/CanvasManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "modules/stage/StageInspector.hpp"
#include "modules/stage/StageModule.hpp"
#include "modules/stage/StagePreviewScene.hpp"
#include "modules/stage/StageSupport.hpp"
#include "modules/stage/StageTimeline.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    using vstg::data::ContentDatabase;
    using vstg::data::Stage;
    using vstg::data::StageEvent;
    using vstg::data::StageEventType;

    // =============================================================================
    // Commands
    // =============================================================================

    StageEvent StageModule::makeEvent(StageEventType type, int tick) const
    {
        StageEvent event;
        event.tick = std::max(0, tick);
        event.type = type;
        const ContentDatabase *db = content();
        const auto firstId = [](const std::vector<std::string> &ids) -> std::string
        {
            return ids.empty() ? std::string() : ids.front();
        };
        const auto firstMusic = [this]() -> std::string
        {
            const QStringList ids = audioIds(true);
            return ids.isEmpty() ? std::string() : ids.front().toStdString();
        };
        switch (type)
        {
            case StageEventType::Wave:
            {
                vstg::data::WaveSpec wave;
                wave.sprite = QStringLiteral("enemy_fairy").toStdString();
                wave.pattern = db != nullptr ? firstId(db->patternIds()) : std::string();
                wave.count = 5;
                wave.spawnInterval = 24;
                wave.hp = 30;
                wave.path = vstg::data::EnemyPath::LeftToRight;
                wave.start = vstg::Vec2f{80.0f, 160.0f};
                wave.end = vstg::Vec2f{880.0f, 160.0f};
                wave.speed = 1.6f;
                wave.dropItem = "point";
                event.wave = wave;
                break;
            }
            case StageEventType::Boss:
            {
                vstg::data::BossSpec boss;
                boss.name = vstg::data::LocalizedText("Boss");
                boss.hp = 3000;
                boss.enter = vstg::Vec2f{480.0f, 180.0f};
                boss.music = firstMusic();
                boss.bgmStyle = "boss";
                vstg::data::BossPhaseSpec phase;
                phase.hp = 1000;
                phase.duration = 1200;
                phase.pattern = db != nullptr ? firstId(db->patternIds()) : std::string();
                phase.label = vstg::data::LocalizedText("Phase 1");
                boss.phases.push_back(phase);
                event.boss = boss;
                break;
            }
            case StageEventType::Dialogue:
                event.dialogue = db != nullptr ? firstId(db->dialogueIds()) : std::string();
                break;
            case StageEventType::Music:
                event.music = firstMusic();
                break;
            case StageEventType::SpellCard:
                event.spellCard = db != nullptr ? firstId(db->spellCardIds()) : std::string();
                break;
            case StageEventType::Effect:
                event.effect.clear();
                break;
            case StageEventType::Wait:
                event.duration = 120;
                break;
            case StageEventType::Clear:
                break;
        }
        return event;
    }

    void StageModule::insertEvent(StageEvent event)
    {
        Stage *doc = mutableStage();
        if (doc == nullptr) { return; }
        int position = 0;
        while (position < static_cast<int>(doc->events.size()) &&
               doc->events[static_cast<std::size_t>(position)].tick <= event.tick) { ++position; }
        selectedEvent_ = position;
        editStage(
            [event = std::move(event), position](Stage &stageDoc)
            {
                const auto at = stageDoc.events.begin() + position;
                stageDoc.events.insert(at, event);
            },
            true);
    }

    void StageModule::insertEventOfType(StageEventType type) { insertEvent(makeEvent(type, canvasTick())); }

    void StageModule::insertWave() { insertEventOfType(StageEventType::Wave); }

    void StageModule::insertBoss() { insertEventOfType(StageEventType::Boss); }

    void StageModule::deleteSelectedEvent()
    {
        const Stage *doc = stage();
        if (doc == nullptr || selectedEvent_ < 0 ||
            selectedEvent_ >= static_cast<int>(doc->events.size())) { return; }
        const int index = selectedEvent_;
        const int count = static_cast<int>(doc->events.size());
        selectedEvent_ = count <= 1 ? -1 : std::min(index, count - 2);
        editStage(
            [index](Stage &stageDoc)
            {
                if (index >= 0 && index < static_cast<int>(stageDoc.events.size()))
                {
                    stageDoc.events.erase(stageDoc.events.begin() + index);
                }
            },
            true);
    }

    void StageModule::duplicateSelectedEvent()
    {
        const Stage *doc = stage();
        if (doc == nullptr || selectedEvent_ < 0 ||
            selectedEvent_ >= static_cast<int>(doc->events.size())) { return; }
        StageEvent copy = doc->events[static_cast<std::size_t>(selectedEvent_)];
        copy.tick = std::max(0, copy.tick + std::max(1, tickRate() / 2));
        insertEvent(std::move(copy));
    }

    void StageModule::moveEventToTick(int eventIndex, int newTick)
    {
        Stage *doc = mutableStage();
        if (doc == nullptr || eventIndex < 0 ||
            eventIndex >= static_cast<int>(doc->events.size())) { return; }
        newTick = stageditor::vgstgClamp(newTick, 0, std::max(1, doc->length));
        if (doc->events[static_cast<std::size_t>(eventIndex)].tick == newTick) { return; }
        Stage before = *doc;
        StageEvent event = doc->events[static_cast<std::size_t>(eventIndex)];
        event.tick = newTick;
        doc->events.erase(doc->events.begin() + eventIndex);
        int position = 0;
        while (position < static_cast<int>(doc->events.size()) &&
               doc->events[static_cast<std::size_t>(position)].tick <= newTick) { ++position; }
        doc->events.insert(doc->events.begin() + position, event);
        selectedEvent_ = position;
        pushSnapshot(before, *doc);
        afterEdit(true);
    }

    // =============================================================================
    // Canvas direct manipulation (pointer events from StagePreviewScene)
    // =============================================================================

    void StageModule::beginCanvasEventDrag(int eventIndex)
    {
        Stage *doc = mutableStage();
        if (doc == nullptr || eventIndex < 0 ||
            eventIndex >= static_cast<int>(doc->events.size())) { return; }
        canvasDragActive_ = true;
        canvasDragMoved_ = false;
        canvasDragBefore_ = *doc;
        canvasDragIndex_ = eventIndex;
        canvasDragOriginalIndex_ = eventIndex;
        canvasDragOriginalTick_ = doc->events[static_cast<std::size_t>(eventIndex)].tick;
        selectedEvent_ = eventIndex;
        if (widgetsBuilt_)
        {
            inspector_->rebuild();
            timeline_->rebuild();
        }
        if (scene_ != nullptr) { scene_->setSelectedEvent(eventIndex); }
    }

    int StageModule::updateCanvasEventDrag(int newTick)
    {
        Stage *doc = mutableStage();
        if (doc == nullptr || !canvasDragActive_ || canvasDragIndex_ < 0 ||
            canvasDragIndex_ >= static_cast<int>(doc->events.size())) { return -1; }
        newTick = stageditor::vgstgClamp(newTick, 0, std::max(1, doc->length));
        if (doc->events[static_cast<std::size_t>(canvasDragIndex_)].tick == newTick) { return canvasDragIndex_; }
        // Live, undo-free tick edit: keep the list sorted (the runtime requires it)
        // and follow the dragged event to its new index. One snapshot is pushed on
        // release by endCanvasEventDrag().
        StageEvent event = doc->events[static_cast<std::size_t>(canvasDragIndex_)];
        event.tick = newTick;
        doc->events.erase(doc->events.begin() + canvasDragIndex_);
        int position = 0;
        while (position < static_cast<int>(doc->events.size()) &&
               doc->events[static_cast<std::size_t>(position)].tick <= newTick) { ++position; }
        doc->events.insert(doc->events.begin() + position, event);
        canvasDragIndex_ = position;
        canvasDragMoved_ = true;
        selectedEvent_ = position;
        computeIssues();
        if (widgetsBuilt_) { timeline_->rebuild(); }
        if (scene_ != nullptr) { scene_->setSelectedEvent(position); }
        schedulePreviewRefresh();
        notifyIssues();
        return position;
    }

    void StageModule::endCanvasEventDrag(bool commit)
    {
        if (!canvasDragActive_) { return; }
        const bool moved = canvasDragMoved_;
        const int index = canvasDragIndex_;
        canvasDragActive_ = false;
        canvasDragMoved_ = false;
        canvasDragIndex_ = -1;
        Stage *doc = mutableStage();
        if (doc == nullptr) { return; }
        if (!moved)
        {
            // Click-to-select gesture: nothing changed, nothing to undo.
            return;
        }
        if (!commit)
        {
            *doc = canvasDragBefore_;
            selectedEvent_ = canvasDragOriginalIndex_;
            computeIssues();
            refreshDocumentUi();
            return;
        }
        pushSnapshot(canvasDragBefore_, *doc);
        selectedEvent_ = index;
        afterEdit(true);
    }

    int StageModule::canvasDragTick() const
    {
        const Stage *doc = stage();
        if (doc != nullptr && canvasDragIndex_ >= 0 &&
            canvasDragIndex_ < static_cast<int>(doc->events.size()))
        {
            return doc->events[static_cast<std::size_t>(canvasDragIndex_)].tick;
        }
        return -1;
    }

    void StageModule::focusInspector()
    {
        if (!widgetsBuilt_) { return; }
        inspector_->rebuild();
        inspector_->setFocus(Qt::OtherFocusReason);
        if (i18n() != nullptr)
        {
            reportStatus(stageditor::tr(*i18n(), "stage.canvas.inspectorFocused",
                                        "Event inspector focused."));
        }
    }

    void StageModule::jumpToSelectedEvent()
    {
        const Stage *doc = stage();
        if (doc == nullptr || selectedEvent_ < 0 ||
            selectedEvent_ >= static_cast<int>(doc->events.size())) { return; }
        const int tick = doc->events[static_cast<std::size_t>(selectedEvent_)].tick;
        seekCanvas(tick);
        if (context().status)
        {
            context().status(stageditor::tr(*i18n(), "stage.status.jumped", "Jumped to tick %1")
                .arg(tick));
        }
    }

    void StageModule::playFromSelectedEvent()
    {
        const Stage *doc = stage();
        if (doc == nullptr || selectedEvent_ < 0 ||
            selectedEvent_ >= static_cast<int>(doc->events.size())) { return; }
        const int tick = doc->events[static_cast<std::size_t>(selectedEvent_)].tick;
        seekCanvas(tick);
        if (context().canvas != nullptr) { context().canvas->setPaused(false); }
        if (context().status)
        {
            context().status(
                stageditor::tr(*i18n(), "stage.status.playingFrom", "Playing from tick %1").arg(tick));
        }
    }

    void StageModule::validateReferences()
    {
        computeIssues();
        if (i18n() == nullptr) { return; }
        if (issues_.isEmpty())
        {
            reportStatus(stageditor::tr(*i18n(), "stage.validate.ok", "All stage references resolve."));
            return;
        }
        reportStatus(
            stageditor::tr(*i18n(), "stage.validate.issues", "%1 missing reference(s) in this stage.")
            .arg(issues_.size()));
        if (widgetsBuilt_)
        {
            inspector_->rebuild();
            timeline_->rebuild();
        }
    }

    void StageModule::notifyIssues()
    {
        if (context().status == nullptr || i18n() == nullptr) { return; }
        if (selectedEvent_ >= 0)
        {
            const QStringList messages = eventIssueMessages(selectedEvent_);
            if (!messages.isEmpty())
            {
                context().status(messages.join(QStringLiteral(" · ")));
                return;
            }
        }
        if (!issues_.isEmpty())
        {
            context().status(
                stageditor::tr(*i18n(), "stage.warning.count", "%1 stage reference warning(s)")
                .arg(issues_.size()));
        }
    }

    void StageModule::reportStatus(const QString &message)
    {
        if (context().status != nullptr && !message.isEmpty()) { context().status(message); }
    }
} // namespace vstg::designer

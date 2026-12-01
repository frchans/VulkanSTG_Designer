#pragma once

// =============================================================================
// TimelineModel — plain data model behind TimelineWidget.
//
// A timeline is a list of tracks; every track holds tick-based events (spawns,
// pattern changes, camera moves, ...). The model is intentionally a dumb,
// non-QObject container: modules own it, mutate it through their document /
// undo system and then ask the view to refresh(). Events use a stable integer
// id, which is what TimelineWidget reports through its signals.
//
//   TimelineModel model;
//   const int track = model.addTrack(tr("Enemy spawns"), QColor("#63a8ff"));
//   TimelineEvent event;
//   event.startTick = 120;
//   event.lengthTicks = 60;
//   event.label = tr("Boss intro");
//   const int id = model.addEvent(track, event);
// =============================================================================

#include <QColor>
#include <QList>
#include <QString>
#include <QVariant>

namespace vstg::designer
{
    // One block on a track. id is assigned by TimelineModel when added with id < 0.
    struct TimelineEvent
    {
        int id{-1};
        int startTick{0};
        int lengthTicks{60};
        QString label;
        QColor color; // invalid => use the track colour
        bool selected{false};
        QVariant userData; // module-specific back reference

        [[nodiscard]] int endTick() const noexcept { return startTick + qMax(1, lengthTicks); }
        [[nodiscard]] bool containsTick(int tick) const noexcept { return tick >= startTick && tick < endTick(); }
    };

    struct TimelineTrack
    {
        QString name;
        QColor color; // invalid => TimelineWidget derives a stable colour
        bool muted{false};
        QList<TimelineEvent> events;

        [[nodiscard]] bool containsEvent(int eventId) const
        {
            for (const TimelineEvent &event: events) { if (event.id == eventId) { return true; } }
            return false;
        }

        [[nodiscard]] TimelineEvent *findEvent(int eventId)
        {
            for (TimelineEvent &event: events) { if (event.id == eventId) { return &event; } }
            return nullptr;
        }

        [[nodiscard]] const TimelineEvent *findEvent(int eventId) const
        {
            for (const TimelineEvent &event: events) { if (event.id == eventId) { return &event; } }
            return nullptr;
        }
    };

    class TimelineModel
    {
    public:
        TimelineModel() = default;

        void clear();

        // ---- Tracks ------------------------------------------------------------
        // Appends a track and returns its index.
        int addTrack(const QString &name, const QColor &color = QColor());

        bool removeTrack(int index);

        [[nodiscard]] int trackCount() const noexcept { return static_cast<int>(tracks_.size()); }
        [[nodiscard]] bool isValidTrack(int index) const noexcept { return index >= 0 && index < trackCount(); }
        // Invalid indexes return a shared empty track so iteration/painting code
        // stays branch-free; callers that mutate must check isValidTrack() first.
        TimelineTrack &track(int index);

        [[nodiscard]] const TimelineTrack &track(int index) const;

        // ---- Timing ------------------------------------------------------------
        void setLengthTicks(int ticks);

        [[nodiscard]] int lengthTicks() const noexcept { return lengthTicks_; }

        void setTickRate(int ticksPerSecond);

        [[nodiscard]] int tickRate() const noexcept { return tickRate_; }

        // ---- Events ------------------------------------------------------------
        // Adds event to track trackIndex; a negative event.id is replaced by a
        // fresh id. Returns the effective id, or -1 when the track is invalid.
        int addEvent(int trackIndex, TimelineEvent event);

        bool removeEvent(int eventId);

        [[nodiscard]] TimelineEvent *findEvent(int eventId);

        [[nodiscard]] const TimelineEvent *findEvent(int eventId) const;

        // Track index holding eventId, or -1.
        [[nodiscard]] int trackOfEvent(int eventId) const;

        // Id that will be assigned to the next event added with id < 0. Ids are
        // monotonic within a model instance and never reused, so a stale selection
        // can never alias a newly created event.
        [[nodiscard]] int nextEventId() const noexcept { return nextEventId_; }

    private:
        QList<TimelineTrack> tracks_;
        int lengthTicks_{3600};
        int tickRate_{60};
        int nextEventId_{1};
    };

    // ---------------------------------------------------------------------------
    // Inline implementation
    // ---------------------------------------------------------------------------

    inline void TimelineModel::clear()
    {
        tracks_.clear();
        lengthTicks_ = 3600;
        tickRate_ = 60;
        nextEventId_ = 1;
    }

    inline int TimelineModel::addTrack(const QString &name, const QColor &color)
    {
        TimelineTrack track;
        track.name = name;
        track.color = color;
        tracks_.append(track);
        return trackCount() - 1;
    }

    inline bool TimelineModel::removeTrack(int index)
    {
        if (!isValidTrack(index)) { return false; }
        tracks_.removeAt(index);
        return true;
    }

    inline TimelineTrack &TimelineModel::track(int index)
    {
        static TimelineTrack empty;
        if (!isValidTrack(index)) { return empty; }
        return tracks_[index];
    }

    inline const TimelineTrack &TimelineModel::track(int index) const
    {
        return const_cast<TimelineModel *>(this)->track(index);
    }

    inline void TimelineModel::setLengthTicks(int ticks) { lengthTicks_ = qMax(1, ticks); }

    inline void TimelineModel::setTickRate(int ticksPerSecond) { tickRate_ = qMax(1, ticksPerSecond); }

    inline int TimelineModel::addEvent(int trackIndex, TimelineEvent event)
    {
        if (!isValidTrack(trackIndex)) { return -1; }
        if (event.id < 0) { event.id = nextEventId_++; } else if (event.id >= nextEventId_)
        {
            // Callers that restore a document may supply explicit ids; keep the
            // generated-id space ahead of them.
            nextEventId_ = event.id + 1;
        }
        event.startTick = qMax(0, event.startTick);
        event.lengthTicks = qMax(1, event.lengthTicks);
        tracks_[trackIndex].events.append(event);
        return event.id;
    }

    inline bool TimelineModel::removeEvent(int eventId)
    {
        for (TimelineTrack &track: tracks_)
        {
            for (qsizetype i = 0; i < track.events.size(); ++i)
            {
                if (track.events.at(i).id == eventId)
                {
                    track.events.removeAt(i);
                    return true;
                }
            }
        }
        return false;
    }

    inline TimelineEvent *TimelineModel::findEvent(int eventId)
    {
        for (TimelineTrack &track: tracks_) { if (TimelineEvent *event = track.findEvent(eventId)) { return event; } }
        return nullptr;
    }

    inline const TimelineEvent *TimelineModel::findEvent(int eventId) const
    {
        for (const TimelineTrack &track: tracks_)
        {
            if (const TimelineEvent *event = track.findEvent(eventId)) { return event; }
        }
        return nullptr;
    }

    inline int TimelineModel::trackOfEvent(int eventId) const
    {
        for (int i = 0; i < trackCount(); ++i) { if (tracks_.at(i).containsEvent(eventId)) { return i; } }
        return -1;
    }
} // namespace vstg::designer

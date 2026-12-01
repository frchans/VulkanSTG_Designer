#pragma once

// =============================================================================
// DanmakuInspector — the Danmaku editor's inspector dock.
//
// A PropertyGrid with two sections:
//   1. Pattern: localized name (5 locales), id, loop flag, timeline length and
//      the emitter list with add/clone/remove/move commands.
//   2. The selected emitter: timing (type, startTick, duration, interval,
//      count), motion (angle/spread/speed/jitter/accel/maxSpeed/
//      angularVelocity/spinPerWave), aim (mode/spread/lead ticks), origin,
//      the inline BulletSpec (sprite/colour/size/hitbox/graze/lifetime/shape)
//      and the schema-v2 references (shapeId / motionId / laserId /
//      advancedId, each with a "none" option).
//
// Values are written through DanmakuModule::editPattern(), which owns the undo
// snapshot, dirty tracking and the live preview refresh.
// =============================================================================

#include <QStringList>

#include <functional>

#include "framework/widgets/PropertyGrid.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    class DanmakuModule;

    class DanmakuInspector final : public PropertyGrid
    {
        Q_OBJECT

    public:
        explicit DanmakuInspector(DanmakuModule *module, QWidget *parent = nullptr);

        void rebuild();

        void retranslate() { rebuild(); }

    private:
        // Implemented in DanmakuInspector.cpp.
        void buildPatternSection(const vstg::data::DanmakuPattern &pattern);

        void buildEmitterList();

        void buildEmitterHeader(int emitterIndex, const vstg::data::EmitterSpec &emitter);

        void buildPreviewIssue();

        // Implemented in DanmakuEmitterEditor.cpp.
        void buildEmitterTiming(int emitterIndex, const vstg::data::EmitterSpec &emitter);

        void buildEmitterMotion(int emitterIndex, const vstg::data::EmitterSpec &emitter);

        void buildEmitterAim(int emitterIndex, const vstg::data::EmitterSpec &emitter);

        void buildEmitterOrigin(int emitterIndex, const vstg::data::EmitterSpec &emitter);

        void buildBulletSection(int emitterIndex, const vstg::data::EmitterSpec &emitter);

        void buildReferenceSection(int emitterIndex, const vstg::data::EmitterSpec &emitter);

        void buildEmitterIssues(int emitterIndex);

        [[nodiscard]] QString trText(const char *key, const char *fallback) const;

        DanmakuModule *module_{nullptr};
    };
} // namespace vstg::designer

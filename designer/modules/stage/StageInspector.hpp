#pragma once

// =============================================================================
// StageInspector — the Stage editor's inspector dock.
//
// A PropertyGrid that renders two sections:
//   1. Stage properties: localized name, id, background, music/boss music, BGM
//      style, length (+ seconds), player spawn, story scene, ending, preview
//      difficulty/seed and the reference warnings for the stage header.
//   2. The selected event's editor: Wave / Boss (+ phase list) / Dialogue /
//      SpellCard / Music / Effect / Wait, plus reference warnings and the
//      duplicate/delete/jump/play commands.
//
// Values are written through StageModule::editStage(); structural edits rebuild
// the grid (PropertyGrid::clear() detaches rows with deleteLater, so a rebuild
// from inside a row callback is safe).
// =============================================================================

#include <QStringList>

#include <functional>

#include "framework/widgets/PropertyGrid.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    class StageModule;

    class StageInspector final : public PropertyGrid
    {
        Q_OBJECT

    public:
        explicit StageInspector(StageModule *module, QWidget *parent = nullptr);

        // Rebuilds every row from the current document and selection.
        void rebuild();

        void retranslate() { rebuild(); }

    private:
        // ---- sections ----------------------------------------------------------
        void buildStageSection(const vstg::data::Stage &stage);

        void buildStageWarnings();

        void buildEventSection(const vstg::data::Stage &stage, int eventIndex);

        // ---- per event type (implemented in StageEventEditor.cpp) -------------
        void buildWaveEditor(int eventIndex, const vstg::data::WaveSpec &wave);

        void buildBossEditor(int eventIndex, const vstg::data::BossSpec &boss);

        void buildBossPhaseList(int eventIndex);

        void buildDialogueEditor(int eventIndex, const QString &dialogueId);

        void buildSpellCardEditor(int eventIndex, const QString &spellCardId);

        void buildMusicEditor(int eventIndex, const QString &musicId);

        void buildEffectEditor(int eventIndex, const QString &effectId);

        void buildWaitEditor(int eventIndex, int duration);

        void buildEventWarnings(int eventIndex);

        void buildEventActions(int eventIndex);

        // ---- helpers -----------------------------------------------------------
        [[nodiscard]] QString trText(const char *key, const char *fallback) const;

        [[nodiscard]] QString eventTypeLabel(vstg::data::StageEventType type) const;

        [[nodiscard]] QString audioLabel(const QString &id) const;

        /** Applies the currently selected boss phase index safely. */
        void mutatePhase(int eventIndex, const std::function<void(vstg::data::BossPhaseSpec &)> &mutate,
                         bool structural = false);

        void clampPhaseIndex(const vstg::data::BossSpec &boss);

        StageModule *module_{nullptr};
        int phaseIndex_{0};
    };
} // namespace vstg::designer

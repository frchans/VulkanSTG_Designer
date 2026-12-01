#pragma once

// =============================================================================
// Small shared helpers for the Audio module.
//
// Category labels are localized editor UI strings (the engine category ids stay
// English in JSON); title helpers resolve LocalizedText with the id fallback the
// project tree also uses.
// =============================================================================

#include <QString>
#include <QStringList>

#include "vstg/data/Types.hpp"

namespace vstg::data
{
    class ContentDatabase;
}

namespace vstg::designer
{
    class LanguageManager;
    class Project;

    // Localized display label for an audio category ("Music", "SFX", ...).
    [[nodiscard]] QString audioCategoryLabel(const LanguageManager &i18n,
                                             vstg::data::AudioCategory category);

    // Same labels in enum order (Music, SFX, Ambience, Voice).
    [[nodiscard]] QStringList audioCategoryLabels(const LanguageManager &i18n);

    // Localized title with the document id as fallback.
    [[nodiscard]] QString audioDisplayTitle(const vstg::data::AudioAsset &asset,
                                            const QString &locale);

    // "1:30" for a tick count at `tickRate` ticks/second (empty when ticks <= 0).
    [[nodiscard]] QString audioDurationText(int ticks, int tickRate);

    // Joined style tags ("battle, boss") or "-" when empty.
    [[nodiscard]] QString audioTagsText(const vstg::data::AudioAsset &asset);

    // Ticks per second from the project's game manifest (defaults to 60).
    [[nodiscard]] int audioTickRate(const vstg::data::ContentDatabase *content);

    // Absolute file path on disk for a content-relative audio path.
    [[nodiscard]] QString audioAbsolutePath(const Project *project, const QString &contentRelative);
} // namespace vstg::designer

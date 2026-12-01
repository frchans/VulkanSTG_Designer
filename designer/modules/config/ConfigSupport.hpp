#pragma once

// =============================================================================
// Shared helpers for the Game Config module.
//
// The editor edits one GameConfig document at a time. These helpers centralize
// the localized labels for the enums the config uses and the canonical gameplay
// action / logical-button mapping so the inspector, the preview card and the
// runtime summary cannot drift apart.
// =============================================================================

#include <QString>
#include <QStringList>

#include <vector>

#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    class LanguageManager;
    class Project;

    // Localized labels for enums stored in GameConfig.
    [[nodiscard]] QString resolutionModeLabel(const LanguageManager &i18n,
                                              vstg::data::ResolutionMode mode);

    [[nodiscard]] QStringList resolutionModeLabels(const LanguageManager &i18n);

    [[nodiscard]] QString difficultyLabel(const LanguageManager &i18n,
                                          vstg::data::Difficulty difficulty);

    [[nodiscard]] QStringList difficultyLabels(const LanguageManager &i18n);

    [[nodiscard]] QString audioCategoryShortLabel(const LanguageManager &i18n,
                                                  vstg::data::AudioCategory category);

    // Gameplay actions a KeyBinding may drive, in the runtime's canonical order.
    [[nodiscard]] QStringList gameplayActionIds();

    [[nodiscard]] QString gameplayActionLabel(const LanguageManager &i18n, const QString &actionId);

    // Default platform-independent key code for a gameplay action (WASD / Z / X /
    // Shift / Esc / Enter, matching the generated project's bindings).
    [[nodiscard]] int defaultKeyCodeForAction(const QString &actionId);

    // Human readable name of a platform-independent key code ("W", "Esc", "Shift",
    // "Enter", ...). Code 0 means unbound and renders as "-".
    [[nodiscard]] QString keyCodeName(int code);

    // Qt key code -> platform-independent key code (0 when not representable).
    [[nodiscard]] int keyCodeFromQtKey(int qtKey);

    // Arrow key mode labels ("Arrows move, buttons shoot" / "Arrows shoot (Touhou)").
    [[nodiscard]] QStringList arrowKeyModeLabels(const LanguageManager &i18n);

    // The GameConfig the runtime will read: manifest.gameConfig when it exists,
    // otherwise the first authored configuration (nullptr when there is none).
    [[nodiscard]] vstg::data::GameConfig *activeGameConfig(vstg::data::ContentDatabase * content);

    [[nodiscard]] const vstg::data::GameConfig *activeGameConfig(
        const vstg::data::ContentDatabase *content);

    // Ids of a document type prefixed with a localized "(none)" entry; the index
    // helpers keep combo boxes in sync with the stored id.
    [[nodiscard]] QStringList documentIdChoices(const vstg::data::ContentDatabase *content,
                                                vstg::data::DocumentType type);

    [[nodiscard]] int documentIdIndex(const QStringList &choices, const std::string &id);

    // Default key bindings for a freshly created config (engine defaults).
    [[nodiscard]] std::vector<vstg::data::KeyBinding> defaultKeyBindings();
} // namespace vstg::designer

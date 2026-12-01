#pragma once

// =============================================================================
// Shared helpers for the in-game Fonts module.
//
// FontSpec uses plain ids for locale coverage ("en", "zh-CN", ...) and usage
// tags ("ui", "hud", "story", "ending", "splash"); the editor shows localized
// labels for both and resolves content-relative font files against Content/.
// =============================================================================

#include <QString>
#include <QStringList>

#include <string>

#include "vstg/data/Types.hpp"

namespace vstg::data
{
    class ContentDatabase;
}

namespace vstg::designer
{
    class LanguageManager;
    class Project;

    // The five shipped content locales, in engine order.
    [[nodiscard]] QStringList fontLocaleIds();

    // Native language name of a locale code ("简体中文" for zh-CN).
    [[nodiscard]] QString fontLocaleNativeName(const QString &code);

    // Locale code for an index in fontLocaleIds() order ("" when out of range).
    [[nodiscard]] QString fontLocaleIdAt(int index);

    // Usage tag ids in canonical order: ui, hud, story, ending, splash.
    [[nodiscard]] QStringList fontUsageIds();

    // Localized label for a usage tag ("User interface", "HUD", ...).
    [[nodiscard]] QString fontUsageLabel(const LanguageManager &i18n, const QString &usageId);

    // Localized font name with the document id fallback.
    [[nodiscard]] QString fontDisplayName(const vstg::data::FontSpec &font, const QString &locale);

    // Absolute path of a content-relative font file.
    [[nodiscard]] QString fontAbsolutePath(const Project *project, const QString &contentRelative);

    // Short specimen lines for a locale (2 short multiline samples each).
    [[nodiscard]] QStringList fontSampleLines(const std::string &locale);

    // True when the font declares coverage for the locale.
    [[nodiscard]] bool fontCoversLocale(const vstg::data::FontSpec &font, const std::string &locale);

    // Tick rate of the project's game manifest (informational for line metrics).
    [[nodiscard]] int fontEditorTickRate(const vstg::data::ContentDatabase *content);
} // namespace vstg::designer

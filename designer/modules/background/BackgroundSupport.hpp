#pragma once

// =============================================================================
// BackgroundSupport — small shared helpers of the Background editor.
//
// The Inspector and the canvas PreviewScene both need to resolve the display
// name of a background document and to convert between the engine's linear
// Color values and QColor (used by the PropertyGrid colour swatches). Keeping
// those helpers here avoids duplicating the locale fallback rules in two files.
// =============================================================================

#include <QColor>
#include <QString>

#include <cstdint>

#include "vstg/data/Types.hpp"

namespace vstg::designer::backgroundeditor
{
    // Active locale, then English, then the document id.
    [[nodiscard]] QString displayName(const vstg::data::Background &background,
                                      const QString &locale);

    // Engine Color <-> QColor. QColor is sRGB, the engine stores linear RGBA in
    // the [0, 1] range; the conversion is a straight component copy because the
    // authored values are treated as sRGB throughout the Designer (matching
    // ColorButton and the other inspectors).
    [[nodiscard]] QColor toQColor(const vstg::Color &color);

    [[nodiscard]] vstg::Color toColor(const QColor &color);

    // Deterministic [0, 1) hash used by the star-field preview; identical to the
    // engine renderer's hash01() so the canvas matches the running game.
    [[nodiscard]] float hash01(std::uint32_t seed);
} // namespace vstg::designer::backgroundeditor

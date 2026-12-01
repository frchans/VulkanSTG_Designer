#pragma once

// =============================================================================
// CanvasGeometry — pure geometry for the canvas resolution simulation.
//
// The Designer canvas hosts one render surface whose *simulated frame* (the
// window resolution the user picked) may differ from the *content size* an
// editor preview authors its pixels in (e.g. a 1280x720 sidebar layout). This
// header owns the (scale, offset) pair that places content inside that frame, so
// the math is testable without a Vulkan instance or a widget:
//
//     content pixel (x, y)  ->  (x, y) * scale + offset
//
// Identity is returned whenever the two sizes match, which is the default: the
// frame follows the active scene, so nothing is ever rescaled unless the user
// explicitly asked for another resolution.
// =============================================================================

#include <QSize>

#include <algorithm>
#include <cmath>

#include "vstg/core/Math.hpp"
#include "vstg/gfx/Renderer.hpp"

namespace vstg::designer
{
    // Places a scene authored at one logical size inside the simulated frame.
    struct CanvasContentTransform
    {
        vstg::Vec2f scale{1.0f, 1.0f};
        vstg::Vec2f offset{0.0f, 0.0f};

        [[nodiscard]] bool identity() const noexcept
        {
            return scale.x == 1.0f && scale.y == 1.0f && offset.x == 0.0f && offset.y == 0.0f;
        }

        // Applied to a content-space point, in the same order as the renderer applies
        // it to every vertex.
        [[nodiscard]] vstg::Vec2f apply(vstg::Vec2f content) const noexcept
        {
            return vstg::Vec2f{content.x * scale.x + offset.x, content.y * scale.y + offset.y};
        }
    };

    // Fits `content` into `frame` with the requested scaling mode:
    //   * Letterbox   — uniform scale, centered (black bars on the odd axis),
    //   * Stretch     — independent x/y scale so the content fills the frame,
    //   * IntegerScale— whole-number upscale when the frame is larger, otherwise fit.
    [[nodiscard]] inline CanvasContentTransform computeContentTransform(
        const QSize &content, const QSize &frame, vstg::gfx::ContentScaling scaling)
    {
        CanvasContentTransform result;
        const float contentWidth = static_cast<float>(content.width());
        const float contentHeight = static_cast<float>(content.height());
        const float frameWidth = static_cast<float>(std::max(1, frame.width()));
        const float frameHeight = static_cast<float>(std::max(1, frame.height()));
        if (!(contentWidth > 0.0f) || !(contentHeight > 0.0f)) { return result; }
        if (std::fabs(contentWidth - frameWidth) < 0.5f &&
            std::fabs(contentHeight - frameHeight) < 0.5f)
        {
            return result;
        }
        switch (scaling)
        {
            case vstg::gfx::ContentScaling::Stretch:
                result.scale = vstg::Vec2f{frameWidth / contentWidth, frameHeight / contentHeight};
                break;
            case vstg::gfx::ContentScaling::IntegerScale:
            {
                // Whole-number upscaling only when the frame is bigger; a frame smaller
                // than the content has to fit instead (integer < 1 would crop).
                const float raw = std::min(frameWidth / contentWidth, frameHeight / contentHeight);
                const float snapped = raw >= 1.0f ? std::floor(raw) : raw;
                result.scale = vstg::Vec2f{snapped, snapped};
                break;
            }
            case vstg::gfx::ContentScaling::Letterbox:
            default:
            {
                const float scale = std::min(frameWidth / contentWidth, frameHeight / contentHeight);
                result.scale = vstg::Vec2f{scale, scale};
                break;
            }
        }
        result.offset = vstg::Vec2f{
            (frameWidth - contentWidth * result.scale.x) * 0.5f,
            (frameHeight - contentHeight * result.scale.y) * 0.5f
        };
        return result;
    }
} // namespace vstg::designer

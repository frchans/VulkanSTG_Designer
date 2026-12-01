#pragma once

// =============================================================================
// AudioPreviewScene — the Audio module's view on the single Vulkan canvas.
//
// The scene is a compact "audition card" for the selected AudioAsset:
//   * the project's splash / title screen background is rendered behind it
//     (gradient + stars from the referenced Background document),
//   * track title / id / category / path / loop & fade settings / style tags,
//   * a deterministic waveform placeholder (seeded from the asset path, so it is
//     stable while the inspector is rebuilt) with fade-in/out and loop regions,
//   * the canvas playhead sweeps the waveform so playback timing is visible.
//
// Drawing happens inside the canvas frame (PreviewScene contract); the scene
// never touches Vulkan or opens a window. The text overlay uses the renderer's
// embedded ASCII font, so localized CJK titles fall back to English/id here —
// the real glyph rendering lives in the in-game Fonts module preview.
// =============================================================================

#include <QSize>
#include <QString>

#include <cstdint>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    class LanguageManager;

    class AudioPreviewScene final : public PreviewScene
    {
    public:
        explicit AudioPreviewScene(const LanguageManager *i18n);

        // Sets the asset to show. `absoluteFile` is the resolved content path used
        // to report whether the audio file is present. Copies are kept on purpose:
        // the scene must never hold a ContentDatabase pointer across edits.
        void setAsset(const vstg::data::AudioAsset &asset, const QString &absoluteFile);

        void clear();

        void setPlaybackState(bool playing, bool paused);

        [[nodiscard]] QString previewName() const override;

        [[nodiscard]] QSize logicalSize() const override;

        [[nodiscard]] bool usesTimeline() const override { return true; }

        [[nodiscard]] int timelineLength() const override;

        void seek(int tick) override;

        void advance(int tick) override;

        void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                  double interpolation) override;

        [[nodiscard]] QString statusLine(int tick) const override;

    private:
        void drawBackground(vstg::gfx::Renderer2D &renderer, const PreviewServices &services);

        void drawCard(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                      float width);

        void drawWaveform(vstg::gfx::Renderer2D &renderer, float width, float height);

        const LanguageManager *i18n_{nullptr};
        vstg::data::AudioAsset asset_{};
        QString absoluteFile_{};
        bool hasAsset_{false};
        bool playing_{false};
        bool paused_{false};
        int tick_{0};
    };
} // namespace vstg::designer

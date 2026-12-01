#pragma once

// =============================================================================
// ConfigPreviewScene — the Game Config module's canvas view.
//
// The scene draws the *real* game screen layout (playfield + optional sidebar /
// PC-98 bottom info bar) from the edited GameConfig, at the layout's derived
// canvas size, so switching presets or editing custom geometry changes the canvas
// resolution immediately. Inside the playfield it shows the summary board
// creators sanity check before running the game (display/scaling, audio levels,
// BGM style rules, key bindings, gameplay values, startup flow); the sidebar
// shows the sidebar title/texture, a sample HUD and the binding list, matching
// what the generated game renders there.
//
// Uses only the canvas renderer (embedded ASCII font for the card labels), so
// ids/numbers stay verbatim and localized CJK canvas labels fall back to English
// instead of rendering replacement glyphs.
// =============================================================================

#include <QSize>
#include <QString>

#include <string>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    class LanguageManager;

    class ConfigPreviewScene final : public PreviewScene
    {
    public:
        explicit ConfigPreviewScene(const LanguageManager *i18n);

        void setConfig(const vstg::data::GameConfig &config);

        void clear();

        [[nodiscard]] QString previewName() const override;

        [[nodiscard]] QSize logicalSize() const override;

        [[nodiscard]] bool usesTimeline() const override { return false; }
        [[nodiscard]] int timelineLength() const override { return 1; }

        void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                  double interpolation) override;

        [[nodiscard]] QString statusLine(int tick) const override;

    private:
        void drawPlayfield(vstg::gfx::Renderer2D &renderer, const vstg::data::ScreenLayoutMetrics &layout,
                           float width) const;

        void drawSidebar(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                         const vstg::data::ScreenLayoutMetrics &layout) const;

        void drawChrome(vstg::gfx::Renderer2D &renderer, const vstg::data::ScreenLayoutMetrics &layout,
                        float width, float height) const;

        [[nodiscard]] QString text(const char *key, const char *fallback) const;

        [[nodiscard]] QString sidebarTitle() const;

        const LanguageManager *i18n_{nullptr};
        vstg::data::GameConfig config_{};
        bool hasConfig_{false};
    };
} // namespace vstg::designer

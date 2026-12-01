#include "modules/config/ConfigPreviewScene.hpp"

#include <QStringList>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "framework/i18n/LanguageManager.hpp"
#include "modules/config/ConfigSupport.hpp"
#include "vstg/core/Math.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/gfx/Renderer.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::Color;
        using vstg::Rect;
        using vstg::Vec2f;
        using vstg::data::KeyBinding;
        using vstg::data::ScreenLayoutMetrics;

        constexpr float kDesignWidth = 960.0f;
        constexpr float kDesignHeight = 720.0f;

        QString asciiOnly(const QString &text)
        {
            for (const QChar character: text)
            {
                if (character.unicode() < 0x20 || character.unicode() > 0x7E) { return {}; }
            }
            return text;
        }

        std::string resolutionModeName(vstg::data::ResolutionMode mode)
        {
            switch (mode)
            {
                case vstg::data::ResolutionMode::Letterbox: return "Letterbox";
                case vstg::data::ResolutionMode::Stretch: return "Stretch";
                case vstg::data::ResolutionMode::IntegerScale: return "IntegerScale";
            }
            return "?";
        }

        std::string difficultyName(vstg::data::Difficulty difficulty)
        {
            switch (difficulty)
            {
                case vstg::data::Difficulty::Easy: return "Easy";
                case vstg::data::Difficulty::Normal: return "Normal";
                case vstg::data::Difficulty::Hard: return "Hard";
                case vstg::data::Difficulty::Lunatic: return "Lunatic";
            }
            return "?";
        }

        QString percent(float value)
        {
            return QStringLiteral("%1%").arg(static_cast<int>(std::lround(value * 100.0f)));
        }

        QString orNone(const std::string &id)
        {
            return id.empty() ? QStringLiteral("(none)") : QString::fromStdString(id);
        }
    } // namespace

    ConfigPreviewScene::ConfigPreviewScene(const LanguageManager *i18n) : i18n_(i18n) {}

    void ConfigPreviewScene::setConfig(const vstg::data::GameConfig &config)
    {
        config_ = config;
        hasConfig_ = true;
    }

    void ConfigPreviewScene::clear() { hasConfig_ = false; }

    QString ConfigPreviewScene::text(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (i18n_ == nullptr) { return english; }
        const QString translated = i18n_->translate(QString::fromUtf8(key), english);
        const QString ascii = asciiOnly(translated);
        return ascii.isEmpty() ? english : ascii;
    }

    QString ConfigPreviewScene::sidebarTitle() const
    {
        const QString locale = i18n_ != nullptr ? i18n_->locale() : QStringLiteral("en");
        const QString active =
                asciiOnly(QString::fromStdString(config_.layout.sidebarTitle.resolve(locale.toStdString())));
        if (!active.isEmpty()) { return active; }
        const QString english =
                asciiOnly(QString::fromStdString(config_.layout.sidebarTitle.resolve("en")));
        if (!english.isEmpty()) { return english; }
        return text("config.layout.sidebarFallback", "SIDEBAR");
    }

    QString ConfigPreviewScene::previewName() const { return text("config.preview.name", "Game Config Summary"); }

    QSize ConfigPreviewScene::logicalSize() const
    {
        if (hasConfig_)
        {
            const ScreenLayoutMetrics layout = vstg::data::layoutMetrics(config_.layout);
            if (layout.canvasWidth > 0 && layout.canvasHeight > 0)
            {
                return QSize(layout.canvasWidth, layout.canvasHeight);
            }
        }
        if (config_.logicalWidth > 0 && config_.logicalHeight > 0)
        {
            return QSize(config_.logicalWidth, config_.logicalHeight);
        }
        return QSize(960, 720);
    }

    void ConfigPreviewScene::draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                                  double interpolation)
    {
        (void) interpolation;
        const ScreenLayoutMetrics layout =
                hasConfig_ ? vstg::data::layoutMetrics(config_.layout) : ScreenLayoutMetrics{};
        const float width = static_cast<float>(std::max(1, layout.canvasWidth));
        const float height = static_cast<float>(std::max(1, layout.canvasHeight));

        // Canvas backdrop (visible when a custom layout leaves margins).
        renderer.drawGradient(Rect{0.0f, 0.0f, width, height}, Color{0.055f, 0.06f, 0.075f, 1.0f},
                              Color{0.035f, 0.038f, 0.05f, 1.0f});
        for (float x = 0.0f; x < width; x += 48.0f)
        {
            renderer.drawLine(Vec2f{x, 0.0f}, Vec2f{x, height}, 1.0f, Color{0.5f, 0.55f, 0.85f, 0.04f});
        }
        for (float y = 0.0f; y < height; y += 48.0f)
        {
            renderer.drawLine(Vec2f{0.0f, y}, Vec2f{width, y}, 1.0f, Color{0.5f, 0.55f, 0.85f, 0.04f});
        }

        if (!hasConfig_)
        {
            const std::string message =
                    text("config.preview.empty", "No game configuration selected.").toStdString();
            const Vec2f size = renderer.measureText(message, 1.5f);
            renderer.drawText(message, Vec2f{(width - size.x) * 0.5f, height * 0.5f}, 1.5f,
                              Color{0.85f, 0.87f, 0.95f, 0.9f});
            return;
        }

        drawPlayfield(renderer, layout, width);
        if (layout.sidebarVisible) { drawSidebar(renderer, services, layout); }
        drawChrome(renderer, layout, width, height);
    }

    void ConfigPreviewScene::drawPlayfield(vstg::gfx::Renderer2D &renderer,
                                           const ScreenLayoutMetrics &layout, float width) const
    {
        (void) width;
        const Rect playfield = layout.playfield;
        if (playfield.w <= 0.0f || playfield.h <= 0.0f) { return; }
        renderer.drawGradient(playfield, Color{0.03f, 0.035f, 0.07f, 1.0f},
                              Color{0.075f, 0.05f, 0.13f, 1.0f});
        // Faint playfield grid so the authored playfield size is visible.
        for (float gx = 48.0f; gx < playfield.w; gx += 48.0f)
        {
            renderer.drawLine(Vec2f{playfield.x + gx, playfield.y},
                              Vec2f{playfield.x + gx, playfield.bottom()}, 1.0f,
                              Color{0.5f, 0.55f, 0.85f, 0.05f});
        }
        for (float gy = 48.0f; gy < playfield.h; gy += 48.0f)
        {
            renderer.drawLine(Vec2f{playfield.x, playfield.y + gy},
                              Vec2f{playfield.right(), playfield.y + gy}, 1.0f,
                              Color{0.5f, 0.55f, 0.85f, 0.05f});
        }

        const float sx = playfield.w / kDesignWidth;
        const float sy = playfield.h / kDesignHeight;
        const float textScale = std::clamp(std::min(sx, sy), 0.8f, 1.5f);
        const auto scaled = [&](float x, float y, float w, float h)
        {
            return Rect{playfield.x + x * sx, playfield.y + y * sy, w * sx, h * sy};
        };

        const Color panelColor{0.015f, 0.02f, 0.05f, 0.72f};
        const Color borderColor{0.42f, 0.47f, 0.80f, 0.50f};
        const Color titleColor{0.78f, 0.83f, 0.98f, 0.95f};
        const Color labelColor{0.58f, 0.63f, 0.80f, 0.9f};
        const Color valueColor{0.92f, 0.95f, 1.0f, 0.95f};

        const float titleScale = textScale * 1.25f;
        const float rowScale = textScale;
        const float rowStep = 21.0f * sy;
        const auto drawPanel = [&](const Rect &rect, const QString &panelTitle)
        {
            renderer.drawRect(rect, panelColor);
            renderer.drawRectOutline(rect, 1.0f, borderColor);
            renderer.drawText(panelTitle.toStdString(),
                              Vec2f{rect.x + 12.0f * sx, rect.y + 10.0f * sy}, titleScale, titleColor);
        };
        float y = 0.0f;
        const auto drawRow = [&](const Rect &rect, const std::string &label, const std::string &value)
        {
            renderer.drawText(label, Vec2f{rect.x + 12.0f * sx, y}, rowScale, labelColor);
            renderer.drawText(value, Vec2f{rect.x + 112.0f * sx, y}, rowScale, valueColor);
            y += rowStep;
        };

        // ---- Header -----------------------------------------------------------
        const Rect header = scaled(20.0f, 14.0f, 920.0f, 58.0f);
        renderer.drawRect(header, panelColor);
        renderer.drawRectOutline(header, 1.5f, borderColor);
        const QString title = QStringLiteral("%1  %2")
                .arg(text("config.preview.title", "Game Config"),
                     QString::fromStdString(config_.id));
        renderer.drawText(title.toStdString(),
                          Vec2f{header.x + 14.0f * sx, header.y + 10.0f * sy}, textScale * 1.9f,
                          Color{1.0f, 0.96f, 0.86f, 1.0f});
        const std::string headerLine =
        (std::to_string(config_.logicalWidth) + " x " + std::to_string(config_.logicalHeight) +
         "  |  " + resolutionModeName(config_.resolutionMode) + "  |  " +
         (config_.vsync ? std::string("vsync on") : std::string("vsync off")) + "  |  " +
         (config_.frameRateLimit > 0
              ? std::to_string(config_.frameRateLimit) + " fps"
              : std::string("unlimited")));
        renderer.drawText(headerLine, Vec2f{header.x + 14.0f * sx, header.y + 36.0f * sy},
                          rowScale, Color{0.80f, 0.85f, 0.98f, 0.9f});

        // ---- Display ----------------------------------------------------------
        const Rect display = scaled(20.0f, 82.0f, 450.0f, 128.0f);
        drawPanel(display, text("config.preview.display", "Display"));
        y = display.y + 32.0f * sy;
        drawRow(display, "logical",
                (std::to_string(config_.logicalWidth) + " x " + std::to_string(config_.logicalHeight)));
        drawRow(display, "mode", resolutionModeName(config_.resolutionMode));
        drawRow(display, "frame limit",
                config_.frameRateLimit > 0
                    ? (std::to_string(config_.frameRateLimit) + " fps")
                    : std::string("unlimited"));
        drawRow(display, "integer scale", config_.integerScaling ? "on" : "off");

        // ---- Audio ------------------------------------------------------------
        const Rect audio = scaled(20.0f, 222.0f, 450.0f, 146.0f);
        drawPanel(audio, text("config.preview.audio", "Audio"));
        y = audio.y + 32.0f * sy;
        drawRow(audio, "master", percent(config_.masterVolume).toStdString());
        drawRow(audio, "music", percent(config_.musicVolume).toStdString());
        drawRow(audio, "sfx", percent(config_.sfxVolume).toStdString());
        drawRow(audio, "voice", percent(config_.voiceVolume).toStdString());
        drawRow(audio, "bgm fade", (std::to_string(config_.bgmFadeTicks) + " ticks" +
                                    (config_.bgmCrossFade ? " (crossfade)" : " (cut)")));

        // ---- BGM style rules --------------------------------------------------
        const Rect bgm = scaled(20.0f, 380.0f, 450.0f, 168.0f);
        drawPanel(bgm, text("config.preview.bgm", "BGM style rules"));
        y = bgm.y + 32.0f * sy;
        if (config_.bgmStyles.empty())
        {
            renderer.drawText("no rules - falls back to style-tagged music",
                              Vec2f{bgm.x + 12.0f * sx, y}, rowScale, labelColor);
        } else
        {
            std::size_t visible = 0;
            for (const vstg::data::BgmStyleRule &rule: config_.bgmStyles)
            {
                if (y + rowStep > bgm.bottom() - 12.0f * sy) { break; }
                const std::string line =
                        rule.style + " -> " + (rule.trackId.empty() ? std::string("(none)") : rule.trackId) +
                        "   p" + std::to_string(rule.priority) + "  " +
                        std::to_string(rule.fadeTicks) + "t";
                renderer.drawText(line, Vec2f{bgm.x + 12.0f * sx, y}, rowScale, valueColor);
                y += rowStep;
                ++visible;
            }
            if (visible < config_.bgmStyles.size())
            {
                renderer.drawText("+" + std::to_string(config_.bgmStyles.size() - visible) + " more",
                                  Vec2f{bgm.x + 12.0f * sx, y}, rowScale, labelColor);
            }
        }

        // ---- Key bindings -----------------------------------------------------
        const Rect input = scaled(490.0f, 82.0f, 450.0f, 286.0f);
        drawPanel(input, text("config.preview.input", "Key bindings"));
        y = input.y + 30.0f * sy;
        if (config_.keyBindings.empty())
        {
            renderer.drawText("no key bindings authored", Vec2f{input.x + 12.0f * sx, y}, rowScale,
                              labelColor);
        } else
        {
            for (const KeyBinding &binding: config_.keyBindings)
            {
                if (y + rowStep > input.bottom() - 10.0f * sy) { break; }
                const std::string primary = keyCodeName(binding.primary).toStdString();
                const std::string secondary = keyCodeName(binding.secondary).toStdString();
                std::string value = primary;
                if (!secondary.empty() && secondary != "-") { value += " / " + secondary; }
                renderer.drawText(binding.action, Vec2f{input.x + 12.0f * sx, y}, rowScale, labelColor);
                renderer.drawText(value, Vec2f{input.x + 120.0f * sx, y}, rowScale, valueColor);
                y += rowStep;
            }
        }

        // ---- Gameplay ---------------------------------------------------------
        const Rect gameplay = scaled(490.0f, 382.0f, 450.0f, 120.0f);
        drawPanel(gameplay, text("config.preview.gameplay", "Gameplay"));
        y = gameplay.y + 32.0f * sy;
        drawRow(gameplay, "lives / bombs",
                std::to_string(config_.startingLives) + " / " + std::to_string(config_.startingBombs));
        drawRow(gameplay, "difficulty", difficultyName(config_.defaultDifficulty));
        drawRow(gameplay, "hitbox",
                (config_.showHitbox ? std::string("shown") : std::string("hidden")) + "  x" +
                QString::number(config_.hitboxVisualScale, 'f', 2).toStdString());
        drawRow(gameplay, "continues", std::to_string(config_.continueCount));

        // ---- Startup flow -----------------------------------------------------
        const Rect startup = scaled(490.0f, 516.0f, 450.0f, 100.0f);
        drawPanel(startup, text("config.preview.startup", "Startup flow"));
        y = startup.y + 32.0f * sy;
        renderer.drawText("flow: " + orNone(config_.splashScreen).toStdString() + " -> " +
                          orNone(config_.titleScreen).toStdString() + " -> " +
                          orNone(config_.startupStage).toStdString(),
                          Vec2f{startup.x + 12.0f * sx, y}, rowScale, valueColor);
        y += rowStep;
        renderer.drawText("story: " + orNone(config_.story).toStdString() + " | font: " +
                          orNone(config_.defaultFont).toStdString() + " | ending: " +
                          orNone(config_.endingScreen).toStdString(),
                          Vec2f{startup.x + 12.0f * sx, y}, rowScale, labelColor);
    }

    void ConfigPreviewScene::drawSidebar(vstg::gfx::Renderer2D &renderer,
                                         const PreviewServices &services,
                                         const ScreenLayoutMetrics &layout) const
    {
        const Rect sidebar = layout.sidebar;
        if (sidebar.w <= 0.0f || sidebar.h <= 0.0f) { return; }
        bool textured = false;
        if (!config_.layout.sidebarTexture.empty() && services.assets != nullptr)
        {
            const vstg::TextureHandle handle = services.assets->load(config_.layout.sidebarTexture);
            if (handle != vstg::gfx::kInvalidTexture)
            {
                renderer.drawSprite(handle, sidebar);
                renderer.drawRect(sidebar, Color{0.0f, 0.0f, 0.0f, 0.35f});
                textured = true;
            }
        }
        if (!textured)
        {
            const vstg::Color color = config_.layout.sidebarColor;
            renderer.drawRect(sidebar, Color{color.r, color.g, color.b, color.a});
        }
        renderer.drawRectOutline(sidebar, 1.5f, Color{0.80f, 0.70f, 0.45f, 0.75f});

        // The sidebar is rendered in real sidebar pixels. Vertical sidebars are tall
        // and narrow (text scales with their width); PC-98 style bottom bars are wide
        // and short, so their text must be much smaller to fit six HUD columns.
        const bool vertical = sidebar.h >= sidebar.w;
        const float textScale = vertical
                                    ? std::clamp(std::min(sidebar.w, sidebar.h) / 22.0f, 1.0f, 2.4f)
                                    : std::clamp(sidebar.h / 110.0f, 1.0f, 1.45f);
        const float titleScale = vertical ? textScale * 1.35f : textScale * 1.15f;
        const Color titleColor{1.0f, 0.93f, 0.72f, 1.0f};
        const Color labelColor{0.80f, 0.84f, 0.94f, 0.95f};
        const Color valueColor{1.0f, 1.0f, 1.0f, 0.98f};

        renderer.drawText(sidebarTitle().toStdString(),
                          Vec2f{sidebar.x + 12.0f, sidebar.y + 10.0f}, titleScale, titleColor);

        const auto hudRow = [&](float x, float y, const std::string &label, const std::string &value)
        {
            renderer.drawText(label, Vec2f{x, y}, textScale, labelColor);
            const Vec2f labelSize = renderer.measureText(label, textScale);
            renderer.drawText(value, Vec2f{x + labelSize.x + 10.0f, y}, textScale, valueColor);
        };

        struct HudSample
        {
            const char *key;
            const char *fallback;
            std::string value;
        };
        const std::vector<HudSample> samples = {
            {"config.layout.hud.hiscore", "HI-SCORE", "00123400"},
            {"config.layout.hud.score", "SCORE", "00001230"},
            {"config.layout.hud.lives", "LIVES", std::to_string(config_.startingLives)},
            {"config.layout.hud.bombs", "BOMBS", std::to_string(config_.startingBombs)},
            {"config.layout.hud.power", "POWER", "4.00"},
            {"config.layout.hud.graze", "GRAZE", "128"},
        };
        if (config_.layout.drawSidebarHud)
        {
            if (!vertical || sidebar.w < 300.0f)
            {
                // PC-98 style bottom bar: HUD entries in columns (one row when wide).
                const int perRow = sidebar.w >= 900.0f ? 6 : 3;
                const float columnWidth = (sidebar.w - 24.0f) / static_cast<float>(perRow);
                for (std::size_t index = 0; index < samples.size(); ++index)
                {
                    const int row = static_cast<int>(index) / perRow;
                    const int column = static_cast<int>(index) % perRow;
                    const float columnX = sidebar.x + 12.0f + static_cast<float>(column) * columnWidth;
                    const float y = sidebar.y + 12.0f + titleScale * 14.0f +
                                    static_cast<float>(row) * textScale * 15.0f;
                    hudRow(columnX, y, text(samples[index].key, samples[index].fallback).toStdString(),
                           samples[index].value);
                }
            } else
            {
                float y = sidebar.y + 16.0f + textScale * 26.0f;
                for (const HudSample &sample: samples)
                {
                    hudRow(sidebar.x + 12.0f, y,
                           text(sample.key, sample.fallback).toStdString(), sample.value);
                    y += textScale * 15.0f;
                }
                // Vertical sidebars have room for the binding list, like the game HUD.
                y += textScale * 8.0f;
                renderer.drawText(text("config.layout.sidebarBindings", "CONTROLS").toStdString(),
                                  Vec2f{sidebar.x + 12.0f, y}, textScale * 1.1f, titleColor);
                y += textScale * 16.0f;
                for (const KeyBinding &binding: config_.keyBindings)
                {
                    if (y + textScale * 14.0f > sidebar.bottom() - 34.0f) { break; }
                    std::string value = keyCodeName(binding.primary).toStdString();
                    const std::string secondary = keyCodeName(binding.secondary).toStdString();
                    if (!secondary.empty() && secondary != "-") { value += "/" + secondary; }
                    hudRow(sidebar.x + 12.0f, y, binding.action, value);
                    y += textScale * 13.5f;
                }
            }
        } else
        {
            renderer.drawText(text("config.layout.sidebarHudOff", "sidebar HUD disabled").toStdString(),
                              Vec2f{sidebar.x + 12.0f, sidebar.y + 16.0f + textScale * 26.0f},
                              textScale, labelColor);
        }

        if (!config_.layout.hudOverlayScreen.empty())
        {
            const std::string overlay = "overlay: " + config_.layout.hudOverlayScreen;
            const float overlayScale = textScale * 0.9f;
            const Vec2f overlaySize = renderer.measureText(overlay, overlayScale);
            // Vertical sidebars put the overlay note bottom-left (the canvas status
            // line owns the screen bottom-right); wide PC-98 bars put it top-right
            // so it never collides with the HUD columns.
            const Vec2f overlayPos =
                    vertical
                        ? Vec2f{
                            sidebar.right() - 12.0f - overlaySize.x,
                            sidebar.y + 10.0f + titleScale * 16.0f
                        }
                        : Vec2f{sidebar.right() - 12.0f - overlaySize.x, sidebar.y + 10.0f};
            renderer.drawText(overlay, overlayPos, overlayScale, Color{0.62f, 0.88f, 1.0f, 0.9f});
        }
    }

    void ConfigPreviewScene::drawChrome(vstg::gfx::Renderer2D &renderer,
                                        const ScreenLayoutMetrics &layout, float width,
                                        float height) const
    {
        const Rect playfield = layout.playfield;
        renderer.drawRectOutline(playfield, 1.5f, Color{0.55f, 0.62f, 0.98f, 0.85f});
        renderer.drawText(text("config.layout.playfieldTag", "PLAYFIELD").toStdString(),
                          Vec2f{playfield.x + 8.0f, playfield.y + 6.0f}, 1.0f,
                          Color{0.55f, 0.62f, 0.98f, 0.8f});
        if (layout.sidebarVisible) { renderer.drawRectOutline(layout.sidebar, 1.5f, Color{0.85f, 0.75f, 0.45f, 0.8f}); }

        const QString presetName = [this]()
        {
            if (config_.layout.preset == "full_canvas")
            {
                return text("config.layout.preset.fullCanvas", "Full canvas");
            }
            if (config_.layout.preset == "touhou_classic")
            {
                return text("config.layout.preset.touhouClassic", "Touhou classic");
            }
            if (config_.layout.preset == "touhou_wide")
            {
                return text("config.layout.preset.touhouWide", "Touhou wide");
            }
            if (config_.layout.preset == "pc98_classic")
            {
                return text("config.layout.preset.pc98Classic", "PC-98 classic");
            }
            return text("config.layout.preset.custom", "Custom");
        }();
        const QString info =
                QStringLiteral("%1  |  canvas %2 x %3  |  playfield %4 x %5")
                .arg(presetName)
                .arg(layout.canvasWidth)
                .arg(layout.canvasHeight)
                .arg(static_cast<int>(layout.playfield.w))
                .arg(static_cast<int>(layout.playfield.h));
        renderer.drawText(text("config.layout.presetTag", "LAYOUT").toStdString(),
                          Vec2f{playfield.x + 8.0f, playfield.bottom() - 16.0f}, 1.0f,
                          Color{0.55f, 0.62f, 0.98f, 0.8f});
        const Vec2f presetSize = renderer.measureText(info.toStdString(), 1.05f);
        renderer.drawText(info.toStdString(),
                          Vec2f{playfield.right() - 8.0f - presetSize.x, playfield.bottom() - 17.0f},
                          1.05f, Color{0.82f, 0.86f, 0.98f, 0.9f});

        if (config_.layout.showFrameBorder)
        {
            renderer.drawRectOutline(Rect{3.0f, 3.0f, width - 6.0f, height - 6.0f}, 5.0f,
                                     Color{0.82f, 0.68f, 0.30f, 0.9f});
            renderer.drawRectOutline(Rect{9.0f, 9.0f, width - 18.0f, height - 18.0f}, 1.0f,
                                     Color{0.82f, 0.68f, 0.30f, 0.55f});
        }
    }

    QString ConfigPreviewScene::statusLine(int tick) const
    {
        (void) tick;
        if (!hasConfig_) { return text("config.preview.noSelection", "Game Config: no configuration selected"); }
        const ScreenLayoutMetrics layout = vstg::data::layoutMetrics(config_.layout);
        return QStringLiteral("%1 | %2 | canvas %3x%4 | playfield %5x%6%7")
                .arg(QString::fromStdString(config_.id),
                     QString::fromStdString(config_.layout.preset))
                .arg(layout.canvasWidth)
                .arg(layout.canvasHeight)
                .arg(static_cast<int>(layout.playfield.w))
                .arg(static_cast<int>(layout.playfield.h))
                .arg(layout.sidebarVisible ? QStringLiteral(" + sidebar") : QString());
    }
} // namespace vstg::designer

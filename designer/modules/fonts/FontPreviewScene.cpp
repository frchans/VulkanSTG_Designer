#include "modules/fonts/FontPreviewScene.hpp"

#include <QStringList>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

#include "framework/i18n/LanguageManager.hpp"
#include "modules/fonts/FontsSupport.hpp"
#include "vstg/core/Math.hpp"
#include "vstg/core/Utf8.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/gfx/Font.hpp"
#include "vstg/gfx/Renderer.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::Color;
        using vstg::Rect;
        using vstg::Vec2f;

        constexpr float kMargin = 36.0f;
        constexpr float kCardGap = 14.0f;
        constexpr float kHeaderTop = 26.0f;
        constexpr float kHeaderHeight = 126.0f;
        constexpr float kBodyTop = kHeaderTop + kHeaderHeight + kCardGap;
        constexpr float kBodyBottom = 74.0f;

        QString asciiOnly(const QString &text)
        {
            for (const QChar character: text)
            {
                if (character.unicode() < 0x20 || character.unicode() > 0x7E) { return {}; }
            }
            return text;
        }

        // Representative code point used to verify that a font really contains glyphs
        // for a locale (declared coverage and actual glyphs can disagree).
        std::uint32_t probeCodepoint(const std::string &locale)
        {
            if (locale == "zh-CN") return 0x6C38u; // 永
            if (locale == "zh-TW") return 0x9AD4u; // 體
            if (locale == "ja") return 0x3042u; // あ
            if (locale == "ko") return 0xD55Cu; // 한
            return 0x0041u; // A
        }

        QString shortError(const QString &error, int maxLength = 60)
        {
            const QString singleLine = error.simplified();
            return singleLine.size() > maxLength
                       ? singleLine.left(maxLength - 1) + QChar(0x2026)
                       : singleLine;
        }
    } // namespace

    FontPreviewScene::FontPreviewScene(const LanguageManager *i18n) : i18n_(i18n) {}

    QString FontPreviewScene::text(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (i18n_ == nullptr) { return english; }
        const QString translated = i18n_->translate(QString::fromUtf8(key), english);
        const QString ascii = asciiOnly(translated);
        return ascii.isEmpty() ? english : ascii;
    }

    QString FontPreviewScene::displayName() const
    {
        const QString locale = i18n_ != nullptr ? i18n_->locale() : QStringLiteral("en");
        const QString active = asciiOnly(QString::fromStdString(font_.name.resolve(locale.toStdString())));
        if (!active.isEmpty()) { return active; }
        const QString english = asciiOnly(QString::fromStdString(font_.name.resolve("en")));
        return english.isEmpty() ? QString::fromStdString(font_.id) : english;
    }

    void FontPreviewScene::setFont(const vstg::data::FontSpec &font, const QString &absoluteFile,
                                   bool fileExists)
    {
        const int pixelSize = std::clamp(static_cast<int>(std::lround(font.pixelSize)), 4, 512);
        const bool changed = !hasFont_ || loadedFile_ != absoluteFile.toStdString() ||
                             loadedPixelSize_ != pixelSize || loadedPixelArt_ != font.pixelArt;
        font_ = font;
        absoluteFile_ = absoluteFile;
        fileExists_ = fileExists;
        hasFont_ = true;
        if (changed)
        {
            gameFont_ = nullptr;
            loadAttempted_ = false;
            lastFontError_.clear();
        }
    }

    void FontPreviewScene::clear()
    {
        hasFont_ = false;
        fileExists_ = false;
        absoluteFile_.clear();
        gameFont_ = nullptr;
        loadAttempted_ = false;
        lastFontError_.clear();
    }

    void FontPreviewScene::onDetached()
    {
        // FontLibrary (and therefore every GameFont) belongs to the canvas window.
        gameFont_ = nullptr;
        loadAttempted_ = false;
    }

    void FontPreviewScene::onProjectReloaded()
    {
        gameFont_ = nullptr;
        loadAttempted_ = false;
        lastFontError_.clear();
    }

    QString FontPreviewScene::previewName() const { return text("fonts.preview.name", "Font Specimen"); }

    QSize FontPreviewScene::logicalSize() const { return QSize(960, 720); }

    void FontPreviewScene::ensureFont(const PreviewServices &services)
    {
        if (!hasFont_ || services.fonts == nullptr || absoluteFile_.isEmpty()) { return; }
        const int pixelSize = std::clamp(static_cast<int>(std::lround(font_.pixelSize)), 4, 512);
        const std::string file = absoluteFile_.toStdString();
        if (gameFont_ != nullptr && loadedFile_ == file && loadedPixelSize_ == pixelSize &&
            loadedPixelArt_ == font_.pixelArt) { return; }
        if (loadAttempted_ &&loadedFile_ == file && loadedPixelSize_ == pixelSize &&
                                            loadedPixelArt_ == font_.pixelArt)
        {
            return; // previous load failed; keep the fallback rendering
        }
        loadedFile_ = file;
        loadedPixelSize_ = pixelSize;
        loadedPixelArt_ = font_.pixelArt;
        loadAttempted_ = true;
        vstg::gfx::FontRequest request;
        request.file = std::filesystem::path(file);
        request.pixelSize = pixelSize;
        request.pixelArt = font_.pixelArt;
        request.hinting = true;
        gameFont_ = services.fonts->load(request);
        lastFontError_ = gameFont_ != nullptr
                             ? QString()
                             : QString::fromStdString(services.fonts->lastError());
    }

    void FontPreviewScene::draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                                double interpolation)
    {
        (void) interpolation;
        const int width = renderer.logicalWidth() > 0 ? renderer.logicalWidth() : 960;
        const int height = renderer.logicalHeight() > 0 ? renderer.logicalHeight() : 720;
        const float w = static_cast<float>(width);
        const float h = static_cast<float>(height);

        drawBackground(renderer);
        if (!hasFont_)
        {
            const std::string message =
                    text("fonts.preview.empty", "Select an in-game font in the font library.").toStdString();
            const Vec2f size = renderer.measureText(message, 1.5f);
            renderer.drawText(message, Vec2f{(w - size.x) * 0.5f, h * 0.5f}, 1.5f,
                              Color{0.85f, 0.87f, 0.95f, 0.9f});
            return;
        }
        ensureFont(services);
        drawHeader(renderer, w);
        drawSpecimen(renderer, w, h);
        drawMetrics(renderer, w, h);
        drawFooter(renderer, w, h);
    }

    void FontPreviewScene::drawBackground(vstg::gfx::Renderer2D &renderer) const
    {
        const int width = renderer.logicalWidth() > 0 ? renderer.logicalWidth() : 960;
        const int height = renderer.logicalHeight() > 0 ? renderer.logicalHeight() : 720;
        renderer.drawGradient(Rect{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)},
                              Color{0.025f, 0.03f, 0.06f, 1.0f}, Color{0.07f, 0.05f, 0.13f, 1.0f});
        // Faint metric grid so glyph heights are easy to judge.
        const Color grid{0.5f, 0.55f, 0.85f, 0.06f};
        for (float x = 0.0f; x < static_cast<float>(width); x += 48.0f)
        {
            renderer.drawLine(Vec2f{x, 0.0f}, Vec2f{x, static_cast<float>(height)}, 1.0f, grid);
        }
        for (float y = 0.0f; y < static_cast<float>(height); y += 48.0f)
        {
            renderer.drawLine(Vec2f{0.0f, y}, Vec2f{static_cast<float>(width), y}, 1.0f, grid);
        }
    }

    void FontPreviewScene::drawHeader(vstg::gfx::Renderer2D &renderer, float width) const
    {
        const Rect card{kMargin, kHeaderTop, width - kMargin * 2.0f, kHeaderHeight};
        renderer.drawRect(card, Color{0.015f, 0.02f, 0.05f, 0.78f});
        renderer.drawRectOutline(card, 1.5f, Color{0.45f, 0.50f, 0.85f, 0.55f});

        renderer.drawText(displayName().toStdString(), Vec2f{card.x + 18.0f, card.y + 14.0f}, 2.4f,
                          Color{1.0f, 0.96f, 0.88f, 1.0f});
        const std::string idLine = "id: " + font_.id;
        renderer.drawText(idLine, Vec2f{card.x + 18.0f, card.y + 46.0f}, 1.15f,
                          Color{0.68f, 0.74f, 0.90f, 0.9f});

        const Color labelColor{0.58f, 0.64f, 0.82f, 0.9f};
        const Color valueColor{0.90f, 0.93f, 1.0f, 0.95f};
        const float leftX = card.x + 18.0f;
        const float rightX = card.x + card.w * 0.54f;
        float yLeft = card.y + 66.0f;
        float yRight = card.y + 66.0f;
        const float step = 18.0f;
        const auto row = [&](float x, float &y, const std::string &label, const std::string &value)
        {
            renderer.drawText(label, Vec2f{x, y}, 1.15f, labelColor);
            renderer.drawText(value, Vec2f{x + 100.0f, y}, 1.15f, valueColor);
            y += step;
        };
        row(leftX, yLeft, "family", asciiOnly(QString::fromStdString(font_.family)).toStdString());
        row(leftX, yLeft, "file",
            asciiOnly(QString::fromStdString(font_.file)).toStdString());
        row(leftX, yLeft, "size", std::to_string(static_cast<int>(std::lround(font_.pixelSize))) + " px");
        const float lineHeightPx =
                static_cast<float>(std::lround(font_.pixelSize * std::max(0.5f, font_.lineHeight)));
        row(leftX, yLeft, "lineHeight",
            QStringLiteral("%1 x = %2 px")
            .arg(font_.lineHeight, 0, 'f', 2)
            .arg(lineHeightPx, 0, 'f', 0)
            .toStdString());
        row(rightX, yRight, "weight", std::to_string(font_.weight));
        row(rightX, yRight, "italic", font_.italic ? "yes" : "no");
        row(rightX, yRight, "pixelArt",
            font_.pixelArt ? "ON (thresholded)" : "off (anti-aliased)");
        row(rightX, yRight, "letterSpacing",
            QStringLiteral("%1 px").arg(font_.letterSpacing, 0, 'f', 2).toStdString());

        if (!fileExists_)
        {
            renderer.drawText("font file not found under Content/ - import it or fix the path",
                              Vec2f{rightX, card.bottom() - 20.0f}, 1.1f,
                              Color{1.0f, 0.52f, 0.42f, 0.95f});
        } else if (gameFont_ == nullptr)
        {
            renderer.drawText("font could not be loaded - showing embedded fallback text",
                              Vec2f{rightX, card.bottom() - 20.0f}, 1.1f,
                              Color{1.0f, 0.72f, 0.35f, 0.95f});
        }
    }

    void FontPreviewScene::drawSpecimen(vstg::gfx::Renderer2D &renderer, float width,
                                        float height) const
    {
        const float usable = width - kMargin * 2.0f;
        const float leftWidth = usable * 0.58f;
        const Rect card{kMargin, kBodyTop, leftWidth, height - kBodyTop - kBodyBottom};
        renderer.drawRect(card, Color{0.015f, 0.02f, 0.05f, 0.68f});
        renderer.drawRectOutline(card, 1.0f, Color{0.38f, 0.43f, 0.72f, 0.45f});
        renderer.drawText(text("fonts.preview.specimen", "Specimen").toStdString(),
                          Vec2f{card.x + 16.0f, card.y + 10.0f}, 1.4f,
                          Color{0.75f, 0.80f, 0.95f, 0.95f});

        const QStringList locales = fontLocaleIds();
        const float rowTop = card.y + 42.0f;
        const float rowSpace = std::max(44.0f, (card.h - 52.0f) / static_cast<float>(locales.size()));
        const bool customAdvance = std::abs(font_.letterSpacing) > 0.01f;

        for (int index = 0; index < locales.size(); ++index)
        {
            const QString localeCode = locales.at(index);
            const std::string locale = localeCode.toStdString();
            const QStringList samples = fontSampleLines(locale);
            const QString sample = samples.isEmpty() ? QString() : samples.first();
            if (sample.isEmpty()) { continue; }
            const float rowY = rowTop + static_cast<float>(index) * rowSpace;

            // Locale label: native name through the specimen font when available so
            // CJK labels are readable too.
            const std::string label = fontLocaleNativeName(localeCode).toStdString();
            if (gameFont_ != nullptr)
            {
                gameFont_->drawText(renderer, label, Vec2f{card.x + 16.0f, rowY},
                                    Color{0.62f, 0.68f, 0.86f, 0.95f}, 0.62f);
            } else
            {
                renderer.drawText(localeCode.toStdString(), Vec2f{card.x + 16.0f, rowY}, 1.1f,
                                  Color{0.62f, 0.68f, 0.86f, 0.95f});
            }

            const float textX = card.x + 118.0f;
            const bool covered = fontCoversLocale(font_, locale);
            Color sampleColor{0.94f, 0.96f, 1.0f, 1.0f};
            if (!covered) { sampleColor = Color{0.72f, 0.70f, 0.66f, 0.95f}; }
            const std::string utf8 = sample.toStdString();
            if (gameFont_ != nullptr)
            {
                if (customAdvance)
                {
                    float x = textX;
                    const float spacing = font_.letterSpacing;
                    for (const vstg::core::Utf8Codepoint &codepoint: vstg::core::codepoints(utf8))
                    {
                        const std::string glyph = vstg::core::fromCodepoint(codepoint.codepoint);
                        gameFont_->drawText(renderer, glyph, Vec2f{x, rowY}, sampleColor);
                        x += gameFont_->measureText(glyph, 1.0f) + spacing;
                    }
                } else { gameFont_->drawText(renderer, utf8, Vec2f{textX, rowY}, sampleColor); }
                const float lineAdvance =
                        gameFont_->lineHeight() * std::max(0.5f, font_.lineHeight);
                if (lineAdvance > 0.0f && samples.size() > 1 && rowSpace >= lineAdvance * 2.0f + 8.0f)
                {
                    gameFont_->drawText(renderer, samples.at(1).toStdString(),
                                        Vec2f{textX, rowY + lineAdvance},
                                        Color{0.85f, 0.88f, 0.98f, 0.85f});
                }
                // Baseline / ascent guides for the authored metrics.
                const float ascent = gameFont_->ascent();
                const float descent = gameFont_->descent();
                renderer.drawLine(Vec2f{textX, rowY + ascent}, Vec2f{card.right() - 12.0f, rowY + ascent},
                                  1.0f, Color{0.40f, 0.45f, 0.70f, 0.30f});
                renderer.drawLine(Vec2f{textX, rowY + ascent + descent},
                                  Vec2f{card.right() - 12.0f, rowY + ascent + descent}, 1.0f,
                                  Color{1.0f, 0.45f, 0.45f, 0.28f});
            } else
            {
                // Embedded 5x7 fallback: readable ASCII, CJK degrades to '?'.
                renderer.drawText(asciiOnly(sample).toStdString(),
                                  Vec2f{textX, rowY + 2.0f}, 1.35f, sampleColor);
            }
            renderer.drawText(covered ? "covered" : "not in coverage",
                              Vec2f{card.right() - 96.0f, rowY + 6.0f}, 1.0f,
                              covered
                                  ? Color{0.5f, 0.9f, 0.6f, 0.85f}
                                  : Color{0.95f, 0.7f, 0.35f, 0.85f});
        }
    }

    void FontPreviewScene::drawMetrics(vstg::gfx::Renderer2D &renderer, float width,
                                       float height) const
    {
        const float usable = width - kMargin * 2.0f;
        const float leftWidth = usable * 0.58f;
        const Rect card{
            kMargin + leftWidth + kCardGap, kBodyTop, usable - leftWidth - kCardGap,
            height - kBodyTop - kBodyBottom
        };
        renderer.drawRect(card, Color{0.015f, 0.02f, 0.05f, 0.68f});
        renderer.drawRectOutline(card, 1.0f, Color{0.38f, 0.43f, 0.72f, 0.45f});
        renderer.drawText(text("fonts.preview.metrics", "Metrics & coverage").toStdString(),
                          Vec2f{card.x + 14.0f, card.y + 10.0f}, 1.4f,
                          Color{0.75f, 0.80f, 0.95f, 0.95f});

        const Color label{0.60f, 0.66f, 0.84f, 0.9f};
        const Color value{0.92f, 0.95f, 1.0f, 0.95f};
        float y = card.y + 40.0f;
        const float step = 18.0f;
        const auto row = [&](const std::string &name, const std::string &content, Color color)
        {
            renderer.drawText(name, Vec2f{card.x + 14.0f, y}, 1.1f, label);
            renderer.drawText(content, Vec2f{card.x + 132.0f, y}, 1.1f, color);
            y += step;
        };
        const std::string missing = "n/a (font not loaded)";
        if (gameFont_ != nullptr)
        {
            row("ascent", QStringLiteral("%1 px").arg(gameFont_->ascent(), 0, 'f', 1).toStdString(),
                value);
            row("descent", QStringLiteral("%1 px").arg(gameFont_->descent(), 0, 'f', 1).toStdString(),
                value);
            row("line height", QStringLiteral("%1 px").arg(gameFont_->lineHeight(), 0, 'f', 1).toStdString(),
                value);
            const QStringList samples = fontSampleLines("en");
            if (!samples.isEmpty())
            {
                row("width (en)",
                    QStringLiteral("%1 px")
                    .arg(gameFont_->measureText(samples.first().toStdString(), 1.0f), 0, 'f', 0)
                    .toStdString(),
                    value);
            }
            y += 4.0f;
            renderer.drawText(text("fonts.preview.glyphProbe", "glyph probe:").toStdString(),
                              Vec2f{card.x + 14.0f, y}, 1.1f, label);
            y += step;
            for (const QString &localeCode: fontLocaleIds())
            {
                const std::string locale = localeCode.toStdString();
                const std::uint32_t codepoint = probeCodepoint(locale);
                const bool hasGlyph = gameFont_->hasGlyph(codepoint);
                const bool declared = fontCoversLocale(font_, locale);
                const std::string state = hasGlyph ? "glyph ok" : "missing glyph";
                const Color stateColor = hasGlyph
                                             ? Color{0.5f, 0.9f, 0.6f, 0.9f}
                                             : Color{1.0f, 0.6f, 0.45f, 0.9f};
                renderer.drawText(localeCode.toStdString(), Vec2f{card.x + 14.0f, y}, 1.05f, label);
                renderer.drawText((declared ? "declared, " : "not declared, ") + state,
                                  Vec2f{card.x + 92.0f, y}, 1.05f, stateColor);
                y += 16.0f;
            }
        } else
        {
            row("ascent", missing, value);
            row("descent", missing, value);
            row("line height", missing, value);
            y += 4.0f;
            renderer.drawText(text("fonts.preview.fallbackNote",
                                   "The selected file could not be loaded; the specimen above uses the")
                              .toStdString(),
                              Vec2f{card.x + 14.0f, y}, 1.05f, label);
            y += 15.0f;
            renderer.drawText(
                text("fonts.preview.fallbackNote2", "renderer's embedded ASCII font instead.").toStdString(),
                Vec2f{card.x + 14.0f, y}, 1.05f, label);
            y += 22.0f;
        }

        y += 6.0f;
        renderer.drawText(text("fonts.preview.usage", "usages:").toStdString(),
                          Vec2f{card.x + 14.0f, y}, 1.1f, label);
        y += step;
        for (const QString &usageId: fontUsageIds())
        {
            const bool used =
                    std::find(font_.usages.begin(), font_.usages.end(), usageId.toStdString()) !=
                    font_.usages.end();
            renderer.drawText((used ? "[x] " : "[ ] ") + usageId.toStdString(),
                              Vec2f{card.x + 14.0f, y}, 1.05f,
                              used ? Color{0.6f, 0.85f, 1.0f, 0.9f} : Color{0.55f, 0.58f, 0.68f, 0.8f});
            y += 16.0f;
        }
        y += 4.0f;
        renderer.drawText("fallback: " + (font_.fallbackId.empty() ? std::string("-") : font_.fallbackId),
                          Vec2f{card.x + 14.0f, y}, 1.05f, label);
    }

    void FontPreviewScene::drawFooter(vstg::gfx::Renderer2D &renderer, float width, float height) const
    {
        const float y = height - 58.0f;
        const std::string note =
                font_.pixelArt
                    ? text("fonts.preview.pixelArtOn",
                           "pixelArt ON: glyphs rasterized without anti-aliasing (toggle the "
                           "checkbox to compare).")
                    .toStdString()
                    : text("fonts.preview.pixelArtOff",
                           "pixelArt off: glyphs rasterized with anti-aliasing (toggle the "
                           "checkbox to compare).")
                    .toStdString();
        renderer.drawText(note, Vec2f{kMargin, y}, 1.15f, Color{0.66f, 0.72f, 0.88f, 0.85f});
        const QString status =
                gameFont_ != nullptr
                    ? text("fonts.preview.loaded", "Font loaded by the engine FontLibrary.")
                    : text("fonts.preview.notLoaded", "Font not loaded: preview falls back to embedded text.");
        renderer.drawText(status.toStdString(), Vec2f{kMargin, y + 18.0f}, 1.15f,
                          gameFont_ != nullptr
                              ? Color{0.55f, 0.90f, 0.65f, 0.9f}
                              : Color{1.0f, 0.65f, 0.45f, 0.9f});
        if (!lastFontError_.isEmpty())
        {
            renderer.drawText(shortError(lastFontError_).toStdString(),
                              Vec2f{width * 0.42f, y + 18.0f}, 1.05f,
                              Color{0.85f, 0.72f, 0.55f, 0.85f});
        }
    }

    QString FontPreviewScene::statusLine(int tick) const
    {
        (void) tick;
        if (!hasFont_) { return text("fonts.preview.noSelection", "Fonts: no font selected"); }
        const QString state = gameFont_ != nullptr
                                  ? text("fonts.preview.stateLoaded", "loaded")
                                  : text("fonts.preview.stateFallback", "fallback");
        return QStringLiteral("%1 | %2 px | %3 | %4")
                .arg(QString::fromStdString(font_.id))
                .arg(static_cast<int>(std::lround(font_.pixelSize)))
                .arg(font_.pixelArt ? QStringLiteral("pixelArt") : QStringLiteral("AA"))
                .arg(state);
    }
} // namespace vstg::designer

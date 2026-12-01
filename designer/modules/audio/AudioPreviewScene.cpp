#include "modules/audio/AudioPreviewScene.hpp"

#include <QFileInfo>
#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "framework/i18n/LanguageManager.hpp"
#include "vstg/core/Math.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::Color;
        using vstg::Rect;
        using vstg::Vec2f;
        using vstg::data::AudioCategory;

        // Deterministic 0..1 hash slice used for the waveform placeholder and the star
        // field. Same input always yields the same picture, so the preview does not
        // flicker while the inspector rebuilds.
        float hash01(std::uint32_t seed)
        {
            std::uint32_t value = seed + 0x9E3779B9u;
            value ^= value >> 16u;
            value *= 0x7FEB352Du;
            value ^= value >> 15u;
            value *= 0x846CA68Bu;
            value ^= value >> 16u;
            return static_cast<float>(value & 0xFFFFFFu) / static_cast<float>(0xFFFFFF);
        }

        std::uint32_t fnv1a(const std::string &text)
        {
            std::uint32_t hash = 2166136261u;
            for (const char character: text)
            {
                hash ^= static_cast<std::uint8_t>(character);
                hash *= 16777619u;
            }
            return hash;
        }

        // The renderer's embedded font is ASCII only; keep content text readable instead
        // of printing '?' boxes for CJK titles.
        QString asciiOnly(const QString &text)
        {
            for (const QChar character: text)
            {
                if (character.unicode() < 0x20 || character.unicode() > 0x7E) { return {}; }
            }
            return text;
        }

        QString localizedAscii(const vstg::data::LocalizedText &text, const QString &id,
                               const QString &locale)
        {
            const QString active = asciiOnly(QString::fromStdString(text.resolve(locale.toStdString())));
            if (!active.isEmpty()) { return active; }
            const QString english = asciiOnly(QString::fromStdString(text.resolve("en")));
            return english.isEmpty() ? id : english;
        }

        // Canvas text uses the renderer's embedded ASCII font, so a translated string is
        // only usable when it stays ASCII; otherwise the English fallback is drawn.
        QString sceneText(const LanguageManager *i18n, const char *key, const char *fallback)
        {
            const QString english = QString::fromUtf8(fallback);
            if (i18n == nullptr) { return english; }
            const QString translated = i18n->translate(QString::fromUtf8(key), english);
            const QString ascii = asciiOnly(translated);
            return ascii.isEmpty() ? english : ascii;
        }

        QString categoryLabel(const LanguageManager *i18n, AudioCategory category)
        {
            const auto tr = [i18n](const char *key, const char *fallback)
            {
                const QString k = QString::fromUtf8(key);
                const QString f = QString::fromUtf8(fallback);
                return i18n != nullptr ? i18n->translate(k, f) : f;
            };
            switch (category)
            {
                case AudioCategory::Music: return tr("audio.category.music", "Music");
                case AudioCategory::Sfx: return tr("audio.category.sfx", "SFX");
                case AudioCategory::Ambience: return tr("audio.category.ambience", "Ambience");
                case AudioCategory::Voice: return tr("audio.category.voice", "Voice");
            }
            return {};
        }

        std::string toUtf8(const QString &text) { return text.toStdString(); }

        QString formatSeconds(double seconds)
        {
            const int total = std::max(0, static_cast<int>(seconds + 0.5));
            return QStringLiteral("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QLatin1Char('0'));
        }
    } // namespace

    AudioPreviewScene::AudioPreviewScene(const LanguageManager *i18n) : i18n_(i18n) {}

    void AudioPreviewScene::setAsset(const vstg::data::AudioAsset &asset, const QString &absoluteFile)
    {
        asset_ = asset;
        absoluteFile_ = absoluteFile;
        hasAsset_ = true;
    }

    void AudioPreviewScene::clear()
    {
        hasAsset_ = false;
        absoluteFile_.clear();
        playing_ = false;
        paused_ = false;
        tick_ = 0;
    }

    void AudioPreviewScene::setPlaybackState(bool playing, bool paused)
    {
        playing_ = playing;
        paused_ = paused;
    }

    QString AudioPreviewScene::previewName() const { return sceneText(i18n_, "audio.preview.name", "Audio Preview"); }

    QSize AudioPreviewScene::logicalSize() const { return QSize(960, 720); }

    int AudioPreviewScene::timelineLength() const { return asset_.durationTicks > 0 ? asset_.durationTicks : 600; }

    void AudioPreviewScene::seek(int tick) { tick_ = std::max(0, tick); }

    void AudioPreviewScene::advance(int tick) { tick_ = std::max(0, tick); }

    void AudioPreviewScene::draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                                 double interpolation)
    {
        (void) interpolation;
        // Draw in the scene's own logical size; the canvas scales it into the
        // simulated frame, so reading the frame size here would scale twice.
        const QSize logical = logicalSize();
        const int width = logical.width();
        const int height = logical.height();
        drawBackground(renderer, services);

        if (!hasAsset_)
        {
            renderer.drawRect(Rect{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)},
                              Color{0.0f, 0.0f, 0.0f, 0.35f});
            const std::string message =
                    toUtf8(sceneText(i18n_, "audio.preview.empty", "No audio asset selected."));
            const Vec2f size = renderer.measureText(message, 1.6f);
            renderer.drawText(message,
                              Vec2f{
                                  (static_cast<float>(width) - size.x) * 0.5f,
                                  static_cast<float>(height) * 0.5f
                              },
                              1.6f, Color{0.85f, 0.87f, 0.95f, 0.9f});
            return;
        }

        drawCard(renderer, services, static_cast<float>(width));
        drawWaveform(renderer, static_cast<float>(width), static_cast<float>(height));
    }

    void AudioPreviewScene::drawBackground(vstg::gfx::Renderer2D &renderer,
                                           const PreviewServices &services)
    {
        const QSize logical = logicalSize();
        const int width = logical.width();
        const int height = logical.height();
        const Rect screen{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)};

        Color top{0.03f, 0.02f, 0.08f, 1.0f};
        Color bottom{0.10f, 0.04f, 0.16f, 1.0f};
        Color starColor{1.0f, 0.9f, 0.8f, 0.55f};
        int starCount = 90;
        float starSpeed = 18.0f;

        const vstg::data::ContentDatabase *content = services.content;
        if (content != nullptr)
        {
            // The audio library is auditioned over the project's own splash/title
            // background, so creators hear and see it in context.
            const vstg::data::ScreenSpec *screen = nullptr;
            const vstg::data::GameManifest &manifest = content->manifest();
            if (!manifest.splashScreen.empty()) { screen = content->findScreen(manifest.splashScreen); }
            if (screen == nullptr && !manifest.titleScreen.empty())
            {
                screen = content->findScreen(manifest.titleScreen);
            }
            if (screen != nullptr)
            {
                const vstg::data::Background *background =
                        content->findBackground(screen->background);
                if (background != nullptr)
                {
                    top = background->topColor;
                    bottom = background->bottomColor;
                    starColor = background->starColor;
                    starCount = std::clamp(background->starCount, 0, 600);
                    starSpeed = background->starSpeed;
                }
            }
        }
        renderer.drawGradient(screen, top, bottom);

        const float seconds = static_cast<float>(tick_) / 60.0f;
        for (int index = 0; index < starCount; ++index)
        {
            const std::uint32_t seed = static_cast<std::uint32_t>(index) * 2654435761u;
            const float x = hash01(seed) * static_cast<float>(width);
            const float startY = hash01(seed ^ 0x51ED270Bu) * static_cast<float>(height);
            const float parallax = 0.4f + hash01(seed ^ 0xA511E9B3u) * 0.9f;
            float y = startY + seconds * starSpeed * parallax;
            y = std::fmod(y, static_cast<float>(height));
            if (y < 0.0f) y += static_cast<float>(height);
            const float size = 1.0f + hash01(seed ^ 0x63D83595u) * 1.6f;
            renderer.drawRect(Rect{x, y, size, size}, starColor);
        }
    }

    void AudioPreviewScene::drawCard(vstg::gfx::Renderer2D &renderer,
                                     const PreviewServices &services, float width)
    {
        const QString locale = services.locale.isEmpty() ? QStringLiteral("en") : services.locale;
        const float margin = 40.0f;
        const Rect card{margin, margin, width - margin * 2.0f, 226.0f};
        renderer.drawRect(card, Color{0.015f, 0.02f, 0.05f, 0.74f});
        renderer.drawRectOutline(card, 1.5f, Color{0.45f, 0.50f, 0.85f, 0.55f});

        const QString title = localizedAscii(asset_.title, QString::fromStdString(asset_.id), locale);
        renderer.drawText(toUtf8(title), Vec2f{card.x + 20.0f, card.y + 16.0f}, 2.3f,
                          Color{1.0f, 0.96f, 0.86f, 1.0f});

        // Right-aligned playback badge.
        QString badge = sceneText(i18n_, "audio.preview.stopped", "STOPPED");
        Color badgeColor{0.62f, 0.66f, 0.78f, 0.9f};
        if (playing_ && !paused_)
        {
            badge = sceneText(i18n_, "audio.preview.playing", "PLAYING");
            badgeColor = Color{0.45f, 1.0f, 0.62f, 0.95f};
        } else if (playing_ && paused_)
        {
            badge = sceneText(i18n_, "audio.preview.paused", "PAUSED");
            badgeColor = Color{1.0f, 0.85f, 0.4f, 0.95f};
        }
        const Vec2f badgeSize = renderer.measureText(toUtf8(badge), 1.4f);
        renderer.drawText(toUtf8(badge),
                          Vec2f{card.right() - 20.0f - badgeSize.x, card.y + 18.0f}, 1.4f, badgeColor);

        const float lineHeight = 24.0f;
        float y = card.y + 62.0f;
        const auto tr = [this](const char *key, const char *fallback) { return sceneText(i18n_, key, fallback); };
        const auto row = [&](const QString &label, const QString &value)
        {
            renderer.drawText(toUtf8(label), Vec2f{card.x + 20.0f, y}, 1.35f,
                              Color{0.62f, 0.66f, 0.80f, 0.9f});
            renderer.drawText(toUtf8(value), Vec2f{card.x + 150.0f, y}, 1.35f,
                              Color{0.92f, 0.94f, 1.0f, 0.95f});
            y += lineHeight;
        };

        row(tr("audio.preview.id", "ID"), QString::fromStdString(asset_.id));
        row(tr("audio.preview.category", "Category"), categoryLabel(i18n_, asset_.category));
        QStringList tags;
        for (const std::string &tag: asset_.styleTags) { tags.append(asciiOnly(QString::fromStdString(tag))); }
        tags.removeAll(QString());
        row(tr("audio.preview.styleTags", "Style tags"),
            tags.isEmpty() ? QStringLiteral("-") : tags.join(QStringLiteral(", ")));
        row(tr("audio.preview.file", "File"),
            asciiOnly(asset_.path.empty()
                          ? QStringLiteral("(not assigned)")
                          : QString::fromStdString(asset_.path)));
        row(tr("audio.preview.duration", "Duration"),
            asset_.durationTicks > 0
                ? formatSeconds(asset_.durationTicks / 60.0)
                : QStringLiteral("unknown"));
        row(tr("audio.preview.loopVolume", "Loop / volume"),
            QStringLiteral("%1 / %2%")
            .arg(asset_.loop
                     ? sceneText(i18n_, "audio.value.on", "on")
                     : sceneText(i18n_, "audio.value.off", "off"))
            .arg(static_cast<int>(asset_.volume * 100.0f)));
        row(tr("audio.preview.fades", "Fade in / out"),
            QStringLiteral("%1 / %2 ticks")
            .arg(static_cast<int>(asset_.fadeInTicks))
            .arg(static_cast<int>(asset_.fadeOutTicks)));
        row(tr("audio.preview.loopStart", "Loop start"),
            QStringLiteral("%1 ticks").arg(asset_.loopStartTick));

        const bool fileExists = !absoluteFile_.isEmpty() && QFileInfo::exists(absoluteFile_);
        renderer.drawText(toUtf8(fileExists
                                     ? sceneText(i18n_, "audio.preview.fileFound", "Audio file found")
                                     : sceneText(i18n_, "audio.preview.fileMissing",
                                                 "Audio file missing in Content/")),
                          Vec2f{card.right() - 220.0f, card.bottom() - 22.0f}, 1.15f,
                          fileExists
                              ? Color{0.55f, 0.85f, 0.62f, 0.9f}
                              : Color{1.0f, 0.55f, 0.45f, 0.95f});
    }

    void AudioPreviewScene::drawWaveform(vstg::gfx::Renderer2D &renderer, float width, float height)
    {
        const float margin = 40.0f;
        const Rect area{margin, height - 208.0f, width - margin * 2.0f, 150.0f};
        renderer.drawRect(area, Color{0.015f, 0.02f, 0.05f, 0.62f});
        renderer.drawRectOutline(area, 1.0f, Color{0.35f, 0.40f, 0.70f, 0.45f});

        const int lengthTicks = std::max(1, timelineLength());
        const float innerPadding = 10.0f;
        const Rect strip{
            area.x + innerPadding, area.y + innerPadding, area.w - innerPadding * 2.0f,
            area.h - innerPadding * 2.0f - 18.0f
        };

        // Fade-in / fade-out / loop regions painted behind the bars.
        const float fadeIn = std::clamp(asset_.fadeInTicks / static_cast<float>(lengthTicks), 0.0f, 1.0f);
        const float fadeOut = std::clamp(asset_.fadeOutTicks / static_cast<float>(lengthTicks), 0.0f, 1.0f);
        if (fadeIn > 0.0f)
        {
            renderer.drawRect(Rect{strip.x, strip.y, strip.w * fadeIn, strip.h},
                              Color{1.0f, 0.65f, 0.25f, 0.10f});
        }
        if (fadeOut > 0.0f)
        {
            renderer.drawRect(Rect{strip.right() - strip.w * fadeOut, strip.y, strip.w * fadeOut, strip.h},
                              Color{1.0f, 0.35f, 0.30f, 0.10f});
        }
        if (asset_.loopStartTick > 0 || (asset_.durationTicks > 0 && asset_.durationTicks < lengthTicks))
        {
            const float start = std::clamp(asset_.loopStartTick / static_cast<float>(lengthTicks), 0.0f, 1.0f);
            const float loopLength =
                    asset_.durationTicks > 0
                        ? std::clamp(asset_.durationTicks / static_cast<float>(lengthTicks), 0.0f, 1.0f)
                        : 1.0f - start;
            renderer.drawRectOutline(
                Rect{strip.x + strip.w * start, strip.y, strip.w * loopLength, strip.h}, 1.0f,
                Color{0.30f, 0.85f, 1.0f, 0.55f});
        }

        // Deterministic waveform placeholder (the engine decodes audio lazily; the
        // editor only needs a stable visual envelope).
        const std::uint32_t seed = fnv1a(asset_.path);
        const int bars = 120;
        const float step = strip.w / static_cast<float>(bars);
        const float centerY = strip.y + strip.h * 0.5f;
        for (int index = 0; index < bars; ++index)
        {
            const float noise = hash01(seed + static_cast<std::uint32_t>(index) * 977u);
            const float beat = 0.55f + 0.45f * std::sin(static_cast<float>(index) * 0.31f);
            float envelope = 0.18f + noise * 0.72f * beat;
            if (static_cast<float>(index) / static_cast<float>(bars) < fadeIn)
            {
                envelope *= std::max(0.05f, static_cast<float>(index) /
                                            std::max(1.0f, fadeIn * static_cast<float>(bars)));
            }
            const float heightPixels = std::clamp(envelope * strip.h, 2.0f, strip.h);
            const float barWidth = std::max(1.5f, step * 0.55f);
            const Rect bar{
                strip.x + static_cast<float>(index) * step, centerY - heightPixels * 0.5f,
                barWidth, heightPixels
            };
            const float t = static_cast<float>(index) / static_cast<float>(bars);
            renderer.drawRect(bar, Color{0.42f + 0.30f * t, 0.58f - 0.20f * t, 1.0f, 0.82f});
        }

        // Canvas playhead across the waveform.
        const float position =
                static_cast<float>(tick_ % lengthTicks) / static_cast<float>(lengthTicks);
        const float playheadX = strip.x + strip.w * position;
        renderer.drawRect(Rect{playheadX - 1.0f, strip.y - 2.0f, 2.0f, strip.h + 4.0f},
                          Color{1.0f, 0.95f, 0.55f, 0.95f});

        const std::string caption =
                toUtf8(sceneText(i18n_, "audio.preview.waveform", "Waveform overview (placeholder)"));
        renderer.drawText(caption, Vec2f{area.x + innerPadding, area.bottom() - 20.0f}, 1.1f,
                          Color{0.60f, 0.64f, 0.78f, 0.85f});
        const QString time = QStringLiteral("%1 / %2")
                .arg(formatSeconds(tick_ / 60.0))
                .arg(formatSeconds(lengthTicks / 60.0));
        const Vec2f timeSize = renderer.measureText(toUtf8(time), 1.15f);
        renderer.drawText(toUtf8(time), Vec2f{
                              area.right() - innerPadding - timeSize.x,
                              area.bottom() - 20.0f
                          },
                          1.15f, Color{0.80f, 0.84f, 0.95f, 0.9f});
    }

    QString AudioPreviewScene::statusLine(int tick) const
    {
        if (!hasAsset_) { return sceneText(i18n_, "audio.preview.noSelection", "Audio: no asset selected"); }
        (void) tick;
        const QString category = categoryLabel(i18n_, asset_.category);
        const QString duration = asset_.durationTicks > 0
                                     ? formatSeconds(asset_.durationTicks / 60.0)
                                     : QStringLiteral("?");
        return QStringLiteral("%1 | %2 | %3")
                .arg(QString::fromStdString(asset_.id), category, duration);
    }
} // namespace vstg::designer

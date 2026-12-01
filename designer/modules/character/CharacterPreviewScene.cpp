#include "modules/character/CharacterPreviewScene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "modules/screens/NarrativeWidgets.hpp"
#include "vstg/gfx/Font.hpp"

namespace vstg::designer
{
    namespace
    {
        std::uint32_t hashIndex(std::uint32_t value)
        {
            value ^= value >> 16;
            value *= 0x7feb352dU;
            value ^= value >> 15;
            value *= 0x846ca68bU;
            value ^= value >> 16;
            return value;
        }

        std::string asciiFallback(const QString &text)
        {
            std::string out;
            out.reserve(static_cast<std::size_t>(text.size()));
            for (const QChar character: text)
            {
                out.push_back(character.unicode() < 0x80 ? static_cast<char>(character.unicode()) : '?');
            }
            return out;
        }
    } // namespace

    CharacterPreviewScene::CharacterPreviewScene() = default;

    CharacterPreviewScene::~CharacterPreviewScene() = default;

    void CharacterPreviewScene::setSource(Project *project, const QString &characterId)
    {
        project_ = project;
        if (characterId_ != characterId) { expressionIndex_ = 0; }
        characterId_ = characterId;
        content_ = project_ != nullptr ? &project_->content() : content_;
    }

    void CharacterPreviewScene::setExpressionIndex(int index) { expressionIndex_ = std::max(0, index); }

    void CharacterPreviewScene::setBackdrop(const QString &backgroundId) { backdropId_ = backgroundId; }

    void CharacterPreviewScene::setLogicalSize(const QSize &size)
    {
        if (size.isValid() && size.width() > 0 && size.height() > 0) { logical_ = size; }
    }

    void CharacterPreviewScene::setContentLocale(const QString &locale) { if (!locale.isEmpty()) { locale_ = locale; } }

    void CharacterPreviewScene::refresh() {}

    void CharacterPreviewScene::setLanguageManager(LanguageManager *i18n) { i18n_ = i18n; }

    void CharacterPreviewScene::setExpressionPickedCallback(std::function<void(int)> callback)
    {
        expressionPicked_ = std::move(callback);
    }

    void CharacterPreviewScene::setExpressionDoubleClickCallback(
        std::function<void(int)> callback) { expressionDoubleClicked_ = std::move(callback); }

    void CharacterPreviewScene::setOffsetCommittedCallback(
        std::function < void(int, const vstg::Vec2f &) > callback) { offsetCommitted_ = std::move(callback); }

    QString CharacterPreviewScene::previewName() const
    {
        return QStringLiteral("Character: ") + (characterId_.isEmpty()
                                                    ? QStringLiteral("(none)")
                                                    : characterId_);
    }

    void CharacterPreviewScene::onAttached(PreviewServices &services)
    {
        if (!services.locale.isEmpty()) { locale_ = services.locale; }
        if (services.content != nullptr) { content_ = services.content; }
        if (project_ != nullptr) { content_ = &project_->content(); }
    }

    void CharacterPreviewScene::onDetached() {}

    void CharacterPreviewScene::onProjectReloaded() { if (project_ != nullptr) { content_ = &project_->content(); } }

    QSize CharacterPreviewScene::logicalSize() const { return logical_; }

    int CharacterPreviewScene::timelineLength() const
    {
        const vstg::data::PortraitExpression *current = expression();
        if (current != nullptr && !current->frames.empty())
        {
            int total = 0;
            for (const vstg::data::PortraitFrame &frame: current->frames) { total += std::max(1, frame.durationTicks); }
            return std::max(60, total);
        }
        return 600;
    }

    int CharacterPreviewScene::frameCount() const
    {
        const vstg::data::PortraitExpression *current = expression();
        return current != nullptr ? static_cast<int>(current->frames.size()) : 0;
    }

    int CharacterPreviewScene::currentFrame() const { return frameAtTick(tick_); }

    void CharacterPreviewScene::seek(int tick) { tick_ = std::max(0, tick); }

    void CharacterPreviewScene::advance(int tick)
    {
        (void) tick;
        ++tick_;
    }

    void CharacterPreviewScene::draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                                     double interpolation)
    {
        (void) interpolation;
        if (project_ != nullptr) { content_ = &project_->content(); } else if (services.content != nullptr)
        {
            content_ = services.content;
        }
        if (services.assets == nullptr || services.fonts == nullptr) { return; }
        drawBackground(renderer, *services.assets, logical_);
        drawPortrait(renderer, *services.assets, *services.fonts, services);
        drawGuides(renderer, logical_);
    }

    QString CharacterPreviewScene::pointerHint() const
    {
        auto translate = [this](const char *key, const char *fallback)
        {
            return i18n_ != nullptr
                       ? i18n_->translate(QString::fromLatin1(key),
                                          QString::fromUtf8(fallback))
                       : QString::fromUtf8(fallback);
        };
        const vstg::data::PortraitExpression *current = expression();
        if (current == nullptr)
        {
            return translate("character.canvas.hint", "Click a portrait to select its expression");
        }
        if (dragging_)
        {
            return translate("character.canvas.dragging", "offset \"%1\" (%2, %3)")
                    .arg(QString::fromStdString(current->id))
                    .arg(static_cast<int>(std::lround(current->offset.x)))
                    .arg(static_cast<int>(std::lround(current->offset.y)));
        }
        return translate("character.canvas.hintSelected",
                         "expression \"%1\" — drag to adjust the offset")
                .arg(QString::fromStdString(current->id));
    }

    void CharacterPreviewScene::onPointerPress(const PreviewPointerEvent &event)
    {
        if (event.button != Qt::LeftButton) { return; }
        const vstg::data::PortraitExpression *current = expression();
        if (current == nullptr) { return; }
        // Before the first draw (or in a headless host) there is no hit rectangle
        // yet; the single visible expression is the sensible target then.
        const bool inside = lastPortraitValid_ ? lastPortraitRect_.contains(event.logical) : true;
        if (!inside) { return; }
        dragging_ = true;
        dragMoved_ = false;
        dragIndex_ = expressionIndex_;
        pressLogical_ = event.logical;
        dragOriginOffset_ = current->offset;
        if (expressionPicked_) { expressionPicked_(dragIndex_); }
    }

    void CharacterPreviewScene::onPointerMove(const PreviewPointerEvent &event)
    {
        if (!dragging_) { return; }
        vstg::data::Character *doc = content_ != nullptr
                                         ? content_->findCharacter(characterId_.toStdString())
                                         : nullptr;
        if (doc == nullptr || dragIndex_ < 0 ||
            dragIndex_ >= static_cast<int>(doc->portraits.size())) { return; }
        vstg::data::PortraitExpression &target = doc->portraits[static_cast<std::size_t>(dragIndex_)];
        const bool coarse = event.modifiers.testFlag(Qt::ShiftModifier);
        const vstg::Vec2f delta{event.logical.x - pressLogical_.x, event.logical.y - pressLogical_.y};
        const vstg::Vec2f next{
            snapCoordinate(dragOriginOffset_.x + delta.x, coarse),
            snapCoordinate(dragOriginOffset_.y + delta.y, coarse)
        };
        if (std::fabs(next.x - target.offset.x) < 0.01f &&
            std::fabs(next.y - target.offset.y) < 0.01f) { return; }
        // Live document mutation for an accurate preview; committed as one undo
        // step by the module on release.
        target.offset = next;
        dragMoved_ = true;
    }

    void CharacterPreviewScene::onPointerRelease(const PreviewPointerEvent &event)
    {
        (void) event;
        if (!dragging_) { return; }
        const int index = dragIndex_;
        const vstg::Vec2f before = dragOriginOffset_;
        const bool moved = dragMoved_;
        dragging_ = false;
        dragMoved_ = false;
        dragIndex_ = -1;
        if (moved && offsetCommitted_) { offsetCommitted_(index, before); }
    }

    void CharacterPreviewScene::onPointerDoubleClick(const PreviewPointerEvent &event)
    {
        const vstg::data::PortraitExpression *current = expression();
        if (current == nullptr) { return; }
        if (!lastPortraitValid_ || !lastPortraitRect_.contains(event.logical)) { return; }
        if (expressionDoubleClicked_) { expressionDoubleClicked_(expressionIndex_); }
    }

    QString CharacterPreviewScene::statusLine(int tick) const
    {
        const vstg::data::Character *ch = character();
        if (ch == nullptr) { return QStringLiteral("Character: none selected"); }
        const QString name = localizedText(ch->name, locale_);
        const QString characterId = QString::fromStdString(ch->id);
        QString line = name.isEmpty() || name == characterId
                           ? QStringLiteral("Character %1").arg(characterId)
                           : QStringLiteral("Character %1 (%2)").arg(characterId, name);
        line += QStringLiteral(" · %1").arg(QString::fromStdString(std::string(vstg::data::toString(ch->role))));
        const vstg::data::PortraitExpression *current = expression();
        if (current != nullptr)
        {
            const QString label = localizedText(current->label, locale_);
            line += QStringLiteral(" · %1").arg(label.isEmpty()
                                                    ? QString::fromStdString(current->id)
                                                    : QStringLiteral("%1 (%2)").arg(
                                                        label, QString::fromStdString(current->id)));
            const int frames = static_cast<int>(current->frames.size());
            if (frames > 0) { line += QStringLiteral(" · frame %1/%2").arg(frameAtTick(tick) + 1).arg(frames); }
        }
        if (!backdropId_.isEmpty()) { line += QStringLiteral(" · backdrop %1").arg(backdropId_); }
        line += QStringLiteral(" · tick %1").arg(tick);
        line += QStringLiteral(" — ") + pointerHint();
        return line;
    }

    const vstg::data::Character *CharacterPreviewScene::character() const
    {
        if (content_ == nullptr || characterId_.isEmpty()) { return nullptr; }
        return content_->findCharacter(characterId_.toStdString());
    }

    const vstg::data::PortraitExpression *CharacterPreviewScene::expression() const
    {
        const vstg::data::Character *ch = character();
        if (ch == nullptr || ch->portraits.empty()) { return nullptr; }
        const int index = std::clamp(expressionIndex_, 0, static_cast<int>(ch->portraits.size()) - 1);
        return &ch->portraits[static_cast<std::size_t>(index)];
    }

    const vstg::data::Background *CharacterPreviewScene::background() const
    {
        if (content_ == nullptr || backdropId_.isEmpty()) { return nullptr; }
        return content_->findBackground(backdropId_.toStdString());
    }

    int CharacterPreviewScene::frameAtTick(int tick) const
    {
        const vstg::data::PortraitExpression *current = expression();
        if (current == nullptr || current->frames.empty()) { return -1; }
        int total = 0;
        for (const vstg::data::PortraitFrame &frame: current->frames) { total += std::max(1, frame.durationTicks); }
        if (total <= 0) { return 0; }
        int position = 0;
        if (current->loop) { position = tick % total; } else { position = std::min(tick, total - 1); }
        int accumulated = 0;
        for (int index = 0; index < static_cast<int>(current->frames.size()); ++index)
        {
            accumulated += std::max(1, current->frames[static_cast<std::size_t>(index)].durationTicks);
            if (position < accumulated) { return index; }
        }
        return static_cast<int>(current->frames.size()) - 1;
    }

    void CharacterPreviewScene::drawBackground(vstg::gfx::Renderer2D &renderer,
                                               vstg::gfx::AssetManager &assets,
                                               const QSize &logical)
    {
        const vstg::Rect playfield{
            0.0f, 0.0f, static_cast<float>(logical.width()),
            static_cast<float>(logical.height())
        };
        const vstg::data::Background *bg = background();
        if (bg == nullptr)
        {
            renderer.drawGradient(playfield, vstg::Color{0.035f, 0.03f, 0.07f, 1.0f},
                                  vstg::Color{0.10f, 0.05f, 0.17f, 1.0f});
            return;
        }
        renderer.drawGradient(playfield, bg->topColor, bg->bottomColor);
        for (const vstg::data::BgLayer &layer: bg->layers)
        {
            if (layer.texture.empty()) { continue; }
            const vstg::gfx::TextureHandle handle = assets.load(layer.texture);
            if (handle == vstg::gfx::kInvalidTexture) { continue; }
            const vstg::gfx::TextureInfo info = assets.info(handle);
            if (info.width <= 0 || info.height <= 0) { continue; }
            renderer.drawSprite(handle, playfield, vstg::Rect{},
                                layer.tint.withAlpha(vstg::clamp(layer.alpha, 0.0f, 1.0f)));
        }
        // Deterministic star field, matching the runtime background look.
        const int stars = std::min(bg->starCount, 240);
        const float width = playfield.w;
        const float height = playfield.h;
        for (int index = 0; index < stars; ++index)
        {
            const std::uint32_t hash = hashIndex(static_cast<std::uint32_t>(index) * 2654435761U);
            const float baseX = static_cast<float>(hash % 1000U) / 1000.0f;
            const float baseY = static_cast<float>((hash >> 10U) % 1000U) / 1000.0f;
            const float speed = bg->starSpeed * static_cast<float>(0.5 + (hash >> 20U) % 100U / 100.0);
            float y = std::fmod(baseY * height + static_cast<float>(tick_) * speed / 60.0f, height);
            if (y < 0.0f) { y += height; }
            renderer.drawRect(vstg::Rect{baseX * width, y, 1.6f, 1.6f},
                              bg->starColor.withAlpha(0.6f));
        }
    }

    void CharacterPreviewScene::drawPortrait(vstg::gfx::Renderer2D &renderer,
                                             vstg::gfx::AssetManager &assets,
                                             gfx::FontLibrary &fonts,
                                             const PreviewServices &services)
    {
        const float width = static_cast<float>(logical_.width());
        const float height = static_cast<float>(logical_.height());
        const vstg::data::Character *ch = character();
        if (ch == nullptr)
        {
            const std::string message = "no character selected";
            const vstg::Vec2f measured = renderer.measureText(message, 1.8f);
            renderer.drawText(message, vstg::Vec2f{(width - measured.x) * 0.5f, height * 0.45f}, 1.8f,
                              vstg::Color{0.7f, 0.75f, 0.9f, 0.9f});
            return;
        }
        if (ch->portraits.empty())
        {
            const std::string message = "this character has no portraits";
            const vstg::Vec2f measured = renderer.measureText(message, 1.6f);
            renderer.drawText(message, vstg::Vec2f{(width - measured.x) * 0.5f, height * 0.45f}, 1.6f,
                              vstg::Color{0.9f, 0.7f, 0.7f, 0.9f});
            return;
        }
        const vstg::data::PortraitExpression *ex = expression();
        if (ex == nullptr) { return; }

        const int frame = frameAtTick(tick_);
        std::string textureName = ex->texture;
        if (frame >= 0 && frame < static_cast<int>(ex->frames.size()))
        {
            const vstg::data::PortraitFrame &current = ex->frames[static_cast<std::size_t>(frame)];
            if (!current.texture.empty()) { textureName = current.texture; }
        }

        const float scale = std::max(0.01f, ex->scale);
        const vstg::Vec2f anchorPoint{
            width * ex->anchorX + ex->offset.x,
            height * ex->anchorY + ex->offset.y
        };
        lastPortraitValid_ = false;
        lastPortraitRect_ = vstg::Rect{};
        bool drawn = false;
        if (!textureName.empty())
        {
            const vstg::gfx::TextureHandle handle = assets.load(textureName);
            if (handle != vstg::gfx::kInvalidTexture)
            {
                const vstg::gfx::TextureInfo info = assets.info(handle);
                if (info.width > 0 && info.height > 0)
                {
                    const float spriteWidth = static_cast<float>(info.width) * scale;
                    const float spriteHeight = static_cast<float>(info.height) * scale;
                    const vstg::Rect destination{
                        anchorPoint.x - spriteWidth * ex->anchorX,
                        anchorPoint.y - spriteHeight * ex->anchorY, spriteWidth, spriteHeight
                    };
                    renderer.drawSprite(handle, destination);
                    lastPortraitRect_ = destination;
                    lastPortraitValid_ = true;
                    drawn = true;
                }
            }
        }
        if (!drawn)
        {
            const vstg::Rect placeholder{
                anchorPoint.x - 120.0f, anchorPoint.y - 200.0f, 240.0f,
                200.0f
            };
            renderer.drawRect(placeholder, vstg::Color{0.18f, 0.16f, 0.26f, 0.85f});
            renderer.drawRectOutline(placeholder, 1.5f, vstg::Color{1.0f, 0.5f, 0.6f, 0.8f});
            const std::string message =
                    textureName.empty()
                        ? std::string("portrait texture not set")
                        : std::string("missing texture: ") + textureName;
            const vstg::Vec2f measured = renderer.measureText(message, 1.3f);
            renderer.drawText(message,
                              vstg::Vec2f{
                                  placeholder.center().x - measured.x * 0.5f,
                                  placeholder.center().y - measured.y * 0.5f
                              },
                              1.3f, vstg::Color{1.0f, 0.75f, 0.8f, 0.95f});
            lastPortraitRect_ = placeholder;
            lastPortraitValid_ = true;
        }

        // Localized name + expression caption through a real project font when one
        // is available (CJK in the canvas needs the game font stack).
        QString caption = localizedText(ch->name, locale_);
        const QString expressionLabel = localizedText(ex->label, locale_);
        if (!expressionLabel.isEmpty()) { caption += QStringLiteral("  ·  ") + expressionLabel; }
        const vstg::data::FontSpec *fontSpec = nullptr;
        if (!ch->defaultFont.empty())
        {
            fontSpec = content_ != nullptr ? content_->findFont(ch->defaultFont) : nullptr;
        }
        if (fontSpec == nullptr && content_ != nullptr && !content_->fontIds().empty())
        {
            fontSpec = content_->findFont(content_->fontIds().front());
        }
        vstg::gfx::GameFont *gameFont = nullptr;
        if (fontSpec != nullptr && !fontSpec->file.empty() && !services.contentRoot.isEmpty())
        {
            const std::filesystem::path file =
                    std::filesystem::path(services.contentRoot.toStdString()) / fontSpec->file;
            vstg::gfx::FontRequest request;
            request.file = file;
            request.pixelSize = 26;
            request.pixelArt = fontSpec->pixelArt;
            gameFont = fonts.load(request);
        }
        const float captionY = height * 0.93f;
        if (gameFont != nullptr && gameFont->valid())
        {
            const float textWidth = gameFont->measureText(caption.toStdString());
            gameFont->drawText(renderer, caption.toStdString(),
                               vstg::Vec2f{(width - textWidth) * 0.5f, captionY - 22.0f},
                               vstg::Color{1.0f, 0.96f, 0.98f, 0.95f});
        } else
        {
            renderer.drawText(asciiFallback(caption),
                              vstg::Vec2f{std::max(8.0f, width * 0.5f - 120.0f), captionY - 8.0f},
                              1.3f, vstg::Color{1.0f, 0.96f, 0.98f, 0.9f});
        }
    }

    void CharacterPreviewScene::drawGuides(vstg::gfx::Renderer2D &renderer, const QSize &logical)
    {
        const float width = static_cast<float>(logical.width());
        const float height = static_cast<float>(logical.height());
        const vstg::data::PortraitExpression *ex = expression();
        if (ex != nullptr)
        {
            const vstg::Vec2f anchor{
                width * ex->anchorX + ex->offset.x,
                height * ex->anchorY + ex->offset.y
            };
            renderer.drawLine(vstg::Vec2f{anchor.x - 18.0f, anchor.y},
                              vstg::Vec2f{anchor.x + 18.0f, anchor.y}, 1.0f,
                              vstg::Color{0.4f, 0.9f, 1.0f, 0.65f});
            renderer.drawLine(vstg::Vec2f{anchor.x, anchor.y - 18.0f},
                              vstg::Vec2f{anchor.x, anchor.y + 18.0f}, 1.0f,
                              vstg::Color{0.4f, 0.9f, 1.0f, 0.65f});
            renderer.drawRing(anchor, 8.0f, 1.0f, vstg::Color{0.4f, 0.9f, 1.0f, 0.55f});
        }
        if (dragging_ && lastPortraitValid_)
        {
            renderer.drawRectOutline(lastPortraitRect_.expanded(2.0f), 2.0f,
                                     vstg::Color{0.4f, 0.9f, 1.0f, 0.95f});
            const vstg::data::PortraitExpression *ex = expression();
            if (ex != nullptr)
            {
                char info[96];
                std::snprintf(info, sizeof(info), "offset %d, %d",
                              static_cast<int>(std::lround(ex->offset.x)),
                              static_cast<int>(std::lround(ex->offset.y)));
                renderer.drawText(info,
                                  vstg::Vec2f{lastPortraitRect_.x, std::max(2.0f, lastPortraitRect_.y - 18.0f)},
                                  1.1f, vstg::Color{0.75f, 0.95f, 1.0f, 0.95f});
            }
        }
        const vstg::data::Character *ch = character();
        if (ch != nullptr)
        {
            const int frames = frameCount();
            std::string badge = "CHAR ";
            badge += ch->id;
            if (ex != nullptr)
            {
                badge += "  EXPR ";
                badge += ex->id;
                if (frames > 0)
                {
                    badge += "  FRAME " + std::to_string(frameAtTick(tick_) + 1) + "/" +
                            std::to_string(frames);
                }
                char scaleText[64];
                std::snprintf(scaleText, sizeof(scaleText), "  SCALE %.2f", static_cast<double>(ex->scale));
                badge += scaleText;
            }
            renderer.drawRect(vstg::Rect{8.0f, 8.0f, 10.0f + 7.6f * static_cast<float>(badge.size()), 22.0f},
                              vstg::Color{0.0f, 0.0f, 0.0f, 0.55f});
            renderer.drawText(badge, vstg::Vec2f{14.0f, 14.0f}, 1.2f,
                              vstg::Color{1.0f, 0.86f, 0.55f, 0.95f});
            if (ex != nullptr)
            {
                std::string frameLine = "frames ";
                frameLine += std::to_string(frames);
                frameLine += frames > 0 ? (ex->loop ? " (loop)" : " (once)") : " (static)";
                renderer.drawText(frameLine, vstg::Vec2f{14.0f, 34.0f}, 1.0f,
                                  vstg::Color{0.75f, 0.82f, 0.95f, 0.85f});
            }
        }
        renderer.drawRectOutline(vstg::Rect{0.5f, 0.5f, width - 1.0f, height - 1.0f}, 1.0f,
                                 vstg::Color{0.5f, 0.7f, 1.0f, 0.3f});
    }
} // namespace vstg::designer

#include "vstg/preview/Previews.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "PreviewCommon.hpp"

namespace vstg::preview
{
    namespace
    {
        constexpr const char *kSeparator = " | "; // ASCII for the embedded pixel font
        constexpr int kTypewriterCharsPerTick = 2;

        // Dialogue box geometry relative to the active logical playfield, so story
        // scenes preview correctly while the resolution simulation tests other logical
        // sizes. At the authored 960x720 space this is the classic 40,500,880,180 box.
        [[nodiscard]] Rect dialogueBoxFor(const Rect &playfield)
        {
            return Rect{
                playfield.x + playfield.w * 0.04f, playfield.y + playfield.h * 0.6944f,
                playfield.w * 0.92f, playfield.h * 0.25f
            };
        }

        // Choice list geometry shared by drawChoices() and pickNodeAt().
        [[nodiscard]] Rect choiceRowRect(const data::StoryNode &node, const Rect &box, int index)
        {
            const float rowHeight = 44.0f;
            const float gap = 8.0f;
            const float width = std::min(box.w * 0.72f, 620.0f);
            const float x = (box.w - width) * 0.5f + box.x;
            const float totalHeight = static_cast<float>(node.choices.size()) * (rowHeight + gap) - gap;
            float y = box.y - totalHeight - 16.0f;
            if (y < 80.0f) { y = 80.0f; }
            y += static_cast<float>(index) * (rowHeight + gap);
            return Rect{x, y, width, rowHeight};
        }

        // Region of the rendered ending card (title/description block) used for
        // picking; matches drawEndingCard()'s lower-canvas layout.
        [[nodiscard]] Rect endingCardRectFor(const Rect &canvas)
        {
            return Rect{
                canvas.x + canvas.w * 0.06f, canvas.y + canvas.h * 0.40f, canvas.w * 0.88f,
                canvas.h * 0.54f
            };
        }

        [[nodiscard]] const data::StoryScene *findScene(const data::Story &story, std::string_view id)
        {
            for (const data::StoryScene &scene: story.scenes) { if (scene.id == id) { return &scene; } }
            return nullptr;
        }

        [[nodiscard]] const data::EndingSpec *findEnding(const data::Story &story, std::string_view id)
        {
            for (const data::EndingSpec &ending: story.endings) { if (ending.id == id) { return &ending; } }
            return nullptr;
        }

        [[nodiscard]] const data::PortraitExpression *findPortrait(const data::Character &character,
                                                                   std::string_view id)
        {
            for (const data::PortraitExpression &portrait: character.portraits)
            {
                if (portrait.id == id) { return &portrait; }
            }
            if (!character.portraits.empty()) { return &character.portraits.front(); }
            return nullptr;
        }

        // Texture for the portrait expression at `tick`, honouring authored frame
        // animations (blink/idle loops). Empty when nothing is authored.
        [[nodiscard]] std::string portraitTextureAt(const data::PortraitExpression &portrait, int tick)
        {
            if (portrait.frames.empty()) { return portrait.texture; }
            int total = 0;
            for (const data::PortraitFrame &frame: portrait.frames) { total += std::max(1, frame.durationTicks); }
            if (total <= 0) { return portrait.texture; }
            int cursor = std::abs(tick) % total;
            for (const data::PortraitFrame &frame: portrait.frames)
            {
                const int duration = std::max(1, frame.durationTicks);
                if (cursor < duration) { return frame.texture; }
                cursor -= duration;
            }
            return portrait.texture;
        }

        void drawPortrait(const detail::DrawContext &context, const data::StoryNode &node, int tick,
                          const Rect &box)
        {
            if (context.renderer == nullptr || context.assets == nullptr || context.content == nullptr) { return; }
            if (node.side == data::Side::Center || node.speakerId.empty()) { return; }
            const data::Character *character = context.content->findCharacter(node.speakerId);
            if (character == nullptr) { return; }
            const data::PortraitExpression *portrait = findPortrait(*character, node.expression);
            if (portrait == nullptr) { return; }
            gfx::Renderer2D &renderer = *context.renderer;
            const std::string textureName = portraitTextureAt(*portrait, tick);
            if (textureName.empty()) { return; }
            const gfx::TextureHandle texture = context.assets->load(textureName);
            const float aspect = detail::textureAspect(*context.assets, texture, 0.62f);
            const float height = 440.0f * clamp(portrait->scale > 0.0f ? portrait->scale : 1.0f, 0.1f, 4.0f);
            const float width = std::max(20.0f, height * aspect);
            const bool right = node.side == data::Side::Right;
            const float baseX = right
                                    ? box.right() - width * 0.5f - 40.0f
                                    : box.x + width * 0.5f + 40.0f;
            const float baseY = box.bottom() - height * 0.5f + 10.0f;
            const Vec2f center{baseX + portrait->offset.x, baseY + portrait->offset.y};
            if (context.assets->info(texture).width > 1)
            {
                renderer.drawSprite(texture, center, Vec2f{width, height}, Color::White, 0.0f);
            } else
            {
                // Missing texture: a neutral silhouette keeps the layout readable.
                const Color silhouette = detail::withAlpha(character->nameColor, 0.35f);
                renderer.drawRect(Rect{
                                      center.x - width * 0.28f, center.y - height * 0.45f,
                                      width * 0.56f, height * 0.9f
                                  },
                                  silhouette);
                renderer.drawRectOutline(Rect{
                                             center.x - width * 0.28f, center.y - height * 0.45f,
                                             width * 0.56f, height * 0.9f
                                         },
                                         1.5f, detail::withAlpha(character->nameColor, 0.8f));
                renderer.drawCircle(Vec2f{center.x, center.y - height * 0.52f}, width * 0.16f,
                                    silhouette, 24);
            }
        }

        void drawChoices(const detail::DrawContext &context, const data::StoryNode &node, const Rect &box)
        {
            if (node.choices.empty() || context.renderer == nullptr) { return; }
            gfx::Renderer2D &renderer = *context.renderer;
            for (std::size_t i = 0; i < node.choices.size(); ++i)
            {
                const data::StoryChoice &choice = node.choices[i];
                const Rect row = choiceRowRect(node, box, static_cast<int>(i));
                renderer.drawRect(row, Color{0.05f, 0.02f, 0.10f, 0.88f});
                renderer.drawRectOutline(row, 1.5f, Color{0.85f, 0.70f, 1.0f, 0.8f});
                const std::string text = detail::resolveText(choice.text, context);
                const Vec2f measured = detail::measureText(context, std::string{}, text, 20.0f);
                detail::drawTextLine(context, std::string{}, text,
                                     Vec2f{
                                         row.x + (row.w - measured.x) * 0.5f,
                                         row.y + (row.h - measured.y) * 0.5f
                                     },
                                     20.0f, Color{0.95f, 0.93f, 1.0f, 1.0f});
            }
        }

        void drawSceneDialogue(const detail::DrawContext &context, const data::StoryNode &node,
                               int revealCodepoints, std::string_view locale, const Rect &box)
        {
            gfx::Renderer2D &renderer = *context.renderer;
            renderer.drawRect(box, Color{0.03f, 0.01f, 0.06f, 0.88f});
            renderer.drawRectOutline(box, 2.0f, Color{0.85f, 0.55f, 0.9f, 0.9f});

            const data::Character *character =
                    context.content != nullptr && !node.speakerId.empty()
                        ? context.content->findCharacter(node.speakerId)
                        : nullptr;
            const std::string fontId =
                    !node.fontId.empty()
                        ? node.fontId
                        : (character != nullptr ? character->defaultFont : std::string{});
            const std::string speaker =
                    character != nullptr ? character->name.resolve(locale) : std::string{};
            const Color nameColor = character != nullptr ? character->nameColor : Color::White;

            // Name plate above the box, tinted with the character's authored name color.
            if (!speaker.empty())
            {
                const Vec2f measured = detail::measureText(context, fontId, speaker, 22.0f);
                const Rect plate{
                    box.x + 18.0f, box.y - 32.0f,
                    std::min(box.w - 36.0f, measured.x + 30.0f), 32.0f
                };
                renderer.drawRect(plate, Color{0.03f, 0.01f, 0.06f, 0.92f});
                renderer.drawRectOutline(plate, 1.5f, detail::withAlpha(nameColor, 0.9f));
                detail::drawTextLine(context, fontId, speaker,
                                     Vec2f{
                                         plate.x + (plate.w - measured.x) * 0.5f,
                                         plate.y + (plate.h - measured.y) * 0.5f
                                     },
                                     22.0f, nameColor);
            }

            const std::string text = node.text.resolve(locale);
            const std::string revealed = detail::truncateUtf8(text, static_cast<std::size_t>(revealCodepoints));
            detail::drawTextWrapped(context, fontId, revealed,
                                    Vec2f{box.x + 26.0f, box.y + 20.0f}, box.w - 52.0f, 22.0f,
                                    Color{0.95f, 0.95f, 1.0f, 1.0f});

            const bool complete = revealCodepoints >= static_cast<int>(detail::codepointCount(text));
            const std::string hint = complete ? "Z / Enter: next" : "...";
            const Vec2f hintSize = renderer.measureText(hint, 1.0f);
            renderer.drawText(hint, Vec2f{box.right() - 20.0f - hintSize.x, box.bottom() - 22.0f}, 1.0f,
                              Color{0.7f, 0.75f, 0.9f, 0.85f});
        }

        void drawEndingCard(const detail::DrawContext &context, const data::EndingSpec &ending,
                            std::string_view locale, const Rect &playfield, int tick)
        {
            gfx::Renderer2D &renderer = *context.renderer;
            std::string backgroundId = ending.backgroundId;
            detail::drawBackground(context, backgroundId, static_cast<float>(tick), playfield);

            if (!ending.imageTexture.empty() && context.assets != nullptr)
            {
                const gfx::TextureHandle texture = context.assets->load(ending.imageTexture);
                const TextureInfo info = context.assets->info(texture);
                if (info.width > 1 && info.height > 0)
                {
                    const float aspect =
                            static_cast<float>(info.width) / static_cast<float>(info.height);
                    float height = playfield.h * 0.45f;
                    float width = height * aspect;
                    if (width > playfield.w * 0.6f)
                    {
                        width = playfield.w * 0.6f;
                        height = width / std::max(0.01f, aspect);
                    }
                    renderer.drawSprite(texture,
                                        Vec2f{playfield.w * 0.5f, playfield.h * 0.32f},
                                        Vec2f{width, height}, Color::White, 0.0f);
                }
            }

            renderer.drawGradient(Rect{
                                      playfield.x, playfield.h * 0.42f, playfield.w,
                                      playfield.h * 0.58f
                                  },
                                  Color{0.0f, 0.0f, 0.0f, 0.0f}, Color{0.0f, 0.0f, 0.0f, 0.82f});

            const std::string title = !ending.title.empty() ? ending.title.resolve(locale) : ending.id;
            const Vec2f titleSize = detail::measureText(context, std::string{}, title, 42.0f);
            detail::drawTextLine(context, std::string{}, title,
                                 Vec2f{
                                     playfield.w * 0.5f - titleSize.x * 0.5f,
                                     playfield.h * 0.52f
                                 },
                                 42.0f, Color{1.0f, 0.92f, 0.82f, 1.0f});
            const std::string description = ending.description.resolve(locale);
            detail::drawTextWrapped(context, std::string{}, description,
                                    Vec2f{playfield.w * 0.18f, playfield.h * 0.62f},
                                    playfield.w * 0.64f, 22.0f, Color{0.92f, 0.92f, 1.0f, 1.0f});
            if (ending.trueEnding)
            {
                const std::string badge = "TRUE ENDING";
                const Vec2f badgeSize = detail::measureText(context, std::string{}, badge, 20.0f);
                detail::drawTextLine(context, std::string{}, badge,
                                     Vec2f{
                                         playfield.w * 0.5f - badgeSize.x * 0.5f,
                                         playfield.h * 0.48f
                                     },
                                     20.0f, Color{1.0f, 0.75f, 0.35f, 1.0f});
            }
        }
    } // namespace

    // =============================================================================
    // StoryPreview::Impl
    // =============================================================================

    struct StoryPreview::Impl
    {
        const data::ContentDatabase *content{nullptr};
        std::string storyId{};
        std::string sceneId{};
        std::string endingId{};
        bool endingMode{false};
        int tick{0};
        int lineStartTick{0};
        int lineIndex{0};
        std::string lastLocale{std::string(data::kDefaultLocale)};
        // Canvas size of the most recent draw() call; picking uses the same
        // rectangles that were rasterized even when the host changes resolution.
        Rect lastCanvas{0.0f, 0.0f, 960.0f, 720.0f};

        [[nodiscard]] const data::Story *story() const
        {
            if (content == nullptr || storyId.empty()) { return nullptr; }
            return content->findStory(storyId);
        }

        [[nodiscard]] const data::StoryScene *scene() const
        {
            const data::Story *document = story();
            if (document == nullptr || sceneId.empty()) { return nullptr; }
            return findScene(*document, sceneId);
        }

        [[nodiscard]] const data::EndingSpec *ending() const
        {
            const data::Story *document = story();
            if (document == nullptr || endingId.empty()) { return nullptr; }
            return findEnding(*document, endingId);
        }

        [[nodiscard]] int lineCount() const
        {
            const data::StoryScene *currentScene = scene();
            return currentScene != nullptr ? static_cast<int>(currentScene->nodes.size()) : 0;
        }

        [[nodiscard]] const data::StoryNode *currentNode() const
        {
            const data::StoryScene *currentScene = scene();
            if (currentScene == nullptr || lineIndex < 0 ||
                lineIndex >= static_cast<int>(currentScene->nodes.size())) { return nullptr; }
            return &currentScene->nodes[static_cast<std::size_t>(lineIndex)];
        }

        // Ending card currently rendered: either an explicitly selected ending or
        // an `ending` typed node in the played scene whose document resolves.
        [[nodiscard]] const data::EndingSpec *activeEnding() const
        {
            if (endingMode) { return ending(); }
            const data::StoryNode *node = currentNode();
            if (node == nullptr || node->kind != data::StoryNodeKind::Ending ||
                node->endingId.empty()) { return nullptr; }
            const data::Story *document = story();
            return document != nullptr ? findEnding(*document, node->endingId) : nullptr;
        }

        [[nodiscard]] bool showsEndingCard() const { return activeEnding() != nullptr; }

        [[nodiscard]] std::string currentText(std::string_view locale) const
        {
            const data::StoryNode *node = currentNode();
            return node != nullptr ? node->text.resolve(locale) : std::string{};
        }

        // Number of code points currently shown by the typewriter for the active
        // node. Deterministic given the preview tick and the line start tick.
        [[nodiscard]] int revealCount(std::string_view locale) const
        {
            const std::string text = currentText(locale);
            const int total = static_cast<int>(detail::codepointCount(text));
            if (total <= 0) { return 0; }
            const int elapsed = std::max(0, tick - lineStartTick);
            return clamp(elapsed * kTypewriterCharsPerTick, 0, total);
        }

        void resetLines()
        {
            const int count = lineCount();
            lineIndex = count > 0 ? 0 : -1;
            lineStartTick = tick;
        }

        void setLineIndexInternal(int index)
        {
            const int count = lineCount();
            if (count <= 0)
            {
                lineIndex = -1;
                return;
            }
            lineIndex = clamp(index, 0, count - 1);
            lineStartTick = tick;
        }
    };

    StoryPreview::StoryPreview() : impl_(std::make_unique<Impl>()) {}

    StoryPreview::~StoryPreview() = default;

    bool StoryPreview::setStory(const data::ContentDatabase &content, std::string storyId,
                                std::string sceneId, std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        clear();
        const data::Story *document = content.findStory(storyId);
        if (document == nullptr)
        {
            if (error != nullptr) { *error = "story '" + storyId + "' not found"; }
            return false;
        }
        const std::string resolvedScene = sceneId.empty() ? document->startScene : sceneId;
        if (findScene(*document, resolvedScene) == nullptr)
        {
            if (error != nullptr) { *error = "scene '" + resolvedScene + "' not found in story '" + storyId + "'"; }
            return false;
        }
        impl_->content = &content;
        impl_->storyId = std::move(storyId);
        impl_->sceneId = resolvedScene;
        impl_->endingId.clear();
        impl_->endingMode = false;
        impl_->tick = 0;
        impl_->lineStartTick = 0;
        impl_->lineIndex = 0;
        impl_->resetLines();
        return true;
    }

    bool StoryPreview::setEnding(const data::ContentDatabase &content, std::string storyId,
                                 std::string endingId, std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        clear();
        const data::Story *document = content.findStory(storyId);
        if (document == nullptr)
        {
            if (error != nullptr) { *error = "story '" + storyId + "' not found"; }
            return false;
        }
        const data::EndingSpec *ending = findEnding(*document, endingId);
        if (ending == nullptr)
        {
            if (error != nullptr) { *error = "ending '" + endingId + "' not found in story '" + storyId + "'"; }
            return false;
        }
        impl_->content = &content;
        impl_->storyId = std::move(storyId);
        impl_->endingId = ending->id;
        impl_->sceneId = ending->sceneId;
        impl_->endingMode = true;
        impl_->tick = 0;
        impl_->lineStartTick = 0;
        impl_->lineIndex = impl_->lineCount() > 0 ? 0 : -1;
        return true;
    }

    void StoryPreview::clear()
    {
        if (impl_ == nullptr) { return; }
        impl_->content = nullptr;
        impl_->storyId.clear();
        impl_->sceneId.clear();
        impl_->endingId.clear();
        impl_->endingMode = false;
        impl_->tick = 0;
        impl_->lineStartTick = 0;
        impl_->lineIndex = 0;
        impl_->lastLocale = std::string(data::kDefaultLocale);
    }

    bool StoryPreview::valid() const
    {
        if (impl_ == nullptr) { return false; }
        if (impl_->endingMode) { return impl_->story() != nullptr && impl_->ending() != nullptr; }
        return impl_->scene() != nullptr;
    }

    const data::StoryScene *StoryPreview::scene() const { return impl_ != nullptr ? impl_->scene() : nullptr; }

    const data::Story *StoryPreview::story() const { return impl_ != nullptr ? impl_->story() : nullptr; }

    void StoryPreview::restart()
    {
        if (impl_ == nullptr) { return; }
        impl_->tick = 0;
        impl_->resetLines();
    }

    void StoryPreview::seek(int tick)
    {
        if (impl_ == nullptr) { return; }
        impl_->tick = std::max(0, tick);
    }

    void StoryPreview::advance(int tick)
    {
        if (impl_ == nullptr || tick <= 0) { return; }
        impl_->tick += tick;
        // Auto-advance across authored node delays. A single large advance may skip
        // several auto lines; the guard bounds pathological authoring data.
        for (int guard = 0; guard < 4096; ++guard)
        {
            const data::StoryNode *node = impl_->currentNode();
            if (node == nullptr || node->autoAdvanceTicks <= 0) { break; }
            if (impl_->tick - impl_->lineStartTick < node->autoAdvanceTicks) { break; }
            if (impl_->lineIndex + 1 >= impl_->lineCount()) { break; }
            impl_->lineStartTick += node->autoAdvanceTicks;
            ++impl_->lineIndex;
        }
    }

    void StoryPreview::setLineIndex(int index)
    {
        if (impl_ == nullptr) { return; }
        impl_->setLineIndexInternal(index);
    }

    int StoryPreview::lineIndex() const { return impl_ != nullptr ? impl_->lineIndex : -1; }

    int StoryPreview::lineCount() const { return impl_ != nullptr ? impl_->lineCount() : 0; }

    int StoryPreview::tick() const { return impl_ != nullptr ? impl_->tick : 0; }

    int StoryPreview::choiceCount() const
    {
        const data::StoryNode *node = impl_ != nullptr ? impl_->currentNode() : nullptr;
        return node != nullptr ? static_cast<int>(node->choices.size()) : 0;
    }

    std::string StoryPreview::choiceText(int index, const std::string &locale) const
    {
        const data::StoryNode *node = impl_ != nullptr ? impl_->currentNode() : nullptr;
        if (node == nullptr || index < 0 || index >= static_cast<int>(node->choices.size())) { return std::string{}; }
        return node->choices[static_cast<std::size_t>(index)].text.resolve(locale);
    }

    int StoryPreview::pickNodeAt(Vec2f logical) const
    {
        if (impl_ == nullptr || !valid()) { return -1; }
        const Rect canvas = impl_->lastCanvas;
        if (impl_->showsEndingCard())
        {
            if (!endingCardRectFor(canvas).contains(logical)) { return -1; }
            if (impl_->lineIndex >= 0) { return impl_->lineIndex; }
            return impl_->lineCount() > 0 ? 0 : -1;
        }
        const data::StoryNode *node = impl_->currentNode();
        if (node == nullptr) { return -1; }
        const Rect box = dialogueBoxFor(canvas);
        if (box.contains(logical)) { return impl_->lineIndex; }
        // Choice rows are rendered above the dialogue box; they select the node
        // that owns the choices (the current choice node).
        for (std::size_t i = 0; i < node->choices.size(); ++i)
        {
            if (choiceRowRect(*node, box, static_cast<int>(i)).contains(logical)) { return impl_->lineIndex; }
        }
        return -1;
    }

    void StoryPreview::draw(gfx::Renderer2D &renderer, gfx::AssetManager &assets,
                            gfx::FontLibrary &fonts, const PreviewOptions &options)
    {
        detail::DrawContext context{
            &renderer, &assets, &fonts, impl_->content, options.locale,
            options.fontScale
        };
        const Rect playfield = detail::playfieldRect(renderer);
        impl_->lastLocale = options.locale;
        impl_->lastCanvas = playfield;

        if (!valid())
        {
            renderer.drawGradient(playfield, Color{0.03f, 0.02f, 0.08f, 1.0f},
                                  Color{0.10f, 0.04f, 0.16f, 1.0f});
            const Vec2f size = renderer.measureText("no story preview", 2.0f);
            renderer.drawText("no story preview",
                              Vec2f{(playfield.w - size.x) * 0.5f, (playfield.h - size.y) * 0.5f},
                              2.0f, Color{1.0f, 0.6f, 0.7f, 1.0f});
            return;
        }

        if (impl_->endingMode)
        {
            const data::EndingSpec *ending = impl_->ending();
            drawEndingCard(context, *ending, options.locale, playfield, impl_->tick);
        } else if (const data::EndingSpec *nodeEnding = impl_->activeEnding();
            nodeEnding !=
            nullptr) { drawEndingCard(context, *nodeEnding, options.locale, playfield, impl_->tick); } else
        {
            const data::StoryScene &currentScene = *impl_->scene();
            // Effective background: the scene default, overridden by the last
            // authored background change at or before the selected node.
            std::string backgroundId = currentScene.backgroundId;
            const int lastIndex =
                    std::min(impl_->lineIndex, static_cast<int>(currentScene.nodes.size()) - 1);
            for (int i = 0; i <= lastIndex; ++i)
            {
                if (!currentScene.nodes[static_cast<std::size_t>(i)].backgroundId.empty())
                {
                    backgroundId = currentScene.nodes[static_cast<std::size_t>(i)].backgroundId;
                }
            }
            detail::drawBackground(context, backgroundId, static_cast<float>(impl_->tick), playfield);
            renderer.drawGradient(Rect{playfield.x, playfield.y, playfield.w, playfield.h * 0.18f},
                                  Color{0.0f, 0.0f, 0.0f, 0.45f}, Color{0.0f, 0.0f, 0.0f, 0.0f});

            const data::StoryNode *node = impl_->currentNode();
            if (node != nullptr)
            {
                const Rect box = dialogueBoxFor(playfield);
                drawPortrait(context, *node, impl_->tick, box);
                const int reveal = impl_->revealCount(options.locale);
                drawSceneDialogue(context, *node, reveal, options.locale, box);
                drawChoices(context, *node, box);
            }
        }

        if (options.drawSafeArea) { detail::drawSafeArea(renderer, playfield, Color{1.0f, 1.0f, 1.0f, 0.20f}); }
        if (!options.drawHelpers) { return; }

        // Editor badge: node kind / speaker / expression of the selected line.
        if (!impl_->endingMode)
        {
            const data::StoryNode *node = impl_->currentNode();
            if (node != nullptr)
            {
                std::string badge = "LINE ";
                badge += std::to_string(impl_->lineIndex + 1);
                badge += "/";
                badge += std::to_string(impl_->lineCount());
                badge += " ";
                badge += data::toString(node->kind);
                if (!node->speakerId.empty())
                {
                    badge += " ";
                    badge += node->speakerId;
                }
                if (!node->expression.empty())
                {
                    badge += " / ";
                    badge += node->expression;
                }
                detail::drawBadge(renderer, Vec2f{playfield.x + 10.0f, playfield.y + 8.0f}, badge,
                                  Color{1.0f, 0.85f, 0.55f, 1.0f});
            }
        }
        detail::drawStatusBar(renderer, playfield, statusLine());
    }

    std::string StoryPreview::statusLine() const
    {
        if (!valid()) { return "no story preview"; }
        std::string status;
        if (impl_->endingMode)
        {
            const data::EndingSpec *ending = impl_->ending();
            status = "ending '" + ending->id + "'";
            status += kSeparator;
            status += "tick " + std::to_string(impl_->tick);
            if (ending->trueEnding)
            {
                status += kSeparator;
                status += "true ending";
            }
            return status;
        }
        const data::StoryNode *node = impl_->currentNode();
        status = "story '" + impl_->storyId + "/" + impl_->sceneId + "'";
        status += kSeparator;
        status += "line " + std::to_string(std::max(0, impl_->lineIndex + 1)) + "/" +
                std::to_string(impl_->lineCount());
        if (node != nullptr)
        {
            status += kSeparator;
            status += "kind ";
            status += data::toString(node->kind);
            status += kSeparator;
            const std::string text = node->text.resolve(impl_->lastLocale);
            const int total = static_cast<int>(detail::codepointCount(text));
            status += "reveal " + std::to_string(impl_->revealCount(impl_->lastLocale)) + "/" +
                    std::to_string(total);
        }
        return status;
    }
} // namespace vstg::preview

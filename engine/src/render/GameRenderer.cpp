#include "vstg/render/GameRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "vstg/core/Log.hpp"

namespace vstg::render
{
    namespace
    {
        Color withAlpha(Color color, float alpha)
        {
            color.a *= alpha;
            return color;
        }

        float hash01(std::uint32_t value)
        {
            value ^= value >> 16u;
            value *= 0x7feb352du;
            value ^= value >> 15u;
            value *= 0x846ca68bu;
            value ^= value >> 16u;
            return static_cast<float>(value & 0x00FFFFFFu) / 16777215.0f;
        }

        void drawTextRight(Renderer2D &renderer, const std::string &text, Vec2f rightAligned, float scale,
                           Color color)
        {
            const Vec2f size = renderer.measureText(text, scale);
            renderer.drawText(text, Vec2f{rightAligned.x - size.x, rightAligned.y}, scale, color, true);
        }

        std::string number(std::uint64_t value) { return std::to_string(value); }
    } // namespace

    void drawStageBackground(const data::Background *background, AssetManager &assets,
                             Renderer2D &renderer, float scrollTicks, Rect playfield)
    {
        if (background == nullptr)
        {
            renderer.drawGradient(playfield, Color{0.03f, 0.02f, 0.08f, 1.0f},
                                  Color{0.10f, 0.04f, 0.16f, 1.0f});
            return;
        }
        renderer.drawGradient(playfield, background->topColor, background->bottomColor);

        // Stars: deterministic per-index positions scrolling downwards.
        const int starCount = clamp(background->starCount, 0, 400);
        for (int i = 0; i < starCount; ++i)
        {
            const float baseX = hash01(static_cast<std::uint32_t>(i) * 1664525u + 1013904223u);
            const float baseY = hash01(static_cast<std::uint32_t>(i) * 22695477u + 1u);
            const float speed = 0.4f + hash01(static_cast<std::uint32_t>(i) * 1103515245u + 12345u) * 1.4f;
            const float y = std::fmod(baseY * playfield.h + scrollTicks * background->starSpeed * speed * 0.1f,
                                      playfield.h);
            const float size = 1.0f + hash01(static_cast<std::uint32_t>(i) * 69069u + 7u) * 2.0f;
            renderer.drawRect(Rect{playfield.x + baseX * playfield.w, playfield.y + y, size, size},
                              background->starColor);
        }

        for (const data::BgLayer &layer: background->layers)
        {
            const gfx::TextureHandle texture = assets.load(layer.texture);
            const TextureInfo description = assets.info(texture);
            // BgLayer::scale and BgLayer::offset are authored in the Background
            // editor; apply them here so the running game matches the live preview.
            const float layerScale = std::max(0.01f, layer.scale);
            const float layerWidth =
                    std::max(4.0f, static_cast<float>(description.width) * layerScale);
            const float layerHeight =
                    std::max(4.0f, static_cast<float>(description.height) * layerScale);
            const Color tint = withAlpha(layer.tint, layer.alpha);
            const auto wrap = [](float value, float span)
            {
                float result = std::fmod(value, span);
                if (result < 0.0f) { result += span; }
                return result;
            };
            const float offsetX = wrap(scrollTicks * layer.scroll.x + layer.offset.x, layerWidth);
            const float offsetY = wrap(scrollTicks * layer.scroll.y + layer.offset.y, layerHeight);
            if (layer.repeat)
            {
                for (float y = -layerHeight; y < playfield.h + layerHeight; y += layerHeight)
                {
                    for (float x = -layerWidth; x < playfield.w + layerWidth; x += layerWidth)
                    {
                        const Rect destination{
                            playfield.x + x - offsetX,
                            playfield.y + y - offsetY,
                            layerWidth,
                            layerHeight
                        };
                        renderer.drawSprite(texture, destination, Rect{}, tint);
                    }
                }
            } else
            {
                const Rect destination{
                    playfield.x - offsetX, playfield.y - offsetY,
                    playfield.w * layerScale, playfield.h * layerScale
                };
                renderer.drawSprite(texture, destination, Rect{}, tint);
                renderer.drawSprite(texture,
                                    Rect{
                                        destination.x + destination.w, destination.y, destination.w,
                                        destination.h
                                    },
                                    Rect{}, tint);
            }
        }
    }

    void drawBullets(const stg::BulletSystem &bullets, AssetManager &assets, Renderer2D &renderer)
    {
        for (const stg::Bullet &bullet: bullets.bullets())
        {
            if (!bullet.alive) { continue; }
            const gfx::TextureHandle texture = assets.load(bullet.sprite);
            const float diameter = std::max(2.0f, bullet.size * 1.8f);
            // Bullet.angle is a content-space (CCW) heading; the renderer rotates
            // clockwise in screen space, hence the negation for directional sprites.
            renderer.drawSprite(texture, bullet.position, Vec2f{diameter, diameter}, bullet.color,
                                -bullet.angle);
        }
    }

    namespace
    {
        void drawPlayer(const stg::GameSession &session, AssetManager &assets, Renderer2D &renderer)
        {
            const stg::PlayerEntity &player = session.player();
            const gfx::TextureHandle texture = assets.load(player.focused ? player.focusSprite : player.sprite);
            renderer.drawSprite(texture, player.position, Vec2f{48.0f, 56.0f}, Color::White, 0.0f);
            if (player.focused)
            {
                renderer.drawRing(player.position, 22.0f, 1.5f, Color{0.55f, 0.9f, 1.0f, 0.55f}, 40);
            }
            // Tiny hitbox dot with a soft outline: the classic STG visual contract.
            renderer.drawCircle(player.position, player.hitbox + 2.5f, Color{1.0f, 0.25f, 0.3f, 0.5f}, 20);
            renderer.drawCircle(player.position, player.hitbox, Color{1.0f, 0.95f, 0.95f, 1.0f}, 20);
            if (player.invulnerable)
            {
                renderer.drawRing(player.position, 30.0f, 2.0f, Color{0.8f, 0.95f, 1.0f, 0.6f}, 48);
            }
        }

        void drawEnemies(const stg::GameSession &session, AssetManager &assets, Renderer2D &renderer)
        {
            for (const stg::EnemyEntity &enemy: session.enemies())
            {
                if (!enemy.alive) continue;
                const gfx::TextureHandle texture = assets.load(enemy.sprite);
                renderer.drawSprite(texture, enemy.position, Vec2f{40.0f, 40.0f}, Color::White, 0.0f);
                if (enemy.maxHp > 0.0f && enemy.hp < enemy.maxHp)
                {
                    const float ratio = clamp(enemy.hp / enemy.maxHp, 0.0f, 1.0f);
                    const Rect bar{enemy.position.x - 18.0f, enemy.position.y - 26.0f, 36.0f, 3.0f};
                    renderer.drawRect(bar, Color{0.1f, 0.05f, 0.12f, 0.8f});
                    renderer.drawRect(Rect{bar.x, bar.y, bar.w * ratio, bar.h},
                                      Color{1.0f, 0.45f, 0.55f, 0.9f});
                }
            }
            if (const stg::BossEntity *boss = session.boss())
            {
                if (!boss->defeated)
                {
                    const gfx::TextureHandle texture = assets.load(boss->sprite);
                    const float size = 96.0f;
                    renderer.drawSprite(texture, boss->position, Vec2f{size, size}, Color::White, 0.0f);
                    if (boss->active)
                    {
                        const float ratio = clamp(boss->hp / std::max(1.0f, boss->maxHp), 0.0f, 1.0f);
                        // Kept below the HUD text rows so labels never overlap the bar.
                        const Rect bar{180.0f, 70.0f, 600.0f, 8.0f};
                        renderer.drawRectOutline(bar.expanded(2.0f), 1.0f, Color{0.9f, 0.8f, 1.0f, 0.8f});
                        renderer.drawRect(Rect{bar.x, bar.y, bar.w * ratio, bar.h},
                                          Color{1.0f, 0.25f, 0.4f, 0.95f});
                    }
                }
            }
        }

        void drawItems(const stg::GameSession &session, Renderer2D &renderer)
        {
            for (const stg::ItemEntity &item: session.items())
            {
                if (!item.alive) continue;
                Color color = Color::Cyan;
                float size = 8.0f;
                switch (item.type)
                {
                    case stg::ItemEntity::Type::Point:
                        color = Color{0.6f, 0.95f, 1.0f, 0.95f};
                        size = 7.0f;
                        break;
                    case stg::ItemEntity::Type::Power:
                        color = Color{1.0f, 0.35f, 0.45f, 0.95f};
                        size = 8.0f;
                        break;
                    case stg::ItemEntity::Type::Bomb:
                        color = Color{0.5f, 1.0f, 0.6f, 0.95f};
                        size = 9.0f;
                        break;
                    case stg::ItemEntity::Type::Life:
                        color = Color{1.0f, 0.6f, 0.9f, 0.95f};
                        size = 10.0f;
                        break;
                }
                renderer.drawRect(Rect{
                                      item.position.x - size * 0.5f, item.position.y - size * 0.5f,
                                      size, size
                                  },
                                  color);
                renderer.drawRectOutline(Rect{
                                             item.position.x - size * 0.5f, item.position.y - size * 0.5f,
                                             size, size
                                         },
                                         1.0f, Color{1.0f, 1.0f, 1.0f, 0.7f});
            }
        }

        void drawDialogue(const stg::GameSession &session, AssetManager &assets, Renderer2D &renderer)
        {
            if (!session.dialogueActive()) { return; }
            const data::Dialogue *dialogue = session.activeDialogue();
            if (dialogue == nullptr || dialogue->lines.empty()) { return; }
            const int index = std::clamp(session.dialogueLineIndex(), 0,
                                         static_cast<int>(dialogue->lines.size()) - 1);
            const data::DialogueLine &line = dialogue->lines[static_cast<std::size_t>(index)];

            const Rect box{40.0f, 500.0f, 880.0f, 180.0f};
            renderer.drawRect(box, Color{0.03f, 0.01f, 0.06f, 0.86f});
            renderer.drawRectOutline(box, 2.0f, Color{0.85f, 0.55f, 0.9f, 0.9f});

            const gfx::TextureHandle portrait = assets.load(line.portrait);
            const TextureInfo portraitInfo = assets.info(portrait);
            if (portraitInfo.width > 1)
            {
                const bool right = line.side == data::Side::Right;
                const float x = right ? box.right() - 150.0f : box.x + 16.0f;
                renderer.drawSprite(portrait, Vec2f{x + 64.0f, box.y + 88.0f}, Vec2f{120.0f, 150.0f},
                                    Color::White, 0.0f);
            }

            const float textX = line.side == data::Side::Right ? box.x + 24.0f : box.x + 178.0f;
            renderer.drawText(line.speaker, Vec2f{textX, box.y + 18.0f}, 2.0f, Color{1.0f, 0.82f, 0.95f, 1.0f});
            renderer.drawText(line.text.resolve(data::kDefaultLocale), Vec2f{textX, box.y + 52.0f}, 2.0f,
                              Color{0.95f, 0.95f, 1.0f, 1.0f});

            const std::string hint = session.dialogueWaitingForInput() ? "Z / Enter: next" : "Z: skip";
            drawTextRight(renderer, hint, Vec2f{box.right() - 20.0f, box.bottom() - 30.0f}, 1.0f,
                          Color{0.7f, 0.75f, 0.9f, 0.85f});
        }
    } // namespace

    void drawSession(const stg::GameSession &session, const data::ContentDatabase &content,
                     AssetManager &assets, Renderer2D &renderer, bool drawHudEnabled,
                     bool drawDialogueEnabled)
    {
        const Rect playfield = stg::kPlayfield;
        const data::Background *background = nullptr;
        if (!session.stage().background.empty()) { background = content.findBackground(session.stage().background); }
        drawStageBackground(background, assets, renderer, static_cast<float>(session.tickCount()),
                            playfield);

        // Slight vignette-ish top/bottom tint keeps sprites readable.
        renderer.drawGradient(Rect{playfield.x, playfield.y, playfield.w, 90.0f},
                              Color{0.0f, 0.0f, 0.0f, 0.35f}, Color{0.0f, 0.0f, 0.0f, 0.0f});

        drawItems(session, renderer);
        drawEnemies(session, assets, renderer);
        drawBullets(session.bullets(), assets, renderer);
        drawPlayer(session, assets, renderer);

        if (drawHudEnabled) { drawHud(session, assets, renderer); }
        if (drawDialogueEnabled) { drawDialogue(session, assets, renderer); }
    }

    void drawHud(const stg::GameSession &session, AssetManager &assets, Renderer2D &renderer)
    {
        (void) assets;
        // Top gradient band.
        renderer.drawGradient(Rect{0.0f, 0.0f, 960.0f, 64.0f}, Color{0.0f, 0.0f, 0.0f, 0.55f},
                              Color{0.0f, 0.0f, 0.0f, 0.0f});
        renderer.drawText("SCORE", Vec2f{18.0f, 12.0f}, 1.0f, Color{0.8f, 0.8f, 0.95f, 1.0f});
        renderer.drawText(number(static_cast<std::uint64_t>(session.score())), Vec2f{18.0f, 26.0f}, 2.0f,
                          Color::White);
        const std::string hi = "HI " + number(static_cast<std::uint64_t>(session.hiScore()));
        renderer.drawText(hi, Vec2f{18.0f, 48.0f}, 1.0f, Color{0.85f, 0.7f, 0.95f, 1.0f});

        renderer.drawText("LIVES " + number(static_cast<std::uint64_t>(session.lives())),
                          Vec2f{640.0f, 14.0f}, 1.0f, Color{1.0f, 0.75f, 0.85f, 1.0f});
        renderer.drawText("BOMBS " + number(static_cast<std::uint64_t>(session.bombs())),
                          Vec2f{640.0f, 32.0f}, 1.0f, Color{0.75f, 1.0f, 0.8f, 1.0f});
        renderer.drawText("POWER " + number(static_cast<std::uint64_t>(session.power())),
                          Vec2f{640.0f, 50.0f}, 1.0f, Color{1.0f, 0.9f, 0.6f, 1.0f});
        drawTextRight(renderer, "GRAZE " + number(static_cast<std::uint64_t>(session.graze())),
                      Vec2f{942.0f, 12.0f}, 1.0f, Color{0.7f, 0.9f, 1.0f, 1.0f});
        drawTextRight(renderer, session.stage().name.resolve(data::kDefaultLocale),
                      Vec2f{942.0f, 32.0f}, 1.0f, Color{0.8f, 0.75f, 1.0f, 0.85f});
        if (session.state() == stg::SessionState::GameOver)
        {
            renderer.drawRect(Rect{0.0f, 300.0f, 960.0f, 100.0f}, Color{0.0f, 0.0f, 0.0f, 0.6f});
            const std::string text = "GAME OVER";
            const Vec2f size = renderer.measureText(text, 4.0f);
            renderer.drawText(text, Vec2f{(960.0f - size.x) * 0.5f, 330.0f}, 4.0f,
                              Color{1.0f, 0.4f, 0.5f, 1.0f});
        } else if (session.state() == stg::SessionState::StageClear)
        {
            renderer.drawRect(Rect{0.0f, 300.0f, 960.0f, 100.0f}, Color{0.0f, 0.0f, 0.0f, 0.6f});
            const std::string text = "STAGE CLEAR";
            const Vec2f size = renderer.measureText(text, 4.0f);
            renderer.drawText(text, Vec2f{(960.0f - size.x) * 0.5f, 330.0f}, 4.0f,
                              Color{0.7f, 1.0f, 0.85f, 1.0f});
        }
    }
} // namespace vstg::render

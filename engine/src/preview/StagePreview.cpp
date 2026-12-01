#include "vstg/preview/Previews.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

#include "PreviewCommon.hpp"
#include "vstg/core/Input.hpp"
#include "vstg/render/GameRenderer.hpp"
#include "vstg/stg/Simulation.hpp"

namespace vstg::preview
{
    namespace
    {
        constexpr std::uint64_t kPreviewSeed = 0x5EEDD00Dull;
        constexpr const char *kSeparator = " | "; // ASCII for the embedded pixel font
        constexpr float kMarkerStripHeight = 10.0f;
        constexpr float kGameWidth = 960.0f; // authored gameplay logical size
        constexpr float kGameHeight = 720.0f;
        constexpr float kPickTolerance = 8.0f; // px around event markers / tick line
        // Forward seeks up to this many ticks continue from the current state instead
        // of replaying the stage from tick 0 (see StagePreview::Impl::seekTo).
        constexpr int kMaxIncrementalSeek = 240;

        // ---------------------------------------------------------------------------
        // Sidebar HUD labels. The engine ships no translation table, so the preview
        // owns the (small, fixed) set of stats strings the sidebar HUD shows. CJK/ko
        // text uses u8 literals so the bytes are UTF-8 on every compiler regardless of
        // the execution character set.
        // ---------------------------------------------------------------------------
        struct LabelSet
        {
            const char *en;
            const char *zhCN;
            const char *zhTW;
            const char *ja;
            const char *ko;
        };

        constexpr LabelSet kHiScoreLabel{
            u8"HI-SCORE", u8"\u6700\u9AD8\u5206", u8"\u6700\u9AD8\u5206",
            u8"\u30CF\u30A4\u30B9\u30B3\u30A2", u8"\uCD5C\uACE0\u0020\uC810\uC218"
        };
        constexpr LabelSet kScoreLabel{
            u8"SCORE", u8"\u5206\u6570", u8"\u5206\u6578", u8"\u30B9\u30B3\u30A2",
            u8"\uC810\uC218"
        };
        constexpr LabelSet kLivesLabel{
            u8"LIVES", u8"\u6B8B\u673A", u8"\u6B98\u6A5F", u8"\u6B8B\u6A5F",
            u8"\uC794\uAE30"
        };
        constexpr LabelSet kBombsLabel{
            u8"BOMBS", u8"\u70B8\u5F39", u8"\u70B8\u5F48", u8"\u30DC\u30E0",
            u8"\uD3ED\uD0C4"
        };
        constexpr LabelSet kPowerLabel{
            u8"POWER", u8"\u706B\u529B", u8"\u706B\u529B", u8"\u30D1\u30EF\u30FC",
            u8"\uD30C\uC6CC"
        };
        constexpr LabelSet kGrazeLabel{
            u8"GRAZE", u8"\u64E6\u5F39", u8"\u64E6\u5F48", u8"\u30B0\u30EC\u30A4\u30BA",
            u8"\uADF8\uB808\uC774\uC988"
        };
        constexpr LabelSet kDifficultyLabel{
            u8"DIFFICULTY", u8"\u96BE\u5EA6",
            u8"\u96E3\u5EA6", u8"\u96E3\u6613\u5EA6",
            u8"\uB09C\uC774\uB3C4"
        };

        constexpr LabelSet kEasyLabel{
            u8"Easy", u8"\u7B80\u5355", u8"\u7C21\u55AE", u8"\u30A4\u30FC\u30B8\u30FC",
            u8"\uC774\uC9C0"
        };
        constexpr LabelSet kNormalLabel{
            u8"Normal", u8"\u666E\u901A", u8"\u666E\u901A",
            u8"\u30CE\u30FC\u30DE\u30EB", u8"\uB178\uBA40"
        };
        constexpr LabelSet kHardLabel{
            u8"Hard", u8"\u56F0\u96BE", u8"\u56F0\u96E3", u8"\u30CF\u30FC\u30C9",
            u8"\uD558\uB4DC"
        };
        constexpr LabelSet kLunaticLabel{
            u8"Lunatic", u8"\u72C2\u6C14", u8"\u72C2\u6C23",
            u8"\u30EB\u30CA\u30C6\u30A3\u30C3\u30AF", u8"\uB8E8\uB098\uD2F1"
        };

        // The built-in sidebar HUD falls back to the engine's embedded 5x7 ASCII font
        // when the project has no in-game TTF, so its built-in labels stay ASCII. Fully
        // localized sidebar text is authored through the optional `hudOverlayScreen`
        // ScreenSpec (UiElement LocalizedText), rendered with the project game font.
        [[nodiscard]] const char *localized(const LabelSet &labels, std::string_view /*locale*/) { return labels.en; }

        [[nodiscard]] const LabelSet &difficultyLabels(data::Difficulty difficulty)
        {
            switch (difficulty)
            {
                case data::Difficulty::Easy: return kEasyLabel;
                case data::Difficulty::Normal: return kNormalLabel;
                case data::Difficulty::Hard: return kHardLabel;
                case data::Difficulty::Lunatic: return kLunaticLabel;
            }
            return kNormalLabel;
        }

        // ---------------------------------------------------------------------------
        // Event marker geometry — a single source of truth shared by draw() and
        // pickEventAt() so hit testing always matches the rendered markers.
        // ---------------------------------------------------------------------------
        [[nodiscard]] float eventMarkerX(const Rect &playfield, int tick, int length)
        {
            const float safeLength = static_cast<float>(std::max(1, length));
            const float position = clamp(static_cast<float>(tick) / safeLength, 0.0f, 1.0f);
            return playfield.x + position * playfield.w;
        }

        [[nodiscard]] Rect markerStripRect(const Rect &playfield)
        {
            return Rect{playfield.x, playfield.y, playfield.w, kMarkerStripHeight};
        }

        // Game offset inside the playfield: authored content is 960x720; when the
        // layout playfield differs we center-fit it (no scaling) and warn in the
        // status line. For every built-in preset this is exactly the playfield origin.
        [[nodiscard]] Vec2f gameOffsetFor(const Rect &playfield)
        {
            return Vec2f{
                playfield.x + (playfield.w - kGameWidth) * 0.5f,
                playfield.y + (playfield.h - kGameHeight) * 0.5f
            };
        }

        [[nodiscard]] bool playfieldMatchesGame(const Rect &playfield)
        {
            return std::fabs(playfield.w - kGameWidth) < 0.5f &&
                   std::fabs(playfield.h - kGameHeight) < 0.5f;
        }

        // ---------------------------------------------------------------------------
        // Stage entity drawing (player-less composition + translated player pass).
        // ---------------------------------------------------------------------------

        void drawEnemiesAndBoss(const stg::GameSession &session, gfx::AssetManager &assets,
                                gfx::Renderer2D &renderer)
        {
            for (const stg::EnemyEntity &enemy: session.enemies())
            {
                if (!enemy.alive) { continue; }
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
            const stg::BossEntity *boss = session.boss();
            if (boss == nullptr || boss->defeated) { return; }
            const gfx::TextureHandle texture = assets.load(boss->sprite);
            renderer.drawSprite(texture, boss->position, Vec2f{96.0f, 96.0f}, Color::White, 0.0f);
            if (boss->active)
            {
                const float ratio = clamp(boss->hp / std::max(1.0f, boss->maxHp), 0.0f, 1.0f);
                const Rect bar{180.0f, 70.0f, 600.0f, 8.0f};
                renderer.drawRectOutline(bar.expanded(2.0f), 1.0f, Color{0.9f, 0.8f, 1.0f, 0.8f});
                renderer.drawRect(Rect{bar.x, bar.y, bar.w * ratio, bar.h}, Color{1.0f, 0.25f, 0.4f, 0.95f});
            }
        }

        void drawItems(const stg::GameSession &session, gfx::Renderer2D &renderer)
        {
            for (const stg::ItemEntity &item: session.items())
            {
                if (!item.alive) { continue; }
                Color color = Color::Cyan;
                float size = 8.0f;
                switch (item.type)
                {
                    case stg::ItemEntity::Type::Point: color = Color{0.6f, 0.95f, 1.0f, 0.95f};
                        break;
                    case stg::ItemEntity::Type::Power: color = Color{1.0f, 0.35f, 0.45f, 0.95f};
                        break;
                    case stg::ItemEntity::Type::Bomb: color = Color{0.5f, 1.0f, 0.6f, 0.95f};
                        break;
                    case stg::ItemEntity::Type::Life: color = Color{1.0f, 0.6f, 0.9f, 0.95f};
                        size = 10.0f;
                        break;
                }
                const Rect rect{item.position.x - size * 0.5f, item.position.y - size * 0.5f, size, size};
                renderer.drawRect(rect, color);
                renderer.drawRectOutline(rect, 1.0f, Color{1.0f, 1.0f, 1.0f, 0.7f});
            }
        }

        // Minimal translated game HUD for the custom-layout path where render::drawHud
        // (authored 0,0 coordinates) cannot be used directly.
        void drawGameHud(const stg::GameSession &session, gfx::Renderer2D &renderer)
        {
            renderer.drawGradient(Rect{0.0f, 0.0f, kGameWidth, 64.0f}, Color{0.0f, 0.0f, 0.0f, 0.55f},
                                  Color{0.0f, 0.0f, 0.0f, 0.0f});
            renderer.drawText("SCORE", Vec2f{18.0f, 12.0f}, 1.0f, Color{0.8f, 0.8f, 0.95f, 1.0f});
            renderer.drawText(std::to_string(session.score()), Vec2f{18.0f, 26.0f}, 2.0f, Color::White);
            renderer.drawText("HI " + std::to_string(session.hiScore()), Vec2f{18.0f, 48.0f}, 1.0f,
                              Color{0.85f, 0.7f, 0.95f, 1.0f});
            renderer.drawText("LIVES " + std::to_string(session.lives()), Vec2f{640.0f, 14.0f}, 1.0f,
                              Color{1.0f, 0.75f, 0.85f, 1.0f});
            renderer.drawText("BOMBS " + std::to_string(session.bombs()), Vec2f{640.0f, 32.0f}, 1.0f,
                              Color{0.75f, 1.0f, 0.8f, 1.0f});
            renderer.drawText("POWER " + std::to_string(session.power()), Vec2f{640.0f, 50.0f}, 1.0f,
                              Color{1.0f, 0.9f, 0.6f, 1.0f});
            renderer.drawText("GRAZE " + std::to_string(session.graze()), Vec2f{800.0f, 12.0f}, 1.0f,
                              Color{0.7f, 0.9f, 1.0f, 1.0f});
        }

        void drawStageDialogue(const stg::GameSession &session, const detail::DrawContext &context)
        {
            if (context.renderer == nullptr || !session.dialogueActive()) { return; }
            const data::Dialogue *dialogue = session.activeDialogue();
            if (dialogue == nullptr || dialogue->lines.empty()) { return; }
            gfx::Renderer2D &renderer = *context.renderer;
            const int index = std::clamp(session.dialogueLineIndex(), 0,
                                         static_cast<int>(dialogue->lines.size()) - 1);
            const data::DialogueLine &line = dialogue->lines[static_cast<std::size_t>(index)];

            const Rect box{40.0f, 500.0f, 880.0f, 180.0f};
            renderer.drawRect(box, Color{0.03f, 0.01f, 0.06f, 0.86f});
            renderer.drawRectOutline(box, 2.0f, Color{0.85f, 0.55f, 0.9f, 0.9f});

            if (context.assets != nullptr)
            {
                const gfx::TextureHandle portrait = context.assets->load(line.portrait);
                const TextureInfo portraitInfo = context.assets->info(portrait);
                if (portraitInfo.width > 1)
                {
                    const bool right = line.side == data::Side::Right;
                    const float x = right ? box.right() - 150.0f : box.x + 16.0f;
                    renderer.drawSprite(portrait, Vec2f{x + 64.0f, box.y + 88.0f}, Vec2f{120.0f, 150.0f},
                                        Color::White, 0.0f);
                }
            }

            const std::string text = detail::resolveText(line.text, context);
            const float textX = line.side == data::Side::Right ? box.x + 24.0f : box.x + 178.0f;
            detail::drawTextLine(context, line.fontId, line.speaker, Vec2f{textX, box.y + 14.0f}, 22.0f,
                                 Color{1.0f, 0.82f, 0.95f, 1.0f});
            detail::drawTextWrapped(context, line.fontId, text, Vec2f{textX, box.y + 48.0f},
                                    box.right() - textX - 24.0f, 20.0f, Color{0.95f, 0.95f, 1.0f, 1.0f});

            const std::string hint = session.dialogueWaitingForInput() ? "Z / Enter: next" : "Z: skip";
            const Vec2f hintSize = renderer.measureText(hint, 1.0f);
            renderer.drawText(hint, Vec2f{box.right() - 20.0f - hintSize.x, box.bottom() - 22.0f}, 1.0f,
                              Color{0.7f, 0.75f, 0.9f, 0.85f});
        }

        // Stage composition for the editor's "hide player" option. render::drawSession
        // always paints the player, so this variant reuses the same background / HUD /
        // bullet helpers and only the entity passes are local. Drawn in authored
        // 0,0-based coordinates; the caller applies the layout draw offset.
        void drawSessionWithoutPlayer(const stg::GameSession &session,
                                      const detail::DrawContext &context, bool drawHudEnabled)
        {
            gfx::Renderer2D &renderer = *context.renderer;
            const Rect playfield = stg::kPlayfield;
            const data::Background *background = nullptr;
            if (context.content != nullptr && !session.stage().background.empty())
            {
                background = context.content->findBackground(session.stage().background);
            }
            detail::drawBackground(context, background, static_cast<float>(session.tickCount()), playfield);
            renderer.drawGradient(Rect{playfield.x, playfield.y, playfield.w, 90.0f},
                                  Color{0.0f, 0.0f, 0.0f, 0.35f}, Color{0.0f, 0.0f, 0.0f, 0.0f});
            drawItems(session, renderer);
            drawEnemiesAndBoss(session, *context.assets, renderer);
            render::drawBullets(session.bullets(), *context.assets, renderer);
            if (drawHudEnabled) { drawGameHud(session, renderer); }
            drawStageDialogue(session, context);
        }

        // ---------------------------------------------------------------------------
        // Sidebar HUD
        // ---------------------------------------------------------------------------

        struct HudEntry
        {
            std::string label;
            std::string value;
            Color accent;
        };

        [[nodiscard]] std::vector<HudEntry> buildSidebarEntries(const stg::GameSession &session,
                                                                std::string_view locale)
        {
            std::vector<HudEntry> entries;
            entries.reserve(7);
            entries.push_back({
                localized(kHiScoreLabel, locale), std::to_string(session.hiScore()),
                Color{1.0f, 0.86f, 0.55f, 1.0f}
            });
            entries.push_back({
                localized(kScoreLabel, locale), std::to_string(session.score()),
                Color{0.98f, 0.96f, 1.0f, 1.0f}
            });
            entries.push_back({
                localized(kLivesLabel, locale), std::to_string(session.lives()),
                Color{1.0f, 0.70f, 0.82f, 1.0f}
            });
            entries.push_back({
                localized(kBombsLabel, locale), std::to_string(session.bombs()),
                Color{0.72f, 1.0f, 0.78f, 1.0f}
            });
            entries.push_back({
                localized(kPowerLabel, locale), std::to_string(session.power()),
                Color{1.0f, 0.90f, 0.58f, 1.0f}
            });
            entries.push_back({
                localized(kGrazeLabel, locale), std::to_string(session.graze()),
                Color{0.62f, 0.90f, 1.0f, 1.0f}
            });
            entries.push_back({
                localized(kDifficultyLabel, locale),
                localized(difficultyLabels(session.config().difficulty), locale),
                Color{0.85f, 0.72f, 1.0f, 1.0f}
            });
            return entries;
        }

        void drawSidebarHud(const detail::DrawContext &context, const Rect &sidebar,
                            const std::vector<HudEntry> &entries, const std::string &title)
        {
            gfx::Renderer2D &renderer = *context.renderer;
            const float padding = clamp(sidebar.w * 0.06f, 10.0f, 26.0f);
            const bool horizontal = sidebar.w >= sidebar.h;
            if (horizontal)
            {
                // Bottom info bar: a 4x2 grid of compact stat blocks; an authored title
                // fills the spare eighth cell.
                const int columns = 4;
                const int rows = 2;
                const float cellWidth = sidebar.w / static_cast<float>(columns);
                const float cellHeight = sidebar.h / static_cast<float>(rows);
                const int lastColumn = columns - 1;
                const int lastRow = rows - 1;
                for (std::size_t i = 0; i < entries.size(); ++i)
                {
                    const int column = static_cast<int>(i) % columns;
                    const int row = static_cast<int>(i) / columns;
                    const float x = sidebar.x + static_cast<float>(column) * cellWidth + 14.0f;
                    const float y = sidebar.y + static_cast<float>(row) * cellHeight + 6.0f;
                    detail::drawTextLine(context, std::string{}, entries[i].label, Vec2f{x, y}, 13.0f,
                                         Color{0.62f, 0.62f, 0.74f, 1.0f});
                    detail::drawTextLine(context, std::string{}, entries[i].value, Vec2f{x, y + 15.0f},
                                         22.0f, entries[i].accent);
                }
                if (!title.empty())
                {
                    const Vec2f measured = detail::measureText(context, std::string{}, title, 18.0f);
                    detail::drawTextLine(context, std::string{}, title,
                                         Vec2f{
                                             sidebar.x + static_cast<float>(lastColumn) * cellWidth +
                                             (cellWidth - measured.x) * 0.5f,
                                             sidebar.y + static_cast<float>(lastRow) * cellHeight +
                                             (cellHeight - measured.y) * 0.5f
                                         },
                                         18.0f, Color{0.85f, 0.80f, 0.95f, 0.95f});
                }
                return;
            }
            // Vertical sidebar: one stat block per row, label above a larger value.
            float top = sidebar.y + padding;
            float available = sidebar.h - padding * 2.0f;
            if (!title.empty())
            {
                const Vec2f measured = detail::measureText(context, std::string{}, title, 22.0f);
                detail::drawTextLine(context, std::string{}, title,
                                     Vec2f{sidebar.x + (sidebar.w - measured.x) * 0.5f, top}, 22.0f,
                                     Color{0.88f, 0.82f, 0.98f, 0.95f});
                top += 38.0f;
                available -= 38.0f;
            }
            // Leave room for the editor status bar drawn at the canvas bottom.
            available -= 22.0f;
            const float rowHeight =
                    std::max(38.0f, available / static_cast<float>(std::max<std::size_t>(1, entries.size())));
            float y = top;
            for (const HudEntry &entry: entries)
            {
                detail::drawTextLine(context, std::string{}, entry.label,
                                     Vec2f{sidebar.x + padding, y}, 15.0f,
                                     Color{0.62f, 0.62f, 0.74f, 1.0f});
                detail::drawTextLine(context, std::string{}, entry.value,
                                     Vec2f{sidebar.x + padding, y + rowHeight * 0.32f}, 28.0f,
                                     entry.accent);
                y += rowHeight;
                if (y < sidebar.bottom() - 30.0f)
                {
                    renderer.drawRect(Rect{sidebar.x + padding, y - 6.0f, sidebar.w - padding * 2.0f, 1.0f},
                                      Color{0.9f, 0.85f, 1.0f, 0.08f});
                }
            }
        }

        void drawHudOverlayElements(const detail::DrawContext &context, const std::string &overlayScreenId)
        {
            if (context.renderer == nullptr || context.content == nullptr || overlayScreenId.empty()) { return; }
            const data::ScreenSpec *overlay = context.content->findScreen(overlayScreenId);
            if (overlay == nullptr) { return; }
            std::vector<std::size_t> order(overlay->elements.size());
            std::iota(order.begin(), order.end(), std::size_t{0});
            std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b)
            {
                return overlay->elements[a].zOrder < overlay->elements[b].zOrder;
            });
            for (const std::size_t index: order)
            {
                const data::UiElement &element = overlay->elements[index];
                if (!element.visible) { continue; }
                detail::drawUiElement(context, element, false);
            }
        }

        void drawCenteredEmbedded(gfx::Renderer2D &renderer, Rect canvas, std::string_view text,
                                  Color color)
        {
            const float scale = 2.0f;
            const Vec2f size = renderer.measureText(text, scale);
            renderer.drawText(text,
                              Vec2f{
                                  canvas.x + (canvas.w - size.x) * 0.5f,
                                  canvas.y + (canvas.h - size.y) * 0.5f
                              },
                              scale, color);
        }
    } // namespace

    // =============================================================================
    // StagePreview::Impl
    // =============================================================================

    struct StagePreview::Impl
    {
        const data::ContentDatabase *content{nullptr};
        std::string stageId{};
        std::string characterId{};
        data::Difficulty difficulty{data::Difficulty::Normal};
        data::GameScreenLayout layout{};
        std::unique_ptr<stg::GameSession> session{};
        bool valid{false};
        int selectedEvent{-1};
        bool showEventMarkers{true};
        bool showPlayer{true};
        bool autoShoot{false};
        bool autoMove{false};

        [[nodiscard]] data::ScreenLayoutMetrics metrics() const { return data::layoutMetrics(layout); }

        [[nodiscard]] InputFrame inputFor(int tick) const
        {
            InputFrame input{};
            if (autoShoot) { input.press(Button::Shot); }
            if (autoMove && session != nullptr)
            {
                // Deterministic scripted movement for the editor preview: sweep the
                // player in a fixed pattern so gameplay looks alive without input.
                const float phase = static_cast<float>(tick);
                const float targetX = 480.0f + 220.0f * std::sin(phase * 0.02f);
                const Vec2f position = session->player().position;
                if (position.x < targetX - 6.0f) { input.press(Button::Right); } else if (position.x > targetX + 6.0f)
                {
                    input.press(Button::Left);
                }
                const float targetY = 610.0f + 40.0f * std::sin(phase * 0.013f);
                if (position.y < targetY - 8.0f) { input.press(Button::Down); } else if (position.y > targetY + 8.0f)
                {
                    input.press(Button::Up);
                }
            }
            return input;
        }

        [[nodiscard]] bool scriptedInput() const noexcept { return autoShoot || autoMove; }

        [[nodiscard]] int timelineLength() const
        {
            if (!session) { return 0; }
            const data::Stage &stage = session->stage();
            int length = stage.length;
            for (const data::StageEvent &event: stage.events) { length = std::max(length, event.tick); }
            return std::max(length, 1);
        }

        // Seeking always rebuilds the simulation from tick 0 and replays the tick
        // function, so the displayed frame is a pure function of the target tick.
        void seekTo(int target)
        {
            if (!session) { return; }
            const int clamped = clamp(target, 0, timelineLength());
            const int current = session->tickCount();
            // Scrubbing forward is exact on this deterministic simulation, and stepping
            // the remaining ticks is O(delta) instead of replaying the whole stage from
            // tick 0 — that keeps a playhead drag responsive on long documents.
            if (!scriptedInput() && clamped >= current && (clamped - current) <= kMaxIncrementalSeek)
            {
                while (session->tickCount() < clamped) { session->tick(InputFrame{}); }
                return;
            }
            session->reset();
            if (!scriptedInput())
            {
                session->seekToTick(clamped);
                return;
            }
            while (session->tickCount() < clamped) { session->tick(inputFor(session->tickCount())); }
        }

        void advanceBy(int delta)
        {
            if (!session || delta == 0) { return; }
            const int target = session->tickCount() + delta;
            if (delta < 0)
            {
                seekTo(target);
                return;
            }
            const int clamped = clamp(target, 0, timelineLength());
            while (session->tickCount() < clamped) { session->tick(inputFor(session->tickCount())); }
        }
    };

    StagePreview::StagePreview() : impl_(std::make_unique<Impl>()) {}

    StagePreview::~StagePreview() = default;

    void StagePreview::setLayout(const data::GameScreenLayout &layout)
    {
        if (impl_ != nullptr) { impl_->layout = layout; }
    }

    data::ScreenLayoutMetrics StagePreview::layoutMetrics() const
    {
        return impl_ != nullptr ? impl_->metrics() : data::ScreenLayoutMetrics{};
    }

    bool StagePreview::setStage(const data::ContentDatabase &content, std::string stageId,
                                std::string characterId, data::Difficulty difficulty,
                                std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        clear();
        const data::Stage *stageDocument = content.findStage(stageId);
        if (stageDocument == nullptr)
        {
            if (error != nullptr) { *error = "stage '" + stageId + "' not found"; }
            return false;
        }

        // The requested character may have been deleted while the stage editor was
        // open; fall back to the project's first player character (then any
        // character, then the runtime's built-in default) so editing keeps working.
        std::string resolvedCharacter = characterId;
        if (resolvedCharacter.empty() || content.findCharacter(resolvedCharacter) == nullptr)
        {
            resolvedCharacter.clear();
            for (const std::string &id: content.characterIds())
            {
                const data::Character *candidate = content.findCharacter(id);
                if (candidate != nullptr && candidate->role == data::CharacterRole::Player)
                {
                    resolvedCharacter = id;
                    break;
                }
            }
            if (resolvedCharacter.empty() && !content.characterIds().empty())
            {
                resolvedCharacter = content.characterIds().front();
            }
            if (resolvedCharacter.empty()) { resolvedCharacter = "reimu"; }
        }

        stg::SessionConfig config{};
        config.characterId = resolvedCharacter;
        config.stageId = stageId;
        config.difficulty = difficulty;
        config.seed = kPreviewSeed;
        config.previewMode = true;
        config.invulnerable = false;

        impl_->content = &content;
        impl_->stageId = stageId;
        impl_->characterId = resolvedCharacter;
        impl_->difficulty = difficulty;
        impl_->session = std::make_unique<stg::GameSession>(content, config);
        impl_->valid = true;
        impl_->selectedEvent = -1;
        impl_->seekTo(0);
        return true;
    }

    void StagePreview::clear()
    {
        if (impl_ == nullptr) { return; }
        impl_->session.reset();
        impl_->content = nullptr;
        impl_->stageId.clear();
        impl_->characterId.clear();
        impl_->valid = false;
        impl_->selectedEvent = -1;
        // The layout is a canvas-level view setting, not part of the stage
        // document, so clearing the document keeps it.
    }

    bool StagePreview::valid() const { return impl_ != nullptr && impl_->valid && impl_->session != nullptr; }

    const data::Stage *StagePreview::stage() const
    {
        if (!valid()) { return nullptr; }
        return &impl_->session->stage();
    }

    const data::ContentDatabase *StagePreview::content() const { return impl_ != nullptr ? impl_->content : nullptr; }

    const stg::GameSession *StagePreview::session() const { return impl_ != nullptr ? impl_->session.get() : nullptr; }

    void StagePreview::restart()
    {
        if (!valid()) { return; }
        impl_->session->reset();
    }

    void StagePreview::seek(int tick)
    {
        if (!valid()) { return; }
        impl_->seekTo(tick);
    }

    void StagePreview::advance(int tick)
    {
        if (!valid()) { return; }
        impl_->advanceBy(tick);
    }

    int StagePreview::tick() const { return valid() ? impl_->session->tickCount() : 0; }

    int StagePreview::timelineLength() const { return impl_ != nullptr ? impl_->timelineLength() : 0; }

    void StagePreview::setSelectedEvent(int eventIndex)
    {
        if (!valid() || eventIndex < 0 ||
            eventIndex >= static_cast<int>(impl_->session->stage().events.size()))
        {
            impl_->selectedEvent = -1;
            return;
        }
        impl_->selectedEvent = eventIndex;
    }

    void StagePreview::setShowEventMarkers(bool show) { if (impl_ != nullptr) { impl_->showEventMarkers = show; } }

    void StagePreview::setShowPlayer(bool show) { if (impl_ != nullptr) { impl_->showPlayer = show; } }

    void StagePreview::setSimulateInput(bool autoShoot, bool autoMove)
    {
        if (impl_ == nullptr) { return; }
        impl_->autoShoot = autoShoot;
        impl_->autoMove = autoMove;
    }

    int StagePreview::pickEventAt(Vec2f logical) const
    {
        if (!valid()) { return -1; }
        const data::ScreenLayoutMetrics metrics = impl_->metrics();
        const Rect playfield = metrics.playfield;
        const std::vector<data::StageEvent> &events = impl_->session->stage().events;
        const int length = std::max(1, impl_->timelineLength());

        // Event markers live on the strip at the top of the playfield. Pick the
        // nearest marker within ~8 px so densely authored events stay selectable.
        if (impl_->showEventMarkers)
        {
            const bool inStripBand =
                    logical.y >= playfield.y - 2.0f && logical.y <= playfield.y + kMarkerStripHeight + 4.0f;
            if (inStripBand)
            {
                int bestIndex = -1;
                float bestDistance = kPickTolerance + 0.001f;
                for (std::size_t i = 0; i < events.size(); ++i)
                {
                    const float distance =
                            std::fabs(logical.x - eventMarkerX(playfield, events[i].tick, length));
                    if (distance <= kPickTolerance && distance < bestDistance)
                    {
                        bestDistance = distance;
                        bestIndex = static_cast<int>(i);
                    }
                }
                if (bestIndex >= 0) { return bestIndex; }
            }
        }

        // Selected event tick line (rendered across the playfield height).
        if (impl_->selectedEvent >= 0 && impl_->selectedEvent < static_cast<int>(events.size()))
        {
            const float x = eventMarkerX(playfield, events[static_cast<std::size_t>(impl_->selectedEvent)].tick,
                                         length);
            if (std::fabs(logical.x - x) <= kPickTolerance && logical.y >= playfield.y &&
                logical.y <= playfield.bottom()) { return impl_->selectedEvent; }
        }
        return -1;
    }

    void StagePreview::draw(gfx::Renderer2D &renderer, gfx::AssetManager &assets,
                            gfx::FontLibrary &fonts, const PreviewOptions &options)
    {
        detail::DrawContext context{
            &renderer, &assets, &fonts, impl_->content, options.locale,
            options.fontScale
        };
        const data::ScreenLayoutMetrics metrics = impl_->metrics();
        const Rect canvas = detail::canvasRectFor(metrics);
        const Rect playfield = metrics.playfield;

        if (!valid())
        {
            renderer.drawGradient(canvas, Color{0.03f, 0.02f, 0.08f, 1.0f},
                                  Color{0.10f, 0.04f, 0.16f, 1.0f});
            drawCenteredEmbedded(renderer, canvas, "no stage preview", Color{1.0f, 0.6f, 0.7f, 1.0f});
            renderer.setDrawOffset(Vec2f{0.0f, 0.0f});
            return;
        }

        // Full-canvas background first: it is the letterbox/pillar colour for
        // layouts where the playfield does not fill the whole canvas.
        renderer.drawGradient(canvas, Color{0.02f, 0.015f, 0.04f, 1.0f},
                              Color{0.055f, 0.03f, 0.09f, 1.0f});

        // Game content is authored in 960x720 coordinates; translate it into the
        // layout playfield. No clip API exists, so the sidebar is painted after the
        // game and covers any right/bottom overflow for the built-in presets.
        const Vec2f gameOffset = gameOffsetFor(playfield);
        renderer.setDrawOffset(gameOffset);
        if (impl_->showPlayer)
        {
            render::drawSession(*impl_->session, *impl_->content, assets, renderer, options.drawHud, true);
        } else { drawSessionWithoutPlayer(*impl_->session, context, options.drawHud); }
        renderer.setDrawOffset(Vec2f{0.0f, 0.0f});

        if (impl_->layout.sidebarVisible)
        {
            const Rect sidebar = metrics.sidebar;
            if (sidebar.w > 1.0f && sidebar.h > 1.0f)
            {
                renderer.drawRect(sidebar, impl_->layout.sidebarColor);
                if (!impl_->layout.sidebarTexture.empty())
                {
                    const gfx::TextureHandle texture = assets.load(impl_->layout.sidebarTexture);
                    if (assets.info(texture).width > 1)
                    {
                        renderer.drawSprite(texture, sidebar.center(), Vec2f{sidebar.w, sidebar.h},
                                            Color::White, 0.0f);
                    }
                }
                const std::string title = detail::resolveText(impl_->layout.sidebarTitle, context);
                if (impl_->layout.drawSidebarHud)
                {
                    const std::vector<HudEntry> entries =
                            buildSidebarEntries(*impl_->session, options.locale);
                    drawSidebarHud(context, sidebar, entries, title);
                }
                // Screen-authored elements are drawn over the default sidebar HUD.
                drawHudOverlayElements(context, impl_->layout.hudOverlayScreen);
            }
        }

        if (impl_->layout.showFrameBorder)
        {
            renderer.drawRectOutline(canvas.expanded(-1.0f), 2.0f, Color{0.35f, 0.32f, 0.44f, 0.95f});
            renderer.drawRectOutline(playfield, 1.0f, Color{0.55f, 0.48f, 0.70f, 0.35f});
        }

        if (options.drawSafeArea) { detail::drawSafeArea(renderer, playfield, Color{1.0f, 1.0f, 1.0f, 0.20f}); }
        if (!options.drawHelpers) { return; }

        const int length = std::max(1, impl_->timelineLength());
        const std::vector<data::StageEvent> &events = impl_->session->stage().events;
        if (impl_->showEventMarkers && !events.empty())
        {
            renderer.drawRect(markerStripRect(playfield), Color{0.0f, 0.0f, 0.0f, 0.45f});
            for (std::size_t i = 0; i < events.size(); ++i)
            {
                const data::StageEvent &event = events[i];
                const float x = eventMarkerX(playfield, event.tick, length);
                const Color color = detail::stageEventColor(event.type);
                renderer.drawRect(Rect{x - 1.0f, playfield.y, 3.0f, kMarkerStripHeight - 2.0f},
                                  color);
                if (i == static_cast<std::size_t>(impl_->selectedEvent))
                {
                    renderer.drawRect(Rect{x - 2.0f, playfield.y, 5.0f, kMarkerStripHeight - 2.0f},
                                      Color::White);
                }
            }
        }

        if (impl_->selectedEvent >= 0 && impl_->selectedEvent < static_cast<int>(events.size()))
        {
            const data::StageEvent &event = events[static_cast<std::size_t>(impl_->selectedEvent)];
            const float x = eventMarkerX(playfield, event.tick, length);
            const Color color = detail::stageEventColor(event.type);
            renderer.drawLine(Vec2f{x, playfield.y}, Vec2f{x, playfield.bottom()}, 1.5f,
                              detail::withAlpha(color, 0.85f));
            renderer.drawRect(Rect{x - 5.0f, playfield.bottom() - 26.0f, 10.0f, 10.0f}, color);
            std::string label = "EVENT ";
            label += data::toString(event.type);
            label += " @";
            label += std::to_string(event.tick);
            detail::drawBadge(renderer, Vec2f{x + 7.0f, playfield.bottom() - 34.0f}, label, color);
        }

        detail::drawStatusBar(renderer, canvas, statusLine());
    }

    std::string StagePreview::statusLine() const
    {
        if (!valid()) { return "no stage preview"; }
        const stg::GameSession &session = *impl_->session;
        const data::ScreenLayoutMetrics metrics = impl_->metrics();
        std::string status = "tick " + std::to_string(session.tickCount()) + " / " +
                             std::to_string(impl_->timelineLength());
        status += kSeparator;
        status += "bullets " + std::to_string(session.bullets().activeCount());
        status += kSeparator;
        const stg::BossEntity *boss = session.boss();
        if (boss != nullptr && !boss->defeated)
        {
            const float ratio = clamp(boss->hp / std::max(1.0f, boss->maxHp), 0.0f, 1.0f);
            const int percent = static_cast<int>(std::lround(ratio * 100.0f));
            status += "boss HP " + std::to_string(percent) + "%";
        } else { status += "boss HP n/a"; }
        status += kSeparator;
        status += "layout ";
        status += impl_->layout.preset.empty() ? "custom" : impl_->layout.preset;
        if (!playfieldMatchesGame(metrics.playfield))
        {
            status += kSeparator;
            status += "warning: game " + std::to_string(static_cast<int>(kGameWidth)) + "x" +
                    std::to_string(static_cast<int>(kGameHeight)) + " vs playfield " +
                    std::to_string(static_cast<int>(std::lround(metrics.playfield.w))) + "x" +
                    std::to_string(static_cast<int>(std::lround(metrics.playfield.h)));
        }
        return status;
    }
} // namespace vstg::preview

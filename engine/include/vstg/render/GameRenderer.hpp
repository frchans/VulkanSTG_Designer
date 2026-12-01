#pragma once

// Reusable rendering helpers for the game application and the Stage Editor.

#include "vstg/assets/Content.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/gfx/Renderer.hpp"
#include "vstg/stg/Simulation.hpp"

namespace vstg::render
{
    // Full stage view: scrolling background, enemies, boss, items, bullets, player,
    // optional HUD and dialogue. Draw into the current logical frame.
    void drawStageBackground(const data::Background *background, AssetManager &assets,
                             Renderer2D &renderer, float scrollTicks, Rect playfield);

    void drawSession(const stg::GameSession &session, const data::ContentDatabase &content,
                     AssetManager &assets, Renderer2D &renderer, bool drawHud,
                     bool drawDialogue = true);

    // Draws a standalone bullet field (used by DanmakuPreview and custom tool views).
    void drawBullets(const stg::BulletSystem &bullets, AssetManager &assets, Renderer2D &renderer);

    // Standard HUD: score/lives/bombs/power/graze, boss HP bar, player indicators.
    void drawHud(const stg::GameSession &session, AssetManager &assets, Renderer2D &renderer);
} // namespace vstg::render

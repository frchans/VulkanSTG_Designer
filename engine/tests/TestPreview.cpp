#include "TestFramework.hpp"

#include <cmath>
#include <vector>

#include "vstg/preview/DanmakuPreview.hpp"

using namespace vstg;

namespace
{
    data::DanmakuPattern previewPattern(data::EmitterType type, int count, float speed, float spread,
                                        int duration, int interval)
    {
        data::DanmakuPattern pattern;
        pattern.id = "preview_test";
        pattern.loop = false;
        data::EmitterSpec emitter;
        emitter.id = "e";
        emitter.type = type;
        emitter.startTick = 0;
        emitter.duration = duration;
        emitter.interval = interval;
        emitter.count = count;
        emitter.speed = speed;
        emitter.spread = spread;
        emitter.bullet.size = 10.0f;
        emitter.bullet.hitbox = 2.0f;
        emitter.bullet.lifetime = 600;
        pattern.emitters.push_back(emitter);
        return pattern;
    }
} // namespace

VSTG_TEST (PreviewAdvancesBulletPositions)
{
    preview::DanmakuPreview preview;
    VSTG_CHECK_FALSE(preview.hasPattern());
    preview.setPattern(previewPattern(data::EmitterType::Ring, 4, 2.0f, 360.0f, 60, 10));
    preview.setSourcePosition(Vec2f{480.0f, 180.0f});
    preview.setTargetEnabled(false);
    VSTG_REQUIRE(preview.hasPattern());
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(0));
    preview.stepOnce();
    VSTG_REQUIRE(preview.bulletCount() == 4);
    std::vector<Vec2f> before;
    for (const stg::Bullet &bullet: preview.bullets().bullets()) { before.push_back(bullet.position); }
    preview.stepOnce();
    VSTG_REQUIRE(preview.bulletCount() >= 4);
    // Every bullet must have moved away from its spawn position.
    for (std::size_t i = 0; i < before.size(); ++i)
    {
        const Vec2f position = preview.bullets().bullets()[i].position;
        VSTG_CHECK((position - before[i]).length() > 1.0f);
    }
    // In particular they must no longer all sit on the emitter origin.
    int atSource = 0;
    for (const stg::Bullet &bullet: preview.bullets().bullets())
    {
        if ((bullet.position - preview.sourcePosition()).length() < 0.5f) ++atSource;
    }
    VSTG_CHECK(atSource < 4);
    VSTG_CHECK(preview.bulletCount() <= 8);
}

VSTG_TEST (PreviewPlayPauseAndSpeed)
{
    preview::DanmakuPreview preview;
    preview.setPattern(previewPattern(data::EmitterType::Fan, 3, 1.0f, 45.0f, 60, 10));
    VSTG_CHECK(preview.playing());
    preview.pause();
    const int tickBefore = preview.tick();
    preview.update(1.0);
    VSTG_CHECK_EQ(preview.tick(), tickBefore);
    preview.play();
    preview.update(1.0 / 60.0);
    VSTG_CHECK_EQ(preview.tick(), tickBefore + 1);
    preview.setSpeed(100.0f);
    VSTG_CHECK_NEAR(preview.speed(), 8.0f, 1e-6);
    preview.setSpeed(0.0f);
    VSTG_CHECK_NEAR(preview.speed(), 0.1f, 1e-6);
    preview.stepOnce();
    VSTG_CHECK_EQ(preview.tick(), tickBefore + 2);
    preview.restart();
    VSTG_CHECK_EQ(preview.tick(), 0);
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(0));
}

VSTG_TEST (PreviewPatternSwapClearsBullets)
{
    preview::DanmakuPreview preview;
    preview.setPattern(previewPattern(data::EmitterType::Ring, 6, 1.0f, 360.0f, 0, 1));
    for (int i = 0; i < 5; ++i) { preview.stepOnce(); }
    VSTG_CHECK(preview.bulletCount() >= 6);
    preview.setPattern(previewPattern(data::EmitterType::Fan, 2, 1.0f, 20.0f, 60, 10), true);
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(0));
    VSTG_CHECK_EQ(preview.tick(), 0);
    preview.stepOnce();
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(2));
}

VSTG_TEST (PreviewTargetAiming)
{
    preview::DanmakuPreview preview;
    preview.setPattern(previewPattern(data::EmitterType::Aimed, 1, 2.0f, 0.0f, 0, 1));
    preview.setSourcePosition(Vec2f{100.0f, 100.0f});
    preview.setTargetEnabled(true);
    preview.setTargetPosition(Vec2f{100.0f, 300.0f});
    preview.stepOnce();
    VSTG_REQUIRE(preview.bulletCount() == 1);
    VSTG_CHECK_NEAR(preview.bullets().bullets()[0].velocity.x, 0.0f, 1e-4);
    VSTG_CHECK_NEAR(preview.bullets().bullets()[0].velocity.y, 2.0f, 1e-4);
    preview.setTargetEnabled(false);
    preview.restart();
    preview.stepOnce();
    VSTG_REQUIRE(preview.bulletCount() == 1);
    VSTG_CHECK_NEAR(preview.bullets().bullets()[0].velocity.x, 2.0f, 1e-4);
    VSTG_CHECK_NEAR(preview.bullets().bullets()[0].velocity.y, 0.0f, 1e-4);
}

VSTG_TEST (PreviewRestartsFinishedOneShot)
{
    preview::DanmakuPreview preview;
    data::DanmakuPattern pattern = previewPattern(data::EmitterType::Ring, 1, 2.0f, 0.0f, 0, 1);
    pattern.emitters[0].bullet.lifetime = 2;
    preview.setPattern(pattern);
    preview.stepOnce();
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(preview.tick(), 1);
    // The last bullet expires; only then does the preview restart the one-shot
    // pattern, so flying bullets are never cut off early.
    preview.stepOnce();
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(0));
    preview.stepOnce();
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(preview.tick(), 1);
}

VSTG_TEST (PreviewLifetimeAndCulling)
{
    preview::DanmakuPreview preview;
    data::DanmakuPattern pattern = previewPattern(data::EmitterType::Ring, 1, 60.0f, 0.0f, 10, 5);
    pattern.emitters[0].bullet.lifetime = 2;
    preview.setPattern(pattern);
    preview.stepOnce();
    preview.stepOnce();
    // Fast bullet either expires (lifetime) or leaves the playfield (culling).
    VSTG_CHECK_EQ(preview.bulletCount(), static_cast<std::size_t>(0));
}

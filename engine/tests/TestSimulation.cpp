#include "TestFramework.hpp"

#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "TestUtils.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/replay/Replay.hpp"
#include "vstg/stg/Simulation.hpp"

using namespace vstg;
using namespace vstg::stg;

namespace
{
    data::DanmakuPattern ringPattern(int count, float speed, int duration, int interval)
    {
        data::DanmakuPattern pattern;
        pattern.id = "ring_test";
        pattern.name = data::LocalizedText{std::string("Ring Test")};
        pattern.loop = false;
        data::EmitterSpec emitter;
        emitter.id = "ring";
        emitter.type = data::EmitterType::Ring;
        emitter.startTick = 0;
        emitter.duration = duration;
        emitter.interval = interval;
        emitter.count = count;
        emitter.speed = speed;
        emitter.spread = 360.0f;
        emitter.bullet.size = 12.0f;
        emitter.bullet.lifetime = 1000;
        emitter.bullet.sprite = "bullet_orb_red";
        pattern.emitters.push_back(emitter);
        return pattern;
    }

    struct SessionFixture
    {
        std::filesystem::path root;
        data::ContentDatabase database;

        ~SessionFixture() { if (!root.empty()) { vstgtest::removeTree(root); } }

        bool create(const std::string &prefix, const data::Stage &stage, const data::Character &character,
                    const std::vector<data::DanmakuPattern> &patterns)
        {
            root = vstgtest::makeTempDir(prefix);
            vstgtest::writeTextFile(root / "game.json",
                                    R"({"formatVersion":1,"id":"test_game","tickRate":60})");
            std::string error;
            if (!database.load(root, &error)) { return false; }
            if (!database.saveCharacter(character, &error)) return false;
            for (const auto &pattern: patterns) { if (!database.savePattern(pattern, &error)) return false; }
            if (!database.saveStage(stage, &error)) return false;
            return true;
        }
    };

    data::Stage combatStage(const std::string &patternId, const Vec2f &enemyStart, int enemyHp,
                            int clearTick = 2000)
    {
        data::Stage stage;
        stage.id = "combat";
        stage.name = data::LocalizedText{std::string("Combat")};
        stage.length = 10000;
        stage.playerSpawn = Vec2f{480.0f, 640.0f};
        data::StageEvent wave;
        wave.tick = 0;
        wave.type = data::StageEventType::Wave;
        wave.wave.sprite = "enemy_fairy";
        wave.wave.pattern = patternId;
        wave.wave.count = 1;
        wave.wave.spawnInterval = 1;
        wave.wave.hp = enemyHp;
        wave.wave.path = data::EnemyPath::TopCenter;
        wave.wave.start = enemyStart;
        wave.wave.speed = 0.0f;
        stage.events.push_back(wave);
        data::StageEvent clear;
        clear.tick = clearTick;
        clear.type = data::StageEventType::Clear;
        stage.events.push_back(clear);
        return stage;
    }

    data::DanmakuPattern staticBulletPattern(float bulletSpeed, int duration, int interval)
    {
        data::DanmakuPattern pattern;
        pattern.id = "sit";
        data::EmitterSpec emitter;
        emitter.id = "sit";
        emitter.type = data::EmitterType::Ring;
        emitter.startTick = 0;
        emitter.duration = duration;
        emitter.interval = interval;
        emitter.count = 1;
        emitter.speed = bulletSpeed;
        emitter.spread = 0.0f;
        emitter.bullet.size = 12.0f;
        emitter.bullet.hitbox = 4.0f;
        emitter.bullet.lifetime = 600;
        pattern.emitters.push_back(emitter);
        return pattern;
    }
} // namespace

VSTG_TEST (PatternRuntimeWaveCounts)
{
    PatternRuntime runtime(ringPattern(12, 0.0f, 12, 6));
    BulletSystem bullets;
    Rng rng(1);
    VSTG_CHECK_FALSE(runtime.finished());
    runtime.tick(Vec2f{480.0f, 180.0f}, nullptr, bullets, rng);
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(12));
    for (int i = 1; i < 7; ++i) { runtime.tick(Vec2f{480.0f, 180.0f}, nullptr, bullets, rng); }
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(24));
    for (int i = 7; i < 13; ++i) { runtime.tick(Vec2f{480.0f, 180.0f}, nullptr, bullets, rng); }
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(36));
    VSTG_CHECK_EQ(runtime.currentTick(), 13);
    VSTG_CHECK(runtime.finished());
    VSTG_CHECK_EQ(runtime.emitterStates().size(), static_cast<std::size_t>(1));
    VSTG_CHECK_EQ(runtime.emitterStates()[0].wavesSpawned, 3);

    // Finished patterns emit nothing more.
    runtime.tick(Vec2f{480.0f, 180.0f}, nullptr, bullets, rng);
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(36));

    // reset() rewinds the emitter timeline.
    runtime.reset();
    VSTG_CHECK_FALSE(runtime.finished());
    VSTG_CHECK_EQ(runtime.currentTick(), 0);
    runtime.tick(Vec2f{0.0f, 0.0f}, nullptr, bullets, rng);
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(48));
}

VSTG_TEST (PatternRuntimeRingGeometry)
{
    data::DanmakuPattern pattern = ringPattern(4, 1.0f, 0, 1);
    PatternRuntime runtime(pattern);
    BulletSystem bullets;
    Rng rng(7);
    runtime.tick(Vec2f{0.0f, 0.0f}, nullptr, bullets, rng);
    VSTG_REQUIRE(bullets.activeCount() == 4);
    // angles 0/90/180/270 degrees in content space -> right/up/left/down.
    const std::vector<Vec2f> expected = {{1.0f, 0.0f}, {0.0f, -1.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}};
    for (std::size_t i = 0; i < 4; ++i)
    {
        VSTG_CHECK_NEAR(bullets.bullets()[i].velocity.x, expected[i].x, 1e-4);
        VSTG_CHECK_NEAR(bullets.bullets()[i].velocity.y, expected[i].y, 1e-4);
    }
}

VSTG_TEST (PatternRuntimeAimedTargeting)
{
    data::DanmakuPattern pattern;
    pattern.id = "aimed";
    data::EmitterSpec emitter;
    emitter.type = data::EmitterType::Aimed;
    emitter.count = 1;
    emitter.spread = 0.0f;
    emitter.speed = 2.0f;
    emitter.duration = 0;
    emitter.interval = 1;
    emitter.aim = data::AimMode::Player;
    emitter.bullet.lifetime = 100;
    pattern.emitters.push_back(emitter);
    PatternRuntime runtime(pattern);

    BulletSystem bullets;
    Rng rng(3);
    const Vec2f source{100.0f, 100.0f};
    const Vec2f target{200.0f, 100.0f};
    runtime.tick(source, &target, bullets, rng);
    VSTG_REQUIRE(bullets.activeCount() == 1);
    VSTG_CHECK_NEAR(bullets.bullets()[0].velocity.x, 2.0f, 1e-4);
    VSTG_CHECK_NEAR(bullets.bullets()[0].velocity.y, 0.0f, 1e-4);

    BulletSystem below;
    PatternRuntime belowRuntime(pattern);
    const Vec2f targetBelow{100.0f, 300.0f};
    belowRuntime.tick(source, &targetBelow, below, rng);
    VSTG_REQUIRE(below.activeCount() == 1);
    VSTG_CHECK_NEAR(below.bullets()[0].velocity.x, 0.0f, 1e-4);
    VSTG_CHECK_NEAR(below.bullets()[0].velocity.y, 2.0f, 1e-4);

    // No target: falls back to the authored angle.
    BulletSystem none;
    PatternRuntime noTargetRuntime(pattern);
    noTargetRuntime.tick(source, nullptr, none, rng);
    VSTG_REQUIRE(none.activeCount() == 1);
    VSTG_CHECK_NEAR(none.bullets()[0].velocity.x, 2.0f, 1e-4); // angle 0 = +X
}

VSTG_TEST (PatternRuntimeDeterministicRng)
{
    data::DanmakuPattern pattern;
    pattern.id = "random";
    data::EmitterSpec emitter;
    emitter.type = data::EmitterType::Random;
    emitter.count = 16;
    emitter.spread = 360.0f;
    emitter.speed = 2.0f;
    emitter.speedJitter = 0.5f;
    emitter.angleJitter = 10.0f;
    emitter.duration = 60;
    emitter.interval = 6;
    emitter.bullet.lifetime = 500;
    pattern.emitters.push_back(emitter);

    auto run = [&](std::uint64_t seed)
    {
        PatternRuntime runtime(pattern);
        BulletSystem bullets;
        Rng rng(seed);
        for (int i = 0; i < 30; ++i) { runtime.tick(Vec2f{480.0f, 180.0f}, nullptr, bullets, rng); }
        std::vector<float> angles;
        for (const Bullet &bullet: bullets.bullets()) { angles.push_back(bullet.angle); }
        return angles;
    };

    const std::vector<float> first = run(0x1234);
    const std::vector<float> second = run(0x1234);
    const std::vector<float> different = run(0x1235);
    VSTG_REQUIRE(!first.empty());
    VSTG_CHECK_EQ(first.size(), second.size());
    for (std::size_t i = 0; i < first.size(); ++i) { VSTG_CHECK_EQ(first[i], second[i]); }
    bool differs = first.size() != different.size();
    if (!differs) { for (std::size_t i = 0; i < first.size(); ++i) { if (first[i] != different[i]) differs = true; } }
    VSTG_CHECK(differs);

    // Fan distributes symmetrically around the base angle.
    data::DanmakuPattern fan;
    fan.id = "fan";
    data::EmitterSpec fanEmitter;
    fanEmitter.type = data::EmitterType::Fan;
    fanEmitter.count = 3;
    fanEmitter.spread = 90.0f;
    fanEmitter.speed = 1.0f;
    fanEmitter.duration = 0;
    fanEmitter.interval = 1;
    fanEmitter.bullet.lifetime = 100;
    fan.emitters.push_back(fanEmitter);
    PatternRuntime fanRuntime(fan);
    BulletSystem fanBullets;
    Rng fanRng(19);
    fanRuntime.tick(Vec2f{0.0f, 0.0f}, nullptr, fanBullets, fanRng);
    VSTG_REQUIRE(fanBullets.activeCount() == 3);
    VSTG_CHECK_NEAR(fanBullets.bullets()[0].angle, radians(-45.0f), 1e-4);
    VSTG_CHECK_NEAR(fanBullets.bullets()[1].angle, 0.0f, 1e-4);
    VSTG_CHECK_NEAR(fanBullets.bullets()[2].angle, radians(45.0f), 1e-4);
}

VSTG_TEST (PatternRuntimeLooping)
{
    data::DanmakuPattern pattern = ringPattern(2, 0.0f, 0, 1);
    pattern.loop = true;
    PatternRuntime runtime(pattern);
    BulletSystem bullets;
    Rng rng(11);
    for (int i = 0; i < 10; ++i) { runtime.tick(Vec2f{0.0f, 0.0f}, nullptr, bullets, rng); }
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(20));
    VSTG_CHECK_FALSE(runtime.finished());
    VSTG_CHECK_EQ(runtime.currentTick(), 0);
    VSTG_CHECK_EQ(runtime.emitterStates()[0].wavesSpawned, 0);
}

VSTG_TEST (BulletSystemIntegration)
{
    BulletSystem bullets;
    data::BulletSpec spec;
    spec.size = 8.0f;
    spec.hitbox = 2.0f;
    spec.lifetime = 1000;

    bullets.spawn(spec, Vec2f{100.0f, 100.0f}, 0.0f, 1.0f);
    bullets.spawn(spec, Vec2f{200.0f, 200.0f}, radians(90.0f), 1.0f);
    bullets.advanceOneTick();
    VSTG_REQUIRE(bullets.activeCount() == 2);
    VSTG_CHECK_NEAR(bullets.bullets()[0].position.x, 101.0f, 1e-5);
    VSTG_CHECK_NEAR(bullets.bullets()[0].position.y, 100.0f, 1e-5);
    VSTG_CHECK_NEAR(bullets.bullets()[1].position.x, 200.0f, 1e-5);
    VSTG_CHECK_NEAR(bullets.bullets()[1].position.y, 199.0f, 1e-5);

    // Acceleration clamps at maxSpeed.
    bullets.clear();
    Bullet bullet;
    bullet.position = Vec2f{100.0f, 100.0f};
    bullet.angle = 0.0f;
    bullet.speed = 1.0f;
    bullet.accel = 0.35f;
    bullet.maxSpeed = 2.0f;
    bullet.lifetime = 100;
    bullets.spawn(bullet);
    for (int i = 0; i < 10; ++i) { bullets.advanceOneTick(); }
    VSTG_REQUIRE(bullets.activeCount() == 1);
    VSTG_CHECK_NEAR(bullets.bullets()[0].speed, 2.0f, 1e-5);

    // Angular velocity re-derives the heading.
    bullets.clear();
    Bullet spinner;
    spinner.position = Vec2f{0.0f, 0.0f};
    spinner.angle = 0.0f;
    spinner.speed = 1.0f;
    spinner.angularVelocity = radians(90.0f);
    spinner.lifetime = 100;
    bullets.spawn(spinner);
    for (int i = 0; i < 2; ++i) { bullets.advanceOneTick(); }
    VSTG_REQUIRE(bullets.activeCount() == 1);
    VSTG_CHECK_NEAR(bullets.bullets()[0].angle, radians(180.0f), 1e-5);
    VSTG_CHECK_NEAR(bullets.bullets()[0].velocity.x, -1.0f, 1e-4);
    VSTG_CHECK_NEAR(bullets.bullets()[0].velocity.y, 0.0f, 1e-4);

    // Lifetime culling.
    bullets.clear();
    Bullet shortLived;
    shortLived.position = Vec2f{480.0f, 360.0f};
    shortLived.speed = 0.0f;
    shortLived.lifetime = 3;
    bullets.spawn(shortLived);
    bullets.advanceOneTick();
    bullets.advanceOneTick();
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(1));
    bullets.advanceOneTick();
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(0));

    // Out-of-bounds culling.
    bullets.clear();
    Bullet fleeing;
    fleeing.position = Vec2f{480.0f, 360.0f};
    fleeing.angle = 0.0f;
    fleeing.speed = 5000.0f;
    fleeing.lifetime = 100;
    bullets.spawn(fleeing);
    bullets.advanceOneTick();
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(0));

    // Capacity is enforced by dropping spawns.
    bullets.clear();
    for (std::size_t i = 0; i < BulletSystem::kMaxBullets + 100; ++i)
    {
        bullets.spawn(spec, Vec2f{480.0f, 360.0f}, 0.0f, 0.0f);
    }
    VSTG_CHECK_EQ(bullets.activeCount(), BulletSystem::kMaxBullets);
    VSTG_CHECK(bullets.full());
    bullets.clear();
    VSTG_CHECK_EQ(bullets.activeCount(), static_cast<std::size_t>(0));
}

VSTG_TEST (GameSessionDeterminism)
{
    std::string failure;
    auto fixture = std::make_unique<SessionFixture>();
    // Reuse the real sample content for the deterministic stage run.
    fixture->root = vstgtest::sampleContentDir();
    VSTG_REQUIRE(fixture->database.load(fixture->root, &failure));
    fixture->root.clear(); // do not delete the sample content!

    SessionConfig config;
    config.characterId = "reimu";
    config.stageId = "stage1";
    config.seed = 0xDEADBEEFCAFEF00Dull;
    config.previewMode = true;

    GameSession first(fixture->database, config);
    GameSession second(fixture->database, config);
    VSTG_CHECK_EQ(first.tickCount(), 0);
    VSTG_CHECK_EQ(first.state(), SessionState::Playing);
    VSTG_CHECK_EQ(first.lives(), 3);
    VSTG_CHECK_EQ(first.bombs(), 3);

    vstgtest::ScriptedInput script;
    for (int tick = 0; tick < 1200; ++tick)
    {
        const InputFrame input = script.frame(tick);
        first.tick(input);
        second.tick(input);
        VSTG_CHECK_EQ(first.stateHash(), second.stateHash());
        if (tick % 200 == 0) { VSTG_CHECK_EQ(first.tickCount(), tick + 1); }
    }
    VSTG_CHECK_EQ(first.tickCount(), 1200);
    VSTG_CHECK_EQ(first.stateHash(), second.stateHash());
    VSTG_CHECK(first.score() >= 0);
    VSTG_CHECK_EQ(first.score(), second.score());

    // A different seed produces a different state.
    SessionConfig otherConfig = config;
    otherConfig.seed = 0x1111111111111111ull;
    GameSession other(fixture->database, otherConfig);
    for (int tick = 0; tick < 300; ++tick) { other.tick(script.frame(tick)); }
    GameSession third(fixture->database, config);
    for (int tick = 0; tick < 300; ++tick) { third.tick(script.frame(tick)); }
    VSTG_CHECK(other.stateHash() != third.stateHash());

    // Resetting rewinds everything, hi-score is preserved by setHiScore().
    first.setHiScore(4242);
    first.reset();
    VSTG_CHECK_EQ(first.tickCount(), 0);
    VSTG_CHECK_EQ(first.hiScore(), 4242);
    VSTG_CHECK_EQ(first.score(), 0);
    VSTG_CHECK_EQ(first.stateHash(), GameSession(fixture->database, config).stateHash());
}

VSTG_TEST (GameSessionReplayReproducesState)
{
    std::string failure;
    auto fixture = std::make_unique<SessionFixture>();
    fixture->root = vstgtest::sampleContentDir();
    VSTG_REQUIRE(fixture->database.load(fixture->root, &failure));
    fixture->root.clear();

    SessionConfig config;
    config.seed = 0x0102030405060708ull;
    config.previewMode = true;

    replay::Recorder recorder;
    replay::Header header;
    header.seed = config.seed;
    header.tickRate = 60;
    header.gameId = "vstg_demo";
    header.stageId = "stage1";
    header.characterId = "reimu";
    header.difficulty = 1;
    recorder.begin(header);

    GameSession original(fixture->database, config);
    vstgtest::ScriptedInput script;
    constexpr int kTicks = 900;
    for (int tick = 0; tick < kTicks; ++tick)
    {
        const InputFrame input = script.frame(tick);
        recorder.record(input);
        original.tick(input);
    }
    const std::uint32_t expectedHash = original.stateHash();
    VSTG_CHECK_EQ(original.tickCount(), kTicks);

    const replay::Replay replay = recorder.finish();
    VSTG_CHECK_EQ(replay.frames.size(), static_cast<std::size_t>(kTicks));
    const std::vector<std::uint8_t> bytes = replay::encodeReplay(replay, &failure);
    VSTG_REQUIRE(!bytes.empty());
    replay::Replay decoded;
    VSTG_REQUIRE(replay::loadReplayFromMemory(bytes.data(), bytes.size(), decoded, &failure));
    VSTG_CHECK_EQ(decoded.frames.size(), replay.frames.size());
    VSTG_CHECK_EQ(decoded.header.payloadCrc32, replay.header.payloadCrc32);

    // Re-run the stage from the replay input records.
    replay::Player player;
    replay::Replay playable = decoded;
    {
        const std::filesystem::path path = vstgtest::makeTempDir("vstg_replay_sim") / "run.vstgreplay";
        VSTG_REQUIRE(replay::saveReplay(path, playable, &failure));
        VSTG_REQUIRE(player.open(path, &failure));
        GameSession replayed(fixture->database, config);
        for (std::size_t i = 0; i < player.frameCount(); ++i) { replayed.tick(player.next()); }
        VSTG_CHECK_EQ(replayed.tickCount(), kTicks);
        VSTG_CHECK_EQ(replayed.stateHash(), expectedHash);
        VSTG_CHECK_EQ(replayed.score(), original.score());
        VSTG_CHECK_EQ(replayed.graze(), original.graze());
        vstgtest::removeTree(path.parent_path());
    }
}

VSTG_TEST (GameSessionSeekToTick)
{
    std::string failure;
    auto fixture = std::make_unique<SessionFixture>();
    fixture->root = vstgtest::sampleContentDir();
    VSTG_REQUIRE(fixture->database.load(fixture->root, &failure));
    fixture->root.clear();

    SessionConfig config;
    config.seed = 777;
    config.previewMode = true;
    GameSession session(fixture->database, config);
    session.seekToTick(600);
    VSTG_CHECK_EQ(session.tickCount(), 600);

    GameSession reference(fixture->database, config);
    for (int i = 0; i < 600; ++i) { reference.tick(InputFrame{}); }
    VSTG_CHECK_EQ(reference.stateHash(), session.stateHash());

    // Seeking backwards restarts from a fresh reset.
    session.seekToTick(120);
    VSTG_CHECK_EQ(session.tickCount(), 120);
    GameSession shortReference(fixture->database, config);
    for (int i = 0; i < 120; ++i) { shortReference.tick(InputFrame{}); }
    VSTG_CHECK_EQ(session.stateHash(), shortReference.stateHash());
    session.seekToTick(-5);
    VSTG_CHECK_EQ(session.tickCount(), 0);
}

VSTG_TEST (GameSessionStageFlowAndDialogue)
{
    std::string failure;
    auto fixture = std::make_unique<SessionFixture>();
    fixture->root = vstgtest::sampleContentDir();
    VSTG_REQUIRE(fixture->database.load(fixture->root, &failure));
    fixture->root.clear();

    SessionConfig config;
    config.seed = 2024;
    config.previewMode = true;
    GameSession session(fixture->database, config);

    // Stage data accessors.
    VSTG_CHECK_EQ(session.stage().id, std::string("stage1"));
    VSTG_CHECK_EQ(session.character().id, std::string("reimu"));
    VSTG_CHECK_EQ(session.stage().events.size(), static_cast<std::size_t>(8));

    // Dialogue starts at tick 60 (end of that tick).
    session.seekToTick(59);
    VSTG_CHECK_FALSE(session.dialogueActive());
    session.tick(InputFrame{});
    VSTG_CHECK(session.dialogueActive());
    VSTG_REQUIRE(session.activeDialogue() != nullptr);
    VSTG_CHECK_EQ(session.activeDialogue()->id, std::string("stage1_intro"));
    VSTG_CHECK_EQ(session.dialogueLineIndex(), 0);
    VSTG_CHECK(session.dialogueLineIndex() >= 0);

    // Auto-duration advancement: first line is 150 ticks.
    for (int i = 0; i < 140; ++i) { session.tick(InputFrame{}); }
    VSTG_CHECK(session.dialogueActive());
    VSTG_CHECK_EQ(session.dialogueLineIndex(), 0);
    for (int i = 0; i < 15; ++i) { session.tick(InputFrame{}); }
    VSTG_CHECK(session.dialogueActive());
    VSTG_CHECK_EQ(session.dialogueLineIndex(), 1);

    // Z/Ok input advances a line immediately.
    InputFrame ok;
    ok.press(Button::Ok);
    session.tick(ok);
    VSTG_CHECK_FALSE(session.dialogueActive());
    VSTG_CHECK(session.activeDialogue() == nullptr);

    // skipDialogue() ends an active dialogue.
    GameSession skipper(fixture->database, config);
    skipper.seekToTick(59);
    skipper.tick(InputFrame{});
    VSTG_REQUIRE(skipper.dialogueActive());
    skipper.skipDialogue();
    VSTG_CHECK_FALSE(skipper.dialogueActive());

    // Run to the boss, pressing Ok periodically to clear the wait-for-input line.
    GameSession full(fixture->database, config);
    bool sawBoss = false;
    bool sawBossActive = false;
    bool sawBossPattern = false;
    for (int tick = 0; tick < 5300; ++tick)
    {
        InputFrame input;
        if (tick % 30 == 0) input.press(Button::Ok);
        if (tick % 7 < 5) input.press(Button::Shot);
        full.tick(input);
        if (full.boss() != nullptr)
        {
            sawBoss = true;
            if (full.bossActive())
            {
                sawBossActive = true;
                if (!full.currentBossPattern().empty()) sawBossPattern = true;
            }
        }
        if (full.state() == SessionState::StageClear) break;
    }
    VSTG_CHECK(sawBoss);
    VSTG_CHECK(sawBossActive);
    VSTG_CHECK(sawBossPattern);
    VSTG_CHECK_EQ(full.state(), SessionState::StageClear);
    VSTG_CHECK(full.tickCount() >= 5200);
    VSTG_CHECK(full.score() > 0);
    VSTG_CHECK(full.bossHpRatio() >= 0.0f && full.bossHpRatio() <= 1.0f);
}

VSTG_TEST (GameSessionPlayerMechanics)
{
    std::string failure;
    auto fixture = std::make_unique<SessionFixture>();
    fixture->root = vstgtest::sampleContentDir();
    VSTG_REQUIRE(fixture->database.load(fixture->root, &failure));
    fixture->root.clear();

    SessionConfig config;
    config.seed = 99;
    config.previewMode = true;
    GameSession session(fixture->database, config);
    const float startX = session.player().position.x;
    const float startY = session.player().position.y;

    InputFrame right;
    right.press(Button::Right);
    session.tick(right);
    VSTG_CHECK_NEAR(session.player().position.x, startX + session.character().speed, 1e-4);
    VSTG_CHECK_NEAR(session.player().position.y, startY, 1e-4);

    InputFrame focusRight;
    focusRight.press(Button::Right);
    focusRight.press(Button::Slow);
    session.tick(focusRight);
    VSTG_CHECK(session.player().focused);
    VSTG_CHECK_NEAR(session.player().position.x,
                    startX + session.character().speed + session.character().focusSpeed, 1e-4);

    // Clamp to the playfield.
    InputFrame left;
    left.press(Button::Left);
    for (int i = 0; i < 400; ++i) session.tick(left);
    VSTG_CHECK(session.player().position.x >= kPlayfield.left());
    VSTG_CHECK(session.player().position.x <= kPlayfield.left() + 40.0f);

    // Diagonal movement is normalised.
    GameSession diagonal(fixture->database, config);
    InputFrame downRight;
    downRight.press(Button::Right);
    downRight.press(Button::Down);
    const Vec2f before = diagonal.player().position;
    diagonal.tick(downRight);
    VSTG_CHECK_NEAR((diagonal.player().position - before).length(), diagonal.character().speed, 1e-4);

    // Bomb clears nearby enemy bullets and grants invulnerability.
    GameSession bomber(fixture->database, config);
    data::BulletSpec spec;
    spec.size = 12.0f;
    spec.hitbox = 3.0f;
    spec.lifetime = 500;
    for (int i = 0; i < 20; ++i)
    {
        bomber.bullets().spawn(spec,
                               bomber.player().position + Vec2f{static_cast<float>(i) * 10.0f, 0.0f},
                               0.0f, 0.0f);
    }
    const std::size_t beforeBomb = bomber.bullets().activeCount();
    VSTG_CHECK_EQ(beforeBomb, static_cast<std::size_t>(20));
    InputFrame bomb;
    bomb.press(Button::Bomb);
    bomber.tick(bomb);
    VSTG_CHECK_EQ(bomber.bombs(), 2);
    VSTG_CHECK_EQ(bomber.bullets().activeCount(), static_cast<std::size_t>(0));
    VSTG_CHECK(bomber.player().invulnerable);
    VSTG_CHECK(bomber.player().invulnerableTicks > 0);

    // Graze is counted once per bullet.
    GameSession grazer(fixture->database, config);
    const Vec2f playerPosition = grazer.player().position;
    data::BulletSpec grazeSpec;
    grazeSpec.hitbox = 1.0f;
    grazeSpec.grazeRadius = 12.0f;
    grazeSpec.lifetime = 100;
    grazer.bullets().spawn(grazeSpec, playerPosition + Vec2f{10.0f, 0.0f}, 0.0f, 0.0f);
    const int scoreBefore = grazer.score();
    grazer.tick(InputFrame{});
    VSTG_CHECK_EQ(grazer.graze(), 1);
    VSTG_CHECK(grazer.score() > scoreBefore);
    grazer.tick(InputFrame{});
    VSTG_CHECK_EQ(grazer.graze(), 1);
}

VSTG_TEST (GameSessionCombatAndGameOver){
    // Enemy dies to player shots and drops score/items.
    {
        auto fixture = std::make_unique<SessionFixture>();
        const bool created = fixture->create("vstg_combat_fixture", combatStage("", Vec2f{480.0f, 300.0f}, 10),
                                             data::Character{}, {});
        VSTG_REQUIRE(created);
        SessionConfig config;
        config.seed = 5;
        config.stageId = "combat";
        GameSession session(fixture->database, config);
        InputFrame shoot;
        shoot.press(Button::Shot);
        for (int i = 0; i < 120; ++i) {
            session.tick(shoot);

        }
        VSTG_CHECK(session.enemies().empty());
        VSTG_CHECK(session.score() > 0);
        VSTG_CHECK(session.power() >= 0);

    }

    // A stationary player standing inside a stream of bullets dies three times.
    {
        auto fixture = std::make_unique<SessionFixture>();
        data::DanmakuPattern sitting = staticBulletPattern(0.0f, 5000, 1);
        const bool created = fixture->create("vstg_gameover_fixture", combatStage("sit", Vec2f{480.0f, 640.0f}, 5000),
                                             data::Character{}, {sitting});
        VSTG_REQUIRE(created);
        SessionConfig config;
        config.seed = 8;
        config.stageId = "combat";
        config.previewMode = false;
        GameSession session(fixture->database, config);
        int ticks = 0;
        while (session.state() == SessionState::Playing && ticks < 3000) {
            session.tick(InputFrame{});
            ++ticks;

        }
        VSTG_CHECK_EQ(session.state(), SessionState::GameOver);
        VSTG_CHECK_EQ(session.lives(), 0);
        VSTG_CHECK(ticks > 100);

        // previewMode never ends the stage with a game over.
        config.previewMode = true;
        GameSession previewSession(fixture->database, config);
        for (int i = 0; i < 3000; ++i) {
            previewSession.tick(InputFrame{});

        }
        VSTG_CHECK(previewSession.state() != SessionState::GameOver);
        VSTG_CHECK_EQ(previewSession.lives(), 3);

    }
}

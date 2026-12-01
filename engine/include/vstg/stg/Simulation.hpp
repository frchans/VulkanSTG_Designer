#pragma once

// Deterministic STG simulation primitives shared by the game runtime, the
// danmaku preview used in the editor, and tests. No rendering or platform
// dependencies here.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "vstg/core/Input.hpp"
#include "vstg/core/Math.hpp"
#include "vstg/core/Rng.hpp"
#include "vstg/data/Types.hpp"

namespace vstg
{
    namespace data
    {
        class ContentDatabase;
    }
}

namespace vstg::stg
{
    // Playfield in logical pixels. Origin is top-left, +Y down.
    inline constexpr Rect kPlayfield{0.0f, 0.0f, 960.0f, 720.0f};

    struct Bullet
    {
        Vec2f position{};
        Vec2f velocity{};
        float angle{0.0f}; // radians, derived heading
        float speed{0.0f};
        float accel{0.0f};
        float maxSpeed{0.0f};
        float angularVelocity{0.0f}; // radians / tick
        float size{12.0f};
        float hitbox{2.6f};
        float grazeRadius{10.0f};
        float rotation{0.0f};
        int age{0};
        int lifetime{420};
        Color color{1.0f, 0.3f, 0.3f, 1.0f};
        std::string sprite{"bullet_orb_red"};
        bool fromPlayer{false};
        bool grazed{false}; // set once per enemy bullet when it grazes the player
        bool alive{true};
    };

    // Fixed-capacity-ish bullet pool. Bullets are kept contiguous by erase-remove so
    // rendering is a simple iteration. Capacity is enforced by dropping new spawns.
    class BulletSystem
    {
    public:
        static constexpr std::size_t kMaxBullets = 16384;

        void clear() noexcept;

        void spawn(const Bullet &bullet);

        void spawn(data::BulletSpec spec, Vec2f position, float angle, float speed,
                   bool fromPlayer = false, float rotation = 0.0f);

        void update(float deltaSeconds, const Rect &cullBounds = kPlayfield, bool cull = true);

        void advanceOneTick(const Rect &cullBounds = kPlayfield, bool cull = true);

        void removeDead();

        [[nodiscard]] std::vector<Bullet> &bullets() noexcept { return bullets_; }
        [[nodiscard]] const std::vector<Bullet> &bullets() const noexcept { return bullets_; }
        [[nodiscard]] std::size_t activeCount() const noexcept { return bullets_.size(); }
        [[nodiscard]] bool full() const noexcept { return bullets_.size() >= kMaxBullets; }

        // Convenience collision iteration. Caller supplies callbacks as lambdas.
        template<typename Fn>
        void forEachEnemyBullet(Fn &&fn) const
        {
            for (const Bullet &bullet: bullets_) { if (!bullet.fromPlayer && bullet.alive) fn(bullet); }
        }

    private:
        std::vector<Bullet> bullets_{};
    };

    // State for one emitter in a pattern. Public so editors can render timelines.
    struct EmitterState
    {
        int wavesSpawned{0};
        int nextWaveTick{0};
        float waveAngle{0.0f};
        bool done{false};
    };

    // Plays a data::DanmakuPattern from tick 0. Deterministic given the supplied RNG.
    class PatternRuntime
    {
    public:
        PatternRuntime() = default;

        explicit PatternRuntime(const data::DanmakuPattern &pattern) : pattern_(pattern) { reset(); }

        void setPattern(const data::DanmakuPattern &pattern);

        void reset();

        // Advances exactly one 60 Hz tick, emitting bullets into `bullets`.
        // `playerTarget` may be nullptr when no aimed emitter needs it.
        void tick(const Vec2f &sourcePosition, const Vec2f *playerTarget, BulletSystem &bullets, Rng &rng);

        [[nodiscard]] int currentTick() const noexcept { return tick_; }

        [[nodiscard]] bool finished() const noexcept;

        [[nodiscard]] const data::DanmakuPattern &pattern() const noexcept { return pattern_; }
        [[nodiscard]] data::DanmakuPattern &pattern() noexcept { return pattern_; }
        [[nodiscard]] const std::vector<EmitterState> &emitterStates() const noexcept { return states_; }
        [[nodiscard]] std::vector<EmitterState> &emitterStates() noexcept { return states_; }

    private:
        void spawnWave(const data::EmitterSpec &emitter, EmitterState &state,
                       const Vec2f &sourcePosition, const Vec2f *playerTarget,
                       BulletSystem &bullets, Rng &rng);

        data::DanmakuPattern pattern_{};
        std::vector<EmitterState> states_{};
        int tick_{0};
    };

    // High-level entities exposed to gameplay, HUD and editor previews.
    struct PlayerEntity
    {
        Vec2f position{480.0f, 640.0f};
        Vec2f lastMove{};
        float hitbox{3.0f};
        float speed{4.2f};
        float focusSpeed{2.2f};
        bool focused{false};
        bool alive{true};
        bool invulnerable{false};
        int invulnerableTicks{0};
        int shotCooldown{0};
        int shotStreams{2};
        std::string sprite{"player_reimu"};
        std::string focusSprite{"player_reimu_focus"};
    };

    struct EnemyEntity
    {
        Vec2f position{};
        Vec2f velocity{};
        float hp{30.0f};
        float maxHp{30.0f};
        float speed{1.6f};
        int age{0};
        int spawnTick{0};
        bool alive{true};
        bool boss{false};
        std::string sprite{"enemy_fairy"};
        std::string pattern{};
        std::string dropItem{"point"};
        data::EnemyPath path{data::EnemyPath::TopCenter};
        float sinePhase{0.0f};
    };

    struct BossEntity
    {
        Vec2f position{480.0f, 180.0f};
        Vec2f targetPosition{480.0f, 180.0f};
        float hp{3000.0f};
        float maxHp{3000.0f};
        int phaseIndex{0};
        int phaseAge{0};
        int phaseDuration{1200};
        bool active{false};
        bool entering{false};
        bool defeated{false};
        std::string name{"Boss"};
        std::string sprite{"boss_remilia"};
        std::string pattern{};
    };

    struct ItemEntity
    {
        enum class Type { Point, Power, Bomb, Life } type{Type::Point};

        Vec2f position{};
        Vec2f velocity{};
        int value{100};
        int age{0};
        bool alive{true};
    };

    struct SessionConfig
    {
        std::string characterId{"reimu"};
        std::string stageId{"stage1"};
        data::Difficulty difficulty{data::Difficulty::Normal};
        std::uint64_t seed{0x853c49e6748fea9bull};
        bool previewMode{false}; // no game over; used by stage editor
        bool invulnerable{false}; // debug/preview
    };

    enum class SessionState { Playing, StageClear, GameOver };

    // The complete deterministic stage simulation. The rendering application calls
    // tick() at exactly 60 Hz with either human input or the next replay frame.
    class GameSession
    {
    public:
        GameSession(const data::ContentDatabase &content, SessionConfig config);

        ~GameSession();

        GameSession(const GameSession &) = delete;

        GameSession &operator=(const GameSession &) = delete;

        GameSession(GameSession &&) noexcept;

        GameSession &operator=(GameSession &&) noexcept;

        void reset();

        void tick(const InputFrame &input);

        void advance(int ticks, const InputFrame &input = {});

        [[nodiscard]] const SessionConfig &config() const noexcept;

        [[nodiscard]] const data::Stage &stage() const;

        [[nodiscard]] const data::Character &character() const;

        [[nodiscard]] int tickCount() const noexcept;

        [[nodiscard]] SessionState state() const noexcept;

        [[nodiscard]] bool dialogueActive() const noexcept;

        [[nodiscard]] bool dialogueWaitingForInput() const noexcept;

        [[nodiscard]] int dialogueLineIndex() const noexcept;

        [[nodiscard]] const data::Dialogue *activeDialogue() const noexcept;

        [[nodiscard]] const PlayerEntity &player() const noexcept;

        [[nodiscard]] PlayerEntity &player() noexcept;

        [[nodiscard]] const BulletSystem &bullets() const noexcept;

        [[nodiscard]] BulletSystem &bullets() noexcept;

        [[nodiscard]] const std::vector<EnemyEntity> &enemies() const noexcept;

        [[nodiscard]] std::vector<EnemyEntity> &enemies() noexcept;

        [[nodiscard]] const BossEntity *boss() const noexcept;

        [[nodiscard]] BossEntity *boss() noexcept;

        [[nodiscard]] const std::vector<ItemEntity> &items() const noexcept;

        [[nodiscard]] std::vector<ItemEntity> &items() noexcept;

        [[nodiscard]] int score() const noexcept;

        [[nodiscard]] int lives() const noexcept;

        [[nodiscard]] int bombs() const noexcept;

        [[nodiscard]] int power() const noexcept;

        [[nodiscard]] int graze() const noexcept;

        [[nodiscard]] int hiScore() const noexcept;

        void setHiScore(int value) noexcept;

        [[nodiscard]] bool bossActive() const noexcept;

        [[nodiscard]] float bossHpRatio() const noexcept;

        [[nodiscard]] const std::string &currentBossPattern() const noexcept;

        // Advances/past the current dialogue line (Z presses handled by session).
        void advanceDialogue();

        void skipDialogue();

        // CRC of the complete deterministic state. Equal for two runs with the same
        // seed/input; used by replay verification and tests.
        [[nodiscard]] std::uint32_t stateHash() const noexcept;

        // Advances to a specific tick from a fresh reset (stage editor scrubbing).
        void seekToTick(int tick);

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
} // namespace vstg::stg

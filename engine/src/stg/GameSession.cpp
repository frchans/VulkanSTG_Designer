#include "vstg/stg/Simulation.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

#include "SimInternal.hpp"
#include "vstg/core/Crc32.hpp"
#include "vstg/core/Log.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::stg
{
    namespace
    {
        constexpr int kBossArrivalStandoff = 8;
        constexpr int kPlayerInvulnerableTicks = 180;
        constexpr float kEnemyHitRadius = 26.0f;
        constexpr float kBossHitRadius = 44.0f;
        constexpr float kItemCollectRadius = 26.0f;
        constexpr int kMaxPower = 128;
        constexpr int kMaxBombs = 8;
        constexpr int kMaxLives = 8;

        struct HashBuilder
        {
            std::uint32_t value{0};

            void bytes(const void *data, std::size_t size) { value = crc32(data, size, value); }
            void u32(std::uint32_t v) { bytes(&v, sizeof(v)); }
            void i32(int v) { u32(static_cast<std::uint32_t>(v)); }
            void u64(std::uint64_t v) { bytes(&v, sizeof(v)); }

            void f32(float v)
            {
                std::uint32_t bits = 0;
                std::memcpy(&bits, &v, sizeof(bits));
                u32(bits);
            }

            void vec2(Vec2f value)
            {
                f32(value.x);
                f32(value.y);
            }

            void boolean(bool v) { u32(v ? 1u : 0u); }
        };

        data::EnemyPath sanitizePath(data::EnemyPath path)
        {
            switch (path)
            {
                case data::EnemyPath::LeftToRight:
                case data::EnemyPath::RightToLeft:
                case data::EnemyPath::TopCenter:
                case data::EnemyPath::SineLeft:
                case data::EnemyPath::SineRight:
                    return path;
                case data::EnemyPath::Custom:
                    break;
            }
            return data::EnemyPath::TopCenter;
        }

        ItemEntity::Type itemTypeFromName(const std::string &name)
        {
            if (name == "power") return ItemEntity::Type::Power;
            if (name == "bomb") return ItemEntity::Type::Bomb;
            if (name == "life") return ItemEntity::Type::Life;
            return ItemEntity::Type::Point;
        }

        int itemValueFor(ItemEntity::Type type)
        {
            switch (type)
            {
                case ItemEntity::Type::Point: return 1000;
                case ItemEntity::Type::Power: return 1;
                case ItemEntity::Type::Bomb: return 1;
                case ItemEntity::Type::Life: return 1;
            }
            return 1000;
        }
    } // namespace

    // ===========================================================================
    // GameSession::Impl
    // ===========================================================================

    struct GameSession::Impl
    {
        struct EnemyRuntime
        {
            PatternRuntime pattern;
            bool hasPattern{false};
        };

        struct PendingWave
        {
            data::WaveSpec spec{};
            int remaining{0};
            int nextSpawnTick{0};
        };

        Impl(const data::ContentDatabase &contentDatabase, SessionConfig sessionConfig)
            : content(&contentDatabase), config(std::move(sessionConfig))
        {
            const data::Stage *stageDocument = content->findStage(config.stageId);
            if (stageDocument != nullptr) { stageDoc = *stageDocument; } else
            {
                VSTG_LOG_WARN("session: stage '%s' not found in content; using defaults", config.stageId.c_str());
                stageDoc = data::ContentDatabase::makeDefaultStage(config.stageId);
            }
            const data::Character *characterDocument = content->findCharacter(config.characterId);
            if (characterDocument != nullptr) { characterDoc = *characterDocument; } else
            {
                VSTG_LOG_WARN("session: character '%s' not found in content; using defaults",
                              config.characterId.c_str());
                characterDoc = data::Character{};
                characterDoc.id = config.characterId;
            }
            reset();
        }

        // ---- configuration / content -----------------------------------------
        const data::ContentDatabase *content{nullptr};
        SessionConfig config{};
        data::Stage stageDoc{};
        data::Character characterDoc{};
        // Player weapon parameters. Schema v2 no longer stores shot/bomb tuning on
        // Character; the engine constants are the shared defaults until a dedicated
        // weapon document is authored.
        data::ShotSpec shotSpec{};
        data::BombSpec bombSpec{};

        // ---- deterministic state ---------------------------------------------
        Rng rng{};
        int tick{0};
        SessionState state{SessionState::Playing};

        PlayerEntity player{};
        BulletSystem bullets{};
        std::vector<EnemyEntity> enemies{};
        std::vector<EnemyRuntime> enemyRuntimes{};
        std::vector<ItemEntity> items{};

        BossEntity bossEntity{};
        bool hasBoss{false};
        std::vector<data::BossPhaseSpec> bossPhases{};
        PatternRuntime bossPattern{};
        std::string bossPatternName{};

        std::vector<PendingWave> pendingWaves{};
        std::size_t nextEvent{0};

        data::Dialogue activeDialogueDoc{};
        bool dialogueActive{false};
        int dialogueLine{0};
        int dialogueLineAge{0};
        bool pendingBossAfterDialogue{false};
        data::BossSpec pendingBossSpec{};

        int score{0};
        int hiScore{0};
        int lives{0};
        int bombs{0};
        int power{0};
        int graze{0};
        int invulnerableTicks{0};
        InputFrame previousInput{};

        // ---- lifecycle --------------------------------------------------------
        void reset()
        {
            rng.seed(config.seed);
            tick = 0;
            state = SessionState::Playing;
            score = 0;
            lives = std::max(1, characterDoc.lives);
            bombs = std::max(0, characterDoc.bombs);
            power = 0;
            graze = 0;
            invulnerableTicks = 0;

            player = PlayerEntity{};
            player.position = stageDoc.playerSpawn;
            player.hitbox = characterDoc.hitbox;
            player.speed = characterDoc.speed;
            player.focusSpeed = characterDoc.focusSpeed;
            player.sprite = characterDoc.sprite;
            player.focusSprite = characterDoc.focusSprite;
            player.shotStreams = std::max(1, shotSpec.streams);
            player.invulnerable = config.invulnerable;
            player.alive = true;

            bullets.clear();
            enemies.clear();
            enemyRuntimes.clear();
            items.clear();
            pendingWaves.clear();
            nextEvent = 0;

            hasBoss = false;
            bossEntity = BossEntity{};
            bossPhases.clear();
            bossPattern = PatternRuntime{};
            bossPatternName.clear();
            pendingBossAfterDialogue = false;
            pendingBossSpec = data::BossSpec{};
            activeDialogueDoc = data::Dialogue{};
            dialogueActive = false;
            dialogueLine = 0;
            dialogueLineAge = 0;
            previousInput.clear();
        }

        void tickOnce(const InputFrame &input)
        {
            ++tick;
            if (state != SessionState::Playing)
            {
                previousInput = input;
                return;
            }

            updateDialogue(input);
            processStageEvents();
            if (state != SessionState::Playing)
            {
                previousInput = input;
                return;
            }
            if (stageDoc.length > 0 && tick >= stageDoc.length)
            {
                finishStage();
                previousInput = input;
                return;
            }

            updatePlayer(input);
            updatePendingWaves();
            updateEnemies();
            updateBoss();
            bullets.advanceOneTick(kPlayfield, true);
            resolveCollisions();
            updateItems();
            previousInput = input;
        }

        // ---- dialogue ---------------------------------------------------------
        bool startDialogue(const std::string &id)
        {
            const data::Dialogue *document = content->findDialogue(id);
            if (document == nullptr || document->lines.empty())
            {
                VSTG_LOG_WARN("session: dialogue '%s' not found or empty", id.c_str());
                return false;
            }
            activeDialogueDoc = *document;
            dialogueActive = true;
            dialogueLine = 0;
            dialogueLineAge = 0;
            return true;
        }

        void endDialogue()
        {
            dialogueActive = false;
            activeDialogueDoc = data::Dialogue{};
            dialogueLine = 0;
            dialogueLineAge = 0;
            if (pendingBossAfterDialogue)
            {
                // Spawn the boss that was waiting for this dialogue. Take a copy and
                // clear the dialogue id so spawnBoss() cannot start it again.
                data::BossSpec pending = pendingBossSpec;
                pending.dialogue.clear();
                pendingBossAfterDialogue = false;
                pendingBossSpec = data::BossSpec{};
                spawnBoss(pending);
            }
        }

        void advanceDialogueLine()
        {
            if (!dialogueActive) { return; }
            ++dialogueLine;
            dialogueLineAge = 0;
            if (dialogueLine >= static_cast<int>(activeDialogueDoc.lines.size())) { endDialogue(); }
        }

        void skipDialogue() { if (dialogueActive) { endDialogue(); } }

        void updateDialogue(const InputFrame &input)
        {
            if (!dialogueActive) { return; }
            if (activeDialogueDoc.lines.empty())
            {
                endDialogue();
                return;
            }
            ++dialogueLineAge;
            const data::DialogueLine &line = activeDialogueDoc.lines[static_cast<std::size_t>(dialogueLine)];
            bool advance = false;
            if (line.duration > 0 && dialogueLineAge >= line.duration) { advance = true; }
            const bool skipHeld = input.held(Button::Shot) || input.held(Button::Ok);
            const bool skipPreviously = previousInput.held(Button::Shot) || previousInput.held(Button::Ok);
            if (skipHeld && !skipPreviously) { advance = true; }
            if (advance) { advanceDialogueLine(); }
        }

        [[nodiscard]] bool dialogueWaitingForInput() const
        {
            if (!dialogueActive || activeDialogueDoc.lines.empty()) { return false; }
            return activeDialogueDoc.lines[static_cast<std::size_t>(dialogueLine)].duration <= 0;
        }

        // ---- stage events -----------------------------------------------------
        void processStageEvents()
        {
            while (nextEvent < stageDoc.events.size() && stageDoc.events[nextEvent].tick <= tick)
            {
                const data::StageEvent &event = stageDoc.events[nextEvent];
                ++nextEvent;
                switch (event.type)
                {
                    case data::StageEventType::Dialogue:
                        if (!event.dialogue.empty()) { startDialogue(event.dialogue); }
                        break;
                    case data::StageEventType::Wave:
                    {
                        const data::WaveSpec &spec = event.wave;
                        const int count = std::max(0, spec.count);
                        if (count > 0)
                        {
                            PendingWave pending;
                            pending.spec = spec;
                            pending.remaining = count;
                            pending.nextSpawnTick = tick;
                            pendingWaves.push_back(std::move(pending));
                        }
                        break;
                    }
                    case data::StageEventType::Boss:
                        spawnBoss(event.boss);
                        break;
                    case data::StageEventType::Clear:
                        finishStage();
                        return;
                    case data::StageEventType::Music:
                    case data::StageEventType::Effect:
                    case data::StageEventType::SpellCard:
                    case data::StageEventType::Wait:
                        // Reserved for the audio/effect runtime; the deterministic
                        // simulation itself only needs the timing of these events.
                        break;
                }
            }
        }

        void finishStage()
        {
            if (state != SessionState::Playing) { return; }
            state = SessionState::StageClear;
            clearEnemyBullets();
            hiScore = std::max(hiScore, score);
        }

        // ---- waves / enemies --------------------------------------------------
        void updatePendingWaves()
        {
            for (std::size_t i = 0; i < pendingWaves.size();)
            {
                PendingWave &pending = pendingWaves[i];
                if (pending.remaining > 0 && tick >= pending.nextSpawnTick)
                {
                    spawnEnemy(pending.spec);
                    --pending.remaining;
                    pending.nextSpawnTick += std::max(1, pending.spec.spawnInterval);
                }
                if (pending.remaining <= 0)
                {
                    pendingWaves.erase(pendingWaves.begin() + static_cast<std::ptrdiff_t>(i));
                } else { ++i; }
            }
        }

        void spawnEnemy(const data::WaveSpec &spec)
        {
            EnemyEntity enemy;
            enemy.position = spec.start;
            enemy.hp = static_cast<float>(std::max(1, spec.hp));
            enemy.maxHp = enemy.hp;
            enemy.speed = std::max(0.0f, spec.speed);
            enemy.age = 0;
            enemy.spawnTick = tick;
            enemy.alive = true;
            enemy.boss = false;
            enemy.sprite = spec.sprite;
            enemy.pattern = spec.pattern;
            enemy.dropItem = spec.dropItem;
            enemy.path = sanitizePath(spec.path);
            enemy.sinePhase = 0.0f;

            EnemyRuntime runtime;
            if (!spec.pattern.empty())
            {
                if (const data::DanmakuPattern *document = content->findPattern(spec.pattern))
                {
                    runtime.pattern.setPattern(*document);
                    runtime.hasPattern = !document->emitters.empty();
                } else { VSTG_LOG_WARN("session: enemy pattern '%s' not found", spec.pattern.c_str()); }
            }
            enemies.push_back(std::move(enemy));
            enemyRuntimes.push_back(std::move(runtime));
        }

        void updateEnemies()
        {
            for (std::size_t i = 0; i < enemies.size(); ++i)
            {
                EnemyEntity &enemy = enemies[i];
                if (!enemy.alive) { continue; }
                ++enemy.age;
                switch (enemy.path)
                {
                    case data::EnemyPath::LeftToRight:
                        enemy.velocity = Vec2f{enemy.speed, 0.0f};
                        break;
                    case data::EnemyPath::RightToLeft:
                        enemy.velocity = Vec2f{-enemy.speed, 0.0f};
                        break;
                    case data::EnemyPath::TopCenter:
                        enemy.velocity = Vec2f{0.0f, enemy.speed};
                        break;
                    case data::EnemyPath::SineLeft:
                        enemy.sinePhase += 0.09f;
                        enemy.velocity = Vec2f{-enemy.speed, enemy.speed * 0.85f * std::sin(enemy.sinePhase)};
                        break;
                    case data::EnemyPath::SineRight:
                        enemy.sinePhase += 0.09f;
                        enemy.velocity = Vec2f{enemy.speed, enemy.speed * 0.85f * std::sin(enemy.sinePhase)};
                        break;
                    case data::EnemyPath::Custom:
                        enemy.velocity = Vec2f{enemy.speed, 0.0f};
                        break;
                }
                enemy.position += enemy.velocity;

                if (enemyRuntimes[i].hasPattern)
                {
                    enemyRuntimes[i].pattern.tick(enemy.position, &player.position, bullets, rng);
                }

                const Rect cull = kPlayfield.expanded(160.0f);
                if (!cull.contains(enemy.position) || enemy.age > 20000) { enemy.alive = false; }
            }
            compactEnemies();
        }

        void compactEnemies()
        {
            std::size_t write = 0;
            for (std::size_t read = 0; read < enemies.size(); ++read)
            {
                if (!enemies[read].alive) { continue; }
                if (write != read)
                {
                    enemies[write] = std::move(enemies[read]);
                    enemyRuntimes[write] = std::move(enemyRuntimes[read]);
                }
                ++write;
            }
            enemies.resize(write);
            enemyRuntimes.resize(write);
        }

        void killEnemy(std::size_t index)
        {
            if (index >= enemies.size()) { return; }
            EnemyEntity &enemy = enemies[index];
            if (!enemy.alive) { return; }
            enemy.alive = false;
            score += 200 + static_cast<int>(enemy.maxHp) * 10;
            spawnItem(enemy.position, itemTypeFromName(enemy.dropItem));
        }

        void spawnItem(Vec2f position, ItemEntity::Type type)
        {
            ItemEntity item;
            item.type = type;
            item.position = position;
            item.velocity = Vec2f{0.0f, 1.2f};
            item.value = itemValueFor(type);
            item.age = 0;
            item.alive = true;
            items.push_back(item);
        }

        // ---- boss -------------------------------------------------------------
        void spawnBoss(const data::BossSpec &spec)
        {
            hasBoss = true;
            bossEntity = BossEntity{};
            bossEntity.maxHp = static_cast<float>(std::max(1, spec.hp));
            bossEntity.hp = bossEntity.maxHp;
            bossEntity.name = spec.name.resolve(data::kDefaultLocale);
            if (bossEntity.name.empty()) { bossEntity.name = "Boss"; }
            bossEntity.sprite = spec.sprite;
            bossEntity.targetPosition = spec.enter;
            bossEntity.position = Vec2f{spec.enter.x, -120.0f};
            bossEntity.entering = true;
            bossEntity.active = false;
            bossEntity.defeated = false;
            bossEntity.phaseIndex = 0;
            bossEntity.phaseAge = 0;
            bossEntity.phaseDuration = 0;
            bossPhases = spec.phases;
            if (bossPhases.empty())
            {
                data::BossPhaseSpec fallback;
                fallback.hp = std::max(1, spec.hp);
                fallback.duration = 0;
                fallback.pattern.clear();
                bossPhases.push_back(fallback);
            }
            bossPattern = PatternRuntime{};
            bossPatternName.clear();

            if (!spec.dialogue.empty())
            {
                pendingBossAfterDialogue = true;
                pendingBossSpec = spec;
                if (startDialogue(spec.dialogue))
                {
                    hasBoss = false;
                    bossEntity = BossEntity{};
                    bossPhases.clear();
                    return;
                }
                VSTG_LOG_WARN("session: boss dialogue '%s' missing; entering without dialogue",
                              spec.dialogue.c_str());
                pendingBossAfterDialogue = false;
                pendingBossSpec = data::BossSpec{};
            }
        }

        void startBossPhase(int index)
        {
            if (!hasBoss || index < 0 || index >= static_cast<int>(bossPhases.size()))
            {
                defeatBoss();
                return;
            }
            const data::BossPhaseSpec &phase = bossPhases[static_cast<std::size_t>(index)];
            bossEntity.phaseIndex = index;
            bossEntity.phaseAge = 0;
            bossEntity.phaseDuration = std::max(0, phase.duration);
            bossEntity.maxHp = static_cast<float>(std::max(1, phase.hp));
            bossEntity.hp = bossEntity.maxHp;
            bossEntity.active = true;
            bossEntity.entering = false;
            bossPatternName = phase.pattern;
            bossPattern = PatternRuntime{};
            if (!phase.pattern.empty())
            {
                if (const data::DanmakuPattern *document = content->findPattern(phase.pattern))
                {
                    bossPattern.setPattern(*document);
                } else { VSTG_LOG_WARN("session: boss phase pattern '%s' not found", phase.pattern.c_str()); }
            }
        }

        void defeatBoss()
        {
            if (!hasBoss || bossEntity.defeated) { return; }
            bossEntity.defeated = true;
            bossEntity.active = false;
            bossEntity.hp = 0.0f;
            bossPattern = PatternRuntime{};
            bossPatternName.clear();
            score += 500000;
            clearEnemyBullets();
            for (int i = 0; i < 12; ++i)
            {
                spawnItem(bossEntity.position + Vec2f{
                              static_cast<float>((i % 4) - 2) * 28.0f,
                              static_cast<float>(i / 4) * 20.0f
                          },
                          i < 8 ? ItemEntity::Type::Point : ItemEntity::Type::Power);
            }
        }

        void updateBoss()
        {
            if (!hasBoss) { return; }
            if (bossEntity.defeated) { return; }
            if (bossEntity.entering)
            {
                const Vec2f delta = bossEntity.targetPosition - bossEntity.position;
                const float distance = delta.length();
                constexpr float kEnterSpeed = 6.0f;
                if (distance <= kEnterSpeed + static_cast<float>(kBossArrivalStandoff))
                {
                    bossEntity.position = bossEntity.targetPosition;
                    bossEntity.entering = false;
                    startBossPhase(0);
                } else { bossEntity.position += delta.normalized() * kEnterSpeed; }
                return;
            }

            ++bossEntity.phaseAge;
            if (bossEntity.hp <= 0.0f ||
                (bossEntity.phaseDuration > 0 && bossEntity.phaseAge >= bossEntity.phaseDuration))
            {
                const int nextPhase = bossEntity.phaseIndex + 1;
                if (nextPhase >= static_cast<int>(bossPhases.size())) { defeatBoss(); } else
                {
                    score += 20000;
                    startBossPhase(nextPhase);
                }
                return;
            }
            bossPattern.tick(bossEntity.position, &player.position, bullets, rng);
        }

        // ---- player -----------------------------------------------------------
        void updatePlayer(const InputFrame &input)
        {
            if (invulnerableTicks > 0) { --invulnerableTicks; }
            player.invulnerable = config.invulnerable || invulnerableTicks > 0;
            player.invulnerableTicks = invulnerableTicks;
            player.focused = input.held(Button::Slow);

            Vec2f direction{};
            float dx = 0.0f;
            float dy = 0.0f;
            if (input.held(Button::Left)) --dx;
            if (input.held(Button::Right)) ++dx;
            if (input.held(Button::Up)) --dy;
            if (input.held(Button::Down)) ++dy;
            if (dx == 0.0f && dy == 0.0f && (input.axisX != 0 || input.axisY != 0))
            {
                dx = static_cast<float>(input.axisX) / 127.0f;
                dy = static_cast<float>(input.axisY) / 127.0f;
            }
            direction = Vec2f{dx, dy};
            const float magnitude = direction.length();
            if (magnitude > 1.0e-6f) { direction = direction / magnitude; }
            const float speed = player.focused ? player.focusSpeed : player.speed;
            player.lastMove = direction * speed;
            player.position += player.lastMove;
            const float halfWidth = 12.0f;
            const float halfHeight = 16.0f;
            player.position.x = clamp(player.position.x, kPlayfield.left() + halfWidth,
                                      kPlayfield.right() - halfWidth);
            player.position.y = clamp(player.position.y, kPlayfield.top() + halfHeight,
                                      kPlayfield.bottom() - halfHeight);

            if (player.shotCooldown > 0) { --player.shotCooldown; }
            if (input.held(Button::Shot) && player.shotCooldown <= 0)
            {
                firePlayerShot();
                player.shotCooldown = std::max(1, shotSpec.cooldown);
            }

            const bool bombHeld = input.held(Button::Bomb);
            const bool bombPreviously = previousInput.held(Button::Bomb);
            if (bombHeld && !bombPreviously && bombs > 0) { useBomb(); }
        }

        void firePlayerShot()
        {
            const data::ShotSpec &shot = shotSpec;
            const int streams = std::max(1, shot.streams);
            const float spread = streams > 1 ? radians(shot.spread) : 0.0f;
            for (int i = 0; i < streams; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(std::max(1, streams - 1));
                const float offset = streams > 1 ? spread * (t - 0.5f) : 0.0f;
                // Content space: +90 degrees points up (-Y).
                const float angle = radians(90.0f) - offset;
                data::BulletSpec spec;
                spec.sprite = shot.sprite;
                spec.color = shot.color;
                spec.size = 10.0f;
                spec.hitbox = 4.0f;
                spec.grazeRadius = 0.0f;
                spec.lifetime = 240;
                bullets.spawn(
                    spec, player.position + Vec2f{static_cast<float>(i - (streams - 1) * 0.5f) * 6.0f, -18.0f},
                    angle, std::max(1.0f, shot.speed), true, 0.0f);
            }
        }

        void useBomb()
        {
            --bombs;
            invulnerableTicks = std::max(invulnerableTicks, std::max(1, bombSpec.duration));
            player.invulnerable = true;
            player.invulnerableTicks = invulnerableTicks;
            const float radius = std::max(1.0f, bombSpec.radius);
            const float radiusSquared = radius * radius;
            for (Bullet &bullet: bullets.bullets())
            {
                if (!bullet.fromPlayer && detail::squaredDistance(bullet.position, player.position) <= radiusSquared)
                {
                    bullet.alive = false;
                }
            }
            bullets.removeDead();
        }

        // ---- collisions -------------------------------------------------------
        void clearEnemyBullets()
        {
            for (Bullet &bullet: bullets.bullets()) { if (!bullet.fromPlayer) { bullet.alive = false; } }
            bullets.removeDead();
        }

        void resolveCollisions()
        {
            // Player shots vs regular enemies.
            for (Bullet &bullet: bullets.bullets())
            {
                if (!bullet.fromPlayer || !bullet.alive) { continue; }
                for (std::size_t i = 0; i < enemies.size(); ++i)
                {
                    EnemyEntity &enemy = enemies[i];
                    if (!enemy.alive) { continue; }
                    if (detail::squaredDistance(bullet.position, enemy.position) <=
                        (kEnemyHitRadius + bullet.size * 0.5f) * (kEnemyHitRadius + bullet.size * 0.5f))
                    {
                        bullet.alive = false;
                        enemy.hp -= shotSpec.damage;
                        if (enemy.hp <= 0.0f) { killEnemy(i); }
                        break;
                    }
                }
                if (!bullet.alive) { continue; }
                if (hasBoss && !bossEntity.defeated && bossEntity.active)
                {
                    if (detail::squaredDistance(bullet.position, bossEntity.position) <=
                        (kBossHitRadius + bullet.size * 0.5f) * (kBossHitRadius + bullet.size * 0.5f))
                    {
                        bullet.alive = false;
                        bossEntity.hp -= shotSpec.damage;
                    }
                }
            }
            bullets.removeDead();

            if (!player.alive) { return; }

            // Enemy bullets vs player: hit first (iteration stops on a hit because
            // onPlayerHit() may clear the bullet field), then graze.
            const float hitRadius = player.hitbox;
            bool playerWasHit = false;
            for (Bullet &bullet: bullets.bullets())
            {
                if (bullet.fromPlayer || !bullet.alive) { continue; }
                const float distanceSq = detail::squaredDistance(bullet.position, player.position);
                const float hitDistance = hitRadius + bullet.hitbox;
                if (distanceSq <= hitDistance * hitDistance)
                {
                    bullet.alive = false;
                    playerWasHit = true;
                    break;
                }
                if (!bullet.grazed)
                {
                    const float grazeDistance = hitRadius + bullet.grazeRadius;
                    if (distanceSq <= grazeDistance * grazeDistance)
                    {
                        bullet.grazed = true;
                        ++graze;
                        score += 100;
                    }
                }
            }
            if (playerWasHit) { onPlayerHit(); }
            bullets.removeDead();
        }

        void onPlayerHit()
        {
            if (config.invulnerable || config.previewMode || player.invulnerable) { return; }
            if (lives > 1) { --lives; } else
            {
                lives = 0;
                state = SessionState::GameOver;
                player.alive = false;
                clearEnemyBullets();
                hiScore = std::max(hiScore, score);
                return;
            }
            bombs = std::max(0, characterDoc.bombs);
            invulnerableTicks = kPlayerInvulnerableTicks;
            player.invulnerable = true;
            player.invulnerableTicks = invulnerableTicks;
            player.position = stageDoc.playerSpawn;
            player.focused = false;
            player.invulnerableTicks = invulnerableTicks;
            clearEnemyBullets();
        }

        // ---- items ------------------------------------------------------------
        void updateItems()
        {
            for (ItemEntity &item: items)
            {
                if (!item.alive) { continue; }
                ++item.age;
                item.velocity.y += 0.05f;
                if (item.velocity.y > 3.0f) { item.velocity.y = 3.0f; }
                item.position += item.velocity;
                if (detail::squaredDistance(item.position, player.position) <=
                    kItemCollectRadius * kItemCollectRadius)
                {
                    item.alive = false;
                    collectItem(item);
                    continue;
                }
                if (item.position.y > kPlayfield.bottom() + 80.0f) { item.alive = false; }
            }
            items.erase(std::remove_if(items.begin(), items.end(),
                                       [](const ItemEntity &item) { return !item.alive; }),
                        items.end());
        }

        void collectItem(const ItemEntity &item)
        {
            switch (item.type)
            {
                case ItemEntity::Type::Point:
                    score += std::max(1, item.value);
                    break;
                case ItemEntity::Type::Power:
                    power = std::min(kMaxPower, power + std::max(1, item.value));
                    break;
                case ItemEntity::Type::Bomb:
                    bombs = std::min(kMaxBombs, bombs + 1);
                    break;
                case ItemEntity::Type::Life:
                    lives = std::min(kMaxLives, lives + 1);
                    break;
            }
        }

        // ---- state hash -------------------------------------------------------
        void hashInto(HashBuilder &hash) const
        {
            hash.i32(tick);
            hash.i32(static_cast<int>(state));
            hash.i32(score);
            hash.i32(lives);
            hash.i32(bombs);
            hash.i32(power);
            hash.i32(graze);
            hash.u64(rng.state());
            hash.i32(invulnerableTicks);
            hash.i32(nextEvent > std::numeric_limits<int>::max() ? -1 : static_cast<int>(nextEvent));

            hash.vec2(player.position);
            hash.vec2(player.lastMove);
            hash.f32(player.hitbox);
            hash.boolean(player.focused);
            hash.boolean(player.alive);
            hash.boolean(player.invulnerable);
            hash.i32(player.shotCooldown);

            hash.u32(static_cast<std::uint32_t>(enemies.size()));
            for (const EnemyEntity &enemy: enemies)
            {
                hash.vec2(enemy.position);
                hash.vec2(enemy.velocity);
                hash.f32(enemy.hp);
                hash.f32(enemy.maxHp);
                hash.i32(enemy.age);
                hash.i32(enemy.spawnTick);
                hash.boolean(enemy.alive);
                hash.i32(static_cast<int>(enemy.path));
                hash.f32(enemy.sinePhase);
            }

            hash.boolean(hasBoss);
            if (hasBoss)
            {
                hash.vec2(bossEntity.position);
                hash.vec2(bossEntity.targetPosition);
                hash.f32(bossEntity.hp);
                hash.f32(bossEntity.maxHp);
                hash.i32(bossEntity.phaseIndex);
                hash.i32(bossEntity.phaseAge);
                hash.i32(bossEntity.phaseDuration);
                hash.boolean(bossEntity.active);
                hash.boolean(bossEntity.entering);
                hash.boolean(bossEntity.defeated);
            }

            hash.u32(static_cast<std::uint32_t>(pendingWaves.size()));
            for (const PendingWave &pending: pendingWaves)
            {
                hash.i32(pending.remaining);
                hash.i32(pending.nextSpawnTick);
                hash.vec2(pending.spec.start);
                hash.i32(pending.spec.count);
                hash.i32(pending.spec.spawnInterval);
            }

            hash.u32(static_cast<std::uint32_t>(bullets.activeCount()));
            for (const Bullet &bullet: bullets.bullets())
            {
                hash.vec2(bullet.position);
                hash.vec2(bullet.velocity);
                hash.f32(bullet.angle);
                hash.f32(bullet.speed);
                hash.f32(bullet.rotation);
                hash.i32(bullet.age);
                hash.boolean(bullet.fromPlayer);
                hash.boolean(bullet.grazed);
            }

            hash.u32(static_cast<std::uint32_t>(items.size()));
            for (const ItemEntity &item: items)
            {
                hash.vec2(item.position);
                hash.vec2(item.velocity);
                hash.i32(item.value);
                hash.i32(item.age);
                hash.i32(static_cast<int>(item.type));
            }

            hash.boolean(dialogueActive);
            if (dialogueActive)
            {
                hash.i32(dialogueLine);
                hash.i32(dialogueLineAge);
                hash.boolean(pendingBossAfterDialogue);
            }
        }

        [[nodiscard]] std::uint32_t stateHash() const
        {
            HashBuilder builder;
            hashInto(builder);
            return builder.value;
        }
    };

    // ===========================================================================
    // GameSession forwarding API
    // ===========================================================================

    GameSession::GameSession(const data::ContentDatabase &content, SessionConfig config)
        : impl_(std::make_unique<Impl>(content, std::move(config))) {}

    GameSession::~GameSession() = default;

    GameSession::GameSession(GameSession &&) noexcept = default;

    GameSession &GameSession::operator=(GameSession &&) noexcept = default;

    void GameSession::reset() { impl_->reset(); }

    void GameSession::tick(const InputFrame &input) { impl_->tickOnce(input); }

    void GameSession::advance(int ticks, const InputFrame &input)
    {
        for (int i = 0; i < ticks; ++i) { impl_->tickOnce(input); }
    }

    const SessionConfig &GameSession::config() const noexcept { return impl_->config; }
    const data::Stage &GameSession::stage() const { return impl_->stageDoc; }
    const data::Character &GameSession::character() const { return impl_->characterDoc; }
    int GameSession::tickCount() const noexcept { return impl_->tick; }
    SessionState GameSession::state() const noexcept { return impl_->state; }
    bool GameSession::dialogueActive() const noexcept { return impl_->dialogueActive; }
    bool GameSession::dialogueWaitingForInput() const noexcept { return impl_->dialogueWaitingForInput(); }
    int GameSession::dialogueLineIndex() const noexcept { return impl_->dialogueActive ? impl_->dialogueLine : -1; }

    const data::Dialogue *GameSession::activeDialogue() const noexcept
    {
        return impl_->dialogueActive ? &impl_->activeDialogueDoc : nullptr;
    }

    const PlayerEntity &GameSession::player() const noexcept { return impl_->player; }
    PlayerEntity &GameSession::player() noexcept { return impl_->player; }
    const BulletSystem &GameSession::bullets() const noexcept { return impl_->bullets; }
    BulletSystem &GameSession::bullets() noexcept { return impl_->bullets; }
    const std::vector<EnemyEntity> &GameSession::enemies() const noexcept { return impl_->enemies; }
    std::vector<EnemyEntity> &GameSession::enemies() noexcept { return impl_->enemies; }
    const BossEntity *GameSession::boss() const noexcept { return impl_->hasBoss ? &impl_->bossEntity : nullptr; }
    BossEntity *GameSession::boss() noexcept { return impl_->hasBoss ? &impl_->bossEntity : nullptr; }
    const std::vector<ItemEntity> &GameSession::items() const noexcept { return impl_->items; }
    std::vector<ItemEntity> &GameSession::items() noexcept { return impl_->items; }
    int GameSession::score() const noexcept { return impl_->score; }
    int GameSession::lives() const noexcept { return impl_->lives; }
    int GameSession::bombs() const noexcept { return impl_->bombs; }
    int GameSession::power() const noexcept { return impl_->power; }
    int GameSession::graze() const noexcept { return impl_->graze; }
    int GameSession::hiScore() const noexcept { return impl_->hiScore; }
    void GameSession::setHiScore(int value) noexcept { impl_->hiScore = value; }

    bool GameSession::bossActive() const noexcept
    {
        return impl_->hasBoss && impl_->bossEntity.active && !impl_->bossEntity.defeated;
    }

    float GameSession::bossHpRatio() const noexcept
    {
        if (!impl_->hasBoss) { return 0.0f; }
        if (impl_->bossEntity.maxHp <= 0.0f) { return 0.0f; }
        return clamp(impl_->bossEntity.hp / impl_->bossEntity.maxHp, 0.0f, 1.0f);
    }

    const std::string &GameSession::currentBossPattern() const noexcept { return impl_->bossPatternName; }

    void GameSession::advanceDialogue() { impl_->advanceDialogueLine(); }
    void GameSession::skipDialogue() { impl_->skipDialogue(); }

    std::uint32_t GameSession::stateHash() const noexcept { return impl_->stateHash(); }

    void GameSession::seekToTick(int tick)
    {
        impl_->reset();
        const int target = std::max(0, tick);
        while (impl_->tick < target) { impl_->tickOnce(InputFrame{}); }
    }
} // namespace vstg::stg

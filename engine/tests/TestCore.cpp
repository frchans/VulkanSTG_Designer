#include "TestFramework.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

#include "TestUtils.hpp"
#include "vstg/core/Crc32.hpp"
#include "vstg/core/Input.hpp"
#include "vstg/core/Log.hpp"
#include "vstg/core/Math.hpp"
#include "vstg/core/Rng.hpp"
#include "vstg/data/Types.hpp"

using namespace vstg;

VSTG_TEST (Crc32KnownVectors)
{
    // The canonical CRC-32/ISO-HDLC check value.
    VSTG_CHECK_EQ(crc32(std::string("123456789")), 0xCBF43926u);
    VSTG_CHECK_EQ(crc32(std::string("")), 0u);
    VSTG_CHECK_EQ(crc32(std::string("a")), 0xE8B7BE43u);
    VSTG_CHECK_EQ(crc32(std::string("abc")), 0x352441C2u);
    VSTG_CHECK_EQ(crc32(std::string("The quick brown fox jumps over the lazy dog")), 0x414FA339u);

    // Incremental use must behave exactly like zlib's crc32 chaining.
    const std::uint32_t partial = crc32(std::string("1234"));
    VSTG_CHECK_EQ(crc32(std::string("56789"), partial), 0xCBF43926u);
    VSTG_CHECK_EQ(crc32(std::string("56789"), crc32(std::string("1234"))), 0xCBF43926u);

    // Binary buffers.
    const unsigned char bytes[] = {0x00, 0x01, 0x02, 0x03, 0xFF};
    const std::uint32_t bufferCrc = crc32(bytes, sizeof(bytes));
    VSTG_CHECK_EQ(crc32(bytes, sizeof(bytes)), bufferCrc);
    VSTG_CHECK(crc32(bytes, sizeof(bytes) - 1) != bufferCrc);
}

VSTG_TEST (RngDeterminism)
{
    Rng a(0x853c49e6748fea9bull);
    Rng b(0x853c49e6748fea9bull);
    for (int i = 0; i < 512; ++i) { VSTG_CHECK_EQ(a.nextU32(), b.nextU32()); }

    Rng other(0x853c49e6748fea9cull);
    VSTG_CHECK(a.nextU32() != other.nextU32());

    // Saving and restoring the state resumes the exact sequence.
    Rng sequence(42);
    (void) sequence.nextU32();
    const std::uint64_t saved = sequence.state();
    const std::uint32_t expectedNext = sequence.nextU32();
    sequence.setState(saved);
    VSTG_CHECK_EQ(sequence.nextU32(), expectedNext);

    Rng range(7);
    for (int i = 0; i < 1000; ++i)
    {
        const float value = range.nextFloat();
        VSTG_CHECK(value >= 0.0f && value < 1.0f);
        const float ranged = range.range(4.0f, 9.0f);
        VSTG_CHECK(ranged >= 4.0f && ranged <= 9.0f);
        const int integer = range.rangeInt(-3, 3);
        VSTG_CHECK(integer >= -3 && integer <= 3);
    }
    VSTG_CHECK_FALSE(range.chance(0.0f));
    VSTG_CHECK(range.chance(1.0f));
}

VSTG_TEST (MathHelpers)
{
    const Vec2f a{3.0f, 4.0f};
    VSTG_CHECK_NEAR(a.length(), 5.0f, 1e-6);
    VSTG_CHECK_NEAR(a.lengthSquared(), 25.0f, 1e-6);
    const Vec2f normalized = a.normalized();
    VSTG_CHECK_NEAR(normalized.length(), 1.0f, 1e-6);
    VSTG_CHECK_NEAR(a.dot(Vec2f{1.0f, 0.0f}), 3.0f, 1e-6);

    const Vec2f headingRight = Vec2f::fromAngle(radians(0.0f), 2.0f);
    VSTG_CHECK_NEAR(headingRight.x, 2.0f, 1e-5);
    VSTG_CHECK_NEAR(headingRight.y, 0.0f, 1e-5);

    VSTG_CHECK_EQ(clamp(12, 0, 10), 10);
    VSTG_CHECK_EQ(clamp(-1, 0, 10), 0);
    VSTG_CHECK_NEAR(lerp(2.0f, 4.0f, 0.25f), 2.5f, 1e-6);

    const Color blended = lerp(Color::Black, Color::White, 0.5f);
    VSTG_CHECK_NEAR(blended.r, 0.5f, 1e-6);
    VSTG_CHECK_NEAR(Color::Red.withAlpha(0.25f).a, 0.25f, 1e-6);

    VSTG_CHECK(circleHit(Vec2f{0.0f, 0.0f}, 2.0f, Vec2f{3.0f, 0.0f}, 1.0f));
    VSTG_CHECK_FALSE(circleHit(Vec2f{0.0f, 0.0f}, 2.0f, Vec2f{4.0f, 0.0f}, 1.0f));

    const Rect rect{10.0f, 20.0f, 30.0f, 40.0f};
    VSTG_CHECK(rect.contains(Vec2f{25.0f, 40.0f}));
    VSTG_CHECK_FALSE(rect.contains(Vec2f{5.0f, 40.0f}));
    VSTG_CHECK(rect.overlaps(Rect{0.0f, 0.0f, 100.0f, 100.0f}));
    VSTG_CHECK_NEAR(rect.right(), 40.0f, 1e-6);
    VSTG_CHECK_NEAR(rect.bottom(), 60.0f, 1e-6);

    VSTG_CHECK_NEAR(wrapAngle(kTau + 0.1f), 0.1f, 1e-5);
    VSTG_CHECK_NEAR(wrapAngle(-kTau - 0.1f), -0.1f, 1e-5);
    VSTG_CHECK_NEAR(degrees(radians(45.0f)), 45.0f, 1e-5);
}

VSTG_TEST (InputFrames)
{
    InputFrame frame;
    VSTG_CHECK_FALSE(frame.any());
    frame.press(Button::Up);
    frame.press(Button::Shot);
    VSTG_CHECK(frame.held(Button::Up));
    VSTG_CHECK(frame.held(Button::Shot));
    VSTG_CHECK_FALSE(frame.held(Button::Down));
    frame.release(Button::Up);
    VSTG_CHECK_FALSE(frame.held(Button::Up));

    VSTG_CHECK_EQ(buttonMask(Button::Bomb), 1u << 5u);
    VSTG_CHECK_EQ(Button::Up | Button::Down, (1u << 0u) | (1u << 1u));

    InputFrame keyboard;
    keyboard.press(Button::Left);
    keyboard.axisX = 40;
    InputFrame gamepad;
    gamepad.press(Button::Shot);
    gamepad.axisX = -100;
    gamepad.axisY = 120;
    const InputFrame merged = mergeInput(keyboard, gamepad);
    VSTG_CHECK(merged.held(Button::Left));
    VSTG_CHECK(merged.held(Button::Shot));
    VSTG_CHECK_EQ(static_cast<int>(merged.axisX), -60);
    VSTG_CHECK_EQ(static_cast<int>(merged.axisY), 120);
    VSTG_CHECK(merged.any());
}

VSTG_TEST (DataEnumHelpers)
{
    using namespace vstg::data;
    for (int i = 0; i < 4; ++i)
    {
        const auto emitter = static_cast<EmitterType>(i);
        EmitterType parsed = EmitterType::Ring;
        VSTG_CHECK(parseEmitterType(toString(emitter), parsed));
        VSTG_CHECK_EQ(static_cast<int>(parsed), static_cast<int>(emitter));

        const auto path = static_cast<EnemyPath>(i);
        EnemyPath parsedPath = EnemyPath::TopCenter;
        VSTG_CHECK(parseEnemyPath(toString(path), parsedPath));
        VSTG_CHECK_EQ(static_cast<int>(parsedPath), static_cast<int>(path));

        const auto event = static_cast<StageEventType>(i);
        StageEventType parsedEvent = StageEventType::Clear;
        VSTG_CHECK(parseStageEventType(toString(event), parsedEvent));
        VSTG_CHECK_EQ(static_cast<int>(parsedEvent), static_cast<int>(event));

        const auto difficulty = static_cast<Difficulty>(i);
        Difficulty parsedDifficulty = Difficulty::Normal;
        VSTG_CHECK(parseDifficulty(toString(difficulty), parsedDifficulty));
        VSTG_CHECK_EQ(static_cast<int>(parsedDifficulty), static_cast<int>(difficulty));
    }
    VSTG_CHECK_EQ(std::string(toString(EmitterType::Aimed)), std::string("aimed"));
    VSTG_CHECK_EQ(std::string(toString(EnemyPath::SineLeft)), std::string("sine_left"));
    VSTG_CHECK_EQ(std::string(toString(Side::Right)), std::string("right"));
    VSTG_CHECK_EQ(std::string(toString(AimMode::Player)), std::string("player"));
    VSTG_CHECK_EQ(std::string(toString(Difficulty::Lunatic)), std::string("Lunatic"));

    EmitterType emitter = EmitterType::Fan;
    VSTG_CHECK(parseEmitterType("RING", emitter));
    VSTG_CHECK_EQ(static_cast<int>(emitter), static_cast<int>(EmitterType::Ring));
    Difficulty difficulty = Difficulty::Easy;
    VSTG_CHECK(parseDifficulty("hard", difficulty));
    VSTG_CHECK_EQ(static_cast<int>(difficulty), static_cast<int>(Difficulty::Hard));
    AimMode aim = AimMode::None;
    VSTG_CHECK(parseAimMode("player", aim));
    VSTG_CHECK_EQ(static_cast<int>(aim), static_cast<int>(AimMode::Player));
    VSTG_CHECK_FALSE(parseEmitterType("not-a-type", emitter));
    EnemyPath path = EnemyPath::TopCenter;
    VSTG_CHECK_FALSE(parseEnemyPath("loop", path));
}

VSTG_TEST (LoggingDoesNotCrash)
{
    const LogLevel previous = logLevel();
    setLogLevel(LogLevel::Error);
    VSTG_LOG_INFO("this info message is suppressed");
    VSTG_LOG_ERROR("test error message %d", 42);
    setLogLevel(previous);
}

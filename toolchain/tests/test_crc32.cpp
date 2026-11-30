#include <cstdint>
#include <string>

#include "test_harness.hpp"
#include "vstg/toolchains/crc32.hpp"

using namespace vstg::toolchains;
using namespace vstg::test;

VSTG_TEST(crc32KnownVectors) {
    CHECK_EQ(crc32(nullptr, 0), std::uint32_t(0x00000000u));
    const std::string nine = "123456789";
    CHECK_EQ(crc32(nine.data(), nine.size()), std::uint32_t(0xCBF43926u));
    const std::string quick = "The quick brown fox jumps over the lazy dog";
    CHECK_EQ(crc32(quick.data(), quick.size()), std::uint32_t(0x414FA339u));
    CHECK_EQ(Crc32::compute("a", 1), std::uint32_t(0xE8B7BE43u));
    CHECK_EQ(Crc32::compute("abc", 3), std::uint32_t(0x352441C2u));
    CHECK_EQ(Crc32::compute("", 0), std::uint32_t(0u));
}

VSTG_TEST(crc32IncrementalMatchesOneShot) {
    const std::string text = "The quick brown fox jumps over the lazy dog";
    Crc32 streaming;
    streaming.update(text.data(), 10);
    streaming.update(text.data() + 10, 20);
    streaming.update(text.data() + 30, text.size() - 30);
    CHECK_EQ(streaming.value(), crc32(text.data(), text.size()));
    streaming.reset();
    CHECK_EQ(streaming.value(), std::uint32_t(0u));
}

VSTG_TEST(crc32ZeroLengthUpdateIsNoOp) {
    Crc32 crc;
    crc.update(static_cast<const void*>(nullptr), 0);
    crc.update(static_cast<const void*>(nullptr), 0);
    CHECK_EQ(crc.value(), std::uint32_t(0u));
}

VSTG_TEST(crc32AllByteValues) {
    std::uint8_t bytes[256];
    for (int value = 0; value < 256; ++value) {
        bytes[value] = static_cast<std::uint8_t>(value);
    }
    // Known CRC-32/IEEE of the byte sequence 0x00..0xff.
    CHECK_EQ(crc32(bytes, sizeof(bytes)), std::uint32_t(0x29058C73u));
}

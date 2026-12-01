#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace vstg
{
    // CRC-32 (IEEE 802.3, reflected polynomial 0xEDB88320). Used by asset packs,
    // replay payloads, and state checksums. Implemented identically in the
    // standalone toolchains so all producers agree.
    std::uint32_t crc32(const void *data, std::size_t size, std::uint32_t seed = 0u) noexcept;

    std::uint32_t crc32(const std::string &text, std::uint32_t seed = 0u) noexcept;
} // namespace vstg

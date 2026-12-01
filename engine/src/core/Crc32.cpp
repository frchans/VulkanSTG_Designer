#include "vstg/core/Crc32.hpp"

#include <array>

namespace vstg
{
    namespace
    {
        constexpr std::uint32_t kPolynomial = 0xEDB88320u;

        struct Crc32Table
        {
            std::array<std::uint32_t, 256> values{};

            constexpr Crc32Table() noexcept
            {
                for (std::uint32_t i = 0; i < 256; ++i)
                {
                    std::uint32_t crc = i;
                    for (int bit = 0; bit < 8; ++bit)
                    {
                        crc = (crc & 1u) != 0u ? (crc >> 1u) ^ kPolynomial : (crc >> 1u);
                    }
                    values[i] = crc;
                }
            }
        };

        constexpr Crc32Table kTable{};
    } // namespace

    std::uint32_t crc32(const void *data, std::size_t size, std::uint32_t seed) noexcept
    {
        if (data == nullptr || size == 0) { return seed; }
        const auto *bytes = static_cast<const unsigned char *>(data);
        std::uint32_t crc = ~seed;
        for (std::size_t i = 0; i < size; ++i) { crc = kTable.values[(crc ^ bytes[i]) & 0xFFu] ^ (crc >> 8u); }
        return ~crc;
    }

    std::uint32_t crc32(const std::string &text, std::uint32_t seed) noexcept
    {
        return crc32(text.data(), text.size(), seed);
    }
} // namespace vstg

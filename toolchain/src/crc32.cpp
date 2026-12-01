#include "vstg/toolchains/crc32.hpp"

#include <array>

namespace vstg::toolchains
{
    namespace
    {
        constexpr std::uint32_t kPolynomial = 0xEDB88320u;
        constexpr std::uint32_t kInitial = 0xFFFFFFFFu;

        constexpr std::array<std::uint32_t, 256> makeTable() noexcept
        {
            std::array<std::uint32_t, 256> table{};
            for (std::uint32_t i = 0; i < 256; ++i)
            {
                std::uint32_t crc = i;
                for (int bit = 0; bit < 8; ++bit) { crc = (crc & 1u) != 0u ? (crc >> 1) ^ kPolynomial : (crc >> 1); }
                table[i] = crc;
            }
            return table;
        }

        constexpr std::array<std::uint32_t, 256> kTable = makeTable();
    } // namespace

    void Crc32::update(const void *data, std::size_t size) noexcept
    {
        if (data == nullptr || size == 0) { return; }
        const auto *bytes = static_cast<const std::uint8_t *>(data);
        for (std::size_t i = 0; i < size; ++i) { state_ = kTable[(state_ ^ bytes[i]) & 0xFFu] ^ (state_ >> 8); }
    }

    void Crc32::update(const std::uint8_t *data, std::size_t size) noexcept
    {
        update(static_cast<const void *>(data), size);
    }

    std::uint32_t Crc32::value() const noexcept { return state_ ^ 0xFFFFFFFFu; }

    void Crc32::reset() noexcept { state_ = kInitial; }

    std::uint32_t Crc32::compute(const void *data, std::size_t size) noexcept
    {
        Crc32 crc;
        crc.update(data, size);
        return crc.value();
    }

    std::uint32_t crc32(const void *data, std::size_t size) noexcept { return Crc32::compute(data, size); }
} // namespace vstg::toolchains

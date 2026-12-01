#ifndef VSTG_TOOLCHAINS_SRC_DETAIL_BYTES_HPP_
#define VSTG_TOOLCHAINS_SRC_DETAIL_BYTES_HPP_

// Internal little-endian byte helpers shared by the binary codecs.
// This header is not installed; it is an implementation detail.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace vstg::toolchains::detail
{
    inline void appendU16(std::vector<std::uint8_t> &out, std::uint16_t value)
    {
        out.push_back(static_cast<std::uint8_t>(value & 0xFFu));
        out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFu));
    }

    inline void appendU32(std::vector<std::uint8_t> &out, std::uint32_t value)
    {
        for (int shift = 0; shift < 32; shift += 8)
        {
            out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFu));
        }
    }

    inline void appendU64(std::vector<std::uint8_t> &out, std::uint64_t value)
    {
        for (int shift = 0; shift < 64; shift += 8)
        {
            out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFu));
        }
    }

    inline void appendI64(std::vector<std::uint8_t> &out, std::int64_t value)
    {
        appendU64(out, static_cast<std::uint64_t>(value));
    }

    inline void appendBytes(std::vector<std::uint8_t> &out, const void *data, std::size_t size)
    {
        const auto *bytes = static_cast<const std::uint8_t *>(data);
        out.insert(out.end(), bytes, bytes + size);
    }

    inline void setU16(std::vector<std::uint8_t> &out, std::size_t offset, std::uint16_t value)
    {
        out[offset] = static_cast<std::uint8_t>(value & 0xFFu);
        out[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xFFu);
    }

    inline std::uint16_t readU16(const std::uint8_t *data)
    {
        return static_cast<std::uint16_t>(data[0]) | static_cast<std::uint16_t>(data[1]) << 8;
    }

    inline std::uint32_t readU32(const std::uint8_t *data)
    {
        return static_cast<std::uint32_t>(data[0]) | static_cast<std::uint32_t>(data[1]) << 8 |
               static_cast<std::uint32_t>(data[2]) << 16 | static_cast<std::uint32_t>(data[3]) << 24;
    }

    inline std::uint64_t readU64(const std::uint8_t *data)
    {
        std::uint64_t value = 0;
        for (int i = 7; i >= 0; --i) { value = (value << 8) | static_cast<std::uint64_t>(data[i]); }
        return value;
    }

    inline std::int64_t readI64(const std::uint8_t *data) { return static_cast<std::int64_t>(readU64(data)); }
} // namespace vstg::toolchains::detail

#endif  // VSTG_TOOLCHAINS_SRC_DETAIL_BYTES_HPP_

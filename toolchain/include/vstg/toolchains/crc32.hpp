#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_CRC32_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_CRC32_HPP_

#include <cstddef>
#include <cstdint>

#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// Incremental CRC-32 (IEEE 802.3, reflected polynomial 0xEDB88320).
///
/// This is the CRC used by zlib and PNG: init 0xFFFFFFFF, reflected input and
/// output, final XOR 0xFFFFFFFF.  The public value()/compute() interface hides
/// the initial/final inversion, so:
///
///   Crc32::compute("", 0)            == 0x00000000
///   Crc32::compute("123456789", 9)   == 0xCBF43926
///
/// The class is usable for streaming: update() may be called any number of
/// times and value() is cheap.
    class VSTG_TOOLCHAINS_API Crc32
    {
    public:
        Crc32() noexcept = default;

        /// Feed `size` bytes.  Passing a null pointer with size == 0 is allowed.
        void update(const void *data, std::size_t size) noexcept;

        /// Feed `size` bytes from a byte buffer.
        void update(const std::uint8_t *data, std::size_t size) noexcept;

        /// Finalized CRC of all bytes fed so far.
        [[nodiscard]] std::uint32_t value() const noexcept;

        /// Reset to the initial state, as if freshly constructed.
        void reset() noexcept;

        /// One-shot CRC-32 of a memory buffer.
        [[nodiscard]] static std::uint32_t compute(const void *data, std::size_t size) noexcept;

    private:
        std::uint32_t state_ = 0xFFFFFFFFu;
    };

    /// Free-function shorthand for Crc32::compute.
    [[nodiscard]] VSTG_TOOLCHAINS_API std::uint32_t crc32(const void *data, std::size_t size) noexcept;
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_CRC32_HPP_

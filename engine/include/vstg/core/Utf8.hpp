#pragma once

// =============================================================================
// Minimal, dependency-free UTF-8 codec helpers.
//
// The engine stores every user-facing string as UTF-8 (content JSON, story
// text, screen labels, locale tables) and the five shipped locales (en,
// zh-CN, zh-TW, ja, ko) are all representable in the Basic Multilingual Plane,
// so no wchar_t / ICU / platform API is involved anywhere.
//
// Error policy
//   Malformed input never throws and never stops iteration: a decode step that
//   sees an invalid byte sequence returns U+FFFD (REPLACEMENT CHARACTER) and
//   consumes exactly one byte. That keeps `decode`/`nextCodepoint` total,
//   makes every invalid byte visible as one replacement character, and lets
//   callers iterate any byte string safely.
//
//   `isValid()` applies the full Unicode well-formedness rules: no overlong
//   encodings, no UTF-16 surrogate code points, nothing above U+10FFFF.
//
// This header is header-only on purpose: the font atlas, the text layout code
// and (later) the Designer's text widgets all include it, and the engine source
// tree must not grow a second copy of these rules.
// =============================================================================

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace vstg::core
{
    // U+FFFD REPLACEMENT CHARACTER, produced for every malformed byte sequence.
    inline constexpr std::uint32_t kReplacementCharacter = 0xFFFD;
    // Highest legal Unicode scalar value.
    inline constexpr std::uint32_t kMaxCodepoint = 0x10FFFF;

    // True when `byte` is a UTF-8 continuation byte (10xxxxxx).
    [[nodiscard]] constexpr bool isUtf8ContinuationByte(std::uint8_t byte) noexcept { return (byte & 0xC0u) == 0x80u; }

    // True when `byte` starts an ASCII (single-byte) code point.
    [[nodiscard]] constexpr bool isUtf8AsciiByte(std::uint8_t byte) noexcept { return byte < 0x80u; }

    // Result of decoding one code point.
    struct Utf8Codepoint
    {
        std::uint32_t codepoint{0}; // decoded value; U+FFFD when valid == false
        std::size_t length{0}; // bytes consumed (0 at end of input, otherwise >= 1)
        bool valid{false}; // well-formed sequence

        [[nodiscard]] bool atEnd() const noexcept { return length == 0; }
    };

    // Decodes the code point that starts at byte offset `offset`.
    //
    // * Valid input: `codepoint` is the scalar value, `length` is 1..4, `valid` is true.
    // * Malformed input: `codepoint` is U+FFFD, `length` is 1, `valid` is false (the
    //   caller can keep going; the bad byte is consumed as one replacement char).
    // * `offset >= text.size()`: `length` is 0, `atEnd()` is true. Decoding the
    //   terminating NUL is not implied: std::string_view may be a substring.
    [[nodiscard]] inline Utf8Codepoint decode(std::string_view text, std::size_t offset) noexcept
    {
        Utf8Codepoint result{};
        const std::size_t size = text.size();
        if (offset >= size)
        {
            return result; // length == 0, atEnd()
        }

        const auto first = static_cast<std::uint8_t>(text[offset]);
        if (first < 0x80u)
        {
            result.codepoint = first;
            result.length = 1;
            result.valid = true;
            return result;
        }

        // Expected continuation-byte count / minimum code point per leading byte.
        std::size_t needed = 0;
        std::uint32_t value = 0;
        std::uint32_t minimum = 0;
        if ((first & 0xE0u) == 0xC0u)
        {
            needed = 1;
            value = first & 0x1Fu;
            minimum = 0x80u;
        } else if ((first & 0xF0u) == 0xE0u)
        {
            needed = 2;
            value = first & 0x0Fu;
            minimum = 0x800u;
        } else if ((first & 0xF8u) == 0xF0u)
        {
            needed = 3;
            value = first & 0x07u;
            minimum = 0x10000u;
        } else
        {
            result.codepoint = kReplacementCharacter;
            result.length = 1;
            return result; // stray continuation byte or invalid lead byte
        }

        if (offset + needed >= size)
        {
            result.codepoint = kReplacementCharacter;
            result.length = 1;
            return result; // truncated sequence at end of input
        }
        for (std::size_t i = 1; i <= needed; ++i)
        {
            const auto continuation = static_cast<std::uint8_t>(text[offset + i]);
            if (!isUtf8ContinuationByte(continuation))
            {
                result.codepoint = kReplacementCharacter;
                result.length = 1;
                return result;
            }
            value = (value << 6u) | (continuation & 0x3Fu);
        }

        if (value < minimum || value > kMaxCodepoint || (value >= 0xD800u && value <= 0xDFFFu))
        {
            // Overlong form, surrogate half or out-of-range value.
            result.codepoint = kReplacementCharacter;
            result.length = 1;
            return result;
        }

        result.codepoint = value;
        result.length = needed + 1;
        result.valid = true;
        return result;
    }

    // Decodes one code point and advances `offset` past it.
    //
    // Returns U+FFFD and advances one byte for malformed input; at end of input it
    // returns U+FFFD without advancing (callers should test `offset < text.size()`).
    [[nodiscard]] inline std::uint32_t nextCodepoint(std::string_view text, std::size_t &offset) noexcept
    {
        const Utf8Codepoint decoded = decode(text, offset);
        offset += decoded.length;
        return decoded.codepoint;
    }

    // True when the whole byte string is well-formed UTF-8. Pure ASCII is a fast path.
    [[nodiscard]] inline bool isValid(std::string_view text) noexcept
    {
        std::size_t offset = 0;
        while (offset < text.size())
        {
            const auto byte = static_cast<std::uint8_t>(text[offset]);
            if (byte < 0x80u)
            {
                ++offset;
                continue;
            }
            const Utf8Codepoint decoded = decode(text, offset);
            if (!decoded.valid) { return false; }
            offset += decoded.length;
        }
        return true;
    }

    // Number of code points. Each malformed byte counts as one replacement char,
    // matching the decode error policy.
    [[nodiscard]] inline std::size_t codepointCount(std::string_view text) noexcept
    {
        std::size_t count = 0;
        std::size_t offset = 0;
        while (offset < text.size())
        {
            offset += decode(text, offset).length;
            ++count;
        }
        return count;
    }

    // True when `codepoint` is a Unicode scalar value (not a surrogate, <= U+10FFFF).
    [[nodiscard]] constexpr bool isScalarValue(std::uint32_t codepoint) noexcept
    {
        return codepoint <= kMaxCodepoint && !(codepoint >= 0xD800u && codepoint <= 0xDFFFu);
    }

    // Encodes `codepoint` as UTF-8 into `out` (capacity >= 4 bytes).
    // Returns the byte count written (1..4), or 0 when `codepoint` is not a valid
    // scalar value (surrogate halves and values above U+10FFFF are rejected).
    [[nodiscard]] inline std::size_t encode(std::uint32_t codepoint, char out[4]) noexcept
    {
        if (!isScalarValue(codepoint)) { return 0; }
        if (codepoint < 0x80u)
        {
            out[0] = static_cast<char>(codepoint);
            return 1;
        }
        if (codepoint < 0x800u)
        {
            out[0] = static_cast<char>(0xC0u | (codepoint >> 6u));
            out[1] = static_cast<char>(0x80u | (codepoint & 0x3Fu));
            return 2;
        }
        if (codepoint < 0x10000u)
        {
            out[0] = static_cast<char>(0xE0u | (codepoint >> 12u));
            out[1] = static_cast<char>(0x80u | ((codepoint >> 6u) & 0x3Fu));
            out[2] = static_cast<char>(0x80u | (codepoint & 0x3Fu));
            return 3;
        }
        out[0] = static_cast<char>(0xF0u | (codepoint >> 18u));
        out[1] = static_cast<char>(0x80u | ((codepoint >> 12u) & 0x3Fu));
        out[2] = static_cast<char>(0x80u | ((codepoint >> 6u) & 0x3Fu));
        out[3] = static_cast<char>(0x80u | (codepoint & 0x3Fu));
        return 4;
    }

    // Appends `codepoint` to `out`; invalid scalar values append U+FFFD so that
    // string building stays total and the result is always valid UTF-8.
    inline void append(std::string &out, std::uint32_t codepoint)
    {
        char bytes[4]{};
        std::size_t written = encode(codepoint, bytes);
        if (written == 0) { written = encode(kReplacementCharacter, bytes); }
        out.append(bytes, written);
    }

    // Convenience wrapper around encode() for a single code point.
    [[nodiscard]] inline std::string fromCodepoint(std::uint32_t codepoint)
    {
        std::string result;
        append(result, codepoint);
        return result;
    }

    // Range-based iteration over code points:
    //
    //   for (const core::Utf8Codepoint& cp : core::codepoints(text)) {
    //       ... cp.codepoint, cp.length, cp.valid ...
    //   }
    //
    // Malformed bytes yield one U+FFFD entry each. The range borrows `text`, so the
    // string_view must outlive the loop (it always does in range-for over an lvalue).
    class Utf8CodepointIterator
    {
    public:
        Utf8CodepointIterator(std::string_view text, std::size_t offset) noexcept
            : text_(text), offset_(offset) {}

        [[nodiscard]] Utf8Codepoint operator*() const noexcept { return decode(text_, offset_); }

        Utf8CodepointIterator &operator++() noexcept
        {
            const std::size_t length = decode(text_, offset_).length;
            offset_ += length > 0 ? length : 1;
            return *this;
        }

        void operator++(int) noexcept { ++(*this); }

        [[nodiscard]] bool operator==(const Utf8CodepointIterator &other) const noexcept
        {
            return offset_ == other.offset_ && text_.data() == other.text_.data() &&
                   text_.size() == other.text_.size();
        }

        [[nodiscard]] bool operator!=(const Utf8CodepointIterator &other) const noexcept { return !(*this == other); }

    private:
        std::string_view text_{};
        std::size_t offset_{0};
    };

    struct Utf8CodepointRange
    {
        std::string_view text{};

        [[nodiscard]] Utf8CodepointIterator begin() const noexcept { return {text, 0}; }
        [[nodiscard]] Utf8CodepointIterator end() const noexcept { return {text, text.size()}; }
    };

    [[nodiscard]] inline Utf8CodepointRange codepoints(std::string_view text) noexcept
    {
        return Utf8CodepointRange{text};
    }
} // namespace vstg::core

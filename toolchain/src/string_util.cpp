#include "vstg/toolchains/string_util.hpp"

#include <ctime>
#include <string>

namespace vstg::toolchains
{
    namespace
    {
        bool isAsciiDigit(char c) noexcept { return c >= '0' && c <= '9'; }

        bool isAsciiAlpha(char c) noexcept { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

        bool isAsciiWhitespace(char c) noexcept
        {
            return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
        }

        bool isContinuation(unsigned char byte) noexcept { return (byte & 0xC0u) == 0x80u; }
    } // namespace

    bool isValidUtf8(std::string_view text) noexcept
    {
        std::size_t i = 0;
        const std::size_t n = text.size();
        while (i < n)
        {
            const auto lead = static_cast<unsigned char>(text[i]);
            if (lead < 0x80u)
            {
                ++i;
                continue;
            }
            std::size_t extra = 0;
            std::uint32_t codepoint = 0;
            if ((lead & 0xE0u) == 0xC0u)
            {
                extra = 1;
                codepoint = lead & 0x1Fu;
                if (codepoint == 0)
                {
                    return false; // overlong
                }
            } else if ((lead & 0xF0u) == 0xE0u)
            {
                extra = 2;
                codepoint = lead & 0x0Fu;
            } else if ((lead & 0xF8u) == 0xF0u)
            {
                extra = 3;
                codepoint = lead & 0x07u;
            } else
            {
                return false; // continuation byte as lead, or 5/6-byte form
            }
            if (i + extra >= n)
            {
                return false; // truncated sequence
            }
            for (std::size_t k = 1; k <= extra; ++k)
            {
                const auto next = static_cast<unsigned char>(text[i + k]);
                if (!isContinuation(next)) { return false; }
                codepoint = (codepoint << 6) | (next & 0x3Fu);
            }
            // Reject overlong encodings, UTF-16 surrogates and out-of-range values.
            if (extra == 2 && codepoint < 0x800u) { return false; }
            if (extra == 3 && codepoint < 0x10000u) { return false; }
            if (codepoint >= 0xD800u && codepoint <= 0xDFFFu) { return false; }
            if (codepoint > 0x10FFFFu) { return false; }
            i += extra + 1;
        }
        return true;
    }

    std::string toLowerAscii(std::string_view text)
    {
        std::string out(text);
        for (char &c: out) { if (c >= 'A' && c <= 'Z') { c = static_cast<char>(c - 'A' + 'a'); } }
        return out;
    }

    std::string trimAscii(std::string_view text)
    {
        std::size_t begin = 0;
        std::size_t end = text.size();
        while (begin < end && isAsciiWhitespace(text[begin])) { ++begin; }
        while (end > begin && isAsciiWhitespace(text[end - 1])) { --end; }
        return std::string(text.substr(begin, end - begin));
    }

    bool startsWith(std::string_view text, std::string_view prefix) noexcept
    {
        return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
    }

    bool endsWith(std::string_view text, std::string_view suffix) noexcept
    {
        return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    std::string slugify(std::string_view text, char separator)
    {
        std::string out;
        out.reserve(text.size());
        bool pendingSeparator = false;
        for (char c: text)
        {
            if (isAsciiAlpha(c) || isAsciiDigit(c))
            {
                if (pendingSeparator && !out.empty() && out.back() != separator) { out.push_back(separator); }
                pendingSeparator = false;
                out.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
            } else { pendingSeparator = true; }
        }
        return out;
    }

    std::string sanitizeIdentifier(std::string_view text)
    {
        std::string out;
        out.reserve(text.size() + 1);
        for (char c: text)
        {
            if (isAsciiAlpha(c) || isAsciiDigit(c) || c == '_') { out.push_back(c); } else { out.push_back('_'); }
        }
        if (out.empty()) { out = "spv"; }
        if (isAsciiDigit(out.front())) { out.insert(out.begin(), '_'); }
        return out;
    }

    std::string hex32(std::uint32_t value)
    {
        static const char *digits = "0123456789abcdef";
        std::string out(8, '0');
        for (int i = 7; i >= 0; --i)
        {
            out[static_cast<std::size_t>(i)] = digits[value & 0xFu];
            value >>= 4;
        }
        return out;
    }

    std::string hex64(std::uint64_t value)
    {
        static const char *digits = "0123456789abcdef";
        std::string out(16, '0');
        for (int i = 15; i >= 0; --i)
        {
            out[static_cast<std::size_t>(i)] = digits[value & 0xFu];
            value >>= 4;
        }
        return out;
    }

    std::string formatUtcTimestamp(std::int64_t unixSeconds)
    {
        const std::time_t seconds = static_cast<std::time_t>(unixSeconds);
        std::tm tm{};
#if defined(_WIN32)
        if (gmtime_s(&tm, &seconds) != 0) { return {}; }
#else
        if (gmtime_r(&seconds, &tm) == nullptr) { return {}; }
#endif
        char buffer[32] = {};
        if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &tm) == 0) { return {}; }
        return std::string(buffer);
    }
} // namespace vstg::toolchains

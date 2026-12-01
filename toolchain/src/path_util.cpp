#include "vstg/toolchains/path_util.hpp"

#include <algorithm>
#include <cctype>
#include <system_error>

#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/string_util.hpp"

namespace vstg::toolchains
{
    namespace
    {
        bool isForbiddenNameChar(unsigned char c) noexcept
        {
            switch (c)
            {
                case '<':
                case '>':
                case ':':
                case '"':
                case '|':
                case '?':
                case '*':
                case '\\':
                    return true;
                default:
                    return false;
            }
        }

        bool isControl(unsigned char c) noexcept { return c < 0x20u || c == 0x7Fu; }

        bool isReservedWindowsName(std::string_view segment) noexcept
        {
            const std::size_t dot = segment.find('.');
            std::string stem(segment.substr(0, dot));
            for (char &c: stem) { if (c >= 'a' && c <= 'z') { c = static_cast<char>(c - 'a' + 'A'); } }
            if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL") { return true; }
            if (stem.size() == 4 && (stem.compare(0, 3, "COM") == 0 || stem.compare(0, 3, "LPT") == 0) &&
                stem[3] >= '1' && stem[3] <= '9') { return true; }
            return false;
        }

        bool matchStarStarSlash(std::string_view pattern, std::size_t patternIndex, std::string_view text,
                                std::size_t textIndex) noexcept;

        bool matchGlob(std::string_view pattern, std::size_t patternIndex, std::string_view text,
                       std::size_t textIndex) noexcept
        {
            while (patternIndex < pattern.size())
            {
                const char pc = pattern[patternIndex];
                if (pc == '*')
                {
                    // "**/" matches zero or more leading path segments.
                    if (patternIndex + 2 < pattern.size() && pattern[patternIndex + 1] == '*' &&
                        pattern[patternIndex + 2] == '/')
                    {
                        return matchStarStarSlash(pattern, patternIndex, text, textIndex);
                    }
                    const bool doubleStar = patternIndex + 1 < pattern.size() && pattern[patternIndex + 1] == '*';
                    patternIndex += doubleStar ? 2 : 1;
                    while (patternIndex < pattern.size() && pattern[patternIndex] == '*')
                    {
                        ++patternIndex; // collapse "***"
                    }
                    if (patternIndex == pattern.size())
                    {
                        return doubleStar || text.find('/', textIndex) == std::string_view::npos;
                    }
                    for (std::size_t candidate = textIndex;; ++candidate)
                    {
                        if (matchGlob(pattern, patternIndex, text, candidate)) { return true; }
                        if (candidate >= text.size()) { return false; }
                        if (!doubleStar && text[candidate] == '/') { return false; }
                    }
                }
                if (pc == '?')
                {
                    if (textIndex >= text.size() || text[textIndex] == '/') { return false; }
                    ++patternIndex;
                    ++textIndex;
                    continue;
                }
                if (textIndex >= text.size() || text[textIndex] != pc) { return false; }
                ++patternIndex;
                ++textIndex;
            }
            return textIndex == text.size();
        }

        bool matchStarStarSlash(std::string_view pattern, std::size_t patternIndex, std::string_view text,
                                std::size_t textIndex) noexcept
        {
            // pattern[patternIndex..] starts with "**/".  Try consuming zero segments
            // first, then every '/' boundary.
            const std::size_t afterGlobstar = patternIndex + 3;
            if (matchGlob(pattern, afterGlobstar, text, textIndex)) { return true; }
            for (std::size_t candidate = textIndex; candidate < text.size(); ++candidate)
            {
                if (text[candidate] == '/' && matchGlob(pattern, afterGlobstar, text, candidate + 1)) { return true; }
            }
            return false;
        }

        std::string basenameOf(std::string_view path)
        {
            const std::size_t slash = path.rfind('/');
            return std::string(slash == std::string_view::npos ? path : path.substr(slash + 1));
        }

        std::string normalizeExcludePattern(std::string_view raw)
        {
            std::string pattern = trimAscii(raw);
            std::replace(pattern.begin(), pattern.end(), '\\', '/');
            while (startsWith(pattern, "./")) { pattern.erase(0, 2); }
            while (!pattern.empty() && pattern.front() == '/') { pattern.erase(pattern.begin()); }
            if (!pattern.empty() && pattern.back() == '/')
            {
                pattern.pop_back();
                if (!pattern.empty()) { pattern += "/**"; }
            }
            return pattern;
        }
    } // namespace

    std::string toGenericString(const std::filesystem::path &path)
    {
        std::string text = path.string();
        std::replace(text.begin(), text.end(), '\\', '/');
        return text;
    }

    std::string validateSafeRelativePath(std::string_view relativePath)
    {
        if (relativePath.empty()) { return "path is empty"; }
        if (relativePath.size() > 4095) { return "path is longer than 4095 bytes"; }
        if (relativePath.front() == '/') { return "path is absolute"; }
        if (relativePath.back() == '/') { return "path ends with a separator"; }
        std::size_t segmentStart = 0;
        while (segmentStart <= relativePath.size())
        {
            std::size_t segmentEnd = relativePath.find('/', segmentStart);
            if (segmentEnd == std::string_view::npos) { segmentEnd = relativePath.size(); }
            const std::string_view segment = relativePath.substr(segmentStart, segmentEnd - segmentStart);
            if (segment.empty()) { return "path contains an empty segment"; }
            if (segment == "." || segment == "..") { return "path contains a '.' or '..' segment"; }
            if (segment.size() > 255) { return "path segment is longer than 255 bytes"; }
            if (isReservedWindowsName(segment)) { return "path segment uses a reserved Windows device name"; }
            for (const char rawChar: segment)
            {
                const auto c = static_cast<unsigned char>(rawChar);
                if (c == 0) { return "path contains a NUL byte"; }
                if (isControl(c)) { return "path contains a control character"; }
                if (isForbiddenNameChar(c))
                {
                    return std::string("path contains a character that is not portable: '") +
                           static_cast<char>(c) + "'";
                }
            }
            if (segment.back() == ' ' || segment.back() == '.') { return "path segment ends with a space or dot"; }
            if (segmentEnd == relativePath.size()) { break; }
            segmentStart = segmentEnd + 1;
        }
        return {};
    }

    bool isSafeRelativePath(std::string_view relativePath) noexcept
    {
        return validateSafeRelativePath(relativePath).empty();
    }

    std::filesystem::path safeJoin(const std::filesystem::path &root, std::string_view relativePath)
    {
        const std::string reason = validateSafeRelativePath(relativePath);
        if (!reason.empty())
        {
            fail(ErrorKind::Format, "unsafe content path \"" + std::string(relativePath) + "\": " + reason);
        }
        return root / std::filesystem::path(std::string(relativePath));
    }

    bool globMatch(std::string_view pattern, std::string_view text) noexcept { return matchGlob(pattern, 0, text, 0); }

    std::vector<std::string> normalizeExcludePatterns(const std::vector<std::string> &patterns)
    {
        std::vector<std::string> normalized;
        normalized.reserve(patterns.size());
        for (const std::string &pattern: patterns)
        {
            std::string value = normalizeExcludePattern(pattern);
            if (!value.empty()) { normalized.push_back(std::move(value)); }
        }
        return normalized;
    }

    bool isExcluded(std::string_view relativePath, const std::vector<std::string> &normalizedPatterns)
    {
        for (const std::string &pattern: normalizedPatterns)
        {
            if (globMatch(pattern, relativePath)) { return true; }
            if (pattern.find('/') == std::string::npos && globMatch(pattern, basenameOf(relativePath))) { return true; }
        }
        return false;
    }

    std::vector<std::string> collectRegularFiles(const std::filesystem::path &root)
    {
        std::error_code statusError;
        if (!std::filesystem::is_directory(root, statusError))
        {
            fail(ErrorKind::Io, "content directory does not exist or is not a directory: " + toGenericString(root) +
                                (statusError ? " (" + statusError.message() + ")" : ""));
        }
        std::vector<std::string> files;
        auto iterator = std::filesystem::recursive_directory_iterator(
            root, std::filesystem::directory_options::skip_permission_denied, statusError);
        if (statusError)
        {
            fail(ErrorKind::Io,
                 "cannot read content directory " + toGenericString(root) + ": " + statusError.message());
        }
        const std::filesystem::recursive_directory_iterator end;
        for (; iterator != end; iterator.increment(statusError))
        {
            if (statusError)
            {
                fail(ErrorKind::Io, "cannot traverse content directory " + toGenericString(root) + ": " +
                                    statusError.message());
            }
            std::error_code entryError;
            const std::filesystem::file_status symlinkStatus = iterator->symlink_status(entryError);
            if (entryError)
            {
                fail(ErrorKind::Io, "cannot stat " + toGenericString(iterator->path()) + ": " + entryError.message());
            }
            if (std::filesystem::is_symlink(symlinkStatus))
            {
                continue; // Symlinks are never packed.
            }
            if (!std::filesystem::is_regular_file(iterator->status(entryError))) { continue; }
            const std::filesystem::path relative = iterator->path().lexically_relative(root);
            files.push_back(toGenericString(relative));
        }
        std::sort(files.begin(), files.end());
        return files;
    }
} // namespace vstg::toolchains

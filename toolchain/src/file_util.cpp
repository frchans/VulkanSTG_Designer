#include "vstg/toolchains/file_util.hpp"

#include <atomic>
#include <limits>
#include <fstream>
#include <system_error>

#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/path_util.hpp"

#if defined(_WIN32)
#include <process.h>
#else
#include <unistd.h>
#endif

namespace vstg::toolchains
{
    namespace
    {
        std::uint64_t currentProcessId() noexcept
        {
#if defined(_WIN32)
            return static_cast<std::uint64_t>(_getpid());
#else
            return static_cast<std::uint64_t>(getpid());
#endif
        }

        std::filesystem::path makeTemporaryPath(const std::filesystem::path &destination)
        {
            static std::atomic<std::uint64_t> counter{0};
            const std::uint64_t serial = counter.fetch_add(1, std::memory_order_relaxed);
            std::string name = destination.filename().string();
            name += ".vstg-tmp-";
            name += std::to_string(currentProcessId());
            name += "-";
            name += std::to_string(serial);
            return destination.parent_path() / name;
        }

        void removeIfExists(const std::filesystem::path &path) noexcept
        {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } // namespace

    std::vector<std::uint8_t> readFileBytes(const std::filesystem::path &path)
    {
        std::error_code sizeError;
        const std::uintmax_t size = std::filesystem::file_size(path, sizeError);
        if (sizeError) { fail(ErrorKind::Io, "cannot read \"" + toGenericString(path) + "\": " + sizeError.message()); }
        if (size > static_cast<std::uintmax_t>(std::numeric_limits<std::size_t>::max()))
        {
            fail(ErrorKind::Io, "file is too large to read: " + toGenericString(path));
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) { fail(ErrorKind::Io, "cannot open file for reading: " + toGenericString(path)); }
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        if (!bytes.empty())
        {
            stream.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            if (stream.gcount() != static_cast<std::streamsize>(bytes.size()))
            {
                fail(ErrorKind::Io, "short read from file: " + toGenericString(path));
            }
        }
        if (stream.bad()) { fail(ErrorKind::Io, "error while reading file: " + toGenericString(path)); }
        return bytes;
    }

    std::string readTextFile(const std::filesystem::path &path)
    {
        const std::vector<std::uint8_t> bytes = readFileBytes(path);
        return std::string(bytes.begin(), bytes.end());
    }

    void writeFileBytes(const std::filesystem::path &path, const void *data, std::size_t size)
    {
        if (path.empty()) { fail(ErrorKind::Io, "cannot write to an empty path"); }
        const std::filesystem::path parent = path.parent_path();
        if (!parent.empty())
        {
            std::error_code directoryError;
            std::filesystem::create_directories(parent, directoryError);
            if (directoryError)
            {
                fail(ErrorKind::Io, "cannot create directory \"" + toGenericString(parent) + "\": " +
                                    directoryError.message());
            }
        }
        const std::filesystem::path temporary = makeTemporaryPath(path);
        {
            std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
            if (!stream)
            {
                fail(ErrorKind::Io, "cannot open temporary file for writing: " + toGenericString(temporary));
            }
            if (size > 0) { stream.write(static_cast<const char *>(data), static_cast<std::streamsize>(size)); }
            stream.flush();
            if (!stream)
            {
                removeIfExists(temporary);
                fail(ErrorKind::Io, "cannot write file: " + toGenericString(path));
            }
        }
        std::error_code renameError;
        std::filesystem::rename(temporary, path, renameError);
        if (renameError)
        {
            // Windows does not replace an existing destination with rename().
            removeIfExists(path);
            renameError.clear();
            std::filesystem::rename(temporary, path, renameError);
            if (renameError)
            {
                removeIfExists(temporary);
                fail(ErrorKind::Io, "cannot replace file \"" + toGenericString(path) + "\": " + renameError.message());
            }
        }
    }

    void writeFileBytes(const std::filesystem::path &path, const std::vector<std::uint8_t> &bytes)
    {
        writeFileBytes(path, bytes.data(), bytes.size());
    }

    void writeTextFile(const std::filesystem::path &path, std::string_view text)
    {
        writeFileBytes(path, text.data(), text.size());
    }
} // namespace vstg::toolchains

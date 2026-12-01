#include "vstg/toolchains/error.hpp"

namespace vstg::toolchains
{
    Error::Error(ErrorKind kind, const std::string &message) : std::runtime_error(message), kind_(kind) {}

    Error::~Error() = default;

    Error::Error(const Error &other) : std::runtime_error(other), kind_(other.kind_) {}

    Error &Error::operator=(const Error &other)
    {
        if (this != &other)
        {
            std::runtime_error::operator=(other);
            kind_ = other.kind_;
        }
        return *this;
    }

    const char *errorKindName(ErrorKind kind) noexcept
    {
        switch (kind)
        {
            case ErrorKind::Io:
                return "io";
            case ErrorKind::Format:
                return "format";
            case ErrorKind::Validation:
                return "validation";
            case ErrorKind::ExternalTool:
                return "external-tool";
            case ErrorKind::Process:
                return "process";
            case ErrorKind::Usage:
                return "usage";
            case ErrorKind::Internal:
                return "internal";
        }
        return "unknown";
    }

    int exitCodeFor(ErrorKind kind) noexcept
    {
        switch (kind)
        {
            // 0 success; 1 artifact/content failed checks; 2 usage; 3 I/O;
            // 4 external tool missing; 5 external tool failed; 1 internal.
            case ErrorKind::Io:
                return 3;
            case ErrorKind::Format:
            case ErrorKind::Validation:
            case ErrorKind::Internal:
                return 1;
            case ErrorKind::Usage:
                return 2;
            case ErrorKind::ExternalTool:
                return 4;
            case ErrorKind::Process:
                return 5;
        }
        return 1;
    }

    void fail(ErrorKind kind, const std::string &message) { throw Error(kind, message); }
} // namespace vstg::toolchains

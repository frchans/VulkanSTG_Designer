#pragma once

#include <cstdarg>
#include <cstdio>
#include <string>
#include <string_view>

namespace vstg
{
    enum class LogLevel { Trace, Info, Warning, Error };

    void setLogLevel(LogLevel level);

    LogLevel logLevel();

    void logMessage(LogLevel level, std::string_view message);

    namespace detail
    {
        inline void logf(LogLevel level, const char *fmt, ...)
        {
            char buffer[1024]{};
            va_list args;
            va_start(args, fmt);
            std::vsnprintf(buffer, sizeof(buffer), fmt, args);
            va_end(args);
            logMessage(level, buffer);
        }
    } // namespace detail

#define VSTG_LOG_INFO(...)  ::vstg::detail::logf(::vstg::LogLevel::Info, __VA_ARGS__)
#define VSTG_LOG_WARN(...)  ::vstg::detail::logf(::vstg::LogLevel::Warning, __VA_ARGS__)
#define VSTG_LOG_ERROR(...) ::vstg::detail::logf(::vstg::LogLevel::Error, __VA_ARGS__)
} // namespace vstg

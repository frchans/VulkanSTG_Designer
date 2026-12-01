#include "vstg/core/Log.hpp"

#include <atomic>

namespace vstg
{
    namespace
    {
        std::atomic<LogLevel> g_level{LogLevel::Info};

        const char *levelName(LogLevel level) noexcept
        {
            switch (level)
            {
                case LogLevel::Trace: return "trace";
                case LogLevel::Info: return "info";
                case LogLevel::Warning: return "warn";
                case LogLevel::Error: return "error";
            }
            return "info";
        }
    } // namespace

    void setLogLevel(LogLevel level) { g_level.store(level, std::memory_order_relaxed); }

    LogLevel logLevel() { return g_level.load(std::memory_order_relaxed); }

    void logMessage(LogLevel level, std::string_view message)
    {
        if (static_cast<int>(level) < static_cast<int>(logLevel())) { return; }
        std::fprintf(stderr, "[vstg][%s] %.*s\n", levelName(level),
                     static_cast<int>(message.size()), message.data());
        std::fflush(stderr);
    }
} // namespace vstg

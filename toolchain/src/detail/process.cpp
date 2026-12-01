#include "detail/process.hpp"

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <system_error>

#include "vstg/toolchains/error.hpp"

#if defined(_WIN32)
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace vstg::toolchains::detail
{
    namespace
    {
        std::uint64_t processId() noexcept
        {
#if defined(_WIN32)
            return static_cast<std::uint64_t>(GetCurrentProcessId());
#else
            return static_cast<std::uint64_t>(getpid());
#endif
        }

        std::filesystem::path makeLogPath()
        {
            static std::atomic<std::uint64_t> counter{0};
            std::error_code error;
            std::filesystem::path directory = std::filesystem::temp_directory_path(error);
            if (error) { directory = std::filesystem::current_path(error); }
            const std::string name = "vstg-process-" + std::to_string(processId()) + "-" +
                                     std::to_string(counter.fetch_add(1, std::memory_order_relaxed)) + ".log";
            return directory / name;
        }

        std::string readLogFile(const std::filesystem::path &path)
        {
            std::ifstream stream(path, std::ios::binary);
            if (!stream) { return {}; }
            std::ostringstream contents;
            contents << stream.rdbuf();
            return contents.str();
        }

        struct LogFileGuard
        {
            std::filesystem::path path;

            ~LogFileGuard()
            {
                if (!path.empty())
                {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
        };

#if defined(_WIN32)
        // Quote one argument following the MSVCRT command-line parsing rules so paths
        // with spaces, tabs, quotes and trailing backslashes survive CreateProcess.
        std::string quoteWindowsArgument(const std::string &argument)
        {
            if (argument.empty()) { return "\"\""; }
            if (argument.find_first_of(" \t\n\v\"") == std::string::npos) { return argument; }
            std::string quoted = "\"";
            for (auto iterator = argument.begin();; ++iterator)
            {
                unsigned backslashes = 0;
                while (iterator != argument.end() && *iterator == '\\')
                {
                    ++iterator;
                    ++backslashes;
                }
                if (iterator == argument.end())
                {
                    quoted.append(static_cast<std::size_t>(backslashes) * 2, '\\');
                    break;
                }
                if (*iterator == '"')
                {
                    quoted.append(static_cast<std::size_t>(backslashes) * 2 + 1, '\\');
                    quoted.push_back('"');
                } else
                {
                    quoted.append(static_cast<std::size_t>(backslashes), '\\');
                    quoted.push_back(*iterator);
                }
            }
            quoted.push_back('"');
            return quoted;
        }
#endif
    } // namespace

    ProcessResult runProcess(const std::filesystem::path &executable, const std::vector<std::string> &arguments)
    {
        if (executable.empty()) { fail(ErrorKind::Process, "cannot run an empty executable path"); }
        const std::string logPath = makeLogPath().string();
        LogFileGuard guard{std::filesystem::path(logPath)};

#if defined(_WIN32)

        SECURITY_ATTRIBUTES attributes{};
        attributes.nLength = sizeof(attributes);
        attributes.bInheritHandle = TRUE;
        HANDLE outputHandle = CreateFileA(logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                          &attributes,
                                          CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (outputHandle == INVALID_HANDLE_VALUE)
        {
            fail(ErrorKind::Process, "cannot create process log file: " + logPath);
        }

        std::string commandLine = quoteWindowsArgument(executable.string());
        for (const std::string &argument: arguments)
        {
            commandLine.push_back(' ');
            commandLine += quoteWindowsArgument(argument);
        }
        std::vector<char> mutableCommandLine(commandLine.begin(), commandLine.end());
        mutableCommandLine.push_back('\0');

        STARTUPINFOA startup{};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdOutput = outputHandle;
        startup.hStdError = outputHandle;
        startup.hStdInput = nullptr;

        PROCESS_INFORMATION process{};
        const BOOL created =
                CreateProcessA(executable.string().c_str(), mutableCommandLine.data(), nullptr, nullptr, TRUE,
                               CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);
        if (!created)
        {
            const DWORD lastError = GetLastError();
            CloseHandle(outputHandle);
            fail(ErrorKind::Process, "cannot start \"" + executable.string() + "\" (Windows error " +
                                     std::to_string(static_cast<unsigned long>(lastError)) + ")");
        }
        CloseHandle(outputHandle);
        const DWORD waitResult = WaitForSingleObject(process.hProcess, INFINITE);
        DWORD exitCode = static_cast<DWORD>(-1);
        GetExitCodeProcess(process.hProcess, &exitCode);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);

        ProcessResult result;
        result.exitCode = waitResult == WAIT_OBJECT_0 ? static_cast<int>(exitCode) : -1;
        result.output = readLogFile(guard.path);
        return result;

#else

        const std::string executableString = executable.string();
        std::vector<std::string> storage;
        storage.reserve(arguments.size() + 1);
        storage.push_back(executableString);
        for (const std::string &argument: arguments) { storage.push_back(argument); }
        std::vector<char *> argv;
        argv.reserve(storage.size() + 1);
        for (std::string &argument: storage) { argv.push_back(argument.data()); }
        argv.push_back(nullptr);

        const pid_t child = fork();
        if (child < 0)
        {
            fail(ErrorKind::Process, "cannot fork to run \"" + executableString + "\": " + std::strerror(errno));
        }
        if (child == 0)
        {
            const int descriptor = ::open(logPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
            if (descriptor < 0) { _exit(127); }
            ::dup2(descriptor, STDOUT_FILENO);
            ::dup2(descriptor, STDERR_FILENO);
            if (descriptor > STDERR_FILENO) { ::close(descriptor); }
            ::execvp(executableString.c_str(), argv.data());
            _exit(127);
        }

        int status = 0;
        while (waitpid(child, &status, 0) < 0)
        {
            if (errno != EINTR)
            {
                fail(ErrorKind::Process, "waitpid failed for \"" + executableString + "\": " + std::strerror(errno));
            }
        }
        ProcessResult result;
        if (WIFEXITED(status)) { result.exitCode = WEXITSTATUS(status); } else if (WIFSIGNALED(status))
        {
            result.exitCode = 128 + WTERMSIG(status);
        } else { result.exitCode = -1; }
        result.output = readLogFile(guard.path);
        return result;

#endif
    }

    std::string describeCommand(const std::filesystem::path &executable, const std::vector<std::string> &arguments)
    {
        std::string description = executable.string();
        for (const std::string &argument: arguments)
        {
            description.push_back(' ');
            if (argument.find_first_of(" \t\"") != std::string::npos)
            {
                description.push_back('"');
                description += argument;
                description.push_back('"');
            } else { description += argument; }
        }
        return description;
    }
} // namespace vstg::toolchains::detail

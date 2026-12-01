#ifndef VSTG_TOOLCHAINS_SRC_DETAIL_PROCESS_HPP_
#define VSTG_TOOLCHAINS_SRC_DETAIL_PROCESS_HPP_

// Internal minimal subprocess runner.  Not installed.
//
// Runs an executable with an explicit argument vector (no shell), capturing
// combined stdout+stderr.  On POSIX this uses fork/exec (arguments are passed
// verbatim, no quoting needed).  On Windows it uses CreateProcess with
// correct MSVCRT command-line quoting so paths/arguments with spaces work.

#include <filesystem>
#include <string>
#include <vector>

namespace vstg::toolchains::detail
{
    struct ProcessResult
    {
        int exitCode = -1;
        std::string output; // combined stdout and stderr
    };

    /// Run `executable` with `arguments` and wait for it to exit.
/// Throws ErrorKind::Process when the process cannot be started.
    ProcessResult runProcess(const std::filesystem::path &executable, const std::vector<std::string> &arguments);

    /// Render a command line for diagnostics (best effort quoting).
    std::string describeCommand(const std::filesystem::path &executable, const std::vector<std::string> &arguments);
} // namespace vstg::toolchains::detail

#endif  // VSTG_TOOLCHAINS_SRC_DETAIL_PROCESS_HPP_

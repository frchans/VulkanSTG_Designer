#include "vstg/toolchains/diagnostics.hpp"

#include <utility>

#include <nlohmann/json.hpp>

namespace vstg::toolchains
{
    const char *severityName(Severity severity) noexcept
    {
        switch (severity)
        {
            case Severity::Info:
                return "info";
            case Severity::Warning:
                return "warning";
            case Severity::Error:
                return "error";
        }
        return "unknown";
    }

    void DiagnosticReport::add(Severity severity,
                               std::string code,
                               std::string file,
                               std::string pointer,
                               std::string message)
    {
        Diagnostic diagnostic;
        diagnostic.severity = severity;
        diagnostic.code = std::move(code);
        diagnostic.file = std::move(file);
        diagnostic.pointer = std::move(pointer);
        diagnostic.message = std::move(message);
        diagnostics_.push_back(std::move(diagnostic));
    }

    void DiagnosticReport::merge(const DiagnosticReport &other) { merge(other, std::string()); }

    void DiagnosticReport::merge(const DiagnosticReport &other, const std::string &filePrefix)
    {
        diagnostics_.reserve(diagnostics_.size() + other.diagnostics_.size());
        for (const Diagnostic &diagnostic: other.diagnostics_)
        {
            Diagnostic copy = diagnostic;
            if (!filePrefix.empty()) { copy.file = filePrefix + "/" + diagnostic.file; }
            diagnostics_.push_back(std::move(copy));
        }
    }

    std::size_t DiagnosticReport::errorCount() const noexcept
    {
        std::size_t count = 0;
        for (const Diagnostic &diagnostic: diagnostics_) { if (diagnostic.severity == Severity::Error) { ++count; } }
        return count;
    }

    std::size_t DiagnosticReport::warningCount() const noexcept
    {
        std::size_t count = 0;
        for (const Diagnostic &diagnostic: diagnostics_) { if (diagnostic.severity == Severity::Warning) { ++count; } }
        return count;
    }

    std::size_t DiagnosticReport::infoCount() const noexcept
    {
        std::size_t count = 0;
        for (const Diagnostic &diagnostic: diagnostics_) { if (diagnostic.severity == Severity::Info) { ++count; } }
        return count;
    }

    bool DiagnosticReport::ok(bool strictWarnings) const noexcept
    {
        for (const Diagnostic &diagnostic: diagnostics_)
        {
            if (diagnostic.severity == Severity::Error) { return false; }
            if (strictWarnings && diagnostic.severity == Severity::Warning) { return false; }
        }
        return true;
    }

    std::string DiagnosticReport::toJson() const
    {
        nlohmann::ordered_json root;
        root["ok"] = ok(false);
        root["errorCount"] = errorCount();
        root["warningCount"] = warningCount();
        root["infoCount"] = infoCount();
        nlohmann::ordered_json diagnostics = nlohmann::ordered_json::array();
        for (const Diagnostic &diagnostic: diagnostics_)
        {
            nlohmann::ordered_json item;
            item["severity"] = severityName(diagnostic.severity);
            item["code"] = diagnostic.code;
            item["file"] = diagnostic.file;
            item["pointer"] = diagnostic.pointer;
            item["message"] = diagnostic.message;
            diagnostics.push_back(std::move(item));
        }
        root["diagnostics"] = std::move(diagnostics);
        return root.dump(2) + "\n";
    }

    std::string DiagnosticReport::toText() const
    {
        std::string out;
        for (const Diagnostic &diagnostic: diagnostics_)
        {
            out += severityName(diagnostic.severity);
            out += " [";
            out += diagnostic.code;
            out += "] ";
            if (!diagnostic.file.empty()) { out += diagnostic.file; }
            if (!diagnostic.pointer.empty())
            {
                out += "#";
                out += diagnostic.pointer;
            }
            if (!diagnostic.file.empty() || !diagnostic.pointer.empty()) { out += ": "; }
            out += diagnostic.message;
            out += '\n';
        }
        return out;
    }
} // namespace vstg::toolchains

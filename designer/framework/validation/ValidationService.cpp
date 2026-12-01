#include "framework/validation/ValidationService.hpp"

#include <QFileInfo>

#include <exception>

#include "framework/project/Project.hpp"

#include "vstg/toolchains/content_validator.hpp"
#include "vstg/toolchains/diagnostics.hpp"

namespace vstg::designer
{
    namespace
    {
        ValidationResult convert(const vstg::toolchains::ValidationReport &report)
        {
            ValidationResult result;
            result.valid = report.valid();
            result.strict = report.strict;
            result.filesChecked = static_cast<int>(report.filesChecked);
            result.errorCount = static_cast<int>(report.errorCount());
            result.warningCount = static_cast<int>(report.warningCount());
            for (const vstg::toolchains::Diagnostic &diagnostic: report.diagnostics.diagnostics())
            {
                ValidationIssue issue;
                switch (diagnostic.severity)
                {
                    case vstg::toolchains::Severity::Error: issue.severity = 2;
                        break;
                    case vstg::toolchains::Severity::Warning: issue.severity = 1;
                        break;
                    case vstg::toolchains::Severity::Info: issue.severity = 0;
                        break;
                }
                issue.code = QString::fromStdString(diagnostic.code);
                issue.file = QString::fromStdString(diagnostic.file);
                issue.pointer = QString::fromStdString(diagnostic.pointer);
                issue.message = QString::fromStdString(diagnostic.message);
                result.issues.append(issue);
            }
            result.text = QString::fromStdString(report.toText());
            return result;
        }

        ValidationResult failureResult(const QString &message)
        {
            ValidationResult result;
            result.valid = false;
            result.errorCount = 1;
            ValidationIssue issue;
            issue.severity = 2;
            issue.code = QStringLiteral("validate.io");
            issue.message = message;
            result.issues.append(issue);
            result.text = message;
            return result;
        }
    } // namespace

    ValidationService::ValidationService(QObject *parent) : QObject(parent) {}

    ValidationResult ValidationService::validateProject(Project *project)
    {
        if (project == nullptr || !project->isOpen()) { return failureResult(tr("No project is open.")); }
        try
        {
            vstg::toolchains::ContentValidationOptions options;
            options.strictWarnings = false;
            options.checkTextureReferences = true;
            options.checkOrphanFiles = false;
            const vstg::toolchains::ContentValidator validator(options);
            ValidationResult result =
                    convert(validator.validate(std::filesystem::path(project->contentRootPath().toStdString())));
            lastResultText_ = result.text;
            emit validationFinished(result);
            return result;
        } catch (const std::exception &error)
        {
            ValidationResult result = failureResult(QString::fromUtf8(error.what()));
            emit validationFinished(result);
            return result;
        } catch (...)
        {
            ValidationResult result = failureResult(tr("Content validation failed with an unknown error."));
            emit validationFinished(result);
            return result;
        }
    }

    ValidationResult ValidationService::validateFile(const QString &filePath)
    {
        if (!QFileInfo::exists(filePath)) { return failureResult(tr("File does not exist: %1").arg(filePath)); }
        try
        {
            const vstg::toolchains::ContentValidator validator;
            ValidationResult result =
                    convert(validator.validate(std::filesystem::path(filePath.toStdString())));
            emit validationFinished(result);
            return result;
        } catch (const std::exception &error)
        {
            ValidationResult result = failureResult(QString::fromUtf8(error.what()));
            emit validationFinished(result);
            return result;
        } catch (...)
        {
            ValidationResult result = failureResult(tr("Content validation failed with an unknown error."));
            emit validationFinished(result);
            return result;
        }
    }
} // namespace vstg::designer

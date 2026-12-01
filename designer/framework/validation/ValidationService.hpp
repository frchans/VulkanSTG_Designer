#pragma once

// =============================================================================
// ValidationService — wraps the embedded toolchain ContentValidator for the UI.
//
// Validates the whole project content root (schema, ranges, enums, duplicate ids,
// cross-file references) and exposes a flat issue list for the Validation panel.
// =============================================================================

#include <QList>
#include <QObject>
#include <QString>

namespace vstg::designer
{
    class Project;

    struct ValidationIssue
    {
        int severity{0}; // 0 info, 1 warning, 2 error
        QString code;
        QString file;
        QString pointer;
        QString message;
    };

    struct ValidationResult
    {
        bool valid{true};
        bool strict{false};
        int filesChecked{0};
        int errorCount{0};
        int warningCount{0};
        QList<ValidationIssue> issues;
        QString text;
    };

    class ValidationService : public QObject
    {
        Q_OBJECT

    public:
        explicit ValidationService(QObject *parent = nullptr);

        ValidationResult validateProject(Project *project);

        ValidationResult validateFile(const QString &filePath);

        signals:


        void validationFinished(const ValidationResult &result);

    private:
        QString lastResultText_;
    };
} // namespace vstg::designer

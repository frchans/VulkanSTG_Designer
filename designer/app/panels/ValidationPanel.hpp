#pragma once

// =============================================================================
// ValidationPanel — content validation report dock.
// =============================================================================

#include <QWidget>

#include "framework/validation/ValidationService.hpp"

class QLabel;
class QTableWidget;

namespace vstg::designer
{
    class LanguageManager;
    class Project;

    class ValidationPanel : public QWidget
    {
        Q_OBJECT

    public:
        explicit ValidationPanel(LanguageManager *i18n, QWidget *parent = nullptr);

        void setProject(Project *project);

        void showResult(const ValidationResult &result);

        void clear();

        void retranslate();

        signals:


        void validateRequested();

    private:
        LanguageManager *i18n_{nullptr};
        Project *project_{nullptr};
        QLabel *summary_{nullptr};
        QTableWidget *table_{nullptr};
    };
} // namespace vstg::designer

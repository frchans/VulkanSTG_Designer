#pragma once

// =============================================================================
// LogPanel — build output / runtime log dock.
// =============================================================================

#include <QWidget>

class QPlainTextEdit;

namespace vstg::designer
{
    class LanguageManager;

    class LogPanel : public QWidget
    {
        Q_OBJECT

    public:
        explicit LogPanel(LanguageManager *i18n, QWidget *parent = nullptr);

        void append(const QString &text);

        void clear();

        void retranslate();

        [[nodiscard]] QString text() const;

        signals:


        void logCleared();

    private:
        LanguageManager *i18n_{nullptr};
        QPlainTextEdit *output_{nullptr};
    };
} // namespace vstg::designer

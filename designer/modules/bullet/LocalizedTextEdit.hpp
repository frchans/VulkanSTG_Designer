#pragma once

// =============================================================================
// LocalizedTextEdit — compact per-locale text editor for LocalizedText fields.
//
// One line edit plus a locale combo: the editor always shows the active locale
// and typing writes that locale's entry, so all five shipped locales can be
// authored without a big tabbed form. setText() is silent; user edits emit
// edited().
// =============================================================================

#include <QWidget>

#include <string>

#include "vstg/data/Types.hpp"

class QComboBox;
class QLineEdit;

namespace vstg::designer
{
    class LanguageManager;

    namespace bullet
    {
        class LocalizedTextEdit : public QWidget
        {
            Q_OBJECT

        public:
            explicit LocalizedTextEdit(LanguageManager *i18n = nullptr, QWidget *parent = nullptr);

            ~LocalizedTextEdit() override;

            // Loads all locales without emitting edited().
            void setText(const vstg::data::LocalizedText &text);

            [[nodiscard]] const vstg::data::LocalizedText &text() const { return text_; }

            void setPlaceholder(const QString &placeholder);

            // Active authoring locale code ("en", "zh-CN", ...).
            [[nodiscard]] QString locale() const;

            signals:


            void edited();

        private:
            void onLocaleSelected(int index);

            void onTextEdited(const QString &text);

            LanguageManager *i18n_{nullptr};
            QComboBox *localeCombo_{nullptr};
            QLineEdit *edit_{nullptr};
            vstg::data::LocalizedText text_{};
            bool updating_{false};
        };
    } // namespace bullet
} // namespace vstg::designer

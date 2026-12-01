#include "modules/fonts/FontLocalizedTextEdit.hpp"

#include <QFormLayout>
#include <QLineEdit>

#include "modules/fonts/FontsSupport.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    FontLocalizedTextEdit::FontLocalizedTextEdit(QWidget *parent) : QWidget(parent)
    {
        auto *form = new QFormLayout(this);
        form->setContentsMargins(0, 0, 0, 0);
        form->setHorizontalSpacing(8);
        form->setVerticalSpacing(3);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

        for (std::size_t index = 0; index < vstg::data::kLocales.size(); ++index)
        {
            const QString code = QString::fromStdString(std::string(vstg::data::kLocales[index]));
            auto *edit = new QLineEdit(this);
            edit->setClearButtonEnabled(true);
            edit->setToolTip(fontLocaleNativeName(code));
            form->addRow(fontLocaleNativeName(code), edit);
            edits_[index] = edit;
            const std::string locale = code.toStdString();
            connect(edit, &QLineEdit::textEdited, this, [this, locale](const QString &text)
            {
                if (onValueChanged) { onValueChanged(locale, text.toStdString()); }
            });
        }
    }

    void FontLocalizedTextEdit::setText(const vstg::data::LocalizedText &text)
    {
        for (std::size_t index = 0; index < vstg::data::kLocales.size(); ++index)
        {
            const std::string locale(vstg::data::kLocales[index]);
            const QSignalBlocker blocker(edits_[index]);
            edits_[index]->setText(QString::fromStdString(text.get(locale)));
        }
    }
} // namespace vstg::designer

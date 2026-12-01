#include "modules/background/BackgroundLocalizedTextEdit.hpp"

#include <QFormLayout>
#include <QLineEdit>
#include <QSignalBlocker>

#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        // Native names of the five shipped locales. Locale names are language neutral
        // (they are always written in the language itself), so they are not translated.
        QString nativeLocaleName(const QString &code)
        {
            if (code == QStringLiteral("en")) return QStringLiteral("English");
            if (code == QStringLiteral("zh-CN")) return QStringLiteral("简体中文");
            if (code == QStringLiteral("zh-TW")) return QStringLiteral("繁體中文");
            if (code == QStringLiteral("ja")) return QStringLiteral("日本語");
            if (code == QStringLiteral("ko")) return QStringLiteral("한국어");
            return code;
        }
    } // namespace

    BackgroundLocalizedTextEdit::BackgroundLocalizedTextEdit(QWidget *parent) : QWidget(parent)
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
            edit->setToolTip(nativeLocaleName(code));
            form->addRow(nativeLocaleName(code), edit);
            edits_[index] = edit;
            const std::string locale = code.toStdString();
            connect(edit, &QLineEdit::textEdited, this,
                    [this, locale](const QString &text)
                    {
                        if (onValueChanged) { onValueChanged(locale, text.toStdString()); }
                        if (onEdited) { onEdited(); }
                    });
        }
    }

    void BackgroundLocalizedTextEdit::setText(const vstg::data::LocalizedText &text)
    {
        for (std::size_t index = 0; index < vstg::data::kLocales.size(); ++index)
        {
            const std::string locale(vstg::data::kLocales[index]);
            const QSignalBlocker blocker(edits_[index]);
            edits_[index]->setText(QString::fromStdString(text.get(locale)));
        }
    }
} // namespace vstg::designer

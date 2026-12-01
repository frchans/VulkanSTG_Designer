#include "modules/bullet/LocalizedTextEdit.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>

#include "framework/i18n/LanguageManager.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        // Native language names for the five shipped locales; used as combo captions so
        // authors recognise their own language regardless of the editor locale.
        QString nativeLocaleName(const QString &code)
        {
            const QList<LanguageInfo> languages = LanguageManager::availableLanguages();
            for (const LanguageInfo &info: languages)
            {
                if (info.code == code)
                {
                    const QString name = info.nativeName.isEmpty() ? info.englishName : info.nativeName;
                    if (!name.isEmpty()) return QStringLiteral("%1 (%2)").arg(name, code);
                }
            }
            return code;
        }
    } // namespace

    LocalizedTextEdit::LocalizedTextEdit(LanguageManager *i18n, QWidget *parent)
        : QWidget(parent), i18n_(i18n)
    {
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);

        localeCombo_ = new QComboBox(this);
        localeCombo_->setObjectName(QStringLiteral("bulletLocaleCombo"));
        for (const std::string_view locale: vstg::data::kLocales)
        {
            const QString code = QString::fromUtf8(locale.data(), static_cast<int>(locale.size()));
            localeCombo_->addItem(nativeLocaleName(code), code);
        }
        localeCombo_->setMinimumContentsLength(8);
        localeCombo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        layout->addWidget(localeCombo_);

        edit_ = new QLineEdit(this);
        edit_->setClearButtonEnabled(true);
        layout->addWidget(edit_, 1);

        connect(localeCombo_, &QComboBox::currentIndexChanged, this,
                &LocalizedTextEdit::onLocaleSelected);
        connect(edit_, &QLineEdit::textEdited, this, &LocalizedTextEdit::onTextEdited);
        onLocaleSelected(0);
    }

    LocalizedTextEdit::~LocalizedTextEdit() = default;

    void LocalizedTextEdit::setText(const vstg::data::LocalizedText &text)
    {
        text_ = text;
        updating_ = true;
        const QString code = locale();
        edit_->setText(QString::fromStdString(text_.resolve(code.toStdString())));
        updating_ = false;
    }

    void LocalizedTextEdit::setPlaceholder(const QString &placeholder) { edit_->setPlaceholderText(placeholder); }

    QString LocalizedTextEdit::locale() const
    {
        if (localeCombo_ == nullptr || localeCombo_->currentIndex() < 0) { return QStringLiteral("en"); }
        return localeCombo_->currentData().toString();
    }

    void LocalizedTextEdit::onLocaleSelected(int index)
    {
        Q_UNUSED(index);
        updating_ = true;
        edit_->setText(QString::fromStdString(text_.resolve(locale().toStdString())));
        updating_ = false;
    }

    void LocalizedTextEdit::onTextEdited(const QString &text)
    {
        if (updating_) return;
        text_.set(locale().toStdString(), text.toStdString());
        emit edited();
    }
} // namespace vstg::designer::bullet

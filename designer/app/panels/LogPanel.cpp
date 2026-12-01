#include "app/panels/LogPanel.hpp"

#include <QPlainTextEdit>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "framework/i18n/LanguageManager.hpp"

namespace vstg::designer
{
    LogPanel::LogPanel(LanguageManager *i18n, QWidget *parent) : QWidget(parent), i18n_(i18n)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(4, 4, 4, 4);
        layout->setSpacing(4);

        auto *toolbar = new QHBoxLayout();
        toolbar->setContentsMargins(0, 0, 0, 0);
        auto *clearButton = new QPushButton(i18n_->translate("panel.log.clear", "Clear"), this);
        toolbar->addWidget(clearButton);
        toolbar->addStretch(1);
        layout->addLayout(toolbar);

        output_ = new QPlainTextEdit(this);
        output_->setReadOnly(true);
        output_->setLineWrapMode(QPlainTextEdit::NoWrap);
        output_->setMaximumBlockCount(20000);
        layout->addWidget(output_, 1);

        QObject::connect(clearButton, &QPushButton::clicked, this, [this]()
        {
            output_->clear();
            emit logCleared();
        });
    }

    void LogPanel::append(const QString &text)
    {
        if (output_ == nullptr || text.isEmpty()) return;
        output_->moveCursor(QTextCursor::End);
        output_->insertPlainText(text);
        output_->moveCursor(QTextCursor::End);
    }

    void LogPanel::clear() { if (output_ != nullptr) output_->clear(); }

    QString LogPanel::text() const { return output_ != nullptr ? output_->toPlainText() : QString(); }

    void LogPanel::retranslate()
    {
        // Text is data, not UI labels; nothing to retranslate beyond platform strings.
    }
} // namespace vstg::designer

#include "modules/audio/AudioTagEditor.hpp"

#include <QHBoxLayout>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace vstg::designer
{
    namespace
    {
        constexpr const char *kDefaultSuggestions[] = {"calm", "battle", "boss", "spell"};
    } // namespace

    QStringList parseAudioTags(const QString &text)
    {
        QStringList tags;
        const QStringList parts = text.split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString &raw: parts)
        {
            const QString tag = raw.trimmed();
            if (!tag.isEmpty() && !tags.contains(tag, Qt::CaseInsensitive)) { tags.append(tag); }
        }
        return tags;
    }

    QString joinAudioTags(const QStringList &tags) { return tags.join(QStringLiteral(", ")); }

    AudioTagEditor::AudioTagEditor(QWidget *parent) : QWidget(parent)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(3);

        edit_ = new QLineEdit(this);
        edit_->setClearButtonEnabled(true);
        layout->addWidget(edit_);

        auto *suggestionHost = new QWidget(this);
        suggestionLayout_ = new QHBoxLayout(suggestionHost);
        suggestionLayout_->setContentsMargins(0, 0, 0, 0);
        suggestionLayout_->setSpacing(4);
        hintLabel_ = new QLabel(suggestionHost);
        hintLabel_->setTextFormat(Qt::PlainText);
        hintLabel_->setStyleSheet(QStringLiteral("color: palette(mid);"));
        suggestionLayout_->addWidget(hintLabel_);
        suggestionLayout_->addStretch(1);
        suggestionRow_ = suggestionHost;
        layout->addWidget(suggestionHost);

        for (const char *tag: kDefaultSuggestions) { suggestions_.append(QString::fromUtf8(tag)); }
        refreshSuggestions();

        connect(edit_, &QLineEdit::textEdited, this, [this](const QString &text)
        {
            if (updating_) { return; }
            pushTags(parseAudioTags(text), true);
        });
    }

    void AudioTagEditor::setTags(const QStringList &tags)
    {
        updating_ = true;
        edit_->setText(joinAudioTags(tags));
        updating_ = false;
        refreshSuggestions();
    }

    QStringList AudioTagEditor::tags() const { return parseAudioTags(edit_->text()); }

    void AudioTagEditor::setSuggestions(const QStringList &suggestions)
    {
        suggestions_ = suggestions;
        refreshSuggestions();
    }

    void AudioTagEditor::setSuggestionHint(const QString &hint)
    {
        hintLabel_->setText(hint);
        hintLabel_->setVisible(!hint.isEmpty());
    }

    void AudioTagEditor::pushTags(const QStringList &tags, bool notify)
    {
        refreshSuggestions();
        if (notify && onTagsChanged) { onTagsChanged(tags); }
    }

    void AudioTagEditor::refreshSuggestions()
    {
        if (suggestionLayout_ == nullptr) { return; }
        // Delete every suggestion button (the hint label and the stretch stay).
        const QList<QPushButton *> old = suggestionRow_->findChildren<QPushButton *>();
        for (QPushButton *button: old)
        {
            suggestionLayout_->removeWidget(button);
            button->deleteLater();
        }
        const QStringList active = parseAudioTags(edit_->text());
        for (const QString &tag: suggestions_)
        {
            auto *button = new QPushButton(tag, suggestionRow_);
            button->setCheckable(true);
            button->setChecked(active.contains(tag, Qt::CaseInsensitive));
            button->setFlat(true);
            button->setAutoDefault(false);
            button->setCursor(Qt::PointingHandCursor);
            suggestionLayout_->addWidget(button);
            connect(button, &QPushButton::clicked, this, [this, tag]() { toggleSuggestion(tag); });
        }
    }

    void AudioTagEditor::toggleSuggestion(const QString &tag)
    {
        QStringList current = parseAudioTags(edit_->text());
        const int existing = current.indexOf(tag, 0);
        if (existing >= 0) { current.removeAt(existing); } else { current.append(tag); }
        setTags(current);
        edit_->setFocus();
        pushTags(current, true);
    }
} // namespace vstg::designer

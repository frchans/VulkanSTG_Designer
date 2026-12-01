#include "modules/config/BgmStyleTable.hpp"

#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <string>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "modules/config/ConfigSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::AudioAsset;
        using vstg::data::AudioCategory;
        using vstg::data::BgmStyleRule;

        QString localizedTrackName(const AudioAsset &asset, const QString &locale)
        {
            QString title = QString::fromStdString(asset.title.resolve(locale.toStdString()));
            if (title.isEmpty()) { title = QString::fromStdString(asset.id); }
            return title;
        }
    } // namespace

    BgmStyleTable::BgmStyleTable(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(context)
    {
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(4);

        scroll_ = new QScrollArea(this);
        scroll_->setWidgetResizable(true);
        scroll_->setFrameShape(QFrame::NoFrame);
        rowsHost_ = new QWidget(scroll_);
        rows_ = new QVBoxLayout(rowsHost_);
        rows_->setContentsMargins(0, 0, 0, 0);
        rows_->setSpacing(6);
        rows_->addStretch(1);
        scroll_->setWidget(rowsHost_);
        root->addWidget(scroll_, 1);

        addButton_ = new QPushButton(this);
        root->addWidget(addButton_);
        connect(addButton_, &QPushButton::clicked, this, &BgmStyleTable::addRule);
    }

    QString BgmStyleTable::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context_.i18n == nullptr) { return english; }
        return context_.i18n->translate(QString::fromUtf8(key), english);
    }

    QStringList BgmStyleTable::musicTrackIds() const
    {
        QStringList ids;
        if (context_.project == nullptr || !context_.project->isOpen()) { return ids; }
        const vstg::data::ContentDatabase &content = context_.project->content();
        for (const std::string &id: content.audioIds())
        {
            const AudioAsset *asset = content.findAudio(id);
            if (asset != nullptr && asset->category == AudioCategory::Music) { ids.append(QString::fromStdString(id)); }
        }
        return ids;
    }

    void BgmStyleTable::retranslate()
    {
        addButton_->setText(translateKey("config.bgm.addRule", "Add BGM style rule"));
        rebuild();
    }

    void BgmStyleTable::setRules(const std::vector<BgmStyleRule> &rules)
    {
        rules_ = rules;
        rebuild();
    }

    void BgmStyleTable::emitChanged()
    {
        if (updating_) { return; }
        if (onChanged) { onChanged(rules_); }
    }

    void BgmStyleTable::rebuild()
    {
        if (rows_ == nullptr) { return; }
        updating_ = true;
        while (rows_->count() > 1)
        {
            QLayoutItem *item = rows_->takeAt(0);
            if (QWidget *widget = item->widget()) { widget->deleteLater(); }
            delete item;
        }
        const QString locale = context_.i18n != nullptr
                                   ? context_.i18n->locale()
                                   : QStringLiteral("en");
        const QStringList trackIds = musicTrackIds();
        const QStringList styleSuggestions = {
            QStringLiteral("calm"), QStringLiteral("battle"),
            QStringLiteral("boss"), QStringLiteral("spell")
        };
        for (int index = 0; index < static_cast<int>(rules_.size()); ++index)
        {
            const BgmStyleRule &rule = rules_[static_cast<std::size_t>(index)];
            auto *card = new QFrame(rowsHost_);
            card->setFrameShape(QFrame::StyledPanel);
            auto *grid = new QGridLayout(card);
            grid->setContentsMargins(6, 6, 6, 6);
            grid->setHorizontalSpacing(4);
            grid->setVerticalSpacing(4);

            auto *styleCombo = new QComboBox(card);
            styleCombo->setEditable(true);
            styleCombo->addItems(styleSuggestions);
            styleCombo->setCurrentText(QString::fromStdString(rule.style));
            styleCombo->setToolTip(translateKey("config.bgm.styleHint",
                                                "BGM style id the runtime switches to (calm, battle, boss, spell or a custom id)"));
            grid->addWidget(styleCombo, 0, 0, 1, 2);
            connect(styleCombo, &QComboBox::currentTextChanged, this,
                    [this, index](const QString &text)
                    {
                        if (index < 0 || index >= static_cast<int>(rules_.size())) { return; }
                        if (text.trimmed().isEmpty()) { return; }
                        rules_[static_cast<std::size_t>(index)].style = text.trimmed().toStdString();
                        emitChanged();
                    });

            auto *removeButton = new QPushButton(QStringLiteral("✕"), card);
            removeButton->setFixedWidth(26);
            removeButton->setToolTip(translateKey("config.bgm.removeRule", "Remove rule"));
            grid->addWidget(removeButton, 0, 2);
            connect(removeButton, &QPushButton::clicked, this, [this, index]() { removeRule(index); });

            auto *upButton = new QPushButton(QStringLiteral("↑"), card);
            upButton->setFixedWidth(24);
            upButton->setEnabled(index > 0);
            grid->addWidget(upButton, 0, 3);
            connect(upButton, &QPushButton::clicked, this, [this, index]() { moveRule(index, -1); });

            auto *downButton = new QPushButton(QStringLiteral("↓"), card);
            downButton->setFixedWidth(24);
            downButton->setEnabled(index + 1 < static_cast<int>(rules_.size()));
            grid->addWidget(downButton, 0, 4);
            connect(downButton, &QPushButton::clicked, this, [this, index]() { moveRule(index, 1); });

            auto *trackCombo = new QComboBox(card);
            trackCombo->addItem(translateKey("config.bgm.noTrack", "(no track)"), QString());
            const std::string currentTrack = rule.trackId;
            int trackIndex = 0;
            bool trackFound = currentTrack.empty();
            for (const QString &trackId: trackIds)
            {
                trackCombo->addItem(trackId, trackId);
                const AudioAsset *asset = nullptr;
                if (context_.project != nullptr && context_.project->isOpen())
                {
                    asset = context_.project->content().findAudio(trackId.toStdString());
                }
                const int itemIndex = trackCombo->count() - 1;
                if (asset != nullptr)
                {
                    trackCombo->setItemData(itemIndex, localizedTrackName(*asset, locale),
                                            Qt::ToolTipRole);
                }
                if (!trackFound && trackId == QString::fromStdString(currentTrack))
                {
                    trackIndex = itemIndex;
                    trackFound = true;
                }
            }
            if (!trackFound && !currentTrack.empty())
            {
                // Keep a reference to a track that no longer exists visible/fixable.
                trackCombo->addItem(QStringLiteral("%1 (missing)").arg(QString::fromStdString(currentTrack)),
                                    QString::fromStdString(currentTrack));
                trackIndex = trackCombo->count() - 1;
            }
            trackCombo->setCurrentIndex(trackIndex);
            grid->addWidget(trackCombo, 1, 0, 1, 5);
            connect(trackCombo, &QComboBox::currentIndexChanged, this, [this, index, trackCombo](int)
            {
                if (index < 0 || index >= static_cast<int>(rules_.size())) { return; }
                rules_[static_cast<std::size_t>(index)].trackId =
                        trackCombo->currentData().toString().toStdString();
                emitChanged();
            });

            auto *fadeSpin = new QSpinBox(card);
            fadeSpin->setRange(0, 3600);
            fadeSpin->setValue(std::clamp(rule.fadeTicks, 0, 3600));
            fadeSpin->setSuffix(translateKey("config.bgm.ticks", " ticks"));
            fadeSpin->setToolTip(translateKey("config.bgm.fadeHint", "Crossfade length"));
            grid->addWidget(fadeSpin, 2, 0);
            connect(fadeSpin, &QSpinBox::valueChanged, this, [this, index](int value)
            {
                if (index < 0 || index >= static_cast<int>(rules_.size())) { return; }
                rules_[static_cast<std::size_t>(index)].fadeTicks = value;
                emitChanged();
            });

            auto *prioritySpin = new QSpinBox(card);
            prioritySpin->setRange(-1000, 1000);
            prioritySpin->setValue(std::clamp(rule.priority, -1000, 1000));
            prioritySpin->setToolTip(translateKey("config.bgm.priorityHint",
                                                  "Higher priority wins when several rules match"));
            grid->addWidget(prioritySpin, 2, 1);
            connect(prioritySpin, &QSpinBox::valueChanged, this, [this, index](int value)
            {
                if (index < 0 || index >= static_cast<int>(rules_.size())) { return; }
                rules_[static_cast<std::size_t>(index)].priority = value;
                emitChanged();
            });

            auto *flagEdit = new QLineEdit(card);
            flagEdit->setText(QString::fromStdString(rule.requireFlag));
            flagEdit->setPlaceholderText(translateKey("config.bgm.requireFlag", "require flag"));
            grid->addWidget(flagEdit, 2, 2, 1, 3);
            connect(flagEdit, &QLineEdit::textEdited, this, [this, index](const QString &text)
            {
                if (index < 0 || index >= static_cast<int>(rules_.size())) { return; }
                rules_[static_cast<std::size_t>(index)].requireFlag = text.trimmed().toStdString();
                emitChanged();
            });

            rows_->insertWidget(index, card);
        }
        if (rules_.empty())
        {
            auto *empty = new QLabel(
                translateKey("config.bgm.noRules", "No BGM style rules yet."), rowsHost_);
            empty->setWordWrap(true);
            rows_->insertWidget(0, empty);
        }
        updating_ = false;
    }

    void BgmStyleTable::addRule()
    {
        BgmStyleRule rule;
        rule.style = "calm";
        const QStringList tracks = musicTrackIds();
        if (!tracks.isEmpty()) { rule.trackId = tracks.first().toStdString(); }
        rule.fadeTicks = 60;
        rule.priority = 0;
        rules_.push_back(rule);
        rebuild();
        emitChanged();
    }

    void BgmStyleTable::removeRule(int index)
    {
        if (index < 0 || index >= static_cast<int>(rules_.size())) { return; }
        rules_.erase(rules_.begin() + index);
        rebuild();
        emitChanged();
    }

    void BgmStyleTable::moveRule(int index, int delta)
    {
        const int target = index + delta;
        if (index < 0 || target < 0 || index >= static_cast<int>(rules_.size()) ||
            target >= static_cast<int>(rules_.size())) { return; }
        std::swap(rules_[static_cast<std::size_t>(index)], rules_[static_cast<std::size_t>(target)]);
        rebuild();
        emitChanged();
    }
} // namespace vstg::designer

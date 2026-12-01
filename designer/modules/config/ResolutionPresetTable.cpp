#include "modules/config/ResolutionPresetTable.hpp"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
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

#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "modules/config/ConfigLocalizedTextEdit.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::LocalizedText;
        using vstg::data::ResolutionPreset;

        QString labelForLocale(const LocalizedText &label, const QString &locale)
        {
            QString text = QString::fromStdString(label.resolve(locale.toStdString()));
            if (text.isEmpty()) { text = QString::fromStdString(label.resolve("en")); }
            return text;
        }
    } // namespace

    ResolutionPresetTable::ResolutionPresetTable(EditorContext &context, QWidget *parent)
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
        connect(addButton_, &QPushButton::clicked, this, &ResolutionPresetTable::addPreset);
    }

    QString ResolutionPresetTable::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context_.i18n == nullptr) { return english; }
        return context_.i18n->translate(QString::fromUtf8(key), english);
    }

    void ResolutionPresetTable::retranslate()
    {
        addButton_->setText(translateKey("config.display.addPreset", "Add resolution preset"));
        rebuild();
    }

    void ResolutionPresetTable::setPresets(const std::vector<ResolutionPreset> &presets)
    {
        presets_ = presets;
        rebuild();
    }

    void ResolutionPresetTable::emitChanged()
    {
        if (updating_) { return; }
        if (onChanged) { onChanged(presets_); }
    }

    void ResolutionPresetTable::rebuild()
    {
        if (rows_ == nullptr) { return; }
        // Remove every card (keep the trailing stretch).
        while (rows_->count() > 1)
        {
            QLayoutItem *item = rows_->takeAt(0);
            if (QWidget *widget = item->widget()) { widget->deleteLater(); }
            delete item;
        }
        const QString locale = context_.i18n != nullptr
                                   ? context_.i18n->locale()
                                   : QStringLiteral("en");
        for (int index = 0; index < static_cast<int>(presets_.size()); ++index)
        {
            ResolutionPreset &preset = presets_[static_cast<std::size_t>(index)];
            auto *card = new QFrame(rowsHost_);
            card->setFrameShape(QFrame::StyledPanel);
            auto *grid = new QGridLayout(card);
            grid->setContentsMargins(6, 6, 6, 6);
            grid->setHorizontalSpacing(4);
            grid->setVerticalSpacing(4);

            auto *labelEdit = new QLineEdit(card);
            labelEdit->setText(labelForLocale(preset.label, locale));
            labelEdit->setPlaceholderText(QStringLiteral("%1 x %2")
                .arg(preset.width)
                .arg(preset.height));
            grid->addWidget(labelEdit, 0, 0, 1, 2);
            connect(labelEdit, &QLineEdit::textEdited, this,
                    [this, index, locale](const QString &text)
                    {
                        if (index < 0 || index >= static_cast<int>(presets_.size())) { return; }
                        presets_[static_cast<std::size_t>(index)].label.set(locale.toStdString(),
                                                                            text.toStdString());
                        emitChanged();
                    });

            auto *localizeButton = new QPushButton(QStringLiteral("…"), card);
            localizeButton->setFixedWidth(26);
            localizeButton->setToolTip(translateKey("config.display.localizeLabel",
                                                    "Edit the label in all five locales"));
            grid->addWidget(localizeButton, 0, 2);
            connect(localizeButton, &QPushButton::clicked, this,
                    [this, index]() { editLabel(index); });

            auto *removeButton = new QPushButton(QStringLiteral("✕"), card);
            removeButton->setFixedWidth(26);
            removeButton->setToolTip(translateKey("config.display.removePreset", "Remove preset"));
            grid->addWidget(removeButton, 0, 3);
            connect(removeButton, &QPushButton::clicked, this,
                    [this, index]() { removePreset(index); });

            auto *widthSpin = new QSpinBox(card);
            widthSpin->setRange(320, 7680);
            widthSpin->setSingleStep(10);
            widthSpin->setValue(std::clamp(preset.width, 320, 7680));
            widthSpin->setSuffix(translateKey("config.display.px", " px"));
            grid->addWidget(widthSpin, 1, 0);
            connect(widthSpin, &QSpinBox::valueChanged, this, [this, index](int value)
            {
                if (index < 0 || index >= static_cast<int>(presets_.size())) { return; }
                presets_[static_cast<std::size_t>(index)].width = value;
                emitChanged();
            });

            auto *heightSpin = new QSpinBox(card);
            heightSpin->setRange(240, 4320);
            heightSpin->setSingleStep(10);
            heightSpin->setValue(std::clamp(preset.height, 240, 4320));
            heightSpin->setSuffix(translateKey("config.display.px", " px"));
            grid->addWidget(heightSpin, 1, 1);
            connect(heightSpin, &QSpinBox::valueChanged, this, [this, index](int value)
            {
                if (index < 0 || index >= static_cast<int>(presets_.size())) { return; }
                presets_[static_cast<std::size_t>(index)].height = value;
                emitChanged();
            });

            auto *highDpi = new QCheckBox(card);
            highDpi->setChecked(preset.simulateHighDpi);
            highDpi->setToolTip(translateKey("config.display.simulateHighDpi",
                                             "Simulate a high-DPI display for this preset"));
            grid->addWidget(highDpi, 1, 2);
            connect(highDpi, &QCheckBox::toggled, this, [this, index](bool checked)
            {
                if (index < 0 || index >= static_cast<int>(presets_.size())) { return; }
                presets_[static_cast<std::size_t>(index)].simulateHighDpi = checked;
                emitChanged();
            });

            auto *upButton = new QPushButton(QStringLiteral("↑"), card);
            upButton->setFixedWidth(24);
            upButton->setEnabled(index > 0);
            grid->addWidget(upButton, 1, 3);
            connect(upButton, &QPushButton::clicked, this, [this, index]() { movePreset(index, -1); });

            auto *downButton = new QPushButton(QStringLiteral("↓"), card);
            downButton->setFixedWidth(24);
            downButton->setEnabled(index + 1 < static_cast<int>(presets_.size()));
            grid->addWidget(downButton, 1, 4);
            connect(downButton, &QPushButton::clicked, this, [this, index]() { movePreset(index, 1); });

            rows_->insertWidget(index, card);
        }
        if (presets_.empty())
        {
            auto *empty = new QLabel(
                translateKey("config.display.noPresets", "No resolution presets yet."), rowsHost_);
            empty->setWordWrap(true);
            rows_->insertWidget(0, empty);
        }
    }

    void ResolutionPresetTable::addPreset()
    {
        ResolutionPreset preset;
        preset.label = LocalizedText(QStringLiteral("1280 x 720").toStdString());
        preset.width = 1280;
        preset.height = 720;
        preset.simulateHighDpi = false;
        presets_.push_back(preset);
        std::sort(presets_.begin(), presets_.end(),
                  [](const ResolutionPreset &a, const ResolutionPreset &b)
                  {
                      return a.width * a.height < b.width * b.height;
                  });
        rebuild();
        emitChanged();
    }

    void ResolutionPresetTable::removePreset(int index)
    {
        if (index < 0 || index >= static_cast<int>(presets_.size())) { return; }
        presets_.erase(presets_.begin() + index);
        rebuild();
        emitChanged();
    }

    void ResolutionPresetTable::movePreset(int index, int delta)
    {
        const int target = index + delta;
        if (index < 0 || target < 0 || index >= static_cast<int>(presets_.size()) ||
            target >= static_cast<int>(presets_.size())) { return; }
        std::swap(presets_[static_cast<std::size_t>(index)],
                  presets_[static_cast<std::size_t>(target)]);
        rebuild();
        emitChanged();
    }

    void ResolutionPresetTable::editLabel(int index)
    {
        if (index < 0 || index >= static_cast<int>(presets_.size())) { return; }
        QDialog dialog(window());
        dialog.setWindowTitle(translateKey("config.display.localizeLabel",
                                           "Localized resolution preset label"));
        auto *layout = new QVBoxLayout(&dialog);
        auto *editor = new ConfigLocalizedTextEdit(&dialog);
        editor->setText(presets_[static_cast<std::size_t>(index)].label);
        layout->addWidget(editor);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        LocalizedText edited = presets_[static_cast<std::size_t>(index)].label;
        editor->onValueChanged = [&edited](const std::string &locale, const std::string &value)
        {
            edited.set(locale, value);
        };
        if (dialog.exec() != QDialog::Accepted) { return; }
        presets_[static_cast<std::size_t>(index)].label = edited;
        rebuild();
        emitChanged();
    }
} // namespace vstg::designer

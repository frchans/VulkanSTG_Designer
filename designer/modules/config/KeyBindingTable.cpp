#include "modules/config/KeyBindingTable.hpp"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>
#include <string>
#include <utility>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "modules/config/ConfigSupport.hpp"
#include "modules/config/KeyCaptureButton.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::KeyBinding;
    } // namespace

    KeyBindingTable::KeyBindingTable(EditorContext &context, QWidget *parent)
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
        rows_->setSpacing(4);
        rows_->addStretch(1);
        scroll_->setWidget(rowsHost_);
        root->addWidget(scroll_, 1);

        auto *footer = new QHBoxLayout();
        addButton_ = new QPushButton(this);
        resetButton_ = new QPushButton(this);
        footer->addWidget(addButton_);
        footer->addWidget(resetButton_);
        footer->addStretch(1);
        root->addLayout(footer);

        connect(addButton_, &QPushButton::clicked, this, &KeyBindingTable::addBinding);
        connect(resetButton_, &QPushButton::clicked, this, &KeyBindingTable::resetToDefaults);
    }

    QString KeyBindingTable::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context_.i18n == nullptr) { return english; }
        return context_.i18n->translate(QString::fromUtf8(key), english);
    }

    void KeyBindingTable::retranslate()
    {
        addButton_->setText(translateKey("config.bindings.add", "Add binding"));
        resetButton_->setText(translateKey("config.bindings.reset", "Reset to defaults"));
        rebuild();
    }

    void KeyBindingTable::setBindings(const std::vector<KeyBinding> &bindings)
    {
        bindings_ = bindings;
        rebuild();
    }

    void KeyBindingTable::resetToDefaults()
    {
        bindings_ = defaultKeyBindings();
        rebuild();
        emitChanged();
    }

    void KeyBindingTable::emitChanged()
    {
        if (updating_) { return; }
        if (onChanged) { onChanged(bindings_); }
    }

    void KeyBindingTable::rebuild()
    {
        if (rows_ == nullptr) { return; }
        updating_ = true;
        while (rows_->count() > 1)
        {
            QLayoutItem *item = rows_->takeAt(0);
            if (QWidget *widget = item->widget()) { widget->deleteLater(); }
            delete item;
        }
        const LanguageManager *i18n = context_.i18n;
        const QStringList actions = gameplayActionIds();
        for (int index = 0; index < static_cast<int>(bindings_.size()); ++index)
        {
            const KeyBinding &binding = bindings_[static_cast<std::size_t>(index)];
            auto *card = new QFrame(rowsHost_);
            card->setFrameShape(QFrame::StyledPanel);
            auto *row = new QHBoxLayout(card);
            row->setContentsMargins(5, 4, 5, 4);
            row->setSpacing(4);

            auto *actionCombo = new QComboBox(card);
            for (const QString &actionId: actions)
            {
                actionCombo->addItem(i18n != nullptr ? gameplayActionLabel(*i18n, actionId) : actionId,
                                     actionId);
            }
            const QString currentAction = QString::fromStdString(binding.action);
            bool actionFound = false;
            for (int item = 0; item < actionCombo->count(); ++item)
            {
                if (actionCombo->itemData(item).toString() == currentAction)
                {
                    actionCombo->setCurrentIndex(item);
                    actionFound = true;
                    break;
                }
            }
            if (!actionFound)
            {
                actionCombo->addItem(currentAction, currentAction);
                actionCombo->setCurrentIndex(actionCombo->count() - 1);
            }
            actionCombo->setToolTip(
                translateKey("config.bindings.actionHint", "Gameplay action this binding drives"));
            row->addWidget(actionCombo, 1);
            connect(actionCombo, &QComboBox::currentIndexChanged, this,
                    [this, index, actionCombo](int)
                    {
                        if (index < 0 || index >= static_cast<int>(bindings_.size())) { return; }
                        bindings_[static_cast<std::size_t>(index)].action =
                                actionCombo->currentData().toString().toStdString();
                        emitChanged();
                    });

            auto *primary = new KeyCaptureButton(i18n, card);
            primary->setCode(binding.primary);
            primary->setToolTip(translateKey("config.bindings.primaryHint",
                                             "Primary logical button for this action"));
            row->addWidget(primary);
            connect(primary, &KeyCaptureButton::codeCaptured, this, [this, index](int code)
            {
                if (index < 0 || index >= static_cast<int>(bindings_.size())) { return; }
                bindings_[static_cast<std::size_t>(index)].primary = code;
                emitChanged();
            });

            auto *secondary = new KeyCaptureButton(i18n, card);
            secondary->setCode(binding.secondary);
            secondary->setToolTip(translateKey("config.bindings.secondaryHint",
                                               "Secondary logical button for this action"));
            row->addWidget(secondary);
            connect(secondary, &KeyCaptureButton::codeCaptured, this, [this, index](int code)
            {
                if (index < 0 || index >= static_cast<int>(bindings_.size())) { return; }
                bindings_[static_cast<std::size_t>(index)].secondary = code;
                emitChanged();
            });

            auto *removeButton = new QPushButton(QStringLiteral("✕"), card);
            removeButton->setFixedWidth(24);
            removeButton->setToolTip(translateKey("config.bindings.remove", "Remove binding"));
            row->addWidget(removeButton);
            connect(removeButton, &QPushButton::clicked, this,
                    [this, index]() { removeBinding(index); });

            rows_->insertWidget(index, card);
        }
        if (bindings_.empty())
        {
            auto *empty = new QLabel(
                translateKey("config.bindings.empty",
                             "No key bindings authored — the runtime action map will be empty."),
                rowsHost_);
            empty->setWordWrap(true);
            rows_->insertWidget(0, empty);
        }
        updating_ = false;
    }

    void KeyBindingTable::addBinding()
    {
        KeyBinding binding;
        const QStringList actions = gameplayActionIds();
        QString chosen = actions.isEmpty() ? QStringLiteral("shoot") : actions.first();
        for (const QString &actionId: actions)
        {
            const bool used = std::any_of(bindings_.begin(), bindings_.end(),
                                          [&actionId](const KeyBinding &existing)
                                          {
                                              return existing.action == actionId.toStdString();
                                          });
            if (!used)
            {
                chosen = actionId;
                break;
            }
        }
        binding.action = chosen.toStdString();
        binding.primary = defaultKeyCodeForAction(chosen);
        binding.secondary = 0;
        bindings_.push_back(binding);
        rebuild();
        emitChanged();
    }

    void KeyBindingTable::removeBinding(int index)
    {
        if (index < 0 || index >= static_cast<int>(bindings_.size())) { return; }
        bindings_.erase(bindings_.begin() + index);
        rebuild();
        emitChanged();
    }
} // namespace vstg::designer

#include "modules/bullet/BulletEditorSupport.hpp"

#include <QAction>
#include <QAbstractButton>
#include <QSignalBlocker>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>

#include <algorithm>
#include <cmath>
#include <string>

#include "framework/i18n/LanguageManager.hpp"

namespace vstg::designer::bullet
{
    // -----------------------------------------------------------------------------
    // BulletUi
    // -----------------------------------------------------------------------------

    BulletUi::BulletUi(LanguageManager *i18n) : i18n_(i18n) {}

    QString BulletUi::tr(const QString &key, const QString &fallback) const
    {
        return i18n_ != nullptr ? i18n_->translate(key, fallback) : fallback;
    }

    void BulletUi::bind(QWidget *widget, const QString &key, const QString &fallback)
    {
        if (widget == nullptr) return;
        widgetTexts_.append(WidgetText{widget, key, fallback, false});
        widget->setProperty("bulletI18nKey", key);
        widget->setProperty("bulletI18nFallback", fallback);
        if (auto *label = qobject_cast<QLabel *>(widget)) { label->setText(tr(key, fallback)); } else if (auto *group =
                qobject_cast<QGroupBox *>(widget)) { group->setTitle(tr(key, fallback)); } else if (auto *button =
                qobject_cast<QAbstractButton *>(widget)) { button->setText(tr(key, fallback)); }
    }

    void BulletUi::bindTip(QWidget *widget, const QString &key, const QString &fallback)
    {
        if (widget == nullptr) return;
        widgetTexts_.append(WidgetText{widget, key, fallback, true});
        widget->setToolTip(tr(key, fallback));
    }

    void BulletUi::bindAction(QAction *action, const QString &key, const QString &fallback)
    {
        if (action == nullptr) return;
        actionTexts_.append(ActionText{action, key, fallback});
        action->setText(tr(key, fallback));
    }

    void BulletUi::bindCombo(QComboBox *combo, const QStringList &keys, const QStringList &fallbacks)
    {
        if (combo == nullptr) return;
        combo->clear();
        for (int i = 0; i < fallbacks.size(); ++i)
        {
            const QString key = i < keys.size() ? keys.at(i) : QString();
            combo->addItem(tr(key, fallbacks.at(i)));
        }
        combos_.append(ComboText{combo, keys, fallbacks});
    }

    void BulletUi::retranslate()
    {
        for (const WidgetText &entry: widgetTexts_)
        {
            if (entry.widget.isNull()) continue;
            if (entry.tooltip)
            {
                entry.widget->setToolTip(tr(entry.key, entry.fallback));
                continue;
            }
            if (auto *label = qobject_cast<QLabel
                *>(entry.widget.data())) { label->setText(tr(entry.key, entry.fallback)); } else if (auto *group =
                    qobject_cast<QGroupBox
                        *>(entry.widget.data())) { group->setTitle(tr(entry.key, entry.fallback)); } else if (auto *
                    button = qobject_cast<QAbstractButton *>(entry.widget.data()))
            {
                button->setText(tr(entry.key, entry.fallback));
            }
        }
        for (const ActionText &entry: actionTexts_)
        {
            if (!entry.action.isNull()) { entry.action->setText(tr(entry.key, entry.fallback)); }
        }
        for (const ComboText &entry: combos_)
        {
            if (entry.combo.isNull()) continue;
            const QSignalBlocker blocker(entry.combo.data());
            for (int i = 0; i < entry.fallbacks.size() && i < entry.combo->count(); ++i)
            {
                const QString key = i < entry.keys.size() ? entry.keys.at(i) : QString();
                entry.combo->setItemText(i, tr(key, entry.fallbacks.at(i)));
            }
        }
    }

    // -----------------------------------------------------------------------------
    // Helpers
    // -----------------------------------------------------------------------------

    void fillDocumentCombo(QComboBox *combo, vstg::data::DocumentType type,
                           const std::vector<std::string> &ids, const QString &currentId,
                           const BulletEditorHost &host, bool includeEmpty,
                           const QString &emptyLabel)
    {
        if (combo == nullptr) return;
        const QSignalBlocker blocker(combo);
        combo->clear();
        if (includeEmpty)
        {
            combo->addItem(emptyLabel.isEmpty()
                               ? host.tr("bullet.common.none", "(none)")
                               : emptyLabel,
                           QString());
        }
        const QString locale = host.i18n != nullptr ? host.i18n->locale() : QStringLiteral("en");
        int selected = includeEmpty ? 0 : -1;
        for (const std::string &rawId: ids)
        {
            const QString id = QString::fromStdString(rawId);
            QString label = id;
            if (host.project != nullptr && host.project->isOpen())
            {
                const QString localized = host.project->localizedName(type, id, locale);
                if (!localized.isEmpty() && localized != QStringLiteral("<missing>"))
                {
                    label = localized == id ? id : QStringLiteral("%1  (%2)").arg(localized, id);
                }
            }
            combo->addItem(label, id);
            if (id == currentId) { selected = combo->count() - 1; }
        }
        if (combo->count() == 0)
        {
            combo->addItem(emptyLabel.isEmpty()
                               ? host.tr("bullet.common.none", "(none)")
                               : emptyLabel,
                           QString());
            selected = 0;
        }
        combo->setCurrentIndex(selected >= 0 ? selected : 0);
    }

    void fillEnumCombo(QComboBox *combo, const QStringList &labels, int currentIndex)
    {
        if (combo == nullptr) return;
        const QSignalBlocker blocker(combo);
        combo->clear();
        combo->addItems(labels);
        if (combo->count() > 0) { combo->setCurrentIndex(std::clamp(currentIndex, 0, combo->count() - 1)); }
    }

    QString comboDocumentId(const QComboBox *combo)
    {
        if (combo == nullptr || combo->currentIndex() < 0) return QString();
        return combo->currentData().toString();
    }

    QColor toQColor(const vstg::Color &color)
    {
        const auto channel = [](float value)
        {
            return static_cast<int>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
        };
        return QColor(channel(color.r), channel(color.g), channel(color.b), channel(color.a));
    }

    vstg::Color fromQColor(const QColor &color)
    {
        const auto channel = [](int value) { return static_cast<float>(value) / 255.0f; };
        return vstg::Color(channel(color.red()), channel(color.green()), channel(color.blue()),
                           channel(color.alpha()));
    }

    QString usageSummary(const BulletEditorHost &host, vstg::data::DocumentType type,
                         const QString &id)
    {
        if (host.assets == nullptr || id.isEmpty()) return {};
        const QStringList usages = host.assets->usagesOf(type, id);
        if (usages.isEmpty()) { return host.tr("bullet.common.unused", "Not referenced yet"); }
        return usages.join(QStringLiteral(", "));
    }
} // namespace vstg::designer::bullet

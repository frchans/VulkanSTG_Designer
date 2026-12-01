#pragma once

// =============================================================================
// DanmakuSupport — header-only helpers shared by the Danmaku module files.
//
// Same conventions as the Stage module: the reusable framework widgets do the
// heavy lifting (PropertyGrid / TimelineWidget / ColorButton / Vector2Edit) and
// this header only contains the authoring glue for vstg::data::DanmakuPattern:
// the five-locale name editor, commit-on-finish editors, content-id combos and
// the snapshot undo command.
// =============================================================================

#include <QColor>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QUndoCommand>
#include <QVBoxLayout>
#include <QWidget>

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "framework/i18n/LanguageManager.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer::danmakueditor
{
    [[nodiscard]] inline QString qs(const std::string &value) { return QString::fromStdString(value); }

    [[nodiscard]] inline std::string toStd(const QString &value) { return value.toStdString(); }

    [[nodiscard]] inline QColor toQColor(const vstg::Color &color)
    {
        const auto channel = [](float value) { return static_cast<double>(vstg::clamp(value, 0.0f, 1.0f)); };
        return QColor::fromRgbF(channel(color.r), channel(color.g), channel(color.b), channel(color.a));
    }

    [[nodiscard]] inline vstg::Color toColor(const QColor &color)
    {
        return vstg::Color{
            static_cast<float>(color.redF()), static_cast<float>(color.greenF()),
            static_cast<float>(color.blueF()), static_cast<float>(color.alphaF())
        };
    }

    template<typename T>
    [[nodiscard]] T vgstgClamp(T value, T low, T high)
    {
        if (value < low) { return low; }
        if (value > high) { return high; }
        return value;
    }

    [[nodiscard]] inline QString tr(const LanguageManager &i18n, const char *key, const char *fallback)
    {
        if (key != nullptr && fallback != nullptr)
        {
            return i18n.translate(QString::fromLatin1(key), QString::fromUtf8(fallback));
        }
        if (key != nullptr) { return i18n.translate(QString::fromLatin1(key)); }
        return fallback != nullptr ? QString::fromUtf8(fallback) : QString();
    }

    // ---- localized name editor (five locales) ----------------------------------

    class LocaleFields final : public QWidget
    {
    public:
        explicit LocaleFields(const vstg::data::LocalizedText &value, QWidget *parent = nullptr)
            : QWidget(parent)
        {
            auto *layout = new QVBoxLayout(this);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(2);
            for (std::size_t index = 0; index < vstg::data::kLocales.size(); ++index)
            {
                auto *row = new QHBoxLayout();
                row->setContentsMargins(0, 0, 0, 0);
                row->setSpacing(6);
                auto *code = new QLabel(QString::fromLatin1(vstg::data::kLocales[index].data(),
                                                            static_cast<int>(
                                                                vstg::data::kLocales[index].size())),
                                        this);
                code->setMinimumWidth(40);
                code->setStyleSheet(QStringLiteral("color: palette(mid);"));
                auto *edit = new QLineEdit(this);
                edit->setClearButtonEnabled(true);
                row->addWidget(code);
                row->addWidget(edit, 1);
                layout->addLayout(row);
                edits_[index] = edit;
                QObject::connect(edit, &QLineEdit::editingFinished, this, [this]()
                {
                    if (onChanged_ != nullptr) { onChanged_(); }
                });
            }
            setValue(value);
        }

        void setValue(const vstg::data::LocalizedText &value)
        {
            for (std::size_t index = 0; index < edits_.size(); ++index)
            {
                const std::string locale(vstg::data::kLocales[index]);
                const auto found = value.byLocale.find(locale);
                edits_[index]->setText(found == value.byLocale.end() ? QString() : qs(found->second));
            }
        }

        [[nodiscard]] vstg::data::LocalizedText value() const
        {
            vstg::data::LocalizedText text;
            for (std::size_t index = 0; index < edits_.size(); ++index)
            {
                const std::string locale(vstg::data::kLocales[index]);
                const QString content = edits_[index]->text().trimmed();
                if (!content.isEmpty()) { text.set(locale, content.toStdString()); }
            }
            return text;
        }

        void setOnChanged(std::function<void()> callback) { onChanged_ = std::move(callback); }

    private:
        std::array<QLineEdit *, vstg::data::kLocales.size()> edits_{};
        std::function<void()> onChanged_{};
    };

    // ---- commit-on-finish editors ---------------------------------------------

    [[nodiscard]] inline QSpinBox *makeSpin(QWidget *parent, int value, int minimum, int maximum,
                                            std::function<void(int)> onChanged,
                                            const QString &suffix = QString(), bool live = true)
    {
        auto *spin = new QSpinBox(parent);
        spin->setRange(minimum, maximum);
        spin->setValue(vgstgClamp(value, minimum, maximum));
        spin->setKeyboardTracking(live);
        if (!suffix.isEmpty()) { spin->setSuffix(suffix); }
        QObject::connect(spin, &QSpinBox::valueChanged, spin,
                         [callback = std::move(onChanged)](int newValue) { if (callback) { callback(newValue); } });
        return spin;
    }

    [[nodiscard]] inline QLineEdit *makeLineEdit(QWidget *parent, const QString &value,
                                                 std::function<void(const QString &)> onCommit)
    {
        auto *edit = new QLineEdit(parent);
        edit->setText(value);
        QObject::connect(edit, &QLineEdit::editingFinished, edit,
                         [edit, callback = std::move(onCommit)]() { if (callback) { callback(edit->text()); } });
        return edit;
    }

    // ---- id combos -------------------------------------------------------------

    struct ComboEntry
    {
        QString id;
        QString label;
    };

    inline void fillIdCombo(QComboBox *combo, const QList<ComboEntry> &entries, const QString &current,
                            const QString &noneLabel)
    {
        combo->clear();
        if (!noneLabel.isNull()) { combo->addItem(noneLabel, QString()); }
        for (const ComboEntry &entry: entries) { combo->addItem(entry.label, entry.id); }
        int index = current.isEmpty() ? -1 : combo->findData(current);
        if (index < 0 && !current.isEmpty())
        {
            combo->addItem(current, current);
            index = combo->count() - 1;
        }
        if (index < 0) { index = 0; }
        combo->setCurrentIndex(index);
    }

    [[nodiscard]] inline QComboBox *makeIdCombo(QWidget *parent, const QList<ComboEntry> &entries,
                                                const QString &current, const QString &noneLabel,
                                                std::function<void(const QString &)> onChanged)
    {
        auto *combo = new QComboBox(parent);
        fillIdCombo(combo, entries, current, noneLabel);
        QObject::connect(combo, &QComboBox::currentIndexChanged, combo,
                         [combo, callback = std::move(onChanged)](int)
                         {
                             if (callback) { callback(combo->currentData().toString()); }
                         });
        return combo;
    }

    [[nodiscard]] inline QComboBox *makeTextureCombo(QWidget *parent, const QStringList &textures,
                                                     const QString &current,
                                                     std::function<void(const QString &)> onCommit)
    {
        auto *combo = new QComboBox(parent);
        combo->setEditable(true);
        combo->addItem(QString(), QString());
        for (const QString &texture: textures) { combo->addItem(texture, texture); }
        if (!current.isEmpty() && combo->findData(current) < 0) { combo->addItem(current, current); }
        const int index = current.isEmpty() ? 0 : combo->findData(current);
        combo->setCurrentIndex(index < 0 ? 0 : index);
        auto last = std::make_shared<QString>(current);
        const auto commit = [combo, callback = std::move(onCommit), last]()
        {
            const QString value = combo->currentText();
            if (value == *last) { return; }
            *last = value;
            if (callback) { callback(value); }
        };
        QObject::connect(combo, &QComboBox::activated, combo, [commit](int) { commit(); });
        if (QLineEdit *edit = combo->lineEdit(); edit != nullptr)
        {
            QObject::connect(edit, &QLineEdit::editingFinished, combo, [commit]() { commit(); });
        }
        return combo;
    }

    // ---- undo ------------------------------------------------------------------

    template<typename T>
    class SnapshotCommand final : public QUndoCommand
    {
    public:
        SnapshotCommand(T before, T after, std::function<void(const T &)> apply, bool *suppress)
            : before_(std::move(before)),
              after_(std::move(after)),
              apply_(std::move(apply)),
              suppress_(suppress) {}

        void undo() override { if (apply_) { apply_(before_); } }

        void redo() override
        {
            if (suppress_ != nullptr && *suppress_) { return; }
            if (apply_) { apply_(after_); }
        }

    private:
        T before_;
        T after_;
        std::function<void(const T &)> apply_;
        bool *suppress_{nullptr};
    };

    // ---- enum display names ----------------------------------------------------

    [[nodiscard]] inline QString emitterTypeName(const LanguageManager &i18n,
                                                 vstg::data::EmitterType type)
    {
        using vstg::data::EmitterType;
        switch (type)
        {
            case EmitterType::Ring: return tr(i18n, "danmaku.emitterType.ring", "Ring");
            case EmitterType::Fan: return tr(i18n, "danmaku.emitterType.fan", "Fan");
            case EmitterType::Aimed: return tr(i18n, "danmaku.emitterType.aimed", "Aimed");
            case EmitterType::Random: return tr(i18n, "danmaku.emitterType.random", "Random");
            case EmitterType::Spiral: return tr(i18n, "danmaku.emitterType.spiral", "Spiral");
            case EmitterType::Burst: return tr(i18n, "danmaku.emitterType.burst", "Burst");
            case EmitterType::Laser: return tr(i18n, "danmaku.emitterType.laser", "Laser");
        }
        return tr(i18n, "danmaku.emitterType.ring", "Ring");
    }

    [[nodiscard]] inline QString aimModeName(const LanguageManager &i18n, vstg::data::AimMode mode)
    {
        using vstg::data::AimMode;
        switch (mode)
        {
            case AimMode::None: return tr(i18n, "danmaku.aimMode.none", "None");
            case AimMode::Player: return tr(i18n, "danmaku.aimMode.player", "At player");
            case AimMode::PlayerLead: return tr(i18n, "danmaku.aimMode.playerLead", "At player (lead)");
            case AimMode::Fixed: return tr(i18n, "danmaku.aimMode.fixed", "Fixed angle");
            case AimMode::Random: return tr(i18n, "danmaku.aimMode.random", "Random");
        }
        return tr(i18n, "danmaku.aimMode.none", "None");
    }
} // namespace vstg::designer::danmakueditor

#pragma once

// =============================================================================
// StageSupport — small, header-only helpers shared by the Stage module files.
//
// The stage editor is built out of the reusable framework widgets
// (PropertyGrid, Vector2Edit, ColorButton, TimelineWidget). This header only
// adds the glue that is specific to authoring vstg::data::Stage documents:
//
//   * LocaleFields        — the five-locale LocalizedText editor row,
//   * makeSpin/makeLineEdit — commit-on-finish editors (avoid an undo snapshot
//                           for every keystroke),
//   * makeIdCombo         — combo boxes over content ids that keep unknown
//                           references intact ("(missing)" placeholder),
//   * SnapshotCommand<T>  — the once-undo-per-edit QUndoCommand template,
//   * tiny string/enum/colour conversion helpers.
//
// Everything user visible goes through LanguageManager::tr(key, fallback) so
// the catalogs can be generated from the fallbacks and the module keeps working
// in English before the catalogs land.
// =============================================================================

#include <QColor>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QUndoCommand>
#include <QVBoxLayout>
#include <QWidget>

#include <array>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "framework/i18n/LanguageManager.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer::stageditor
{
    // ---- conversions -----------------------------------------------------------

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

    [[nodiscard]] inline QString localeName(std::string_view locale)
    {
        return QString::fromLatin1(locale.data(), static_cast<int>(locale.size()));
    }

    // Small helper because QSpinBox needs a plain clamp before construction.
    template<typename T>
    [[nodiscard]] T vgstgClamp(T value, T low, T high)
    {
        if (value < low) { return low; }
        if (value > high) { return high; }
        return value;
    }

    // ---- i18n helper -----------------------------------------------------------

    [[nodiscard]] inline QString tr(const LanguageManager &i18n, const char *key, const char *fallback)
    {
        if (key != nullptr && fallback != nullptr)
        {
            return i18n.translate(QString::fromLatin1(key), QString::fromUtf8(fallback));
        }
        if (key != nullptr) { return i18n.translate(QString::fromLatin1(key)); }
        return fallback != nullptr ? QString::fromUtf8(fallback) : QString();
    }

    // ---- localized text editor (five locales) ----------------------------------

    // Compact vertical stack: locale code + line edit per shipped locale. Emits a
    // single change callback when a line edit is committed (editingFinished), which
    // keeps the undo stack readable.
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
                auto *code = new QLabel(localeName(vstg::data::kLocales[index]), this);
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
                edits_[index]->setText(found == value.byLocale.end()
                                           ? QString()
                                           : qs(found->second));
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

        void retranslate()
        {
            // Locale codes are not translated; kept for symmetry with other panels.
        }

    private:
        std::array<QLineEdit *, vstg::data::kLocales.size()> edits_{};
        std::function<void()> onChanged_{};
    };

    // ---- commit-on-finish editors ---------------------------------------------

    // QSpinBox that only reports committed values (Enter / focus loss) when
    // `live` is false. Structural edits (event ticks) use the delayed mode so a
    // full inspector rebuild never interrupts a multi-step edit.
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

    // QLineEdit that reports its value on editingFinished (not per keystroke).
    [[nodiscard]] inline QLineEdit *makeLineEdit(QWidget *parent, const QString &value,
                                                 std::function<void(const QString &)> onCommit,
                                                 const QString &placeholder = QString())
    {
        auto *edit = new QLineEdit(parent);
        edit->setText(value);
        if (!placeholder.isEmpty()) { edit->setPlaceholderText(placeholder); }
        QObject::connect(edit, &QLineEdit::editingFinished, edit,
                         [edit, callback = std::move(onCommit)]() { if (callback) { callback(edit->text()); } });
        return edit;
    }

    // Editable combo box used for free-form authored tags such as bgmStyle.
    [[nodiscard]] inline QComboBox *makeEditableCombo(QWidget *parent, const QStringList &items,
                                                      const QString &current,
                                                      std::function<void(const QString &)> onCommit)
    {
        auto *combo = new QComboBox(parent);
        combo->setEditable(true);
        combo->addItems(items);
        if (combo->findText(current) < 0 && !current.isEmpty()) { combo->addItem(current); }
        combo->setCurrentText(current);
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

    // ---- id combo boxes --------------------------------------------------------

    struct ComboEntry
    {
        QString id;
        QString label;
    };

    // Fills `combo` with content-id entries plus an optional "(none)" entry. When
    // the authored id is not part of the project it is preserved as a "(missing)"
    // entry so loading a broken reference never silently rewrites the document.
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

    // Editable texture picker: lists the project textures (content-relative paths)
    // and accepts hand-typed sprite ids for compatibility with runtime ids.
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

    // Snapshot-per-edit undo command. `apply` replaces the whole document (the
    // module re-fetches it by id and refreshes every panel). While the edit is
    // being pushed the stack calls redo() immediately; `suppress` lets the module
    // skip that redundant application (the change is already in the document).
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

    [[nodiscard]] inline QString eventTypeName(const LanguageManager &i18n,
                                               vstg::data::StageEventType type)
    {
        using vstg::data::StageEventType;
        switch (type)
        {
            case StageEventType::Wave: return tr(i18n, "stage.eventType.wave", "Wave");
            case StageEventType::Dialogue: return tr(i18n, "stage.eventType.dialogue", "Dialogue");
            case StageEventType::Boss: return tr(i18n, "stage.eventType.boss", "Boss");
            case StageEventType::Clear: return tr(i18n, "stage.eventType.clear", "Clear");
            case StageEventType::Music: return tr(i18n, "stage.eventType.music", "Music");
            case StageEventType::Effect: return tr(i18n, "stage.eventType.effect", "Effect");
            case StageEventType::SpellCard: return tr(i18n, "stage.eventType.spellCard", "Spell Card");
            case StageEventType::Wait: return tr(i18n, "stage.eventType.wait", "Wait");
        }
        return tr(i18n, "stage.eventType.unknown", "Event");
    }

    [[nodiscard]] inline QString enemyPathName(const LanguageManager &i18n,
                                               vstg::data::EnemyPath path)
    {
        using vstg::data::EnemyPath;
        switch (path)
        {
            case EnemyPath::LeftToRight: return tr(i18n, "stage.path.leftToRight", "Left to right");
            case EnemyPath::RightToLeft: return tr(i18n, "stage.path.rightToLeft", "Right to left");
            case EnemyPath::TopCenter: return tr(i18n, "stage.path.topCenter", "Top center");
            case EnemyPath::SineLeft: return tr(i18n, "stage.path.sineLeft", "Sine (left)");
            case EnemyPath::SineRight: return tr(i18n, "stage.path.sineRight", "Sine (right)");
            case EnemyPath::Custom: return tr(i18n, "stage.path.custom", "Custom");
        }
        return tr(i18n, "stage.path.custom", "Custom");
    }

    [[nodiscard]] inline QString difficultyName(const LanguageManager &i18n,
                                                vstg::data::Difficulty difficulty)
    {
        using vstg::data::Difficulty;
        switch (difficulty)
        {
            case Difficulty::Easy: return tr(i18n, "stage.difficulty.easy", "Easy");
            case Difficulty::Normal: return tr(i18n, "stage.difficulty.normal", "Normal");
            case Difficulty::Hard: return tr(i18n, "stage.difficulty.hard", "Hard");
            case Difficulty::Lunatic: return tr(i18n, "stage.difficulty.lunatic", "Lunatic");
        }
        return tr(i18n, "stage.difficulty.normal", "Normal");
    }
} // namespace vstg::designer::stageditor

#pragma once

// =============================================================================
// DialogSupport — small helpers shared by the Designer dialogs.
//
// This header is header-only and contains no QObject subclass, so it never
// needs a moc pass. It provides:
//
//   * TranslationBinder — registers widgets with an i18n key + English fallback
//     pair and re-applies every text on LanguageManager::localeChanged(). Every
//     dialog owns one binder, which is how the whole dialog set retranslates
//     live while it is open.
//   * restoreDialogGeometry()/saveDialogGeometry() — persist a dialog's size and
//     position in EditorSettings::moduleState("<moduleId>"), as required by the
//     dialog specification.
//   * Palette-aware error/warning colours: the dialogs use plain Qt widgets
//     (no ThemeManager dependency), so the helpers pick a readable tone from the
//     current QPalette. The values mirror ThemeManager's Error/Warning roles.
//   * Shortcut text helpers around QKeySequence::PortableText.
// =============================================================================

#include <QAbstractButton>
#include <QColor>
#include <QDialog>
#include <QGroupBox>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QPalette>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QWidget>

#include <functional>
#include <utility>
#include <vector>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/settings/EditorSettings.hpp"

namespace vstg::designer::dialogs
{
    // Translate an i18n key with an English fallback. Both are UTF-8 literals.
    [[nodiscard]] inline QString translatedText(const LanguageManager &i18n, const char *key,
                                                const char *fallback)
    {
        return i18n.translate(QString::fromUtf8(key), QString::fromUtf8(fallback));
    }

    // Display text for a list of portable key sequences ("Ctrl+S") using the
    // platform's native representation (menu style, e.g. "Cmd+S" on macOS).
    [[nodiscard]] inline QString nativeShortcutText(const QStringList &portableSequences)
    {
        QStringList parts;
        for (const QString &portable: portableSequences)
        {
            if (portable.isEmpty()) { continue; }
            const QKeySequence sequence = QKeySequence::fromString(portable, QKeySequence::PortableText);
            parts.append(sequence.isEmpty() ? portable : sequence.toString(QKeySequence::NativeText));
        }
        return parts.join(QStringLiteral(" / "));
    }

    // Portable ("Ctrl+S") representation, the format ShortcutManager persists.
    [[nodiscard]] inline QString portableShortcutText(const QKeySequence &sequence)
    {
        return sequence.toString(QKeySequence::PortableText);
    }

    // -----------------------------------------------------------------------------
    // TranslationBinder
    // -----------------------------------------------------------------------------
    //
    // Usage:
    //   binder_.bindWindowTitle(this, "dialog.about.title", "About ...");
    //   binder_.bindLabel(titleLabel_, "dialog.about.appName", "VulkanSTG Designer");
    //   ...
    //   connect(&i18n_, &LanguageManager::localeChanged, this, [this] { retranslateUi(); });
    // where retranslateUi() starts with binder_.retranslate().
    class TranslationBinder final
    {
    public:
        explicit TranslationBinder(const LanguageManager &i18n) : i18n_(i18n) {}

        // Generic binding: `apply` receives the translated text.
        void bind(std::function<void(const QString &)> apply, const char *key, const char *fallback)
        {
            entries_.push_back(Entry{
                std::move(apply), QString::fromUtf8(key),
                QString::fromUtf8(fallback)
            });
            entries_.back().apply(i18n_.translate(entries_.back().key, entries_.back().fallback));
        }

        void bindWindowTitle(QDialog *dialog, const char *key, const char *fallback)
        {
            if (dialog == nullptr) { return; }
            bind([dialog](const QString &text) { dialog->setWindowTitle(text); }, key, fallback);
        }

        void bindLabel(QLabel *label, const char *key, const char *fallback)
        {
            if (label == nullptr) { return; }
            bind([label](const QString &text) { label->setText(text); }, key, fallback);
        }

        void bindButton(QAbstractButton *button, const char *key, const char *fallback)
        {
            if (button == nullptr) { return; }
            bind([button](const QString &text) { button->setText(text); }, key, fallback);
        }

        void bindGroupBox(QGroupBox *box, const char *key, const char *fallback)
        {
            if (box == nullptr) { return; }
            bind([box](const QString &text) { box->setTitle(text); }, key, fallback);
        }

        void bindTab(QTabWidget *tabs, int index, const char *key, const char *fallback)
        {
            if (tabs == nullptr) { return; }
            bind([tabs, index](const QString &text) { tabs->setTabText(index, text); }, key, fallback);
        }

        // Re-applies every registered translation (call from retranslateUi()).
        void retranslate() { for (Entry &entry: entries_) { entry.apply(i18n_.translate(entry.key, entry.fallback)); } }

        [[nodiscard]] const LanguageManager &languageManager() const { return i18n_; }

    private:
        struct Entry
        {
            std::function<void(const QString &)> apply;
            QString key;
            QString fallback;
        };

        const LanguageManager &i18n_;
        std::vector<Entry> entries_;
    };

    // -----------------------------------------------------------------------------
    // Geometry persistence
    // -----------------------------------------------------------------------------

    // Restores the dialog geometry stored in EditorSettings::moduleState(moduleId).
    // Does nothing when no state has been stored yet or no EditorSettings is
    // available (dialogs are usable standalone, e.g. in tests).
    inline void restoreDialogGeometry(QDialog &dialog, const EditorSettings *settings,
                                      const QString &moduleId)
    {
        if (settings == nullptr) { return; }
        const QJsonObject state = settings->moduleState(moduleId);
        const int width = state.value(QStringLiteral("width")).toInt(0);
        const int height = state.value(QStringLiteral("height")).toInt(0);
        if (width >= 240 && height >= 160) { dialog.resize(width, height); }
        if (state.contains(QStringLiteral("x")) && state.contains(QStringLiteral("y")))
        {
            dialog.move(state.value(QStringLiteral("x")).toInt(), state.value(QStringLiteral("y")).toInt());
        }
    }

    // Stores the dialog geometry in EditorSettings::moduleState(moduleId) and
    // persists the settings file. Other keys already in the module state (e.g. a
    // remembered tab index or last-used directory) are preserved.
    inline void saveDialogGeometry(const QDialog &dialog, EditorSettings *settings,
                                   const QString &moduleId)
    {
        if (settings == nullptr) { return; }
        QJsonObject state = settings->moduleState(moduleId);
        state.insert(QStringLiteral("width"), dialog.width());
        state.insert(QStringLiteral("height"), dialog.height());
        state.insert(QStringLiteral("x"), dialog.x());
        state.insert(QStringLiteral("y"), dialog.y());
        settings->setModuleState(moduleId, state);
        settings->save();
    }

    // -----------------------------------------------------------------------------
    // Palette-aware status colours
    // -----------------------------------------------------------------------------
    //
    // Dialogs use standard widgets, so palette() already follows ThemeManager's
    // dark/light palettes. These helpers pick a readable tone for both themes; the
    // values mirror the Error/Warning/Success roles of the ThemeManager palettes.
    [[nodiscard]] inline bool isDarkPalette(const QWidget &widget)
    {
        return widget.palette().color(QPalette::Window).lightness() < 128;
    }

    [[nodiscard]] inline QColor dialogErrorColor(const QWidget &widget)
    {
        return isDarkPalette(widget) ? QColor(0xff, 0x6b, 0x6b) : QColor(0xd0, 0x2f, 0x3f);
    }

    [[nodiscard]] inline QColor dialogWarningColor(const QWidget &widget)
    {
        return isDarkPalette(widget) ? QColor(0xff, 0xc2, 0x4d) : QColor(0xb9, 0x7a, 0x00);
    }

    [[nodiscard]] inline QColor dialogSuccessColor(const QWidget &widget)
    {
        return isDarkPalette(widget) ? QColor(0x54, 0xd6, 0x8a) : QColor(0x1f, 0x9b, 0x5d);
    }

    // Translucent red used to flag conflicting shortcut rows; reads fine on both
    // themes because it is mixed over the table base colour.
    [[nodiscard]] inline QColor dialogConflictBackground(const QWidget &widget)
    {
        QColor colour = dialogErrorColor(widget);
        colour.setAlpha(isDarkPalette(widget) ? 56 : 36);
        return colour;
    }

    // Translated name of a ShortcutManager category ("file" -> "File" / "文件").
    // Missing catalog entries fall back to the capitalised raw id.
    [[nodiscard]] inline QString shortcutCategoryText(const LanguageManager &i18n,
                                                      const QString &category)
    {
        const QString capitalised = category.isEmpty()
                                        ? category
                                        : category.left(1).toUpper() + category.mid(1);
        return i18n.translate(QStringLiteral("dialog.shortcuts.category.%1").arg(category), capitalised);
    }
} // namespace vstg::designer::dialogs

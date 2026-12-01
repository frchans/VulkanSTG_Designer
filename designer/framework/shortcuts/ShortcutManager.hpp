#pragma once

// =============================================================================
// ShortcutManager — one source of truth for every Designer command.
//
// * Modern defaults: every action ships with a familiar, conflict-free key
//   sequence (see defineStandardActions()).
// * Custom shortcuts: the user can rebind any action; overrides are persisted in
//   EditorSettings and conflict-checked in real time.
// * Display: menus/toolbars are built from these QActions, so the active
//   shortcut is always shown next to the command, and a searchable cheat-sheet
//   dialog lists everything.
// * Restore defaults: per action, per category or globally.
// =============================================================================

#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

class QAction;

namespace vstg::designer
{
    class EditorSettings;
    class LanguageManager;

    struct ShortcutSpec
    {
        QString id;
        QString category;
        QString titleKey; // i18n key for the command name
        QString descriptionKey; // i18n key for the longer description (optional)
        QString titleFallback; // English label derived from the id (catalog key)
        QString descriptionFallback;
        QStringList defaults; // portable key sequence strings, e.g. "Ctrl+S"
        QStringList current; // effective bindings (first = primary)
    };

    struct ShortcutConflict
    {
        QString firstId;
        QString secondId;
        QString sequence;
    };

    class ShortcutManager : public QObject
    {
        Q_OBJECT

    public:
        ShortcutManager(EditorSettings &settings, LanguageManager &i18n, QObject *parent = nullptr);

        // Registers the built-in Designer commands (File/Edit/View/Playback/Project/Tools/Help).
        void defineStandardActions();

        // Adds module-defined commands. Safe to call before or after actions exist.
        void defineAction(const QString &id, const QString &category, const QString &titleKey,
                          const QStringList &defaults, const QString &descriptionKey = QString());

        void defineAction(const QString &id, const QString &category, const QString &titleKey,
                          const QKeySequence &defaultKey, const QString &descriptionKey = QString());

        // Creates (once) the QAction for a command id and applies its shortcut/text.
        QAction *ensureAction(const QString &id, QObject *parent);

        [[nodiscard]] QAction *action(const QString &id) const;

        [[nodiscard]] QKeySequence primary(const QString &id) const;

        [[nodiscard]] QString shortcutText(const QString &id) const;

        [[nodiscard]] bool isRegistered(const QString &id) const;

        // Customization
        bool setShortcut(const QString &id, const QKeySequence &sequence, QString *error = nullptr);

        bool setShortcuts(const QString &id, const QStringList &sequences, QString *error = nullptr);

        bool clearShortcuts(const QString &id);

        void resetAction(const QString &id);

        void resetCategory(const QString &category);

        void resetAll();

        [[nodiscard]] QList<ShortcutSpec> specs() const;

        [[nodiscard]] QList<ShortcutSpec> specsInCategory(const QString &category) const;

        [[nodiscard]] QStringList categories() const;

        [[nodiscard]] QList<ShortcutConflict> conflicts() const;

        void retranslateActions();

        void loadFromSettings();

        void saveToSettings();

        signals:


        void shortcutsChanged();

        void shortcutApplied(const QString &id, const QString &sequenceText);

    private:
        [[nodiscard]] ShortcutSpec *findSpec(const QString &id);

        [[nodiscard]] const ShortcutSpec *findSpec(const QString &id) const;

        void applyToAction(const ShortcutSpec &spec);

        [[nodiscard]] QStringList overridesJson(const ShortcutSpec &spec) const;

        EditorSettings &settings_;
        LanguageManager &i18n_;
        QList<ShortcutSpec> specs_;
        QHash<QString, QAction *> actions_;
        bool loading_{false};
    };
} // namespace vstg::designer

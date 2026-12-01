// =============================================================================
// TestShortcuts — coverage for framework/shortcuts/ShortcutManager.
//
// Covers the standard command registry, QAction creation/application, shortcut
// text and primary-key reporting, customization (apply/clear/reset) with
// persistence into EditorSettings, conflict refusal (including that a refused
// assignment leaves the previous binding intact), conflict detection after
// hand-edited overrides and the settings round-trip.
//
// QKeySequence values are compared in PortableText form so the assertions are
// platform independent (on macOS NativeText renders Cmd as "⌘" while the stored
// overrides are always portable text).
// =============================================================================

#include "TestHarness.hpp"

#include "framework/i18n/LanguageManager.hpp"
#include "framework/settings/EditorSettings.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"

#include <QAction>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeySequence>
#include <QObject>
#include <QString>
#include <QStringList>

namespace
{
    using vstg::designer::EditorSettings;
    using vstg::designer::LanguageManager;
    using vstg::designer::ShortcutConflict;
    using vstg::designer::ShortcutManager;
    using vstg::designer::ShortcutSpec;

    const QStringList kCategories = {
        QStringLiteral("file"), QStringLiteral("edit"), QStringLiteral("view"),
        QStringLiteral("playback"), QStringLiteral("project"), QStringLiteral("tools"),
        QStringLiteral("help"),
    };

    QString settingsFilePath() { return EditorSettings::settingsFilePath(); }

    // Settings overrides are persisted by setShortcut/reset*; keep the test-mode
    // config directory clean between tests.
    struct SettingsFileGuard
    {
        SettingsFileGuard() { QFile::remove(settingsFilePath()); }
        ~SettingsFileGuard() { QFile::remove(settingsFilePath()); }

        SettingsFileGuard(const SettingsFileGuard &) = delete;

        SettingsFileGuard &operator=(const SettingsFileGuard &) = delete;
    };

    QString portable(const QKeySequence &sequence) { return sequence.toString(QKeySequence::PortableText); }

    QKeySequence portableSequence(const char *text)
    {
        return QKeySequence::fromString(QString::fromLatin1(text), QKeySequence::PortableText);
    }


    // Settings + i18n + a manager with the built-in standard actions registered.
    struct Fixture
    {
        Fixture() { manager.defineStandardActions(); }

        EditorSettings settings;
        LanguageManager i18n;
        ShortcutManager manager{settings, i18n};
    };

    int categoryIndex(const QString &category) { return static_cast<int>(kCategories.indexOf(category)); }
} // namespace

TEST (shortcuts_standard_actions_registered)
{
    Fixture fixture;
    const QList<ShortcutSpec> specs = fixture.manager.specs();
    EXPECT_EQ(static_cast<int>(specs.size()), 54);

    EXPECT_EQ(fixture.manager.categories(), kCategories);
    EXPECT_EQ(static_cast<int>(fixture.manager.specsInCategory(QStringLiteral("file")).size()), 8);
    EXPECT_EQ(static_cast<int>(fixture.manager.specsInCategory(QStringLiteral("edit")).size()), 9);
    EXPECT_EQ(static_cast<int>(fixture.manager.specsInCategory(QStringLiteral("view")).size()), 13);
    EXPECT_EQ(static_cast<int>(fixture.manager.specsInCategory(QStringLiteral("playback")).size()), 7);
    EXPECT_EQ(static_cast<int>(fixture.manager.specsInCategory(QStringLiteral("project")).size()), 9);
    EXPECT_EQ(static_cast<int>(fixture.manager.specsInCategory(QStringLiteral("tools")).size()), 5);
    EXPECT_EQ(static_cast<int>(fixture.manager.specsInCategory(QStringLiteral("help")).size()), 3);

    // The documented command ids from the module guide.
    const char *const documentedIds[] = {
        "file.newProject", "file.openProject", "file.save", "file.saveAll",
        "file.saveAs", "file.closeProject", "file.quit", "edit.undo",
        "edit.redo", "edit.cut", "edit.copy", "edit.paste",
        "edit.delete", "edit.duplicate", "edit.rename", "edit.find",
        "view.projectPanel", "view.timelinePanel", "view.focusCanvas", "view.zoomIn",
        "view.canvasGrid", "view.canvasSafeArea", "view.canvasScreenshot", "view.fullscreen",
        "playback.playPause", "playback.restart", "playback.step", "playback.seekStart",
        "playback.seekEnd", "project.validate", "project.build", "project.run",
        "project.cleanBuild", "tools.settings", "tools.shortcutEditor", "tools.quickSwitch",
        "tools.latexReference", "help.manual", "help.shortcutCheatSheet", "help.about",
    };
    for (const char *id: documentedIds) { EXPECT_TRUE(fixture.manager.isRegistered(QString::fromLatin1(id))); }

    // Every spec has an identity, a category from the documented list and a
    // non-empty title key; specs() is grouped in category order.
    int previousCategory = -1;
    for (const ShortcutSpec &spec: specs)
    {
        EXPECT_FALSE(spec.id.isEmpty());
        EXPECT_FALSE(spec.titleKey.isEmpty());
        EXPECT_TRUE(kCategories.contains(spec.category));
        const int index = categoryIndex(spec.category);
        EXPECT_TRUE(index >= previousCategory);
        previousCategory = index;
    }
    EXPECT_EQ(specs.first().category, QStringLiteral("file"));
    EXPECT_EQ(specs.last().category, QStringLiteral("help"));

    // Defaults reflect the documented conventions.
    const auto defaultsOf = [&fixture](const QString &id) -> QStringList
    {
        for (const ShortcutSpec &spec: fixture.manager.specs()) { if (spec.id == id) return spec.defaults; }
        return {};
    };
    EXPECT_EQ(defaultsOf(QStringLiteral("file.save")), QStringList{QStringLiteral("Ctrl+S")});
    EXPECT_EQ(defaultsOf(QStringLiteral("edit.undo")), QStringList{QStringLiteral("Ctrl+Z")});
    EXPECT_EQ(defaultsOf(QStringLiteral("view.canvasGrid")), QStringList{QStringLiteral("Ctrl+G")});
    EXPECT_EQ(defaultsOf(QStringLiteral("playback.playPause")), QStringList{QStringLiteral("Space")});
    EXPECT_EQ(defaultsOf(QStringLiteral("project.build")), QStringList{QStringLiteral("Ctrl+B")});
    EXPECT_EQ(defaultsOf(QStringLiteral("tools.settings")), QStringList{QStringLiteral("Ctrl+,")});
    EXPECT_EQ(defaultsOf(QStringLiteral("help.manual")), QStringList{QStringLiteral("F1")});
    // A multi-chord default is stored as one portable sequence string.
    EXPECT_EQ(defaultsOf(QStringLiteral("tools.shortcutEditor")),
              QStringList{QStringLiteral("Ctrl+K, Ctrl+S")});
    EXPECT_TRUE(defaultsOf(QStringLiteral("file.openRecent")).isEmpty());
    EXPECT_TRUE(defaultsOf(QStringLiteral("help.about")).isEmpty());

    // The shipped defaults must not collide with each other.
    EXPECT_TRUE(fixture.manager.conflicts().isEmpty());
}

TEST (shortcuts_ensure_action)
{
    Fixture fixture;
    QObject parent;

    QAction *action = fixture.manager.ensureAction(QStringLiteral("file.save"), &parent);
    CHECK(action != nullptr);
    EXPECT_EQ(action->parent(), &parent);
    EXPECT_EQ(fixture.manager.action(QStringLiteral("file.save")), action);
    // ensureAction is idempotent: the same QAction is returned again.
    EXPECT_EQ(fixture.manager.ensureAction(QStringLiteral("file.save"), &parent), action);
    EXPECT_EQ(static_cast<int>(action->shortcuts().size()), 1);
    EXPECT_EQ(portable(action->shortcut()), QStringLiteral("Ctrl+S"));
    EXPECT_EQ(action->shortcutContext(), Qt::WindowShortcut);
    EXPECT_FALSE(action->text().isEmpty());
    EXPECT_TRUE(action->toolTip().contains(fixture.manager.shortcutText(QStringLiteral("file.save"))));

    EXPECT_EQ(fixture.manager.action(QStringLiteral("no.such.action")), nullptr);
    EXPECT_EQ(fixture.manager.ensureAction(QStringLiteral("no.such.action"), &parent), nullptr);

    // Actions are created on demand only; the manager starts with none.
    Fixture fresh;
    EXPECT_EQ(fresh.manager.action(QStringLiteral("file.save")), nullptr);
}

TEST (shortcuts_shortcut_text_and_primary)
{
    SettingsFileGuard guard;
    Fixture fixture;

    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("file.save"))),
              QStringLiteral("Ctrl+S"));
    const QString expectedNative =
            portableSequence("Ctrl+S").toString(QKeySequence::NativeText);
    EXPECT_EQ(fixture.manager.shortcutText(QStringLiteral("file.save")), expectedNative);
    EXPECT_FALSE(fixture.manager.shortcutText(QStringLiteral("file.save")).isEmpty());

    // A multi-chord default (one portable sequence holding two chords) is exposed
    // as a single primary sequence and displayed with the native separator.
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("tools.shortcutEditor"))),
              QStringLiteral("Ctrl+K, Ctrl+S"));
    EXPECT_EQ(fixture.manager.shortcutText(QStringLiteral("tools.shortcutEditor")),
              portableSequence("Ctrl+K, Ctrl+S").toString(QKeySequence::NativeText));

    // Multiple alternative bindings are joined with " / " in the display text;
    // the first entry is the primary binding.
    CHECK(fixture.manager.setShortcuts(QStringLiteral("file.save"),
                                       QStringList{QStringLiteral("F9"), QStringLiteral("F10")}));
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("file.save"))),
              QStringLiteral("F9"));
    const QString alternatives =
            fixture.manager.shortcutText(QStringLiteral("file.save"));
    EXPECT_TRUE(alternatives.contains(QStringLiteral(" / ")));
    EXPECT_TRUE(alternatives.contains(
        portableSequence("F9").toString(QKeySequence::NativeText)));
    EXPECT_TRUE(alternatives.contains(
        portableSequence("F10").toString(QKeySequence::NativeText)));
    fixture.manager.resetAll();

    // Actions without a default binding report empty values.
    EXPECT_TRUE(fixture.manager.primary(QStringLiteral("file.openRecent")).isEmpty());
    EXPECT_TRUE(fixture.manager.shortcutText(QStringLiteral("file.openRecent")).isEmpty());
    // Unknown ids behave like unbound commands.
    EXPECT_TRUE(fixture.manager.primary(QStringLiteral("no.such.action")).isEmpty());
    EXPECT_TRUE(fixture.manager.shortcutText(QStringLiteral("no.such.action")).isEmpty());
}

TEST (shortcuts_set_shortcut_applies_and_persists)
{
    SettingsFileGuard guard;
    Fixture fixture;
    QObject parent;
    QAction *action = fixture.manager.ensureAction(QStringLiteral("file.save"), &parent);
    CHECK(action != nullptr);

    int changedCount = 0;
    int appliedCount = 0;
    QString appliedId;
    QString appliedText;
    QObject::connect(&fixture.manager, &ShortcutManager::shortcutsChanged,
                     [&changedCount]() { ++changedCount; });
    QObject::connect(&fixture.manager, &ShortcutManager::shortcutApplied,
                     [&appliedCount, &appliedId, &appliedText](const QString &id, const QString &text)
                     {
                         ++appliedCount;
                         appliedId = id;
                         appliedText = text;
                     });

    QString error;
    CHECK(fixture.manager.setShortcut(QStringLiteral("file.save"),
                                      portableSequence("F9"), &error));
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("file.save"))), QStringLiteral("F9"));
    EXPECT_EQ(static_cast<int>(action->shortcuts().size()), 1);
    EXPECT_EQ(portable(action->shortcut()), QStringLiteral("F9"));
    EXPECT_EQ(changedCount, 1);
    EXPECT_EQ(appliedCount, 1);
    EXPECT_EQ(appliedId, QStringLiteral("file.save"));
    EXPECT_EQ(appliedText, fixture.manager.shortcutText(QStringLiteral("file.save")));

    // The override is persisted into EditorSettings (and saved to disk).
    const QJsonObject overrides = fixture.settings.shortcutOverrides();
    CHECK(overrides.contains(QStringLiteral("file.save")));
    const QJsonArray stored = overrides.value(QStringLiteral("file.save")).toArray();
    EXPECT_EQ(static_cast<int>(stored.size()), 1);
    EXPECT_EQ(stored.at(0).toString(), QStringLiteral("F9"));
    EXPECT_TRUE(QFile::exists(settingsFilePath()));

    // A new manager over the same settings picks the override up.
    ShortcutManager reloaded(fixture.settings, fixture.i18n);
    reloaded.defineStandardActions();
    EXPECT_EQ(portable(reloaded.primary(QStringLiteral("file.save"))), QStringLiteral("F9"));

    // A fresh settings instance loaded from disk does too.
    EditorSettings loaded;
    loaded.load();
    ShortcutManager fromDisk(loaded, fixture.i18n);
    fromDisk.defineStandardActions();
    EXPECT_EQ(portable(fromDisk.primary(QStringLiteral("file.save"))), QStringLiteral("F9"));
}

TEST (shortcuts_conflicting_assignment_refused)
{
    Fixture fixture;
    QObject parent;
    QAction *undoAction = fixture.manager.ensureAction(QStringLiteral("edit.undo"), &parent);
    CHECK(undoAction != nullptr);
    const QString originalPrimary =
            portable(fixture.manager.primary(QStringLiteral("edit.undo")));

    QString error;
    // Ctrl+S already belongs to file.save.
    CHECK(!fixture.manager.setShortcuts(QStringLiteral("edit.undo"),
                                        QStringList{QStringLiteral("Ctrl+S")}, &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_TRUE(error.contains(QStringLiteral("uses")));
    // The refused assignment leaves the previous binding untouched.
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("edit.undo"))), originalPrimary);
    EXPECT_EQ(portable(undoAction->shortcut()), originalPrimary);
    EXPECT_FALSE(fixture.settings.shortcutOverrides().contains(QStringLiteral("edit.undo")));

    // Also via the QKeySequence overload (F2 is edit.rename).
    error.clear();
    CHECK(!fixture.manager.setShortcut(QStringLiteral("edit.undo"),
                                       portableSequence("F2"), &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("edit.undo"))), originalPrimary);

    // And the other direction: file.save cannot steal undo's Ctrl+Z.
    error.clear();
    CHECK(!fixture.manager.setShortcuts(QStringLiteral("file.save"),
                                        QStringList{QStringLiteral("Ctrl+Z")}, &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("file.save"))),
              QStringLiteral("Ctrl+S"));
}

TEST (shortcuts_clear_shortcuts_unbinds)
{
    SettingsFileGuard guard;
    Fixture fixture;
    QObject parent;
    QAction *action = fixture.manager.ensureAction(QStringLiteral("file.save"), &parent);
    CHECK(action != nullptr);

    CHECK(fixture.manager.setShortcut(QStringLiteral("file.save"), portableSequence("F9")));
    CHECK(fixture.manager.clearShortcuts(QStringLiteral("file.save")));
    EXPECT_TRUE(fixture.manager.primary(QStringLiteral("file.save")).isEmpty());
    EXPECT_TRUE(fixture.manager.shortcutText(QStringLiteral("file.save")).isEmpty());
    EXPECT_TRUE(action->shortcuts().isEmpty());

    // An explicit unbind is stored as an empty array so it survives a reload.
    const QJsonObject overrides = fixture.settings.shortcutOverrides();
    CHECK(overrides.contains(QStringLiteral("file.save")));
    EXPECT_TRUE(overrides.value(QStringLiteral("file.save")).toArray().isEmpty());

    ShortcutManager reloaded(fixture.settings, fixture.i18n);
    reloaded.defineStandardActions();
    EXPECT_TRUE(reloaded.primary(QStringLiteral("file.save")).isEmpty());
}

TEST (shortcuts_reset_action_category_and_all)
{
    SettingsFileGuard guard;
    Fixture fixture;
    QObject parent;
    QAction *saveAction = fixture.manager.ensureAction(QStringLiteral("file.save"), &parent);
    QAction *undoAction = fixture.manager.ensureAction(QStringLiteral("edit.undo"), &parent);
    QAction *zoomAction = fixture.manager.ensureAction(QStringLiteral("view.zoomIn"), &parent);
    CHECK(saveAction != nullptr);
    CHECK(undoAction != nullptr);
    CHECK(zoomAction != nullptr);

    CHECK(fixture.manager.setShortcut(QStringLiteral("file.save"), portableSequence("F9")));
    CHECK(fixture.manager.setShortcut(QStringLiteral("edit.undo"), portableSequence("F8")));
    CHECK(fixture.manager.setShortcut(QStringLiteral("view.zoomIn"), portableSequence("F7")));
    EXPECT_EQ(static_cast<int>(fixture.settings.shortcutOverrides().size()), 3);

    fixture.manager.resetAction(QStringLiteral("file.save"));
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("file.save"))),
              QStringLiteral("Ctrl+S"));
    EXPECT_EQ(portable(saveAction->shortcut()), QStringLiteral("Ctrl+S"));
    EXPECT_FALSE(fixture.settings.shortcutOverrides().contains(QStringLiteral("file.save")));

    fixture.manager.resetCategory(QStringLiteral("view"));
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("view.zoomIn"))),
              QStringLiteral("Ctrl+="));
    EXPECT_EQ(portable(zoomAction->shortcut()), QStringLiteral("Ctrl+="));
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("view.canvasGrid"))),
              QStringLiteral("Ctrl+G"));
    EXPECT_FALSE(fixture.settings.shortcutOverrides().contains(QStringLiteral("view.zoomIn")));
    // Other categories keep their overrides.
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("edit.undo"))), QStringLiteral("F8"));

    fixture.manager.resetAll();
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("edit.undo"))),
              QStringLiteral("Ctrl+Z"));
    EXPECT_EQ(portable(undoAction->shortcut()), QStringLiteral("Ctrl+Z"));
    EXPECT_TRUE(fixture.settings.shortcutOverrides().isEmpty());

    // Resetting unknown ids/categories is a safe no-op.
    fixture.manager.resetAction(QStringLiteral("no.such.action"));
    fixture.manager.resetCategory(QStringLiteral("no.such.category"));
    EXPECT_TRUE(fixture.manager.conflicts().isEmpty());
}

TEST (shortcuts_defining_custom_actions)
{
    Fixture fixture;
    QObject parent;

    const int standardCount = static_cast<int>(fixture.manager.specs().size());
    fixture.manager.defineAction(QStringLiteral("custom.command"), QStringLiteral("tools"),
                                 QStringLiteral("custom.command.title"),
                                 QStringList{QStringLiteral("Ctrl+Alt+F6")});
    EXPECT_TRUE(fixture.manager.isRegistered(QStringLiteral("custom.command")));
    EXPECT_EQ(static_cast<int>(fixture.manager.specs().size()), standardCount + 1);
    EXPECT_EQ(static_cast<int>(
                  fixture.manager.specsInCategory(QStringLiteral("tools")).size()),
              6);

    QAction *custom = fixture.manager.ensureAction(QStringLiteral("custom.command"), &parent);
    CHECK(custom != nullptr);
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("custom.command"))),
              QStringLiteral("Ctrl+Alt+F6"));

    // Duplicate ids and empty ids are ignored.
    fixture.manager.defineAction(QStringLiteral("custom.command"), QStringLiteral("tools"),
                                 QStringLiteral("custom.ignored"), QStringList{QStringLiteral("F5")});
    EXPECT_EQ(static_cast<int>(fixture.manager.specs().size()), standardCount + 1);
    fixture.manager.defineAction(QString(), QStringLiteral("tools"), QStringLiteral("ignored"),
                                 QStringList{QStringLiteral("F4")});
    EXPECT_EQ(static_cast<int>(fixture.manager.specs().size()), standardCount + 1);

    // The QKeySequence overload stores the portable text.
    fixture.manager.defineAction(QStringLiteral("custom.qkey"), QStringLiteral("tools"),
                                 QStringLiteral("custom.qkey.title"),
                                 portableSequence("Ctrl+Alt+F7"));
    const QList<ShortcutSpec> toolsSpecs =
            fixture.manager.specsInCategory(QStringLiteral("tools"));
    QStringList qkeyDefaults;
    for (const ShortcutSpec &spec: toolsSpecs)
    {
        if (spec.id == QStringLiteral("custom.qkey")) qkeyDefaults = spec.defaults;
    }
    EXPECT_EQ(qkeyDefaults, QStringList{QStringLiteral("Ctrl+Alt+F7")});

    // resetAll also restores module-defined defaults.
    CHECK(fixture.manager.setShortcut(QStringLiteral("custom.command"),
                                      portableSequence("F3")));
    fixture.manager.resetAll();
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("custom.command"))),
              QStringLiteral("Ctrl+Alt+F6"));
}

TEST (shortcuts_load_from_settings_round_trip)
{
    SettingsFileGuard guard;
    Fixture fixture;

    QJsonObject overrides;
    overrides.insert(QStringLiteral("file.save"),
                     QJsonArray{QStringLiteral("Ctrl+Alt+F5")});
    overrides.insert(QStringLiteral("edit.undo"), QJsonArray{});
    fixture.settings.setShortcutOverrides(overrides);

    ShortcutManager manager(fixture.settings, fixture.i18n);
    manager.defineStandardActions();
    EXPECT_EQ(portable(manager.primary(QStringLiteral("file.save"))),
              QStringLiteral("Ctrl+Alt+F5"));
    // Empty override array means "explicitly unbound".
    EXPECT_TRUE(manager.primary(QStringLiteral("edit.undo")).isEmpty());
    // Every other command keeps its default.
    EXPECT_EQ(portable(manager.primary(QStringLiteral("view.canvasGrid"))),
              QStringLiteral("Ctrl+G"));
    EXPECT_TRUE(manager.conflicts().isEmpty());

    // QActions created after loading also reflect the overrides.
    QObject parent;
    QAction *action = manager.ensureAction(QStringLiteral("file.save"), &parent);
    CHECK(action != nullptr);
    EXPECT_EQ(portable(action->shortcut()), QStringLiteral("Ctrl+Alt+F5"));
}

TEST (shortcuts_conflicts_detected_after_manual_overrides)
{
    Fixture fixture;
    EXPECT_TRUE(fixture.manager.conflicts().isEmpty());

    // A hand-edited settings file can introduce a conflict; conflicts() reports
    // it rather than silently hiding it (loadFromSettings does not validate).
    QJsonObject overrides;
    overrides.insert(QStringLiteral("file.save"), QJsonArray{QStringLiteral("F2")});
    fixture.settings.setShortcutOverrides(overrides);
    fixture.manager.loadFromSettings();

    const QList<ShortcutConflict> conflicts = fixture.manager.conflicts();
    CHECK_EQ(static_cast<int>(conflicts.size()), 1);
    EXPECT_EQ(conflicts.first().firstId, QStringLiteral("file.save"));
    EXPECT_EQ(conflicts.first().secondId, QStringLiteral("edit.rename"));
    EXPECT_EQ(conflicts.first().sequence, QStringLiteral("F2"));

    fixture.settings.setShortcutOverrides(QJsonObject{});
    fixture.manager.loadFromSettings();
    EXPECT_TRUE(fixture.manager.conflicts().isEmpty());
    EXPECT_EQ(portable(fixture.manager.primary(QStringLiteral("file.save"))),
              QStringLiteral("Ctrl+S"));
}

TEST (shortcuts_unknown_action_handling)
{
    Fixture fixture;
    QString error;
    CHECK(!fixture.manager.setShortcuts(QStringLiteral("no.such.action"),
                                        QStringList{QStringLiteral("F1")}, &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_TRUE(error.contains(QStringLiteral("unknown action")));

    error.clear();
    CHECK(!fixture.manager.setShortcut(QStringLiteral("no.such.action"),
                                       portableSequence("F1"), &error));
    EXPECT_FALSE(error.isEmpty());

    EXPECT_FALSE(fixture.manager.clearShortcuts(QStringLiteral("no.such.action")));
    EXPECT_FALSE(fixture.manager.isRegistered(QStringLiteral("no.such.action")));
    fixture.manager.resetAction(QStringLiteral("no.such.action"));
    fixture.manager.resetCategory(QStringLiteral("no.such.category"));
    EXPECT_EQ(fixture.manager.action(QStringLiteral("no.such.action")), nullptr);
}

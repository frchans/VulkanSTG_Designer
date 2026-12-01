// =============================================================================
// TestSettings — coverage for framework/settings/EditorSettings.
//
// EditorSettings persists the Designer preferences as JSON in the application
// config directory. The tests exercise the in-memory defaults/setters/restore
// logic and the real save()/load() JSON round-trip; the on-disk location is
// redirected by TestMain through QStandardPaths test mode, and every test that
// touches the file verifies that redirection before writing so a broken test
// environment can never overwrite a developer's real Designer settings.
// =============================================================================

#include "TestHarness.hpp"

#include "framework/settings/EditorSettings.hpp"

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace
{
    using vstg::designer::EditorSettings;

    QString settingsFilePath() { return EditorSettings::settingsFilePath(); }

    bool settingsAreIsolated() { return settingsFilePath().contains(QStringLiteral("qttest")); }

    void removeSettingsFile() { QFile::remove(settingsFilePath()); }

    // Removes any settings file before and after the test so tests stay independent
    // and the test-mode config directory is left clean.
    struct SettingsFileGuard
    {
        SettingsFileGuard() { removeSettingsFile(); }
        ~SettingsFileGuard() { removeSettingsFile(); }

        SettingsFileGuard(const SettingsFileGuard &) = delete;

        SettingsFileGuard &operator=(const SettingsFileGuard &) = delete;
    };

    bool writeSettingsFile(const QByteArray &contents)
    {
        const QString path = settingsFilePath();
        if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
        const qint64 written = file.write(contents);
        file.close();
        return written == static_cast<qint64>(contents.size());
    }

    QJsonObject readSettingsFile()
    {
        QFile file(settingsFilePath());
        if (!file.open(QIODevice::ReadOnly)) return QJsonObject();
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
        return document.object();
    }

    QStringList makeRecentPaths(int count)
    {
        QStringList paths;
        for (int index = 0; index < count; ++index)
        {
            paths.append(QStringLiteral("/projects/project_%1.vstg.json").arg(index));
        }
        return paths;
    }
} // namespace

TEST (settings_defaults_without_file)
{
    SettingsFileGuard guard;
    CHECK(settingsAreIsolated());

    EditorSettings settings;
    // Constructor defaults do not depend on a file existing.
    EXPECT_EQ(settings.language(), QStringLiteral("en"));
    EXPECT_EQ(settings.theme(), QStringLiteral("dark"));
    EXPECT_TRUE(settings.openLastProject());
    // A fresh install has no session to restore: the launcher is shown.
    EXPECT_FALSE(settings.lastProjectWasOpen());

    EXPECT_FALSE(settings.canvasGrid());
    EXPECT_FALSE(settings.canvasSafeArea());
    EXPECT_TRUE(settings.canvasFps());
    EXPECT_TRUE(settings.canvasVsync());
    EXPECT_EQ(settings.canvasLogicalWidth(), 960);
    EXPECT_EQ(settings.canvasLogicalHeight(), 720);
    EXPECT_EQ(settings.canvasScaling(), QStringLiteral("letterbox"));

    EXPECT_EQ(settings.buildPreset(), QStringLiteral("RelWithDebInfo"));
    EXPECT_EQ(settings.buildJobs(), 0);
    EXPECT_TRUE(settings.autoValidateBeforeBuild());
    EXPECT_TRUE(settings.engineSourceDir().isEmpty());

    EXPECT_TRUE(settings.recentProjects().isEmpty());
    EXPECT_TRUE(settings.lastProject().isEmpty());
    EXPECT_TRUE(settings.shortcutOverrides().isEmpty());
    EXPECT_TRUE(settings.moduleState(QStringLiteral("stage")).isEmpty());

    // load() without an existing file keeps every default.
    settings.load();
    EXPECT_EQ(settings.language(), QStringLiteral("en"));
    EXPECT_EQ(settings.theme(), QStringLiteral("dark"));
    EXPECT_EQ(settings.canvasLogicalWidth(), 960);
    EXPECT_TRUE(settings.recentProjects().isEmpty());
}

TEST (settings_setters_and_getters)
{
    EditorSettings settings;

    settings.setLanguage(QStringLiteral("ja"));
    EXPECT_EQ(settings.language(), QStringLiteral("ja"));
    settings.setTheme(QStringLiteral("light"));
    EXPECT_EQ(settings.theme(), QStringLiteral("light"));

    settings.setOpenLastProject(false);
    EXPECT_FALSE(settings.openLastProject());
    settings.setLastProjectWasOpen(true);
    EXPECT_TRUE(settings.lastProjectWasOpen());
    settings.setLastProjectWasOpen(false);
    EXPECT_FALSE(settings.lastProjectWasOpen());

    settings.setCanvasGrid(true);
    EXPECT_TRUE(settings.canvasGrid());
    settings.setCanvasSafeArea(true);
    EXPECT_TRUE(settings.canvasSafeArea());
    settings.setCanvasFps(false);
    EXPECT_FALSE(settings.canvasFps());
    settings.setCanvasVsync(false);
    EXPECT_FALSE(settings.canvasVsync());
    settings.setCanvasLogicalSize(1280, 960);
    EXPECT_EQ(settings.canvasLogicalWidth(), 1280);
    EXPECT_EQ(settings.canvasLogicalHeight(), 960);
    settings.setCanvasScaling(QStringLiteral("integer"));
    EXPECT_EQ(settings.canvasScaling(), QStringLiteral("integer"));

    settings.setBuildPreset(QStringLiteral("Debug"));
    EXPECT_EQ(settings.buildPreset(), QStringLiteral("Debug"));
    settings.setBuildJobs(6);
    EXPECT_EQ(settings.buildJobs(), 6);
    settings.setAutoValidateBeforeBuild(false);
    EXPECT_FALSE(settings.autoValidateBeforeBuild());
    settings.setEngineSourceDir(QStringLiteral("/opt/vulkanstg/engine"));
    EXPECT_EQ(settings.engineSourceDir(), QStringLiteral("/opt/vulkanstg/engine"));
}

TEST (settings_recent_projects_dedupe_and_cap)
{
    EditorSettings settings;
    const QStringList paths = makeRecentPaths(13);

    for (const QString &path: paths) { settings.addRecentProject(path); }
    QStringList recent = settings.recentProjects();
    // addRecentProject prepends and caps the list at 12 entries.
    EXPECT_EQ(static_cast<int>(recent.size()), 12);
    EXPECT_EQ(recent.first(), paths.last());
    EXPECT_EQ(recent.last(), paths.at(1)); // project_0 fell off the end
    EXPECT_FALSE(recent.contains(paths.at(0)));

    // Re-adding an existing path moves it to the front without duplicating it.
    settings.addRecentProject(paths.at(1));
    recent = settings.recentProjects();
    EXPECT_EQ(static_cast<int>(recent.size()), 12);
    EXPECT_EQ(recent.first(), paths.at(1));
    EXPECT_EQ(recent.count(paths.at(1)), 1);

    // addRecentProject also records the last project.
    EXPECT_EQ(settings.lastProject(), paths.at(1));

    // Empty paths are ignored.
    settings.addRecentProject(QString());
    EXPECT_EQ(static_cast<int>(settings.recentProjects().size()), 12);

    settings.removeRecentProject(paths.at(1));
    recent = settings.recentProjects();
    EXPECT_EQ(static_cast<int>(recent.size()), 11);
    EXPECT_FALSE(recent.contains(paths.at(1)));
    // Removing a path that is not tracked is a no-op.
    settings.removeRecentProject(QStringLiteral("/not/tracked"));
    EXPECT_EQ(static_cast<int>(settings.recentProjects().size()), 11);

    settings.setLastProject(QStringLiteral("/projects/last.vstg.json"));
    EXPECT_EQ(settings.lastProject(), QStringLiteral("/projects/last.vstg.json"));
}

TEST (settings_module_state_and_shortcut_overrides)
{
    EditorSettings settings;

    EXPECT_TRUE(settings.moduleState(QStringLiteral("stage")).isEmpty());
    QJsonObject stageState;
    stageState["splitter"] = 220;
    stageState["selectedId"] = QStringLiteral("stage_01");
    settings.setModuleState(QStringLiteral("stage"), stageState);
    EXPECT_EQ(settings.moduleState(QStringLiteral("stage")), stageState);
    // Module state is per module id.
    EXPECT_TRUE(settings.moduleState(QStringLiteral("danmaku")).isEmpty());

    QJsonObject replacement;
    replacement["splitter"] = 300;
    settings.setModuleState(QStringLiteral("stage"), replacement);
    EXPECT_EQ(settings.moduleState(QStringLiteral("stage")), replacement);

    EXPECT_TRUE(settings.shortcutOverrides().isEmpty());
    QJsonObject overrides;
    overrides.insert(QStringLiteral("file.save"), QJsonArray{QStringLiteral("Ctrl+Alt+F5")});
    overrides.insert(QStringLiteral("edit.undo"), QJsonArray{});
    settings.setShortcutOverrides(overrides);
    EXPECT_EQ(settings.shortcutOverrides(), overrides);
    EXPECT_EQ(static_cast<int>(settings.shortcutOverrides().size()), 2);
}

TEST (settings_changed_signal_emitted_by_setters)
{
    EditorSettings settings;
    int changes = 0;
    QObject::connect(&settings, &EditorSettings::changed, [&changes]() { ++changes; });

    settings.setLanguage(QStringLiteral("ja"));
    EXPECT_EQ(changes, 1);
    // Setting the same value again is a no-op (no signal).
    settings.setLanguage(QStringLiteral("ja"));
    EXPECT_EQ(changes, 1);

    settings.setTheme(QStringLiteral("light"));
    EXPECT_EQ(changes, 2);
    settings.setCanvasGrid(true);
    EXPECT_EQ(changes, 3);
    // setCanvasLogicalSize changes two values, so it may emit twice.
    settings.setCanvasLogicalSize(100, 200);
    EXPECT_TRUE(changes >= 5);
    const int beforeRecent = changes;
    settings.addRecentProject(QStringLiteral("/p.vstg.json"));
    EXPECT_TRUE(changes > beforeRecent);
}

TEST (settings_save_and_load_round_trip)
{
    SettingsFileGuard guard;
    CHECK(settingsAreIsolated());

    EditorSettings settings;
    settings.setLanguage(QStringLiteral("zh-TW"));
    settings.setTheme(QStringLiteral("light"));
    settings.setLastProjectWasOpen(true);
    settings.setOpenLastProject(false);
    settings.addRecentProject(QStringLiteral("/projects/one.vstg.json"));
    settings.addRecentProject(QStringLiteral("/projects/two.vstg.json"));
    settings.setLastProject(QStringLiteral("/projects/two.vstg.json"));
    settings.setCanvasGrid(true);
    settings.setCanvasSafeArea(true);
    settings.setCanvasFps(false);
    settings.setCanvasVsync(false);
    settings.setCanvasLogicalSize(1280, 960);
    settings.setCanvasScaling(QStringLiteral("integer"));
    settings.setBuildPreset(QStringLiteral("Debug"));
    settings.setBuildJobs(6);
    settings.setAutoValidateBeforeBuild(false);
    settings.setEngineSourceDir(QStringLiteral("/opt/vulkanstg/engine"));
    QJsonObject overrides;
    overrides.insert(QStringLiteral("file.save"), QJsonArray{QStringLiteral("Ctrl+Alt+F5")});
    settings.setShortcutOverrides(overrides);
    QJsonObject moduleState;
    moduleState["splitter"] = 200;
    settings.setModuleState(QStringLiteral("stage"), moduleState);
    settings.save();

    EXPECT_TRUE(QFile::exists(settingsFilePath()));
    const QJsonObject root = readSettingsFile();
    CHECK(root.contains(QStringLiteral("designer")));
    const QJsonObject designer = root.value(QStringLiteral("designer")).toObject();
    EXPECT_EQ(designer.value(QStringLiteral("general"))
              .toObject()
              .value(QStringLiteral("language"))
              .toString(),
              QStringLiteral("zh-TW"));
    EXPECT_EQ(designer.value(QStringLiteral("build"))
              .toObject()
              .value(QStringLiteral("preset"))
              .toString(),
              QStringLiteral("Debug"));

    EditorSettings loaded;
    loaded.load();
    EXPECT_EQ(loaded.language(), QStringLiteral("zh-TW"));
    EXPECT_EQ(loaded.theme(), QStringLiteral("light"));
    EXPECT_TRUE(loaded.lastProjectWasOpen());
    EXPECT_FALSE(loaded.openLastProject());
    EXPECT_EQ(loaded.recentProjects(),
              (QStringList{
                  QStringLiteral("/projects/two.vstg.json"),
                  QStringLiteral("/projects/one.vstg.json")
              }));
    EXPECT_EQ(loaded.lastProject(), QStringLiteral("/projects/two.vstg.json"));
    EXPECT_TRUE(loaded.canvasGrid());
    EXPECT_TRUE(loaded.canvasSafeArea());
    EXPECT_FALSE(loaded.canvasFps());
    EXPECT_FALSE(loaded.canvasVsync());
    EXPECT_EQ(loaded.canvasLogicalWidth(), 1280);
    EXPECT_EQ(loaded.canvasLogicalHeight(), 960);
    EXPECT_EQ(loaded.canvasScaling(), QStringLiteral("integer"));
    EXPECT_EQ(loaded.buildPreset(), QStringLiteral("Debug"));
    EXPECT_EQ(loaded.buildJobs(), 6);
    EXPECT_FALSE(loaded.autoValidateBeforeBuild());
    EXPECT_EQ(loaded.engineSourceDir(), QStringLiteral("/opt/vulkanstg/engine"));
    EXPECT_EQ(loaded.shortcutOverrides(), overrides);
    EXPECT_EQ(loaded.moduleState(QStringLiteral("stage")), moduleState);
}

TEST (settings_load_merges_defaults)
{
    SettingsFileGuard guard;
    CHECK(settingsAreIsolated());

    // A partial file only overrides the keys it mentions; every other preference
    // falls back to the built-in default.
    const QByteArray partial =
            R"({"designer":{"general":{"language":"ja"},"canvas":{"grid":true}}})";
    CHECK(writeSettingsFile(partial));

    EditorSettings settings;
    settings.load();
    EXPECT_EQ(settings.language(), QStringLiteral("ja"));
    EXPECT_TRUE(settings.canvasGrid());
    // Untouched defaults survive the merge.
    EXPECT_EQ(settings.theme(), QStringLiteral("dark"));
    EXPECT_FALSE(settings.canvasSafeArea());
    EXPECT_EQ(settings.buildPreset(), QStringLiteral("RelWithDebInfo"));
    EXPECT_TRUE(settings.recentProjects().isEmpty());

    // Unknown groups/keys are preserved so forward-compatible settings survive a
    // downgrade round-trip.
    const QByteArray extra =
            R"({"designer":{"general":{"language":"ko"},"future":{"flag":true}}})";
    CHECK(writeSettingsFile(extra));
    EditorSettings second;
    second.load();
    EXPECT_EQ(second.language(), QStringLiteral("ko"));
    second.save();
    const QJsonObject written = readSettingsFile();
    EXPECT_TRUE(written.value(QStringLiteral("designer"))
        .toObject()
        .contains(QStringLiteral("future")));
    EXPECT_TRUE(written.value(QStringLiteral("designer"))
        .toObject()
        .value(QStringLiteral("future"))
        .toObject()
        .value(QStringLiteral("flag"))
        .toBool());
}

TEST (settings_load_ignores_invalid_json)
{
    SettingsFileGuard guard;
    CHECK(settingsAreIsolated());

    CHECK(writeSettingsFile(QByteArray("this is not json")));
    EditorSettings settings;
    settings.load();
    EXPECT_EQ(settings.language(), QStringLiteral("en"));
    EXPECT_EQ(settings.theme(), QStringLiteral("dark"));

    // A valid JSON document that is not an object is also ignored.
    CHECK(writeSettingsFile(QByteArray("[1, 2, 3]")));
    EditorSettings arrayRoot;
    arrayRoot.load();
    EXPECT_EQ(arrayRoot.language(), QStringLiteral("en"));
    EXPECT_EQ(arrayRoot.canvasLogicalWidth(), 960);
}

TEST (settings_save_skips_clean_settings)
{
    SettingsFileGuard guard;
    CHECK(settingsAreIsolated());

    // save() only writes when something changed: a clean instance must not create
    // the file (avoids clobbering an existing configuration on startup).
    EditorSettings clean;
    clean.save();
    EXPECT_FALSE(QFile::exists(settingsFilePath()));

    clean.setTheme(QStringLiteral("light"));
    clean.save();
    EXPECT_TRUE(QFile::exists(settingsFilePath()));

    // A reload from the written file is clean and does not rewrite it.
    EditorSettings loaded;
    loaded.load();
    EXPECT_EQ(loaded.theme(), QStringLiteral("light"));
    const QDateTime modified = QFileInfo(settingsFilePath()).lastModified();
    loaded.save();
    EXPECT_EQ(QFileInfo(settingsFilePath()).lastModified(), modified);
}

TEST (settings_restore_defaults)
{
    SettingsFileGuard guard;
    CHECK(settingsAreIsolated());

    EditorSettings settings;
    settings.setLanguage(QStringLiteral("zh-TW"));
    settings.addRecentProject(QStringLiteral("/projects/a.vstg.json"));
    settings.addRecentProject(QStringLiteral("/projects/b.vstg.json"));
    settings.setTheme(QStringLiteral("light"));
    settings.setCanvasGrid(true);
    settings.setCanvasLogicalSize(100, 200);
    settings.setBuildPreset(QStringLiteral("Debug"));
    settings.setBuildJobs(8);
    settings.setAutoValidateBeforeBuild(false);
    settings.setEngineSourceDir(QStringLiteral("/tmp/engine"));
    settings.setLastProject(QStringLiteral("/projects/b.vstg.json"));
    QJsonObject overrides;
    overrides.insert(QStringLiteral("file.save"), QJsonArray{QStringLiteral("F9")});
    settings.setShortcutOverrides(overrides);
    QJsonObject moduleState;
    moduleState["splitter"] = 42;
    settings.setModuleState(QStringLiteral("stage"), moduleState);

    settings.restoreDefaults();

    // Language and the recent project list are user data, not preferences, and
    // must survive a "restore defaults".
    EXPECT_EQ(settings.language(), QStringLiteral("zh-TW"));
    EXPECT_EQ(settings.recentProjects(),
              (QStringList{
                  QStringLiteral("/projects/b.vstg.json"),
                  QStringLiteral("/projects/a.vstg.json")
              }));

    // Everything else returns to the documented defaults.
    EXPECT_EQ(settings.theme(), QStringLiteral("dark"));
    EXPECT_FALSE(settings.canvasGrid());
    EXPECT_FALSE(settings.canvasSafeArea());
    EXPECT_TRUE(settings.canvasFps());
    EXPECT_TRUE(settings.canvasVsync());
    EXPECT_EQ(settings.canvasLogicalWidth(), 960);
    EXPECT_EQ(settings.canvasLogicalHeight(), 720);
    EXPECT_EQ(settings.canvasScaling(), QStringLiteral("letterbox"));
    EXPECT_EQ(settings.buildPreset(), QStringLiteral("RelWithDebInfo"));
    EXPECT_EQ(settings.buildJobs(), 0);
    EXPECT_TRUE(settings.autoValidateBeforeBuild());
    EXPECT_TRUE(settings.engineSourceDir().isEmpty());
    EXPECT_TRUE(settings.shortcutOverrides().isEmpty());
    EXPECT_TRUE(settings.moduleState(QStringLiteral("stage")).isEmpty());
    EXPECT_TRUE(settings.lastProject().isEmpty());
    EXPECT_FALSE(settings.lastProjectWasOpen());
    EXPECT_TRUE(settings.openLastProject());

    // restoreDefaults persists the reset state.
    EXPECT_TRUE(QFile::exists(settingsFilePath()));
}

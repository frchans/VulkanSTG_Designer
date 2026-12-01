#pragma once

// =============================================================================
// EditorSettings — persisted Designer preferences (JSON in the app config dir).
// Everything that must survive a restart lives here: language, theme, recent
// projects, canvas display settings, build preferences and shortcut overrides.
// =============================================================================

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

namespace vstg::designer
{
    class EditorSettings : public QObject
    {
        Q_OBJECT

    public:
        explicit EditorSettings(QObject *parent = nullptr);

        static QString settingsFilePath();

        void load();

        void save();

        void restoreDefaults();

        // General
        [[nodiscard]] QString language() const;

        void setLanguage(const QString &code);

        [[nodiscard]] QString theme() const;

        void setTheme(const QString &theme);

        // Recent projects
        [[nodiscard]] QStringList recentProjects() const;

        void addRecentProject(const QString &path);

        void removeRecentProject(const QString &path);

        [[nodiscard]] QString lastProject() const;

        void setLastProject(const QString &path);

        // True when a project was still open when the Designer last exited. The
        // launcher/main-window decision at startup reads this flag: a project that
        // was closed before exiting means the next launch shows the launcher.
        [[nodiscard]] bool lastProjectWasOpen() const;

        void setLastProjectWasOpen(bool wasOpen);

        // Re-open the project that was open when the Designer exited (the launcher
        // is shown instead when it is disabled or when no project was open).
        [[nodiscard]] bool openLastProject() const;

        void setOpenLastProject(bool enabled);

        // Canvas display
        [[nodiscard]] bool canvasGrid() const;

        void setCanvasGrid(bool enabled);

        [[nodiscard]] bool canvasSafeArea() const;

        void setCanvasSafeArea(bool enabled);

        [[nodiscard]] bool canvasFps() const;

        void setCanvasFps(bool enabled);

        [[nodiscard]] bool canvasVsync() const;

        void setCanvasVsync(bool enabled);

        [[nodiscard]] int canvasLogicalWidth() const;

        [[nodiscard]] int canvasLogicalHeight() const;

        void setCanvasLogicalSize(int width, int height);

        // True when the user pinned the simulated canvas resolution. While it is
        // false the canvas frame follows the active preview scene's authored size.
        [[nodiscard]] bool canvasResolutionOverride() const;

        void setCanvasResolutionOverride(bool enabled);

        [[nodiscard]] QString canvasScaling() const;

        void setCanvasScaling(const QString &scaling);

        // Build / project
        [[nodiscard]] QString buildPreset() const;

        void setBuildPreset(const QString &preset);

        [[nodiscard]] int buildJobs() const;

        void setBuildJobs(int jobs);

        [[nodiscard]] bool autoValidateBeforeBuild() const;

        void setAutoValidateBeforeBuild(bool enabled);

        [[nodiscard]] QString engineSourceDir() const;

        void setEngineSourceDir(const QString &path);

        // Shortcuts (JSON map: actionId -> array of portable key sequences)
        [[nodiscard]] QJsonObject shortcutOverrides() const;

        void setShortcutOverrides(const QJsonObject &overrides);

        // Free-form per-module state (column widths, last selected ids, ...)
        [[nodiscard]] QJsonObject moduleState(const QString &moduleId) const;

        void setModuleState(const QString &moduleId, const QJsonObject &state);

        signals:


        void changed();

    private:
        QJsonObject groupValue(const QString &group) const;

        void setValue(const QString &group, const QString &key, const QJsonValue &value);

        void markDirty();

        QJsonObject root_;
        bool dirty_{false};
    };
} // namespace vstg::designer

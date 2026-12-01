#include "framework/settings/EditorSettings.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QSaveFile>
#include <QStandardPaths>

namespace vstg::designer
{
    namespace
    {
        constexpr int kMaxRecentProjects = 12;
        constexpr const char *kRootGroup = "designer";

        QJsonObject defaults()
        {
            QJsonObject root;
            QJsonObject designer;
            QJsonObject general;
            general["language"] = QStringLiteral("en");
            general["theme"] = QStringLiteral("dark");
            general["openLastProject"] = true;
            designer["general"] = general;

            QJsonObject canvas;
            canvas["grid"] = false;
            canvas["safeArea"] = false;
            canvas["fps"] = true;
            canvas["vsync"] = true;
            canvas["logicalWidth"] = 960;
            canvas["logicalHeight"] = 720;
            // `resolutionOverride` is intentionally not seeded here: the key only
            // exists once the user pins a resolution (see canvasResolutionOverride()),
            // so settings written by older builds keep their explicit size. Seeding it
            // in the defaults would silently overwrite that choice on the next save.
            canvas["scaling"] = QStringLiteral("letterbox");
            designer["canvas"] = canvas;

            QJsonObject build;
            build["preset"] = QStringLiteral("RelWithDebInfo");
            build["jobs"] = 0;
            build["validateBeforeBuild"] = true;
            build["engineSourceDir"] = QString();
            designer["build"] = build;

            QJsonObject files;
            files["recent"] = QJsonArray();
            files["lastProject"] = QString();
            // False until a project is opened: a fresh install starts in the launcher.
            files["lastProjectWasOpen"] = false;
            designer["files"] = files;

            designer["shortcuts"] = QJsonObject();
            designer["modules"] = QJsonObject();
            root[kRootGroup] = designer;
            return root;
        }

        QJsonObject mergeObjects(const QJsonObject &base, const QJsonObject &overrideValues)
        {
            QJsonObject result = base;
            for (auto it = overrideValues.begin(); it != overrideValues.end(); ++it)
            {
                if (it.value().isObject() && result.value(it.key()).isObject())
                {
                    result[it.key()] = mergeObjects(result.value(it.key()).toObject(), it.value().toObject());
                } else { result[it.key()] = it.value(); }
            }
            return result;
        }
    } // namespace

    EditorSettings::EditorSettings(QObject *parent) : QObject(parent), root_(defaults()) {}

    QString EditorSettings::settingsFilePath()
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        return QDir(dir).filePath(QStringLiteral("designer.json"));
    }

    void EditorSettings::load()
    {
        const QString path = settingsFilePath();
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) { return; }
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        if (!doc.isObject()) { return; }
        root_ = mergeObjects(defaults(), doc.object());
        dirty_ = false;
    }

    void EditorSettings::save()
    {
        if (!dirty_) { return; }
        const QString path = settingsFilePath();
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly)) { return; }
        file.write(QJsonDocument(root_).toJson(QJsonDocument::Indented));
        if (file.commit()) { dirty_ = false; }
    }

    void EditorSettings::restoreDefaults()
    {
        const QString language = this->language();
        const QStringList recent = recentProjects();
        root_ = defaults();
        setValue(QStringLiteral("general"), QStringLiteral("language"), language);
        QJsonArray array;
        for (const QString &item: recent) array.append(item);
        setValue(QStringLiteral("files"), QStringLiteral("recent"), array);
        dirty_ = true;
        save();
        emit changed();
    }

    QJsonObject EditorSettings::groupValue(const QString &group) const
    {
        return root_.value(kRootGroup).toObject().value(group).toObject();
    }

    void EditorSettings::setValue(const QString &group, const QString &key, const QJsonValue &value)
    {
        QJsonObject designer = root_.value(kRootGroup).toObject();
        QJsonObject values = designer.value(group).toObject();
        values[key] = value;
        designer[group] = values;
        root_[kRootGroup] = designer;
        markDirty();
    }

    void EditorSettings::markDirty()
    {
        dirty_ = true;
        emit changed();
    }

    QString EditorSettings::language() const
    {
        return groupValue(QStringLiteral("general"))
                .value(QStringLiteral("language"))
                .toString(QStringLiteral("en"));
    }

    void EditorSettings::setLanguage(const QString &code)
    {
        if (language() == code) return;
        setValue(QStringLiteral("general"), QStringLiteral("language"), code);
    }

    QString EditorSettings::theme() const
    {
        return groupValue(QStringLiteral("general")).value(QStringLiteral("theme")).toString(QStringLiteral("dark"));
    }

    void EditorSettings::setTheme(const QString &theme)
    {
        setValue(QStringLiteral("general"), QStringLiteral("theme"), theme);
    }

    QStringList EditorSettings::recentProjects() const
    {
        QStringList result;
        const QJsonArray array =
                groupValue(QStringLiteral("files")).value(QStringLiteral("recent")).toArray();
        for (const QJsonValue &entry: array) { if (entry.isString()) result.append(entry.toString()); }
        return result;
    }

    void EditorSettings::addRecentProject(const QString &path)
    {
        if (path.isEmpty()) return;
        QStringList list = recentProjects();
        list.removeAll(path);
        list.prepend(path);
        while (list.size() > kMaxRecentProjects) list.removeLast();
        QJsonArray array;
        for (const QString &item: list) array.append(item);
        setValue(QStringLiteral("files"), QStringLiteral("recent"), array);
        setLastProject(path);
    }

    void EditorSettings::removeRecentProject(const QString &path)
    {
        QStringList list = recentProjects();
        list.removeAll(path);
        QJsonArray array;
        for (const QString &item: list) array.append(item);
        setValue(QStringLiteral("files"), QStringLiteral("recent"), array);
    }

    QString EditorSettings::lastProject() const
    {
        return groupValue(QStringLiteral("files")).value(QStringLiteral("lastProject")).toString();
    }

    void EditorSettings::setLastProject(const QString &path)
    {
        setValue(QStringLiteral("files"), QStringLiteral("lastProject"), path);
    }

    bool EditorSettings::lastProjectWasOpen() const
    {
        return groupValue(QStringLiteral("files"))
                .value(QStringLiteral("lastProjectWasOpen"))
                .toBool(false);
    }

    void EditorSettings::setLastProjectWasOpen(bool wasOpen)
    {
        setValue(QStringLiteral("files"), QStringLiteral("lastProjectWasOpen"), wasOpen);
    }

    bool EditorSettings::openLastProject() const
    {
        return groupValue(QStringLiteral("general")).value(QStringLiteral("openLastProject")).toBool(true);
    }

    void EditorSettings::setOpenLastProject(bool enabled)
    {
        setValue(QStringLiteral("general"), QStringLiteral("openLastProject"), enabled);
    }

    bool EditorSettings::canvasGrid() const
    {
        return groupValue(QStringLiteral("canvas")).value(QStringLiteral("grid")).toBool(false);
    }

    void EditorSettings::setCanvasGrid(bool enabled)
    {
        setValue(QStringLiteral("canvas"), QStringLiteral("grid"), enabled);
    }

    bool EditorSettings::canvasSafeArea() const
    {
        return groupValue(QStringLiteral("canvas")).value(QStringLiteral("safeArea")).toBool(false);
    }

    void EditorSettings::setCanvasSafeArea(bool enabled)
    {
        setValue(QStringLiteral("canvas"), QStringLiteral("safeArea"), enabled);
    }

    bool EditorSettings::canvasFps() const
    {
        return groupValue(QStringLiteral("canvas")).value(QStringLiteral("fps")).toBool(true);
    }

    void EditorSettings::setCanvasFps(bool enabled)
    {
        setValue(QStringLiteral("canvas"), QStringLiteral("fps"), enabled);
    }

    bool EditorSettings::canvasVsync() const
    {
        return groupValue(QStringLiteral("canvas")).value(QStringLiteral("vsync")).toBool(true);
    }

    void EditorSettings::setCanvasVsync(bool enabled)
    {
        setValue(QStringLiteral("canvas"), QStringLiteral("vsync"), enabled);
    }

    int EditorSettings::canvasLogicalWidth() const
    {
        return groupValue(QStringLiteral("canvas")).value(QStringLiteral("logicalWidth")).toInt(960);
    }

    int EditorSettings::canvasLogicalHeight() const
    {
        return groupValue(QStringLiteral("canvas")).value(QStringLiteral("logicalHeight")).toInt(720);
    }

    void EditorSettings::setCanvasLogicalSize(int width, int height)
    {
        setValue(QStringLiteral("canvas"), QStringLiteral("logicalWidth"), width);
        setValue(QStringLiteral("canvas"), QStringLiteral("logicalHeight"), height);
    }

    bool EditorSettings::canvasResolutionOverride() const
    {
        const QJsonObject canvas = groupValue(QStringLiteral("canvas"));
        if (canvas.contains(QStringLiteral("resolutionOverride")))
        {
            return canvas.value(QStringLiteral("resolutionOverride")).toBool(false);
        }
        // Settings written before the flag existed recorded the simulated resolution
        // directly. A non-default size there is an explicit choice, so keep honouring
        // it instead of silently dropping the user's resolution on the first start.
        return canvasLogicalWidth() != 960 || canvasLogicalHeight() != 720;
    }

    void EditorSettings::setCanvasResolutionOverride(bool enabled)
    {
        setValue(QStringLiteral("canvas"), QStringLiteral("resolutionOverride"), enabled);
    }

    QString EditorSettings::canvasScaling() const
    {
        return groupValue(QStringLiteral("canvas"))
                .value(QStringLiteral("scaling"))
                .toString(QStringLiteral("letterbox"));
    }

    void EditorSettings::setCanvasScaling(const QString &scaling)
    {
        setValue(QStringLiteral("canvas"), QStringLiteral("scaling"), scaling);
    }

    QString EditorSettings::buildPreset() const
    {
        return groupValue(QStringLiteral("build"))
                .value(QStringLiteral("preset"))
                .toString(QStringLiteral("RelWithDebInfo"));
    }

    void EditorSettings::setBuildPreset(const QString &preset)
    {
        setValue(QStringLiteral("build"), QStringLiteral("preset"), preset);
    }

    int EditorSettings::buildJobs() const
    {
        return groupValue(QStringLiteral("build")).value(QStringLiteral("jobs")).toInt(0);
    }

    void EditorSettings::setBuildJobs(int jobs) { setValue(QStringLiteral("build"), QStringLiteral("jobs"), jobs); }

    bool EditorSettings::autoValidateBeforeBuild() const
    {
        return groupValue(QStringLiteral("build")).value(QStringLiteral("validateBeforeBuild")).toBool(true);
    }

    void EditorSettings::setAutoValidateBeforeBuild(bool enabled)
    {
        setValue(QStringLiteral("build"), QStringLiteral("validateBeforeBuild"), enabled);
    }

    QString EditorSettings::engineSourceDir() const
    {
        return groupValue(QStringLiteral("build")).value(QStringLiteral("engineSourceDir")).toString();
    }

    void EditorSettings::setEngineSourceDir(const QString &path)
    {
        setValue(QStringLiteral("build"), QStringLiteral("engineSourceDir"), path);
    }

    QJsonObject EditorSettings::shortcutOverrides() const
    {
        return root_.value(kRootGroup).toObject().value(QStringLiteral("shortcuts")).toObject();
    }

    void EditorSettings::setShortcutOverrides(const QJsonObject &overrides)
    {
        QJsonObject designer = root_.value(kRootGroup).toObject();
        designer[QStringLiteral("shortcuts")] = overrides;
        root_[kRootGroup] = designer;
        markDirty();
    }

    QJsonObject EditorSettings::moduleState(const QString &moduleId) const
    {
        return root_.value(kRootGroup)
                .toObject()
                .value(QStringLiteral("modules"))
                .toObject()
                .value(moduleId)
                .toObject();
    }

    void EditorSettings::setModuleState(const QString &moduleId, const QJsonObject &state)
    {
        QJsonObject designer = root_.value(kRootGroup).toObject();
        QJsonObject modules = designer.value(QStringLiteral("modules")).toObject();
        modules[moduleId] = state;
        designer[QStringLiteral("modules")] = modules;
        root_[kRootGroup] = designer;
        markDirty();
    }
} // namespace vstg::designer

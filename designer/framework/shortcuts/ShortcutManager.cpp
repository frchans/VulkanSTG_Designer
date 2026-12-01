#include "framework/shortcuts/ShortcutManager.hpp"

#include <QAction>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>

#include <algorithm>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/settings/EditorSettings.hpp"

namespace vstg::designer
{
    namespace
    {
        // Category order in menus / shortcut editor.
        const QStringList kCategoryOrder = {
            QStringLiteral("file"), QStringLiteral("edit"), QStringLiteral("view"),
            QStringLiteral("playback"), QStringLiteral("project"), QStringLiteral("tools"),
            QStringLiteral("help"),
        };

        struct StandardSpec
        {
            const char *id;
            const char *category;
            const char *titleKey;
            const char *defaultKey;
            const char *descriptionKey;
        };

        // Modern, conventional defaults. Kept deliberately close to VS Code/Blender so
        // the editor feels familiar; the Settings page can rebind all of them.
        constexpr StandardSpec kStandardSpecs[] = {
            // File
            {"file.newProject", "file", "action.newProject", "Ctrl+Shift+N", "action.newProject.desc"},
            {"file.openProject", "file", "action.openProject", "Ctrl+Shift+O", "action.openProject.desc"},
            {"file.openRecent", "file", "action.openRecent", "", ""},
            {"file.save", "file", "action.save", "Ctrl+S", "action.save.desc"},
            {"file.saveAll", "file", "action.saveAll", "Ctrl+Alt+S", ""},
            {"file.saveAs", "file", "action.saveAs", "Ctrl+Shift+S", ""},
            {"file.closeProject", "file", "action.closeProject", "Ctrl+W", ""},
            {"file.quit", "file", "action.quit", "Ctrl+Q", ""},
            // Edit
            {"edit.undo", "edit", "action.undo", "Ctrl+Z", ""},
            {"edit.redo", "edit", "action.redo", "Ctrl+Shift+Z", ""},
            {"edit.cut", "edit", "action.cut", "Ctrl+X", ""},
            {"edit.copy", "edit", "action.copy", "Ctrl+C", ""},
            {"edit.paste", "edit", "action.paste", "Ctrl+V", ""},
            {"edit.delete", "edit", "action.delete", "Delete", ""},
            {"edit.duplicate", "edit", "action.duplicate", "Ctrl+D", ""},
            {"edit.rename", "edit", "action.rename", "F2", ""},
            {"edit.find", "edit", "action.find", "Ctrl+F", ""},
            // View
            {"view.projectPanel", "view", "action.projectPanel", "Ctrl+1", ""},
            {"view.assetsPanel", "view", "action.assetsPanel", "Ctrl+2", ""},
            {"view.inspectorPanel", "view", "action.inspectorPanel", "Ctrl+3", ""},
            {"view.timelinePanel", "view", "action.timelinePanel", "Ctrl+4", ""},
            {"view.logPanel", "view", "action.logPanel", "Ctrl+5", ""},
            {"view.focusCanvas", "view", "action.focusCanvas", "Ctrl+6", ""},
            {"view.zoomIn", "view", "action.zoomIn", "Ctrl+=", ""},
            {"view.zoomOut", "view", "action.zoomOut", "Ctrl+-", ""},
            {"view.zoomReset", "view", "action.zoomReset", "Ctrl+0", ""},
            {"view.canvasGrid", "view", "action.canvasGrid", "Ctrl+G", "action.canvasGrid.desc"},
            {"view.canvasSafeArea", "view", "action.canvasSafeArea", "Ctrl+Shift+G", ""},
            {
                "view.canvasScreenshot", "view", "action.canvasScreenshot", "Ctrl+Shift+P",
                "action.canvasScreenshot.desc"
            },
            {"view.fullscreen", "view", "action.fullscreen", "F11", ""},
            // Playback
            {"playback.playPause", "playback", "action.playPause", "Space", "action.playPause.desc"},
            {"playback.restart", "playback", "action.restart", "Ctrl+R", "action.restart.desc"},
            {"playback.step", "playback", "action.step", "Ctrl+Right", "action.step.desc"},
            {"playback.seekStart", "playback", "action.seekStart", "Home", ""},
            {"playback.seekEnd", "playback", "action.seekEnd", "End", ""},
            {"playback.speedUp", "playback", "action.speedUp", "Ctrl+]", ""},
            {"playback.speedDown", "playback", "action.speedDown", "Ctrl+[", ""},
            // Project
            {"project.validate", "project", "action.validate", "Ctrl+Shift+V", "action.validate.desc"},
            {"project.build", "project", "action.build", "Ctrl+B", "action.build.desc"},
            {"project.run", "project", "action.run", "Ctrl+Shift+R", "action.run.desc"},
            {"project.cleanBuild", "project", "action.cleanBuild", "", ""},
            {"project.package", "project", "action.package", "", "action.package.desc"},
            {"project.revealFolder", "project", "action.revealFolder", "", ""},
            {"project.importTexture", "project", "action.importTexture", "", ""},
            {"project.importAudio", "project", "action.importAudio", "", ""},
            {"project.importFont", "project", "action.importFont", "", ""},
            // Tools
            {"tools.settings", "tools", "action.settings", "Ctrl+,", "action.settings.desc"},
            {
                "tools.shortcutEditor", "tools", "action.shortcutEditor", "Ctrl+K, Ctrl+S",
                "action.shortcutEditor.desc"
            },
            {"tools.quickSwitch", "tools", "action.quickSwitch", "Ctrl+P", "action.quickSwitch.desc"},
            {
                "tools.resolutionTest", "tools", "action.resolutionTest", "Ctrl+Shift+D",
                "action.resolutionTest.desc"
            },
            {"tools.latexReference", "tools", "action.latexReference", "", ""},
            // Help
            {"help.manual", "help", "action.manual", "F1", "action.manual.desc"},
            {"help.shortcutCheatSheet", "help", "action.shortcutCheatSheet", "Ctrl+/", ""},
            {"help.about", "help", "action.about", "", ""},
        };

        // "action.saveAll" -> "Save All"; "action.stage.insertWave" -> "Insert Wave".
        QString humanizeCommandKey(const QString &key)
        {
            QString tail = key;
            const qsizetype dot = tail.lastIndexOf(QLatin1Char('.'));
            if (dot >= 0) tail = tail.mid(dot + 1);
            if (tail.endsWith(QStringLiteral("Desc"))) tail.chop(4);
            QString spaced;
            for (qsizetype index = 0; index < tail.size(); ++index)
            {
                const QChar character = tail.at(index);
                if (character == QLatin1Char('_'))
                {
                    spaced.append(QLatin1Char(' '));
                    continue;
                }
                if (index > 0 && character.isUpper() && !tail.at(index - 1).isUpper() &&
                    !tail.at(index - 1).isSpace()) { spaced.append(QLatin1Char(' ')); }
                spaced.append(character);
            }
            spaced = spaced.simplified();
            if (spaced.isEmpty()) return key;
            spaced[0] = spaced[0].toUpper();
            return spaced;
        }
    } // namespace

    ShortcutManager::ShortcutManager(EditorSettings &settings, LanguageManager &i18n, QObject *parent)
        : QObject(parent), settings_(settings), i18n_(i18n) {}

    void ShortcutManager::defineStandardActions()
    {
        for (const StandardSpec &spec: kStandardSpecs)
        {
            defineAction(QString::fromLatin1(spec.id), QString::fromLatin1(spec.category),
                         QString::fromLatin1(spec.titleKey),
                         spec.defaultKey[0] == '\0'
                             ? QStringList{}
                             : QStringList{QString::fromLatin1(spec.defaultKey)},
                         QString::fromLatin1(spec.descriptionKey));
        }
        loadFromSettings();
    }

    void ShortcutManager::defineAction(const QString &id, const QString &category,
                                       const QString &titleKey, const QStringList &defaults,
                                       const QString &descriptionKey)
    {
        if (id.isEmpty() || findSpec(id) != nullptr) { return; }
        ShortcutSpec spec;
        spec.id = id;
        spec.category = category.isEmpty() ? QStringLiteral("tools") : category;
        spec.titleKey = titleKey;
        spec.titleFallback = humanizeCommandKey(titleKey);
        spec.descriptionFallback = spec.titleFallback;
        spec.defaults = defaults;
        spec.current = defaults;
        spec.descriptionKey = descriptionKey;
        specs_.append(spec);
        auto actionIt = actions_.find(id);
        if (actionIt != actions_.end()) { applyToAction(*findSpec(id)); }
    }

    void ShortcutManager::defineAction(const QString &id, const QString &category,
                                       const QString &titleKey, const QKeySequence &defaultKey,
                                       const QString &descriptionKey)
    {
        defineAction(id, category, titleKey,
                     defaultKey.isEmpty() ? QStringList{} : QStringList{defaultKey.toString()},
                     descriptionKey);
    }

    ShortcutSpec *ShortcutManager::findSpec(const QString &id)
    {
        for (ShortcutSpec &spec: specs_) { if (spec.id == id) return &spec; }
        return nullptr;
    }

    const ShortcutSpec *ShortcutManager::findSpec(const QString &id) const
    {
        for (const ShortcutSpec &spec: specs_) { if (spec.id == id) return &spec; }
        return nullptr;
    }

    bool ShortcutManager::isRegistered(const QString &id) const { return findSpec(id) != nullptr; }

    QAction *ShortcutManager::ensureAction(const QString &id, QObject *parent)
    {
        if (actions_.contains(id)) { return actions_.value(id); }
        const ShortcutSpec *spec = findSpec(id);
        if (spec == nullptr) { return nullptr; }
        auto *action = new QAction(parent);
        action->setObjectName(id);
        actions_.insert(id, action);
        applyToAction(*spec);
        return action;
    }

    QAction *ShortcutManager::action(const QString &id) const { return actions_.value(id, nullptr); }

    QKeySequence ShortcutManager::primary(const QString &id) const
    {
        const ShortcutSpec *spec = findSpec(id);
        if (spec == nullptr || spec->current.isEmpty()) { return {}; }
        return QKeySequence::fromString(spec->current.first(), QKeySequence::PortableText);
    }

    QString ShortcutManager::shortcutText(const QString &id) const
    {
        const ShortcutSpec *spec = findSpec(id);
        if (spec == nullptr || spec->current.isEmpty()) { return {}; }
        QStringList parts;
        for (const QString &sequence: spec->current)
        {
            parts.append(QKeySequence::fromString(sequence, QKeySequence::PortableText)
                .toString(QKeySequence::NativeText));
        }
        return parts.join(QStringLiteral(" / "));
    }

    void ShortcutManager::applyToAction(const ShortcutSpec &spec)
    {
        auto *action = actions_.value(spec.id, nullptr);
        if (action == nullptr) { return; }
        QList<QKeySequence> shortcuts;
        for (const QString &sequence: spec.current)
        {
            shortcuts.append(QKeySequence::fromString(sequence, QKeySequence::PortableText));
        }
        action->setShortcuts(shortcuts);
        const QString hint = shortcutText(spec.id);
        action->setToolTip(hint.isEmpty()
                               ? i18n_.translate(spec.titleKey, spec.titleFallback)
                               : QStringLiteral("%1 (%2)")
                               .arg(i18n_.translate(spec.titleKey, spec.titleFallback), hint));
        action->setText(i18n_.translate(spec.titleKey, spec.titleFallback));
        action->setShortcutContext(Qt::WindowShortcut);
    }

    QList<ShortcutSpec> ShortcutManager::specs() const
    {
        QList<ShortcutSpec> result = specs_;
        std::sort(result.begin(), result.end(), [](const ShortcutSpec &a, const ShortcutSpec &b)
        {
            const int ai = kCategoryOrder.indexOf(a.category);
            const int bi = kCategoryOrder.indexOf(b.category);
            if (ai != bi) return ai < bi;
            if (a.category != b.category) return a.category < b.category;
            return a.id < b.id;
        });
        return result;
    }

    QList<ShortcutSpec> ShortcutManager::specsInCategory(const QString &category) const
    {
        QList<ShortcutSpec> result;
        for (const ShortcutSpec &spec: specs_) { if (spec.category == category) result.append(spec); }
        return result;
    }

    QStringList ShortcutManager::categories() const
    {
        QStringList result;
        for (const ShortcutSpec &spec: specs_) { if (!result.contains(spec.category)) result.append(spec.category); }
        std::sort(result.begin(), result.end(), [](const QString &a, const QString &b)
        {
            const int ai = kCategoryOrder.indexOf(a);
            const int bi = kCategoryOrder.indexOf(b);
            return ai < bi;
        });
        return result;
    }

    QList<ShortcutConflict> ShortcutManager::conflicts() const
    {
        QHash<QString, QString> seen; // sequence -> action id
        QList<ShortcutConflict> result;
        for (const ShortcutSpec &spec: specs_)
        {
            for (const QString &sequence: spec.current)
            {
                if (sequence.isEmpty()) continue;
                const auto it = seen.find(sequence);
                if (it != seen.end()) { result.append({it.value(), spec.id, sequence}); } else
                {
                    seen.insert(sequence, spec.id);
                }
            }
        }
        return result;
    }

    bool ShortcutManager::setShortcut(const QString &id, const QKeySequence &sequence,
                                      QString *error)
    {
        return setShortcuts(id, sequence.isEmpty() ? QStringList{} : QStringList{sequence.toString()},
                            error);
    }

    bool ShortcutManager::setShortcuts(const QString &id, const QStringList &sequences,
                                       QString *error)
    {
        if (error != nullptr) error->clear();
        ShortcutSpec *spec = findSpec(id);
        if (spec == nullptr)
        {
            if (error != nullptr) *error = QStringLiteral("unknown action: %1").arg(id);
            return false;
        }
        const QSet<QString> wanted(sequences.begin(), sequences.end());
        for (const ShortcutSpec &other: specs_)
        {
            if (other.id == id) continue;
            for (const QString &existing: other.current)
            {
                if (wanted.contains(existing))
                {
                    if (error != nullptr)
                    {
                        *error = QStringLiteral("%1 already uses %2")
                                .arg(i18n_.translate(other.titleKey),
                                     QKeySequence::fromString(existing, QKeySequence::PortableText)
                                     .toString(QKeySequence::NativeText));
                    }
                    return false;
                }
            }
        }
        spec->current = sequences;
        applyToAction(*spec);
        saveToSettings();
        emit shortcutsChanged();
        emit shortcutApplied(id, shortcutText(id));
        return true;
    }

    bool ShortcutManager::clearShortcuts(const QString &id) { return setShortcuts(id, {}); }

    void ShortcutManager::resetAction(const QString &id)
    {
        ShortcutSpec *spec = findSpec(id);
        if (spec == nullptr) return;
        spec->current = spec->defaults;
        applyToAction(*spec);
        saveToSettings();
        emit shortcutsChanged();
    }

    void ShortcutManager::resetCategory(const QString &category)
    {
        for (ShortcutSpec &spec: specs_)
        {
            if (spec.category != category) continue;
            spec.current = spec.defaults;
            applyToAction(spec);
        }
        saveToSettings();
        emit shortcutsChanged();
    }

    void ShortcutManager::resetAll()
    {
        for (ShortcutSpec &spec: specs_)
        {
            spec.current = spec.defaults;
            applyToAction(spec);
        }
        saveToSettings();
        emit shortcutsChanged();
    }

    QStringList ShortcutManager::overridesJson(const ShortcutSpec &spec) const
    {
        if (spec.current == spec.defaults) { return {}; }
        return spec.current;
    }

    void ShortcutManager::loadFromSettings()
    {
        loading_ = true;
        const QJsonObject overrides = settings_.shortcutOverrides();
        for (ShortcutSpec &spec: specs_)
        {
            spec.current = spec.defaults;
            const auto it = overrides.find(spec.id);
            if (it != overrides.end() && it.value().isArray())
            {
                QStringList sequences;
                for (const QJsonValue &value: it.value().toArray())
                {
                    if (value.isString()) sequences.append(value.toString());
                }
                spec.current = sequences;
            }
            if (actions_.contains(spec.id)) { applyToAction(spec); }
        }
        loading_ = false;
        emit shortcutsChanged();
    }

    void ShortcutManager::saveToSettings()
    {
        if (loading_) { return; }
        QJsonObject overrides;
        for (const ShortcutSpec &spec: specs_)
        {
            const QStringList custom = overridesJson(spec);
            if (custom.isEmpty() && spec.current != spec.defaults)
            {
                overrides.insert(spec.id, QJsonArray()); // explicitly unbound
                continue;
            }
            if (!custom.isEmpty())
            {
                QJsonArray array;
                for (const QString &sequence: custom) array.append(sequence);
                overrides.insert(spec.id, array);
            }
        }
        settings_.setShortcutOverrides(overrides);
        settings_.save();
    }

    void ShortcutManager::retranslateActions() { for (ShortcutSpec &spec: specs_) { applyToAction(spec); } }
} // namespace vstg::designer

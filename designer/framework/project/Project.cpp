#include "framework/project/Project.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

#include "vstg/core/Log.hpp"

#if __has_include("vstg/toolchains/project_generator.hpp")
#include "vstg/toolchains/project_generator.hpp"
#define VSTG_HAVE_PROJECT_GENERATOR 1
#endif

namespace vstg::designer
{
    namespace
    {
        std::filesystem::path fsPath(const QString &path) { return std::filesystem::path(path.toStdString()); }

        QString qPath(const std::filesystem::path &path) { return QString::fromStdString(path.string()); }

        QString localized(const vstg::data::LocalizedText &text, const QString &locale)
        {
            return QString::fromStdString(text.resolve(locale.toStdString()));
        }

        QString copyIntoDirectory(const QString &filePath, const QString &targetDir, QString *error)
        {
            const QFileInfo info(filePath);
            if (!info.exists() || !info.isFile())
            {
                if (error != nullptr) *error = QStringLiteral("Not a file: %1").arg(filePath);
                return {};
            }
            QDir().mkpath(targetDir);
            QString target = QDir(targetDir).filePath(info.fileName());
            if (QFile::exists(target))
            {
                // Avoid clobbering an existing imported asset silently.
                const QString base = info.completeBaseName();
                const QString suffix = info.suffix().isEmpty() ? QString() : QStringLiteral(".") + info.suffix();
                int counter = 1;
                while (QFile::exists(target))
                {
                    target = QDir(targetDir).filePath(
                        QStringLiteral("%1_%2%3").arg(base).arg(counter++).arg(suffix));
                }
            }
            if (!QFile::copy(filePath, target))
            {
                if (error != nullptr) { *error = QStringLiteral("Could not copy %1 to %2").arg(filePath, target); }
                return {};
            }
            return QFileInfo(target).fileName();
        }
    } // namespace

    Project::Project(QObject *parent) : QObject(parent) {}

    Project::~Project() = default;

    QString Project::projectFilePath() const { return QDir(rootPath_).filePath(QStringLiteral("project.vstg.json")); }

    QString Project::buildPath() const { return QDir(rootPath_).filePath(QString::fromStdString(manifest_.buildRoot)); }

    bool Project::create(const ProjectCreationOptions &request, QString *error)
    {
#if defined(VSTG_HAVE_PROJECT_GENERATOR)
        vstg::toolchains::ProjectGenerationOptions options;
        options.directory = fsPath(request.directory);
        options.name = request.name.toStdString();
        options.templateName = request.templateId.toStdString();
        options.engineSourceDir = fsPath(engineSourcePath());
        options.vendorEngine = request.vendorEngine;
        options.locales = {"en", "zh-CN", "zh-TW", "ja", "ko"};
        options.logicalWidth = request.logicalWidth;
        options.logicalHeight = request.logicalHeight;
        options.overwrite = false;
        const vstg::toolchains::ProjectGenerationResult result =
                vstg::toolchains::generateProject(options);
        if (!result.ok)
        {
            if (error != nullptr) *error = QString::fromStdString(result.error);
            return false;
        }
        return open(request.directory, error);
#else
        (void) request;
        if (error != nullptr)
        {
            *error = QStringLiteral(
                "The embedded toolchain does not provide a project generator in this build.");
        }
        return false;
#endif
    }

    bool Project::open(const QString &directory, QString *error)
    {
        QString root = directory;
        QFileInfo info(directory);
        if (info.isFile() && info.fileName() == QStringLiteral("project.vstg.json")) { root = info.absolutePath(); }
        const QString manifestFile = QDir(root).filePath(QStringLiteral("project.vstg.json"));
        if (!QFile::exists(manifestFile))
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("Not a VulkanSTG project (project.vstg.json missing):\n%1")
                        .arg(root);
            }
            return false;
        }

        vstg::data::ProjectManifest manifest;
        std::string manifestError;
        if (!vstg::data::ContentDatabase::loadProjectManifest(fsPath(manifestFile), manifest,
                                                              &manifestError))
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("Could not read project manifest:\n%1")
                        .arg(QString::fromStdString(manifestError));
            }
            return false;
        }

        close();

        rootPath_ = QFileInfo(root).absoluteFilePath();
        manifest_ = std::move(manifest);
        name_ = QString::fromStdString(manifest_.name.resolve("en"));
        if (name_.isEmpty()) { name_ = QFileInfo(rootPath_).fileName(); }
        contentRootPath_ = QDir(rootPath_).filePath(QString::fromStdString(manifest_.contentRoot));
        sourcePath_ = QDir(rootPath_).filePath(QString::fromStdString(manifest_.sourceRoot));

        if (!loadContent(error))
        {
            close();
            return false;
        }
        open_ = true;
        emit opened();
        return true;
    }

    bool Project::loadContent(QString *error)
    {
        std::string contentError;
        if (!content_.load(fsPath(contentRootPath_), &contentError))
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("Could not load project content:\n%1")
                        .arg(QString::fromStdString(contentError));
            }
            return false;
        }
        return true;
    }

    void Project::close()
    {
        if (!open_)
        {
            rootPath_.clear();
            contentRootPath_.clear();
            sourcePath_.clear();
            name_.clear();
            return;
        }
        open_ = false;
        content_ = vstg::data::ContentDatabase();
        rootPath_.clear();
        contentRootPath_.clear();
        sourcePath_.clear();
        name_.clear();
        emit closed();
    }

    QString Project::name() const { return name_; }

    ProjectSummary Project::summarize(const QString &directory, const QString &locale)
    {
        ProjectSummary summary;
        if (directory.trimmed().isEmpty())
        {
            summary.error = QStringLiteral("No project folder given.");
            return summary;
        }
        // Accept both the folder and the project.vstg.json path, like open().
        QString root = directory;
        const QFileInfo info(directory);
        if (info.isFile() && info.fileName() == QStringLiteral("project.vstg.json"))
        {
            root = info.absolutePath();
        }
        const QString manifestFile = QDir(root).filePath(QStringLiteral("project.vstg.json"));
        const QFileInfo manifestInfo(manifestFile);
        summary.rootPath = QFileInfo(root).absoluteFilePath();
        if (!manifestInfo.exists() || !manifestInfo.isFile())
        {
            summary.error = QStringLiteral("project.vstg.json not found in %1").arg(summary.rootPath);
            return summary;
        }
        vstg::data::ProjectManifest manifest;
        std::string manifestError;
        if (!vstg::data::ContentDatabase::loadProjectManifest(fsPath(manifestFile), manifest,
                                                              &manifestError))
        {
            summary.error = QStringLiteral("Could not read the project manifest: %1")
                    .arg(QString::fromStdString(manifestError));
            return summary;
        }
        summary.lastModified = manifestInfo.lastModified();
        summary.projectId = QString::fromStdString(manifest.projectId);
        summary.engineVersion = QString::fromStdString(manifest.engineVersion);
        summary.defaultLocale = QString::fromStdString(manifest.defaultLocale);
        const QString effectiveLocale =
                locale.isEmpty() ? summary.defaultLocale : locale;
        summary.name = QString::fromStdString(
            manifest.name.resolve(effectiveLocale.toStdString()));
        if (summary.name.trimmed().isEmpty())
        {
            summary.name = QFileInfo(summary.rootPath).fileName();
        }
        summary.valid = true;
        return summary;
    }

    bool Project::renameProjectFolder(const QString &directory, const QString &newName,
                                      QString *error)
    {
        if (error != nullptr) { error->clear(); }
        const QString trimmed = newName.trimmed();
        if (trimmed.isEmpty())
        {
            if (error != nullptr) { *error = QStringLiteral("The project name must not be empty."); }
            return false;
        }
        if (trimmed.size() > 200)
        {
            if (error != nullptr) { *error = QStringLiteral("The project name is too long."); }
            return false;
        }
        QString root = directory;
        const QFileInfo info(directory);
        if (info.isFile() && info.fileName() == QStringLiteral("project.vstg.json"))
        {
            root = info.absolutePath();
        }
        const QString manifestFile = QDir(root).filePath(QStringLiteral("project.vstg.json"));
        if (!QFileInfo::exists(manifestFile))
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("project.vstg.json not found in %1")
                        .arg(QFileInfo(root).absoluteFilePath());
            }
            return false;
        }
        vstg::data::ProjectManifest manifest;
        std::string manifestError;
        if (!vstg::data::ContentDatabase::loadProjectManifest(fsPath(manifestFile), manifest,
                                                              &manifestError))
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("Could not read the project manifest: %1")
                        .arg(QString::fromStdString(manifestError));
            }
            return false;
        }
        // A project name is authored once: write it to every locale the manifest
        // already carries (plus English/default so the manifest stays resolvable).
        const std::string value = trimmed.toStdString();
        for (const std::string &locale: manifest.name.locales()) { manifest.name.set(locale, value); }
        if (!manifest.defaultLocale.empty()) { manifest.name.set(manifest.defaultLocale, value); }
        manifest.name.set(std::string("en"), value);
        std::string saveError;
        if (!vstg::data::ContentDatabase::saveProjectManifest(fsPath(manifestFile), manifest,
                                                              &saveError))
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("Could not write the project manifest: %1")
                        .arg(QString::fromStdString(saveError));
            }
            return false;
        }
        return true;
    }

    QString Project::engineSourcePath() const
    {
        if (!manifest_.enginePath.empty())
        {
            const QString candidate = QDir(rootPath_).filePath(QString::fromStdString(manifest_.enginePath));
            if (QFileInfo::exists(qPath(fsPath(candidate) / "CMakeLists.txt")))
            {
                return QFileInfo(candidate).absoluteFilePath();
            }
        }
        const QString vendored =
                QDir(rootPath_).filePath(QStringLiteral("vendor/VulkanSTG_Engine/CMakeLists.txt"));
        if (QFileInfo::exists(vendored)) { return QFileInfo(vendored).absolutePath(); }
#ifdef VSTG_ENGINE_SOURCE_DIR
        return QString::fromUtf8(VSTG_ENGINE_SOURCE_DIR);
#else
        return {};
#endif
    }

    QString Project::localizedName(vstg::data::DocumentType type, const QString &id,
                                   const QString &locale) const
    {
        const std::string key = id.toStdString();
        if (const auto *doc = content_.findCharacter(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findPattern(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findStage(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findDialogue(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findBackground(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findAudio(key)) return localized(doc->title, locale);
        if (const auto *doc = content_.findScreen(key)) return localized(doc->title, locale);
        if (const auto *doc = content_.findStory(key)) return localized(doc->title, locale);
        if (const auto *doc = content_.findFont(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findShape(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findMotion(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findLaser(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findAdvanced(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findSpellCard(key)) return localized(doc->name, locale);
        if (const auto *doc = content_.findGameConfig(key)) return localized(doc->title, locale);
        if (type == vstg::data::DocumentType::Manifest) { return localized(content_.manifest().title, locale); }
        return id;
    }

    bool Project::saveAll(QString *error)
    {
        if (!open_) return true;
        std::string contentError;
        if (!content_.saveAll(&contentError))
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("Saving content failed:\n%1")
                        .arg(QString::fromStdString(contentError));
            }
            return false;
        }
        if (!saveManifest(error)) { return false; }
        emit contentChanged();
        emit projectSaved();
        return true;
    }

    bool Project::saveManifest(QString *error)
    {
        if (rootPath_.isEmpty()) return true;
        std::string manifestError;
        if (!vstg::data::ContentDatabase::saveProjectManifest(fsPath(projectFilePath()), manifest_,
                                                              &manifestError))
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("Saving project manifest failed:\n%1")
                        .arg(QString::fromStdString(manifestError));
            }
            return false;
        }
        return true;
    }

    bool Project::saveContentDocument(vstg::data::DocumentType type, const QString &id,
                                      QString *error)
    {
        if (!open_)
        {
            if (error != nullptr) *error = QStringLiteral("No project is open.");
            return false;
        }
        std::string contentError;
        bool ok = false;
        const std::string key = id.toStdString();
        using vstg::data::DocumentType;
        switch (type)
        {
            case DocumentType::Manifest: ok = content_.saveManifest(&contentError);
                break;
            case DocumentType::Character:
                if (const auto *doc = content_.findCharacter(key)) ok = content_.saveCharacter(*doc, &contentError);
                break;
            case DocumentType::Pattern:
                if (const auto *doc = content_.findPattern(key)) ok = content_.savePattern(*doc, &contentError);
                break;
            case DocumentType::Stage:
                if (const auto *doc = content_.findStage(key)) ok = content_.saveStage(*doc, &contentError);
                break;
            case DocumentType::Dialogue:
                if (const auto *doc = content_.findDialogue(key)) ok = content_.saveDialogue(*doc, &contentError);
                break;
            case DocumentType::Background:
                if (const auto *doc = content_.findBackground(key)) ok = content_.saveBackground(*doc, &contentError);
                break;
            case DocumentType::Audio:
                if (const auto *doc = content_.findAudio(key)) ok = content_.saveAudio(*doc, &contentError);
                break;
            case DocumentType::Screen:
                if (const auto *doc = content_.findScreen(key)) ok = content_.saveScreen(*doc, &contentError);
                break;
            case DocumentType::Story:
                if (const auto *doc = content_.findStory(key)) ok = content_.saveStory(*doc, &contentError);
                break;
            case DocumentType::Font:
                if (const auto *doc = content_.findFont(key)) ok = content_.saveFont(*doc, &contentError);
                break;
            case DocumentType::BulletShape:
                if (const auto *doc = content_.findShape(key)) ok = content_.saveShape(*doc, &contentError);
                break;
            case DocumentType::BulletMotion:
                if (const auto *doc = content_.findMotion(key)) ok = content_.saveMotion(*doc, &contentError);
                break;
            case DocumentType::Laser:
                if (const auto *doc = content_.findLaser(key)) ok = content_.saveLaser(*doc, &contentError);
                break;
            case DocumentType::AdvancedBullet:
                if (const auto *doc = content_.findAdvanced(key)) ok = content_.saveAdvanced(*doc, &contentError);
                break;
            case DocumentType::SpellCard:
                if (const auto *doc = content_.findSpellCard(key)) ok = content_.saveSpellCard(*doc, &contentError);
                break;
            case DocumentType::GameConfig:
                if (const auto *doc = content_.findGameConfig(key)) ok = content_.saveGameConfig(*doc, &contentError);
                break;
            case DocumentType::Project:
                ok = saveManifest(error);
                break;
        }
        if (!ok)
        {
            if (error != nullptr && !contentError.empty()) { *error = QString::fromStdString(contentError); }
            return false;
        }
        emit documentSaved(type, id);
        return true;
    }

    bool Project::deleteContentDocument(vstg::data::DocumentType type, const QString &id,
                                        QString *error)
    {
        if (!open_) return false;
        if (!content_.remove(type, id.toStdString()))
        {
            if (error != nullptr) *error = QStringLiteral("Document not found: %1").arg(id);
            return false;
        }
        std::string fileError;
        if (!content_.deleteDocumentFile(type, id.toStdString(), &fileError))
        {
            if (error != nullptr) *error = QString::fromStdString(fileError);
            return false;
        }
        emit documentDeleted(type, id);
        emit contentChanged();
        return true;
    }


    namespace
    {
        bool replaceReference(std::string &field, const std::string &from, const std::string &to)
        {
            if (field != from) return false;
            field = to;
            return true;
        }
    } // namespace

    bool Project::renameContentDocument(vstg::data::DocumentType type, const QString &oldId,
                                        const QString &newId, QString *error)
    {
        if (!open_)
        {
            if (error != nullptr) *error = QStringLiteral("No project is open.");
            return false;
        }
        static const QRegularExpression idPattern(QStringLiteral("^[a-z0-9][a-z0-9_-]{0,63}$"));
        if (!idPattern.match(newId).hasMatch())
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("Ids may only contain a-z, 0-9, '-' and '_' (max 64 characters) "
                    "and must not start with '-' or '_'.");
            }
            return false;
        }
        const std::string from = oldId.toStdString();
        const std::string to = newId.toStdString();
        using vstg::data::DocumentType;

        auto exists = [this, &to](DocumentType kind)
        {
            switch (kind)
            {
                case DocumentType::Stage: return content_.findStage(to) != nullptr;
                case DocumentType::Pattern: return content_.findPattern(to) != nullptr;
                case DocumentType::Screen: return content_.findScreen(to) != nullptr;
                case DocumentType::Story: return content_.findStory(to) != nullptr;
                case DocumentType::Character: return content_.findCharacter(to) != nullptr;
                case DocumentType::Dialogue: return content_.findDialogue(to) != nullptr;
                case DocumentType::Background: return content_.findBackground(to) != nullptr;
                case DocumentType::Audio: return content_.findAudio(to) != nullptr;
                case DocumentType::Font: return content_.findFont(to) != nullptr;
                case DocumentType::BulletShape: return content_.findShape(to) != nullptr;
                case DocumentType::BulletMotion: return content_.findMotion(to) != nullptr;
                case DocumentType::Laser: return content_.findLaser(to) != nullptr;
                case DocumentType::AdvancedBullet: return content_.findAdvanced(to) != nullptr;
                case DocumentType::SpellCard: return content_.findSpellCard(to) != nullptr;
                case DocumentType::GameConfig: return content_.findGameConfig(to) != nullptr;
                case DocumentType::Manifest:
                case DocumentType::Project: return false;
            }
            return false;
        };
        if (exists(type))
        {
            if (error != nullptr) *error = QStringLiteral("An asset with id '%1' already exists.").arg(newId);
            return false;
        }

        bool anyReferenceChanged = false;
        const auto touch = [&anyReferenceChanged](bool changed) { anyReferenceChanged |= changed; };
        const auto in = [&from, &to](std::string &field) { return replaceReference(field, from, to); };

        // 1. Rewrite cross-document references for the renamed document kind.
        switch (type)
        {
            case DocumentType::Character:
                for (auto &[id, stage]: content_.stages())
                {
                    Q_UNUSED(id);
                    for (auto &event: stage.events) { touch(in(event.boss.characterId)); }
                }
                for (auto &[id, spell]: content_.spellCards())
                {
                    Q_UNUSED(id);
                    touch(in(spell.characterId));
                }
                for (auto &[id, story]: content_.stories())
                {
                    Q_UNUSED(id);
                    for (auto &scene: story.scenes) { for (auto &node: scene.nodes) touch(in(node.speakerId)); }
                }
                break;
            case DocumentType::Pattern:
                for (auto &[id, stage]: content_.stages())
                {
                    Q_UNUSED(id);
                    for (auto &event: stage.events)
                    {
                        touch(in(event.wave.pattern));
                        for (auto &phase: event.boss.phases) touch(in(phase.pattern));
                    }
                }
                for (auto &[id, spell]: content_.spellCards())
                {
                    Q_UNUSED(id);
                    touch(in(spell.patternId));
                }
                break;
            case DocumentType::Dialogue:
                for (auto &[id, stage]: content_.stages())
                {
                    Q_UNUSED(id);
                    for (auto &event: stage.events)
                    {
                        touch(in(event.dialogue));
                        touch(in(event.boss.dialogue));
                    }
                }
                break;
            case DocumentType::Background:
                for (auto &[id, stage]: content_.stages())
                {
                    Q_UNUSED(id);
                    touch(in(stage.background));
                }
                for (auto &[id, screen]: content_.screens())
                {
                    Q_UNUSED(id);
                    touch(in(screen.background));
                }
                for (auto &[id, story]: content_.stories())
                {
                    Q_UNUSED(id);
                    for (auto &scene: story.scenes) touch(in(scene.backgroundId));
                    for (auto &ending: story.endings) touch(in(ending.backgroundId));
                }
                break;
            case DocumentType::Audio:
                for (auto &[id, stage]: content_.stages())
                {
                    Q_UNUSED(id);
                    touch(in(stage.music));
                    touch(in(stage.bossMusic));
                    for (auto &event: stage.events)
                    {
                        touch(in(event.music));
                        touch(in(event.boss.music));
                        touch(in(event.wave.music));
                        touch(in(event.wave.sfx));
                    }
                }
                for (auto &[id, screen]: content_.screens())
                {
                    Q_UNUSED(id);
                    touch(in(screen.music));
                    touch(in(screen.ambience));
                }
                for (auto &[id, story]: content_.stories())
                {
                    Q_UNUSED(id);
                    for (auto &scene: story.scenes)
                    {
                        touch(in(scene.musicId));
                        for (auto &node: scene.nodes)
                        {
                            touch(in(node.musicId));
                            touch(in(node.voiceId));
                        }
                    }
                    for (auto &ending: story.endings) touch(in(ending.musicId));
                }
                for (auto &[id, spell]: content_.spellCards())
                {
                    Q_UNUSED(id);
                    touch(in(spell.startSfx));
                    touch(in(spell.declareVoice));
                }
                break;
            case DocumentType::Screen:
                for (auto &[id, screen]: content_.screens())
                {
                    Q_UNUSED(id);
                    touch(in(screen.nextScreen));
                }
                for (auto &[id, story]: content_.stories())
                {
                    Q_UNUSED(id);
                    for (auto &ending: story.endings) touch(in(ending.screenId));
                }
                for (auto &[id, config]: content_.gameConfigs())
                {
                    Q_UNUSED(id);
                    touch(in(config.splashScreen));
                    touch(in(config.titleScreen));
                    touch(in(config.endingScreen));
                    touch(in(config.layout.hudOverlayScreen));
                }
                break;
            case DocumentType::Story:
                for (auto &[id, config]: content_.gameConfigs())
                {
                    Q_UNUSED(id);
                    touch(in(config.story));
                }
                break;
            case DocumentType::Font:
                for (auto &[id, character]: content_.characters())
                {
                    Q_UNUSED(id);
                    touch(in(character.defaultFont));
                }
                for (auto &[id, screen]: content_.screens())
                {
                    Q_UNUSED(id);
                    for (auto &element: screen.elements) touch(in(element.fontId));
                }
                for (auto &[id, story]: content_.stories())
                {
                    Q_UNUSED(id);
                    for (auto &scene: story.scenes) { for (auto &node: scene.nodes) touch(in(node.fontId)); }
                }
                for (auto &[id, config]: content_.gameConfigs())
                {
                    Q_UNUSED(id);
                    touch(in(config.defaultFont));
                }
                break;
            case DocumentType::BulletShape:
                for (auto &[id, pattern]: content_.patterns())
                {
                    Q_UNUSED(id);
                    for (auto &emitter: pattern.emitters)
                    {
                        touch(in(emitter.shapeId));
                        touch(in(emitter.bullet.shapeId));
                    }
                }
                for (auto &[id, advanced]: content_.advanced())
                {
                    Q_UNUSED(id);
                    touch(in(advanced.shapeId));
                    touch(in(advanced.splitShapeId));
                }
                break;
            case DocumentType::BulletMotion:
                for (auto &[id, pattern]: content_.patterns())
                {
                    Q_UNUSED(id);
                    for (auto &emitter: pattern.emitters) touch(in(emitter.motionId));
                }
                for (auto &[id, laser]: content_.lasers())
                {
                    Q_UNUSED(id);
                    touch(in(laser.motionId));
                }
                for (auto &[id, advanced]: content_.advanced())
                {
                    Q_UNUSED(id);
                    touch(in(advanced.motionId));
                }
                break;
            case DocumentType::Laser:
                for (auto &[id, pattern]: content_.patterns())
                {
                    Q_UNUSED(id);
                    for (auto &emitter: pattern.emitters) touch(in(emitter.laserId));
                }
                break;
            case DocumentType::AdvancedBullet:
                for (auto &[id, pattern]: content_.patterns())
                {
                    Q_UNUSED(id);
                    for (auto &emitter: pattern.emitters) touch(in(emitter.advancedId));
                }
                break;
            case DocumentType::SpellCard:
                for (auto &[id, stage]: content_.stages())
                {
                    Q_UNUSED(id);
                    for (auto &event: stage.events)
                    {
                        touch(in(event.spellCard));
                        for (auto &phase: event.boss.phases) touch(in(phase.spellCard));
                    }
                }
                break;
            case DocumentType::GameConfig:
                // The manifest references the GameConfig by id in a derived field only;
                // configs are selected by the project's first config document.
                break;
            case DocumentType::Stage:
                break;
            case DocumentType::Manifest:
            case DocumentType::Project:
                break;
        }

        // 2. Move the document itself: read, rewrite id, save as new file, delete old.
        bool moved = false;
        switch (type)
        {
            case DocumentType::Stage:
            {
                if (auto *doc = content_.findStage(from))
                {
                    vstg::data::Stage copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveStage(copy, nullptr);
                }
                break;
            }
            case DocumentType::Pattern:
            {
                if (auto *doc = content_.findPattern(from))
                {
                    vstg::data::DanmakuPattern copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.savePattern(copy, nullptr);
                }
                break;
            }
            case DocumentType::Screen:
            {
                if (auto *doc = content_.findScreen(from))
                {
                    vstg::data::ScreenSpec copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveScreen(copy, nullptr);
                }
                break;
            }
            case DocumentType::Story:
            {
                if (auto *doc = content_.findStory(from))
                {
                    vstg::data::Story copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveStory(copy, nullptr);
                }
                break;
            }
            case DocumentType::Character:
            {
                if (auto *doc = content_.findCharacter(from))
                {
                    vstg::data::Character copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveCharacter(copy, nullptr);
                }
                break;
            }
            case DocumentType::Dialogue:
            {
                if (auto *doc = content_.findDialogue(from))
                {
                    vstg::data::Dialogue copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveDialogue(copy, nullptr);
                }
                break;
            }
            case DocumentType::Background:
            {
                if (auto *doc = content_.findBackground(from))
                {
                    vstg::data::Background copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveBackground(copy, nullptr);
                }
                break;
            }
            case DocumentType::Audio:
            {
                if (auto *doc = content_.findAudio(from))
                {
                    vstg::data::AudioAsset copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveAudio(copy, nullptr);
                }
                break;
            }
            case DocumentType::Font:
            {
                if (auto *doc = content_.findFont(from))
                {
                    vstg::data::FontSpec copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveFont(copy, nullptr);
                }
                break;
            }
            case DocumentType::BulletShape:
            {
                if (auto *doc = content_.findShape(from))
                {
                    vstg::data::BulletShape copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveShape(copy, nullptr);
                }
                break;
            }
            case DocumentType::BulletMotion:
            {
                if (auto *doc = content_.findMotion(from))
                {
                    vstg::data::BulletMotion copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveMotion(copy, nullptr);
                }
                break;
            }
            case DocumentType::Laser:
            {
                if (auto *doc = content_.findLaser(from))
                {
                    vstg::data::LaserSpec copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveLaser(copy, nullptr);
                }
                break;
            }
            case DocumentType::AdvancedBullet:
            {
                if (auto *doc = content_.findAdvanced(from))
                {
                    vstg::data::AdvancedBulletSpec copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveAdvanced(copy, nullptr);
                }
                break;
            }
            case DocumentType::SpellCard:
            {
                if (auto *doc = content_.findSpellCard(from))
                {
                    vstg::data::SpellCard copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveSpellCard(copy, nullptr);
                }
                break;
            }
            case DocumentType::GameConfig:
            {
                if (auto *doc = content_.findGameConfig(from))
                {
                    vstg::data::GameConfig copy = *doc;
                    copy.id = to;
                    content_.remove(type, from);
                    content_.insert(copy);
                    moved = content_.saveGameConfig(copy, nullptr);
                }
                break;
            }
            case DocumentType::Manifest:
            case DocumentType::Project:
                break;
        }
        if (!moved)
        {
            if (error != nullptr) *error = QStringLiteral("Could not move the document '%1'.").arg(oldId);
            return false;
        }
        // Delete the old file only after the new one was written successfully.
        content_.deleteDocumentFile(type, from, nullptr);

        // 3. Persist the reference updates (deterministic full save is fine here).
        std::string saveError;
        if (!content_.saveAll(&saveError) || !saveManifest(error))
        {
            if (error != nullptr && !saveError.empty()) *error = QString::fromStdString(saveError);
            return false;
        }
        content_.refreshIdLists();
        emit documentRenamed(type, oldId, newId);
        emit contentChanged();
        return true;
    }

    bool Project::createContentDocument(vstg::data::DocumentType type, const QString &id,
                                        QString *error)
    {
        if (!open_)
        {
            if (error != nullptr) *error = QStringLiteral("No project is open.");
            return false;
        }
        using vstg::data::DocumentType;
        const std::string key = id.toStdString();
        std::string contentError;
        bool ok = true;
        switch (type)
        {
            case DocumentType::Character:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultCharacter(
                    key, vstg::data::CharacterRole::Player);
                ok = content_.insert(doc) && content_.saveCharacter(doc, &contentError);
                break;
            }
            case DocumentType::Pattern:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultPattern(key);
                ok = content_.insert(doc) && content_.savePattern(doc, &contentError);
                break;
            }
            case DocumentType::Stage:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultStage(key);
                ok = content_.insert(doc) && content_.saveStage(doc, &contentError);
                break;
            }
            case DocumentType::Dialogue:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultDialogue(key);
                ok = content_.insert(doc) && content_.saveDialogue(doc, &contentError);
                break;
            }
            case DocumentType::Background:
            {
                vstg::data::Background doc;
                doc.id = key;
                doc.name = vstg::data::LocalizedText(key);
                ok = content_.insert(doc) && content_.saveBackground(doc, &contentError);
                break;
            }
            case DocumentType::Audio:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultAudio(
                    key, vstg::data::AudioCategory::Music);
                ok = content_.insert(doc) && content_.saveAudio(doc, &contentError);
                break;
            }
            case DocumentType::Screen:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultScreen(
                    key, vstg::data::ScreenKind::Custom);
                ok = content_.insert(doc) && content_.saveScreen(doc, &contentError);
                break;
            }
            case DocumentType::Story:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultStory(key);
                ok = content_.insert(doc) && content_.saveStory(doc, &contentError);
                break;
            }
            case DocumentType::Font:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultFont(key);
                ok = content_.insert(doc) && content_.saveFont(doc, &contentError);
                break;
            }
            case DocumentType::BulletShape:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultShape(key);
                ok = content_.insert(doc) && content_.saveShape(doc, &contentError);
                break;
            }
            case DocumentType::BulletMotion:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultMotion(key);
                ok = content_.insert(doc) && content_.saveMotion(doc, &contentError);
                break;
            }
            case DocumentType::Laser:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultLaser(key);
                ok = content_.insert(doc) && content_.saveLaser(doc, &contentError);
                break;
            }
            case DocumentType::AdvancedBullet:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultAdvanced(key);
                ok = content_.insert(doc) && content_.saveAdvanced(doc, &contentError);
                break;
            }
            case DocumentType::SpellCard:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultSpellCard(key);
                ok = content_.insert(doc) && content_.saveSpellCard(doc, &contentError);
                break;
            }
            case DocumentType::GameConfig:
            {
                const auto doc = vstg::data::ContentDatabase::makeDefaultGameConfig(key);
                ok = content_.insert(doc) && content_.saveGameConfig(doc, &contentError);
                break;
            }
            case DocumentType::Manifest:
            case DocumentType::Project:
                break;
        }
        if (!ok)
        {
            if (error != nullptr)
            {
                *error = contentError.empty()
                             ? QStringLiteral("Could not create document.")
                             : QString::fromStdString(contentError);
            }
            return false;
        }
        content_.refreshIdLists();
        emit documentCreated(type, id);
        emit contentChanged();
        return true;
    }

    bool Project::importTexture(const QStringList &files, QStringList *imported, QString *error)
    {
        if (!open_) return false;
        const QString target = QDir(contentRootPath_).filePath(QStringLiteral("textures"));
        for (const QString &file: files)
        {
            QString copyError;
            const QString name = copyIntoDirectory(file, target, &copyError);
            if (name.isEmpty())
            {
                if (error != nullptr) *error = copyError;
                return false;
            }
            if (imported != nullptr) imported->append(name);
        }
        emit contentChanged();
        return true;
    }

    bool Project::importAudio(const QStringList &files, bool music, QStringList *imported,
                              QString *error)
    {
        if (!open_) return false;
        const QString target = QDir(contentRootPath_)
                .filePath(music
                              ? QStringLiteral("audio/bgm")
                              : QStringLiteral("audio/sfx"));
        for (const QString &file: files)
        {
            QString copyError;
            const QString name = copyIntoDirectory(file, target, &copyError);
            if (name.isEmpty())
            {
                if (error != nullptr) *error = copyError;
                return false;
            }
            if (imported != nullptr) imported->append(name);
        }
        emit contentChanged();
        return true;
    }

    bool Project::importFont(const QStringList &files, QStringList *imported, QString *error)
    {
        if (!open_) return false;
        const QString target = QDir(contentRootPath_).filePath(QStringLiteral("fonts"));
        for (const QString &file: files)
        {
            QString copyError;
            const QString name = copyIntoDirectory(file, target, &copyError);
            if (name.isEmpty())
            {
                if (error != nullptr) *error = copyError;
                return false;
            }
            if (imported != nullptr) imported->append(name);
        }
        emit contentChanged();
        return true;
    }

    QString Project::resolveContentRelative(const QString &relative) const
    {
        return QDir(contentRootPath_).filePath(relative);
    }
} // namespace vstg::designer

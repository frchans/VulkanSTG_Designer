#include "framework/assets/AssetDatabase.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QRegularExpression>

#include "framework/project/Project.hpp"

#include <algorithm>
#include <map>

namespace vstg::designer
{
    namespace
    {
        using vstg::data::DocumentType;

        template<typename Map, typename GetName>
        QList<AssetEntry> collect(const Map &map, DocumentType type, const QString &locale,
                                  GetName getName)
        {
            QList<AssetEntry> result;
            result.reserve(static_cast<int>(map.size()));
            for (const auto &[id, document]: map)
            {
                AssetEntry entry;
                entry.type = type;
                entry.id = QString::fromStdString(id);
                entry.name = QString::fromStdString(getName(document).resolve(locale.toStdString()));
                if (entry.name.isEmpty()) entry.name = entry.id;
                result.append(entry);
            }
            std::sort(result.begin(), result.end(),
                      [](const AssetEntry &a, const AssetEntry &b) { return a.id < b.id; });
            return result;
        }
    } // namespace

    AssetDatabase::AssetDatabase(QObject *parent) : QObject(parent) {}

    void AssetDatabase::setProject(Project *project)
    {
        project_ = project;
        rebuild();
    }

    QString AssetDatabase::typeTitleKey(DocumentType type)
    {
        switch (type)
        {
            case DocumentType::Stage: return QStringLiteral("asset.type.stage");
            case DocumentType::Pattern: return QStringLiteral("asset.type.danmaku");
            case DocumentType::Screen: return QStringLiteral("asset.type.screen");
            case DocumentType::Story: return QStringLiteral("asset.type.story");
            case DocumentType::Character: return QStringLiteral("asset.type.character");
            case DocumentType::Dialogue: return QStringLiteral("asset.type.dialogue");
            case DocumentType::Background: return QStringLiteral("asset.type.background");
            case DocumentType::Audio: return QStringLiteral("asset.type.audio");
            case DocumentType::Font: return QStringLiteral("asset.type.font");
            case DocumentType::BulletShape: return QStringLiteral("asset.type.bulletShape");
            case DocumentType::BulletMotion: return QStringLiteral("asset.type.bulletMotion");
            case DocumentType::Laser: return QStringLiteral("asset.type.laser");
            case DocumentType::AdvancedBullet: return QStringLiteral("asset.type.advancedBullet");
            case DocumentType::SpellCard: return QStringLiteral("asset.type.spellCard");
            case DocumentType::GameConfig: return QStringLiteral("asset.type.gameConfig");
            case DocumentType::Manifest: return QStringLiteral("asset.type.manifest");
            case DocumentType::Project: return QStringLiteral("asset.type.project");
        }
        return QStringLiteral("asset.type.unknown");
    }

    QString AssetDatabase::typeEnglishName(DocumentType type)
    {
        switch (type)
        {
            case DocumentType::Stage: return QStringLiteral("Stages");
            case DocumentType::Pattern: return QStringLiteral("Danmaku Patterns");
            case DocumentType::Screen: return QStringLiteral("Screens");
            case DocumentType::Story: return QStringLiteral("Stories & Endings");
            case DocumentType::Character: return QStringLiteral("Characters");
            case DocumentType::Dialogue: return QStringLiteral("Dialogues");
            case DocumentType::Background: return QStringLiteral("Backgrounds");
            case DocumentType::Audio: return QStringLiteral("Audio Library");
            case DocumentType::Font: return QStringLiteral("Fonts");
            case DocumentType::BulletShape: return QStringLiteral("Bullet Shapes");
            case DocumentType::BulletMotion: return QStringLiteral("Bullet Motions");
            case DocumentType::Laser: return QStringLiteral("Lasers");
            case DocumentType::AdvancedBullet: return QStringLiteral("Advanced Bullets");
            case DocumentType::SpellCard: return QStringLiteral("Spell Cards");
            case DocumentType::GameConfig: return QStringLiteral("Game Configs");
            case DocumentType::Manifest: return QStringLiteral("Game");
            case DocumentType::Project: return QStringLiteral("Project");
        }
        return QStringLiteral("Assets");
    }

    QString AssetDatabase::typeIcon(DocumentType type)
    {
        switch (type)
        {
            case DocumentType::Stage: return QStringLiteral("STG");
            case DocumentType::Pattern: return QStringLiteral("DMK");
            case DocumentType::Screen: return QStringLiteral("UI");
            case DocumentType::Story: return QStringLiteral("STR");
            case DocumentType::Character: return QStringLiteral("CHR");
            case DocumentType::Dialogue: return QStringLiteral("DLG");
            case DocumentType::Background: return QStringLiteral("BG");
            case DocumentType::Audio: return QStringLiteral("AUD");
            case DocumentType::Font: return QStringLiteral("FNT");
            case DocumentType::BulletShape: return QStringLiteral("SHP");
            case DocumentType::BulletMotion: return QStringLiteral("MOT");
            case DocumentType::Laser: return QStringLiteral("LSR");
            case DocumentType::AdvancedBullet: return QStringLiteral("ADV");
            case DocumentType::SpellCard: return QStringLiteral("SPL");
            case DocumentType::GameConfig: return QStringLiteral("CFG");
            case DocumentType::Manifest: return QStringLiteral("GME");
            case DocumentType::Project: return QStringLiteral("PRJ");
        }
        return QStringLiteral("?");
    }

    bool AssetDatabase::isDocumentType(DocumentType type)
    {
        return type != DocumentType::Manifest && type != DocumentType::Project;
    }

    void AssetDatabase::rebuild()
    {
        textures_.clear();
        audioFiles_.clear();
        fontFiles_.clear();
        scanBinaryAssets();
        emit rebuilt();
    }

    void AssetDatabase::scanBinaryAssets()
    {
        if (project_ == nullptr || !project_->isOpen()) { return; }
        const QString contentRoot = project_->contentRootPath();
        const auto scan = [&](const QString &relative, const QStringList &filters, QStringList *out)
        {
            const QString directory = QDir(contentRoot).filePath(relative);
            QDirIterator it(directory, filters, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext())
            {
                const QString file = it.next();
                *out << QDir(contentRoot).relativeFilePath(file);
            }
            out->sort();
        };
        scan(QStringLiteral("textures"), {
                 QStringLiteral("*.png"), QStringLiteral("*.jpg"),
                 QStringLiteral("*.jpeg"), QStringLiteral("*.bmp"),
                 QStringLiteral("*.tga")
             }, &textures_);
        scan(QStringLiteral("audio"),
             {
                 QStringLiteral("*.wav"), QStringLiteral("*.mp3"), QStringLiteral("*.ogg"),
                 QStringLiteral("*.flac")
             }, &audioFiles_);
        scan(QStringLiteral("fonts"),
             {QStringLiteral("*.ttf"), QStringLiteral("*.otf"), QStringLiteral("*.ttc")}, &fontFiles_);
    }

    QList<AssetEntry> AssetDatabase::entries(DocumentType type) const
    {
        if (project_ == nullptr || !project_->isOpen()) { return {}; }
        const vstg::data::ContentDatabase &content = project_->content();
        switch (type)
        {
            case DocumentType::Stage:
                return collect(content.stages(), type, locale_,
                               [](const vstg::data::Stage &d) { return d.name; });
            case DocumentType::Pattern:
                return collect(content.patterns(), type, locale_,
                               [](const vstg::data::DanmakuPattern &d) { return d.name; });
            case DocumentType::Screen:
                return collect(content.screens(), type, locale_,
                               [](const vstg::data::ScreenSpec &d) { return d.title; });
            case DocumentType::Story:
                return collect(content.stories(), type, locale_,
                               [](const vstg::data::Story &d) { return d.title; });
            case DocumentType::Character:
                return collect(content.characters(), type, locale_,
                               [](const vstg::data::Character &d) { return d.name; });
            case DocumentType::Dialogue:
                return collect(content.dialogues(), type, locale_,
                               [](const vstg::data::Dialogue &d) { return d.name; });
            case DocumentType::Background:
                return collect(content.backgrounds(), type, locale_,
                               [](const vstg::data::Background &d) { return d.name; });
            case DocumentType::Audio:
                return collect(content.audio(), type, locale_,
                               [](const vstg::data::AudioAsset &d) { return d.title; });
            case DocumentType::Font:
                return collect(content.fonts(), type, locale_,
                               [](const vstg::data::FontSpec &d) { return d.name; });
            case DocumentType::BulletShape:
                return collect(content.shapes(), type, locale_,
                               [](const vstg::data::BulletShape &d) { return d.name; });
            case DocumentType::BulletMotion:
                return collect(content.motions(), type, locale_,
                               [](const vstg::data::BulletMotion &d) { return d.name; });
            case DocumentType::Laser:
                return collect(content.lasers(), type, locale_,
                               [](const vstg::data::LaserSpec &d) { return d.name; });
            case DocumentType::AdvancedBullet:
                return collect(content.advanced(), type, locale_,
                               [](const vstg::data::AdvancedBulletSpec &d) { return d.name; });
            case DocumentType::SpellCard:
                return collect(content.spellCards(), type, locale_,
                               [](const vstg::data::SpellCard &d) { return d.name; });
            case DocumentType::GameConfig:
                return collect(content.gameConfigs(), type, locale_,
                               [](const vstg::data::GameConfig &d) { return d.title; });
            case DocumentType::Manifest:
            case DocumentType::Project:
                return {};
        }
        return {};
    }

    QList<DocumentType> AssetDatabase::documentTypes() const
    {
        return {
            DocumentType::Stage, DocumentType::Pattern, DocumentType::Screen,
            DocumentType::Story, DocumentType::Character, DocumentType::Dialogue,
            DocumentType::Background, DocumentType::Audio, DocumentType::Font,
            DocumentType::BulletShape, DocumentType::BulletMotion, DocumentType::Laser,
            DocumentType::AdvancedBullet, DocumentType::SpellCard, DocumentType::GameConfig,
        };
    }

    QString AssetDatabase::localizedName(DocumentType type, const QString &id,
                                         const QString &locale) const
    {
        if (project_ == nullptr) return id;
        return project_->localizedName(type, id, locale);
    }

    QString AssetDatabase::displayName(DocumentType type, const QString &id,
                                       const QString &locale) const { return localizedName(type, id, locale); }

    QString AssetDatabase::suggestNewId(DocumentType type) const
    {
        if (project_ == nullptr || !project_->isOpen()) { return QStringLiteral("new_01"); }
        QList<AssetEntry> existing = entries(type);
        QString prefix = QStringLiteral("new");
        switch (type)
        {
            case DocumentType::Stage: prefix = QStringLiteral("stage");
                break;
            case DocumentType::Pattern: prefix = QStringLiteral("pattern");
                break;
            case DocumentType::Screen: prefix = QStringLiteral("screen");
                break;
            case DocumentType::Story: prefix = QStringLiteral("story");
                break;
            case DocumentType::Character: prefix = QStringLiteral("character");
                break;
            case DocumentType::Dialogue: prefix = QStringLiteral("dialogue");
                break;
            case DocumentType::Background: prefix = QStringLiteral("bg");
                break;
            case DocumentType::Audio: prefix = QStringLiteral("audio");
                break;
            case DocumentType::Font: prefix = QStringLiteral("font");
                break;
            case DocumentType::BulletShape: prefix = QStringLiteral("shape");
                break;
            case DocumentType::BulletMotion: prefix = QStringLiteral("motion");
                break;
            case DocumentType::Laser: prefix = QStringLiteral("laser");
                break;
            case DocumentType::AdvancedBullet: prefix = QStringLiteral("advanced");
                break;
            case DocumentType::SpellCard: prefix = QStringLiteral("spell");
                break;
            case DocumentType::GameConfig: prefix = QStringLiteral("config");
                break;
            default: break;
        }
        for (int index = 1; index < 1000; ++index)
        {
            const QString candidate = QStringLiteral("%1_%2").arg(prefix).arg(index, 2, 10, QLatin1Char('0'));
            bool taken = false;
            for (const AssetEntry &entry: existing)
            {
                if (entry.id == candidate)
                {
                    taken = true;
                    break;
                }
            }
            if (!taken) return candidate;
        }
        return QStringLiteral("%1_%2").arg(prefix).arg(existing.size() + 1);
    }

    QStringList AssetDatabase::usagesOf(DocumentType type, const QString &id) const
    {
        QStringList result;
        if (project_ == nullptr || !project_->isOpen()) { return result; }
        const vstg::data::ContentDatabase &content = project_->content();
        const std::string key = id.toStdString();
        const auto add = [&result](const QString &label) { if (!result.contains(label)) result.append(label); };
        const auto contains = [&key](const std::string &value) { return value == key; };

        for (const auto &[stageId, stage]: content.stages())
        {
            const QString label = QStringLiteral("Stage: %1").arg(QString::fromStdString(stageId));
            if (type == DocumentType::Background && contains(stage.background)) add(label);
            if (type == DocumentType::Audio && (contains(stage.music) || contains(stage.bossMusic))) add(label);
            if (type == DocumentType::Story && contains(stage.storyScene)) add(label);
            for (const auto &event: stage.events)
            {
                if (type == DocumentType::Dialogue && contains(event.dialogue)) add(label);
                if (type == DocumentType::Pattern && contains(event.wave.pattern)) add(label);
                if (type == DocumentType::Dialogue && contains(event.boss.dialogue)) add(label);
                if (type == DocumentType::SpellCard && contains(event.spellCard)) add(label);
                if (type == DocumentType::Audio && (contains(event.music) || contains(event.boss.music))) add(label);
                for (const auto &phase: event.boss.phases)
                {
                    if (type == DocumentType::Pattern && contains(phase.pattern)) add(label);
                    if (type == DocumentType::SpellCard && contains(phase.spellCard)) add(label);
                }
            }
        }
        for (const auto &[storyId, story]: content.stories())
        {
            const QString label = QStringLiteral("Story: %1").arg(QString::fromStdString(storyId));
            for (const auto &scene: story.scenes)
            {
                if (type == DocumentType::Background && contains(scene.backgroundId)) add(label);
                if (type == DocumentType::Audio && contains(scene.musicId)) add(label);
                for (const auto &node: scene.nodes)
                {
                    if (type == DocumentType::Character && contains(node.speakerId)) add(label);
                    if (type == DocumentType::Audio && contains(node.musicId)) add(label);
                    if (type == DocumentType::Font && contains(node.fontId)) add(label);
                }
            }
            for (const auto &ending: story.endings)
            {
                if (type == DocumentType::Screen && contains(ending.screenId)) add(label);
                if (type == DocumentType::Audio && contains(ending.musicId)) add(label);
                if (type == DocumentType::Background && contains(ending.backgroundId)) add(label);
            }
        }
        for (const auto &[screenId, screen]: content.screens())
        {
            const QString label = QStringLiteral("Screen: %1").arg(QString::fromStdString(screenId));
            if (type == DocumentType::Background && contains(screen.background)) add(label);
            if (type == DocumentType::Audio && (contains(screen.music) || contains(screen.ambience))) add(label);
            for (const auto &element: screen.elements)
            {
                if (type == DocumentType::Font && contains(element.fontId)) add(label);
            }
        }
        for (const auto &[patternId, pattern]: content.patterns())
        {
            const QString label = QStringLiteral("Danmaku: %1").arg(QString::fromStdString(patternId));
            for (const auto &emitter: pattern.emitters)
            {
                if (type == DocumentType::BulletShape &&
                    (contains(emitter.shapeId) || contains(emitter.bullet.shapeId)))
                    add(label);
                if (type == DocumentType::BulletMotion && contains(emitter.motionId)) add(label);
                if (type == DocumentType::Laser && contains(emitter.laserId)) add(label);
                if (type == DocumentType::AdvancedBullet && contains(emitter.advancedId)) add(label);
            }
        }
        for (const auto &[spellId, spell]: content.spellCards())
        {
            const QString label = QStringLiteral("SpellCard: %1").arg(QString::fromStdString(spellId));
            if (type == DocumentType::Pattern && contains(spell.patternId)) add(label);
            if (type == DocumentType::Character && contains(spell.characterId)) add(label);
        }
        for (const auto &[screenId, config]: content.gameConfigs())
        {
            Q_UNUSED(screenId);
            const QString label = QStringLiteral("GameConfig: %1")
                    .arg(QString::fromStdString(config.id));
            if (type == DocumentType::Font && contains(config.defaultFont)) add(label);
            if (type == DocumentType::Screen && contains(config.splashScreen)) add(label);
            if (type == DocumentType::Screen && contains(config.titleScreen)) add(label);
            if (type == DocumentType::Story && contains(config.story)) add(label);
            if (type == DocumentType::Stage && contains(config.startupStage)) add(label);
        }
        return result;
    }

    bool AssetDatabase::isReferenced(DocumentType type, const QString &id) const
    {
        return !usagesOf(type, id).isEmpty();
    }
} // namespace vstg::designer

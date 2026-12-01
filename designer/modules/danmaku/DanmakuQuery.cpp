// DanmakuQuery.cpp — content-id lists and localized display names used by the
// Danmaku emitter inspector (shape/motion/laser/advanced pickers).

#include <QStringList>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "modules/danmaku/DanmakuModule.hpp"
#include "modules/danmaku/DanmakuSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    using vstg::data::ContentDatabase;

    // =============================================================================
    // Content lists used by the inspector
    // =============================================================================

    QStringList DanmakuModule::shapeIds() const
    {
        const ContentDatabase *db = content();
        QStringList ids;
        if (db != nullptr) { for (const std::string &id: db->shapeIds()) { ids.append(danmakueditor::qs(id)); } }
        return ids;
    }

    QStringList DanmakuModule::motionIds() const
    {
        const ContentDatabase *db = content();
        QStringList ids;
        if (db != nullptr) { for (const std::string &id: db->motionIds()) { ids.append(danmakueditor::qs(id)); } }
        return ids;
    }

    QStringList DanmakuModule::laserIds() const
    {
        const ContentDatabase *db = content();
        QStringList ids;
        if (db != nullptr) { for (const std::string &id: db->laserIds()) { ids.append(danmakueditor::qs(id)); } }
        return ids;
    }

    QStringList DanmakuModule::advancedIds() const
    {
        const ContentDatabase *db = content();
        QStringList ids;
        if (db != nullptr) { for (const std::string &id: db->advancedIds()) { ids.append(danmakueditor::qs(id)); } }
        return ids;
    }

    QStringList DanmakuModule::textureIds() const
    {
        if (context().assets == nullptr) { return {}; }
        return context().assets->textures();
    }

    QString DanmakuModule::localizedShapeName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::BulletShape *shape = db->findShape(id.toStdString());
        if (shape == nullptr) { return id; }
        const QString name = localized(shape->name);
        return name.isEmpty() ? id : name;
    }

    QString DanmakuModule::localizedMotionName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::BulletMotion *motion = db->findMotion(id.toStdString());
        if (motion == nullptr) { return id; }
        const QString name = localized(motion->name);
        return name.isEmpty() ? id : name;
    }

    QString DanmakuModule::localizedLaserName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::LaserSpec *laser = db->findLaser(id.toStdString());
        if (laser == nullptr) { return id; }
        const QString name = localized(laser->name);
        return name.isEmpty() ? id : name;
    }

    QString DanmakuModule::localizedAdvancedName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::AdvancedBulletSpec *advanced = db->findAdvanced(id.toStdString());
        if (advanced == nullptr) { return id; }
        const QString name = localized(advanced->name);
        return name.isEmpty() ? id : name;
    }
} // namespace vstg::designer

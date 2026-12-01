// DanmakuValidation.cpp — reference validation for DanmakuPattern documents.
//
// The emitter inspector and the emitter timeline mark broken v2 references
// (shape/motion/laser/advanced/bullet shape) with the theme warning colour; the
// canvas status line reports the preview error for the same reason.

#include <QStringList>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>

#include "framework/i18n/LanguageManager.hpp"
#include "modules/danmaku/DanmakuModule.hpp"
#include "modules/danmaku/DanmakuPreviewScene.hpp"
#include "modules/danmaku/DanmakuSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    using vstg::data::ContentDatabase;
    using vstg::data::DanmakuPattern;
    using vstg::data::EmitterSpec;

    // =============================================================================
    // Validation hints
    // =============================================================================

    void DanmakuModule::computeIssues()
    {
        issues_.clear();
        const ContentDatabase *db = content();
        const DanmakuPattern *doc = pattern();
        if (db == nullptr || doc == nullptr || i18n() == nullptr) { return; }
        const auto tr = [this](const char *key, const char *fallback)
        {
            return danmakueditor::tr(*i18n(), key, fallback);
        };
        const auto add = [this](int emitterIndex, const QString &message)
        {
            issues_.append(DanmakuReferenceIssue{emitterIndex, message});
        };
        for (int index = 0; index < static_cast<int>(doc->emitters.size()); ++index)
        {
            const EmitterSpec &emitter = doc->emitters[static_cast<std::size_t>(index)];
            const auto check = [&](const std::string &id, const char *key, const char *fallback,
                                   auto finder)
            {
                if (!id.empty() && finder(id) == nullptr) { add(index, tr(key, fallback).arg(danmakueditor::qs(id))); }
            };
            check(emitter.shapeId, "danmaku.warning.missingShape", "Missing shape: %1",
                  [db](const std::string &id) { return static_cast<const void *>(db->findShape(id)); });
            check(emitter.motionId, "danmaku.warning.missingMotion", "Missing motion: %1",
                  [db](const std::string &id) { return static_cast<const void *>(db->findMotion(id)); });
            check(emitter.laserId, "danmaku.warning.missingLaser", "Missing laser: %1",
                  [db](const std::string &id) { return static_cast<const void *>(db->findLaser(id)); });
            check(emitter.advancedId, "danmaku.warning.missingAdvanced", "Missing advanced bullet: %1",
                  [db](const std::string &id) { return static_cast<const void *>(db->findAdvanced(id)); });
            check(emitter.bullet.shapeId, "danmaku.warning.missingBulletShape",
                  "Missing bullet shape: %1",
                  [db](const std::string &id) { return static_cast<const void *>(db->findShape(id)); });
        }
    }

    bool DanmakuModule::emitterHasIssue(int emitterIndex) const
    {
        for (const DanmakuReferenceIssue &issue: issues_) { if (issue.emitterIndex == emitterIndex) { return true; } }
        return false;
    }

    QStringList DanmakuModule::emitterIssueMessages(int emitterIndex) const
    {
        QStringList messages;
        for (const DanmakuReferenceIssue &issue: issues_)
        {
            if (issue.emitterIndex == emitterIndex) { messages.append(issue.message); }
        }
        return messages;
    }

    QString DanmakuModule::previewError() const { return scene_ != nullptr ? scene_->lastError() : QString(); }
} // namespace vstg::designer

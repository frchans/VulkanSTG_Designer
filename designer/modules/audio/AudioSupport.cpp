#include "modules/audio/AudioSupport.hpp"

#include <QDir>

#include <algorithm>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    QString audioCategoryLabel(const LanguageManager &i18n, vstg::data::AudioCategory category)
    {
        switch (category)
        {
            case vstg::data::AudioCategory::Music:
                return i18n.translate(QStringLiteral("audio.category.music"), QStringLiteral("Music"));
            case vstg::data::AudioCategory::Sfx:
                return i18n.translate(QStringLiteral("audio.category.sfx"), QStringLiteral("SFX"));
            case vstg::data::AudioCategory::Ambience:
                return i18n.translate(QStringLiteral("audio.category.ambience"), QStringLiteral("Ambience"));
            case vstg::data::AudioCategory::Voice:
                return i18n.translate(QStringLiteral("audio.category.voice"), QStringLiteral("Voice"));
        }
        return QStringLiteral("Music");
    }

    QStringList audioCategoryLabels(const LanguageManager &i18n)
    {
        return {
            audioCategoryLabel(i18n, vstg::data::AudioCategory::Music),
            audioCategoryLabel(i18n, vstg::data::AudioCategory::Sfx),
            audioCategoryLabel(i18n, vstg::data::AudioCategory::Ambience),
            audioCategoryLabel(i18n, vstg::data::AudioCategory::Voice)
        };
    }

    QString audioDisplayTitle(const vstg::data::AudioAsset &asset, const QString &locale)
    {
        const QString title = QString::fromStdString(asset.title.resolve(locale.toStdString()));
        return title.isEmpty() ? QString::fromStdString(asset.id) : title;
    }

    QString audioDurationText(int ticks, int tickRate)
    {
        if (ticks <= 0) { return {}; }
        const int rate = tickRate > 0 ? tickRate : 60;
        const int totalSeconds = std::max(0, ticks / rate);
        return QStringLiteral("%1:%2").arg(totalSeconds / 60).arg(totalSeconds % 60, 2, 10,
                                                                  QLatin1Char('0'));
    }

    QString audioTagsText(const vstg::data::AudioAsset &asset)
    {
        QStringList tags;
        for (const std::string &tag: asset.styleTags) { tags.append(QString::fromStdString(tag)); }
        tags.removeAll(QString());
        return tags.isEmpty() ? QStringLiteral("-") : tags.join(QStringLiteral(", "));
    }

    int audioTickRate(const vstg::data::ContentDatabase *content)
    {
        if (content == nullptr) { return 60; }
        const int rate = content->manifest().tickRate;
        return rate > 0 ? rate : 60;
    }

    QString audioAbsolutePath(const Project *project, const QString &contentRelative)
    {
        if (project == nullptr || !project->isOpen() || contentRelative.isEmpty()) { return {}; }
        return QDir(project->contentRootPath()).filePath(contentRelative);
    }
} // namespace vstg::designer

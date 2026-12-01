#include "modules/fonts/FontsSupport.hpp"

#include <QDir>

#include <algorithm>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        const char *const kUsageIds[] = {"ui", "hud", "story", "ending", "splash"};
    } // namespace

    QStringList fontLocaleIds()
    {
        QStringList ids;
        for (const std::string_view locale: vstg::data::kLocales)
        {
            ids.append(QString::fromStdString(std::string(locale)));
        }
        return ids;
    }

    QString fontLocaleNativeName(const QString &code)
    {
        if (code == QStringLiteral("en")) return QStringLiteral("English");
        if (code == QStringLiteral("zh-CN")) return QStringLiteral("简体中文");
        if (code == QStringLiteral("zh-TW")) return QStringLiteral("繁體中文");
        if (code == QStringLiteral("ja")) return QStringLiteral("日本語");
        if (code == QStringLiteral("ko")) return QStringLiteral("한국어");
        return code;
    }

    QString fontLocaleIdAt(int index)
    {
        const QStringList ids = fontLocaleIds();
        return index >= 0 && index < ids.size() ? ids.at(index) : QString();
    }

    QStringList fontUsageIds()
    {
        QStringList ids;
        for (const char *id: kUsageIds) { ids.append(QString::fromUtf8(id)); }
        return ids;
    }

    QString fontUsageLabel(const LanguageManager &i18n, const QString &usageId)
    {
        if (usageId == QStringLiteral("ui"))
        {
            return i18n.translate(QStringLiteral("fonts.usage.ui"), QStringLiteral("User interface"));
        }
        if (usageId == QStringLiteral("hud"))
        {
            return i18n.translate(QStringLiteral("fonts.usage.hud"), QStringLiteral("HUD"));
        }
        if (usageId == QStringLiteral("story"))
        {
            return i18n.translate(QStringLiteral("fonts.usage.story"), QStringLiteral("Story text"));
        }
        if (usageId == QStringLiteral("ending"))
        {
            return i18n.translate(QStringLiteral("fonts.usage.ending"), QStringLiteral("Ending"));
        }
        if (usageId == QStringLiteral("splash"))
        {
            return i18n.translate(QStringLiteral("fonts.usage.splash"), QStringLiteral("Splash screen"));
        }
        return usageId;
    }

    QString fontDisplayName(const vstg::data::FontSpec &font, const QString &locale)
    {
        const QString name = QString::fromStdString(font.name.resolve(locale.toStdString()));
        return name.isEmpty() ? QString::fromStdString(font.id) : name;
    }

    QString fontAbsolutePath(const Project *project, const QString &contentRelative)
    {
        if (project == nullptr || !project->isOpen() || contentRelative.isEmpty()) { return {}; }
        return QDir(project->contentRootPath()).filePath(contentRelative);
    }

    QStringList fontSampleLines(const std::string &locale)
    {
        if (locale == "zh-CN")
        {
            return {
                QStringLiteral("永葆青春的弹幕艺术，字体测试样本。"),
                QStringLiteral("天地玄黄，宇宙洪荒。日月盈昃，辰宿列张。")
            };
        }
        if (locale == "zh-TW")
        {
            return {
                QStringLiteral("永保青春的彈幕藝術，字體測試樣本。"),
                QStringLiteral("天地玄黃，宇宙洪荒。日月盈昃，辰宿列張。")
            };
        }
        if (locale == "ja")
        {
            return {
                QStringLiteral("イロハニホヘト 天地人 日本語の書体見本です。"),
                QStringLiteral("ひらがな・カタカナ・漢字 0123456789")
            };
        }
        if (locale == "ko")
        {
            return {
                QStringLiteral("다람쥐 헌 쳇바퀴에 타고파 글꼴 견본입니다."),
                QStringLiteral("한글 가나다라마바사 0123456789")
            };
        }
        return {
            QStringLiteral("The quick brown fox jumps over the lazy dog."),
            QStringLiteral("ABCDEFG abcdefg 0123456789 !?.,:;")
        };
    }

    bool fontCoversLocale(const vstg::data::FontSpec &font, const std::string &locale)
    {
        return std::find(font.locales.begin(), font.locales.end(), locale) != font.locales.end();
    }

    int fontEditorTickRate(const vstg::data::ContentDatabase *content)
    {
        if (content == nullptr) { return 60; }
        const int rate = content->manifest().tickRate;
        return rate > 0 ? rate : 60;
    }
} // namespace vstg::designer

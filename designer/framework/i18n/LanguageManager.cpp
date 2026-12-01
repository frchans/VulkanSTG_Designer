#include "framework/i18n/LanguageManager.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace vstg::designer
{
    namespace
    {
        QString catalogPath(const QString &code) { return QStringLiteral(":/i18n/%1.json").arg(code); }
    } // namespace

    // Translates plain QObject::tr("English source") calls through the same JSON
    // catalogs the key based API uses. Catalogs are keyed by English source text, so
    // Qt widgets/dialogs written with tr() are localized without extra plumbing.
    class LanguageManager::JsonTranslator final : public QTranslator
    {
    public:
        JsonTranslator(LanguageManager &manager, QObject *parent)
            : QTranslator(parent), manager_(manager) {}

        [[nodiscard]] bool isEmpty() const override
        {
            const QHash<QString, QString> &active = manager_.catalog(manager_.locale_);
            return active.isEmpty();
        }

        QString translate(const char *context, const char *sourceText,
                          const char *disambiguation = nullptr, int n = -1) const override
        {
            Q_UNUSED(context);
            Q_UNUSED(disambiguation);
            Q_UNUSED(n);
            if (sourceText == nullptr || manager_.locale_ == QStringLiteral("en")) { return {}; }
            const auto found = manager_.catalog(manager_.locale_).find(QString::fromUtf8(sourceText));
            if (found == manager_.catalog(manager_.locale_).end()) { return {}; }
            return found.value();
        }

    private:
        LanguageManager &manager_;
    };

    LanguageManager::LanguageManager(QObject *parent) : QObject(parent)
    {
        for (const LanguageInfo &info: availableLanguages()) { loadCatalog(info.code); }
        locale_ = QStringLiteral("en");
    }

    LanguageManager::~LanguageManager()
    {
        if (jsonTranslator_ != nullptr)
        {
            QCoreApplication::removeTranslator(jsonTranslator_);
            delete jsonTranslator_;
            jsonTranslator_ = nullptr;
        }
        installQtTranslator(QString());
    }

    QList<LanguageInfo> LanguageManager::availableLanguages()
    {
        return {
            {QStringLiteral("en"), QStringLiteral("English"), QStringLiteral("English")},
            {QStringLiteral("zh-CN"), QStringLiteral("简体中文"), QStringLiteral("Simplified Chinese")},
            {QStringLiteral("zh-TW"), QStringLiteral("繁體中文"), QStringLiteral("Traditional Chinese")},
            {QStringLiteral("ja"), QStringLiteral("日本語"), QStringLiteral("Japanese")},
            {QStringLiteral("ko"), QStringLiteral("한국어"), QStringLiteral("Korean")},
        };
    }

    bool LanguageManager::isSupported(const QString &code)
    {
        for (const LanguageInfo &info: availableLanguages()) { if (info.code == code) return true; }
        return false;
    }

    void LanguageManager::loadCatalog(const QString &code)
    {
        QHash<QString, QString> catalog;
        QFile file(catalogPath(code));
#ifdef VSTG_DESIGNER_I18N_DIR
        // Development fallback: read the source catalogs directly when the compiled
        // resource is unavailable (e.g. running an unpackaged build with resources
        // stripped). The embedded resource is always preferred.
        const bool resourceFile = file.open(QIODevice::ReadOnly);
        if (!resourceFile) { file.setFileName(QStringLiteral(VSTG_DESIGNER_I18N_DIR "/%1.json").arg(code)); }
        if ((resourceFile || file.open(QIODevice::ReadOnly))) {
#else
        if (file.open(QIODevice::ReadOnly))
        {
#endif
            const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            if (doc.isObject())
            {
                const QJsonObject object = doc.object();
                for (auto it = object.begin(); it != object.end(); ++it)
                {
                    if (it.value().isString()) { catalog.insert(it.key(), it.value().toString()); }
                }
            }
        }
        catalogs_.insert(code, catalog);
    }

    const QHash<QString, QString> &LanguageManager::catalog(const QString &code) const
    {
        static const QHash<QString, QString> empty;
        const auto it = catalogs_.find(code);
        return it == catalogs_.end() ? empty : it.value();
    }

    void LanguageManager::setLocale(const QString &code)
    {
        const QString normalized = isSupported(code) ? code : QStringLiteral("en");
        if (locale_ == normalized && !catalogs_.value(locale_).isEmpty())
        {
            // Still reload in case resources changed (hot reload during development).
        }
        locale_ = normalized;
        QLocale::setDefault(QLocale(normalized));
        installQtTranslator(normalized);
        if (jsonTranslator_ != nullptr)
        {
            QCoreApplication::removeTranslator(jsonTranslator_);
            delete jsonTranslator_;
            jsonTranslator_ = nullptr;
        }
        if (locale_ != QStringLiteral("en"))
        {
            jsonTranslator_ = new JsonTranslator(*this, this);
            QCoreApplication::installTranslator(jsonTranslator_);
        }
        emit localeChanged(locale_);
    }

    QString LanguageManager::translate(const QString &key, const QString &fallback) const
    {
        const QHash<QString, QString> &active = catalog(locale_);
        const auto found = active.find(key);
        if (found != active.end()) { return found.value(); }
        if (!fallback.isEmpty())
        {
            const auto byFallback = active.find(fallback);
            if (byFallback != active.end()) { return byFallback.value(); }
        }
        const QHash<QString, QString> &english = catalog(QStringLiteral("en"));
        const auto englishFound = english.find(key);
        if (englishFound != english.end()) { return englishFound.value(); }
        if (!fallback.isEmpty())
        {
            const auto englishFallback = english.find(fallback);
            if (englishFallback != english.end()) { return englishFallback.value(); }
        }
        return fallback.isEmpty() ? key : fallback;
    }

    QString LanguageManager::operator()(const QString &key) const { return translate(key); }

    bool LanguageManager::hasTranslation(const QString &key) const
    {
        return catalog(locale_).contains(key) || catalog(QStringLiteral("en")).contains(key);
    }

    int LanguageManager::keyCount(const QString &locale) const { return catalog(locale).size(); }

    QStringList LanguageManager::missingKeys(const QString &locale) const
    {
        QStringList missing;
        const QHash<QString, QString> &english = catalog(QStringLiteral("en"));
        const QHash<QString, QString> &target = catalog(locale);
        for (auto it = english.begin(); it != english.end(); ++it)
        {
            if (!target.contains(it.key())) { missing.append(it.key()); }
        }
        missing.sort();
        return missing;
    }

    void LanguageManager::installQtTranslator(const QString &code)
    {
        if (qtTranslator_ != nullptr)
        {
            QCoreApplication::removeTranslator(qtTranslator_);
            delete qtTranslator_;
            qtTranslator_ = nullptr;
        }
        if (code.isEmpty() || code == QStringLiteral("en")) { return; }
        const QString qtLocale = code == QStringLiteral("zh-CN")
                                     ? QStringLiteral("zh_CN")
                                     : code == QStringLiteral("zh-TW")
                                           ? QStringLiteral("zh_TW")
                                           : code;
        const QString path = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
        auto *translator = new QTranslator(this);
        if (translator->load(QStringLiteral("qtbase_%1").arg(qtLocale), path))
        {
            QCoreApplication::installTranslator(translator);
            qtTranslator_ = translator;
            return;
        }
        delete translator;
    }
} // namespace vstg::designer

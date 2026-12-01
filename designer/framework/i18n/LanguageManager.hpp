#pragma once

// =============================================================================
// LanguageManager — runtime localization for the Designer UI.
//
// The five shipped locales are zh-CN, zh-TW, ja, en and ko. Catalogs are JSON
// files compiled into the binary (resources/i18n/<locale>.json); a missing key
// falls back to English, then to the inline fallback the caller passes.
//
// Game *content* is localized independently through vstg::data::LocalizedText;
// this class only covers the editor UI itself.
// =============================================================================

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

class QTranslator;

namespace vstg::designer
{
    struct LanguageInfo
    {
        QString code; // "en", "zh-CN", ...
        QString nativeName; // "English", "简体中文", ...
        QString englishName;
    };

    class LanguageManager : public QObject
    {
        Q_OBJECT

    public:
        explicit LanguageManager(QObject *parent = nullptr);

        ~LanguageManager() override;

        [[nodiscard]] static QList<LanguageInfo> availableLanguages();

        [[nodiscard]] static bool isSupported(const QString &code);

        // Loads the catalog and emits localeChanged().
        void setLocale(const QString &code);

        [[nodiscard]] QString locale() const { return locale_; }

        // Translate a key. Lookup order: active catalog[key], active catalog[fallback],
        // English catalog[key], English catalog[fallback], fallback, key. This lets
        // call sites use either stable keys or English source strings and still be
        // translated by the catalogs.
        [[nodiscard]] QString translate(const QString &key,
                                        const QString &fallback = QString()) const;

        // Convenience: translate() with the key as fallback.
        [[nodiscard]] QString operator()(const QString &key) const;

        [[nodiscard]] bool hasTranslation(const QString &key) const;

        // Catalog statistics (used by the settings/language page and CI checks).
        [[nodiscard]] int keyCount(const QString &locale) const;

        [[nodiscard]] QStringList missingKeys(const QString &locale) const;

        signals:


        void localeChanged(const QString &code);

    private:
        void loadCatalog(const QString &code);

        void installQtTranslator(const QString &code);

        [[nodiscard]] const QHash<QString, QString> &catalog(const QString &code) const;

        QString locale_{QStringLiteral("en")};
        QHash<QString, QHash<QString, QString> > catalogs_;
        QTranslator *qtTranslator_{nullptr};
        class JsonTranslator;
        JsonTranslator *jsonTranslator_{nullptr};
    };
} // namespace vstg::designer

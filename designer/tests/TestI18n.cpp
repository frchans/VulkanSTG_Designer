// =============================================================================
// TestI18n — coverage for framework/i18n/LanguageManager and the shipped JSON
// catalogs.
//
// Two layers are tested:
//   1. LanguageManager API behaviour (languages, locale switching/signals,
//      fallback order, catalog statistics) and, because the framework provides a
//      VSTG_DESIGNER_I18N_DIR development fallback for the compiled resources,
//      live lookups against the real catalogs.
//   2. The catalog files themselves, read from VSTG_DESIGNER_I18N_DIR. The
//      translator agent is filling these concurrently, so the suite asserts
//      *structure* (identical key coverage for generated English source strings,
//      no stale keys, no empty values, preserved %1/%2 placeholders) and never
//      asserts that a particular value is translated yet; untranslated values
//      are counted and reported.
//
// Module titles are localized through their English label fallback
// (MainWindow::moduleTitleFallback) rather than through manual module.*.title
// catalog entries: extract_i18n.py generates an identity catalog keyed by
// English source text. The test asserts that documented resolution path and
// warns if the older module.*.title manual keys are absent from en.json.
// =============================================================================

#include "TestHarness.hpp"

#include "framework/i18n/LanguageManager.hpp"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLocale>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QThread>

#include <string>

namespace
{
    using vstg::designer::LanguageInfo;
    using vstg::designer::LanguageManager;

    const QString kI18nDir = QStringLiteral(VSTG_DESIGNER_I18N_DIR);
    const QStringList kAllLocales = {
        QStringLiteral("en"), QStringLiteral("zh-CN"),
        QStringLiteral("zh-TW"), QStringLiteral("ja"),
        QStringLiteral("ko")
    };
    const QStringList kNonEnglishLocales = {
        QStringLiteral("zh-CN"), QStringLiteral("zh-TW"),
        QStringLiteral("ja"), QStringLiteral("ko")
    };

    struct Catalog
    {
        bool ok{false};
        QString error;
        QJsonObject entries;
        int topLevelEntryLines{0};
    };

    int countTopLevelKeyLines(const QByteArray &raw)
    {
        int count = 0;
        const QStringList lines = QString::fromUtf8(raw).split(QLatin1Char('\n'));
        for (const QString &line: lines) { if (line.startsWith(QStringLiteral("  \""))) ++count; }
        return count;
    }

    // Reads one catalog. A few retries guard against a concurrent translator process
    // rewriting the file while the suite runs (a torn read is not a test failure).
    Catalog loadCatalog(const QString &locale)
    {
        const QString path = QDir(kI18nDir).filePath(locale + QStringLiteral(".json"));
        Catalog catalog;
        for (int attempt = 0; attempt < 3; ++attempt)
        {
            catalog = Catalog{};
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
            {
                catalog.error = QStringLiteral("cannot open %1: %2").arg(path, file.errorString());
            } else
            {
                const QByteArray raw = file.readAll();
                file.close();
                QJsonParseError parseError{};
                const QJsonDocument document = QJsonDocument::fromJson(raw, &parseError);
                if (parseError.error == QJsonParseError::NoError && document.isObject())
                {
                    catalog.entries = document.object();
                    catalog.topLevelEntryLines = countTopLevelKeyLines(raw);
                    catalog.ok = true;
                    return catalog;
                }
                catalog.error = QStringLiteral("%1: %2").arg(path, parseError.errorString());
            }
            if (attempt < 2) QThread::msleep(25);
        }
        return catalog;
    }

    QString catalogValue(const QString &locale, const QString &key)
    {
        const Catalog catalog = loadCatalog(locale);
        if (!catalog.ok) return {};
        return catalog.entries.value(key).toString();
    }

    QStringList formatTokens(const QString &text)
    {
        static const QRegularExpression pattern(QStringLiteral("%[0-9]"));
        QStringList tokens;
        auto iterator = pattern.globalMatch(text);
        while (iterator.hasNext()) tokens.append(iterator.next().captured(0));
        return tokens;
    }

    QString abbreviated(const QStringList &values, int limit = 8)
    {
        if (values.isEmpty()) return QStringLiteral("(none)");
        QString text = values.mid(0, limit).join(QStringLiteral(", "));
        if (values.size() > limit)
        {
            text += QStringLiteral(" … (+%1 more)").arg(static_cast<int>(values.size()) - limit);
        }
        return text;
    }

    QStringList identityKeys(const QJsonObject &catalog)
    {
        QStringList keys;
        for (auto it = catalog.begin(); it != catalog.end(); ++it)
        {
            if (it.value().toString() == it.key()) keys.append(it.key());
        }
        keys.sort();
        return keys;
    }

    QStringList catalogOnlyKeys(const QJsonObject &catalog)
    {
        QStringList keys;
        for (auto it = catalog.begin(); it != catalog.end(); ++it)
        {
            if (it.value().toString() != it.key()) keys.append(it.key());
        }
        keys.sort();
        return keys;
    }
} // namespace

// ---------------------------------------------------------------------------
// LanguageManager API
// ---------------------------------------------------------------------------

TEST (i18n_available_languages)
{
    const QList<LanguageInfo> languages = LanguageManager::availableLanguages();
    CHECK_EQ(static_cast<int>(languages.size()), 5);

    QStringList codes;
    for (const LanguageInfo &info: languages)
    {
        codes.append(info.code);
        EXPECT_FALSE(info.code.isEmpty());
        EXPECT_FALSE(info.nativeName.isEmpty());
        EXPECT_FALSE(info.englishName.isEmpty());
        EXPECT_TRUE(LanguageManager::isSupported(info.code));
    }
    EXPECT_EQ(codes, (QStringList{
                  QStringLiteral("en"), QStringLiteral("zh-CN"),
                  QStringLiteral("zh-TW"), QStringLiteral("ja"),
                  QStringLiteral("ko")
              }));
    QStringList unique = codes;
    EXPECT_EQ(unique.removeDuplicates(), 0);
    EXPECT_EQ(languages.first().code, QStringLiteral("en"));
    EXPECT_EQ(languages.first().nativeName, QStringLiteral("English"));

    EXPECT_TRUE(LanguageManager::isSupported(QStringLiteral("en")));
    EXPECT_TRUE(LanguageManager::isSupported(QStringLiteral("zh-CN")));
    EXPECT_TRUE(LanguageManager::isSupported(QStringLiteral("zh-TW")));
    EXPECT_TRUE(LanguageManager::isSupported(QStringLiteral("ja")));
    EXPECT_TRUE(LanguageManager::isSupported(QStringLiteral("ko")));
    EXPECT_FALSE(LanguageManager::isSupported(QStringLiteral("fr")));
    EXPECT_FALSE(LanguageManager::isSupported(QString()));
    EXPECT_FALSE(LanguageManager::isSupported(QStringLiteral("en-US")));
    EXPECT_FALSE(LanguageManager::isSupported(QStringLiteral("zh")));
    EXPECT_FALSE(LanguageManager::isSupported(QStringLiteral("zh_CN")));
    EXPECT_FALSE(LanguageManager::isSupported(QStringLiteral("ja-JP")));
}

TEST (i18n_set_locale_emits_and_normalizes)
{
    LanguageManager manager;
    EXPECT_EQ(manager.locale(), QStringLiteral("en"));

    int signalCount = 0;
    QString lastCode;
    QObject::connect(&manager, &LanguageManager::localeChanged,
                     [&signalCount, &lastCode](const QString &code)
                     {
                         ++signalCount;
                         lastCode = code;
                     });

    manager.setLocale(QStringLiteral("ja"));
    EXPECT_EQ(manager.locale(), QStringLiteral("ja"));
    EXPECT_EQ(signalCount, 1);
    EXPECT_EQ(lastCode, QStringLiteral("ja"));

    manager.setLocale(QStringLiteral("zh-CN"));
    EXPECT_EQ(manager.locale(), QStringLiteral("zh-CN"));
    EXPECT_EQ(signalCount, 2);
    EXPECT_EQ(lastCode, QStringLiteral("zh-CN"));

    // Unsupported locales fall back to English rather than failing.
    manager.setLocale(QStringLiteral("fr"));
    EXPECT_EQ(manager.locale(), QStringLiteral("en"));
    EXPECT_EQ(signalCount, 3);
    EXPECT_EQ(lastCode, QStringLiteral("en"));

    // Setting the current locale still notifies listeners (language page reload).
    manager.setLocale(QStringLiteral("en"));
    EXPECT_EQ(manager.locale(), QStringLiteral("en"));
    EXPECT_EQ(signalCount, 4);
    EXPECT_EQ(lastCode, QStringLiteral("en"));

    // Restore the process default so later tests are not locale dependent.
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
}

TEST (i18n_fallback_order)
{
    LanguageManager manager;
    const bool catalogsLinked = manager.keyCount(QStringLiteral("en")) > 0;
    if (catalogsLinked)
    {
        NOTE(QStringLiteral("catalogs loaded in-process: en=%1 ja=%2 entries (via the "
                "VSTG_DESIGNER_I18N_DIR development fallback)")
            .arg(manager.keyCount(QStringLiteral("en")))
            .arg(manager.keyCount(QStringLiteral("ja")))
            .toStdString());
    } else
    {
        NOTE("runtime i18n catalogs are empty in this build; only the empty-catalog fallback "
            "chain is exercised, catalog contents are covered by the JSON structure tests");
    }

    // Unknown key without a fallback returns the key itself.
    EXPECT_EQ(manager.translate(QStringLiteral("no.such.key")),
              QStringLiteral("no.such.key"));
    EXPECT_EQ(manager(QStringLiteral("no.such.key")), QStringLiteral("no.such.key"));
    // Unknown key with a fallback returns the fallback.
    EXPECT_EQ(manager.translate(QStringLiteral("no.such.key"), QStringLiteral("Fallback text")),
              QStringLiteral("Fallback text"));
    EXPECT_FALSE(manager.hasTranslation(QStringLiteral("no.such.key")));
    EXPECT_EQ(manager.keyCount(QStringLiteral("fr")), 0);

    // A fallback that is itself a catalog key resolves through the fallback lookup
    // (English source strings are the catalog keys).
    EXPECT_EQ(manager.translate(QStringLiteral("no.such.key"), QStringLiteral("Save failed")),
              QStringLiteral("Save failed"));
    const QString englishSaved = catalogValue(QStringLiteral("en"), QStringLiteral("Save failed"));
    CHECK(!englishSaved.isEmpty());
    EXPECT_EQ(englishSaved, QStringLiteral("Save failed"));

    // Module titles resolve through their English label fallback.
    EXPECT_EQ(manager.translate(QStringLiteral("module.stage.title"),
                                QStringLiteral("Stage Editor")),
              QStringLiteral("Stage Editor"));

    if (catalogsLinked)
    {
        EXPECT_TRUE(manager.hasTranslation(QStringLiteral("Save failed")));
        EXPECT_TRUE(manager.missingKeys(QStringLiteral("ja")).isEmpty());
        // A locale that does not exist has every English key missing.
        EXPECT_EQ(static_cast<int>(manager.missingKeys(QStringLiteral("fr")).size()),
                  manager.keyCount(QStringLiteral("en")));

        manager.setLocale(QStringLiteral("ja"));
        const QString japaneseSaved =
                catalogValue(QStringLiteral("ja"), QStringLiteral("Save failed"));
        CHECK(!japaneseSaved.isEmpty());
        EXPECT_EQ(manager.translate(QStringLiteral("Save failed")), japaneseSaved);
        EXPECT_EQ(manager.translate(QStringLiteral("no.such.key"), QStringLiteral("Save failed")),
                  japaneseSaved);
        EXPECT_TRUE(manager.hasTranslation(QStringLiteral("Save failed")));

        // The module title goes through the active catalog's English-label entry.
        const QString japaneseStage =
                catalogValue(QStringLiteral("ja"), QStringLiteral("Stage Editor"));
        CHECK(!japaneseStage.isEmpty());
        EXPECT_EQ(manager.translate(QStringLiteral("module.stage.title"),
                                    QStringLiteral("Stage Editor")),
                  japaneseStage);

        manager.setLocale(QStringLiteral("en"));
        EXPECT_EQ(manager.translate(QStringLiteral("Save failed")), QStringLiteral("Save failed"));
    } else
    {
        for (const QString &locale: kAllLocales) { EXPECT_EQ(manager.keyCount(locale), 0); }
        EXPECT_FALSE(manager.hasTranslation(QStringLiteral("Save failed")));
        EXPECT_TRUE(manager.missingKeys(QStringLiteral("ja")).isEmpty());
    }
}

TEST (i18n_manager_lookups_match_catalog_files)
{
    const QStringList sampleKeys = {
        QStringLiteral("All documents saved."),
        QStringLiteral("Save failed"),
        QStringLiteral("Stage Editor"),
        QStringLiteral("%1 fps · tick %2"),
        QStringLiteral("VulkanSTG Designer"),
    };

    LanguageManager manager;
    for (const QString &locale: kAllLocales)
    {
        const Catalog catalog = loadCatalog(locale);
        CHECK(catalog.ok);
        manager.setLocale(locale);
        for (const QString &key: sampleKeys)
        {
            if (!catalog.entries.contains(key)) continue;
            const QString expected = catalog.entries.value(key).toString();
            const QString actual = manager.translate(key);
            if (actual != expected)
            {
                vstg_test::recordFailure(
                    __FILE__, __LINE__,
                    QStringLiteral("%1: translate(%2) returned '%3' but the catalog holds '%4'")
                    .arg(locale, key, actual, expected)
                    .toStdString());
            }
            EXPECT_TRUE(manager.hasTranslation(key));
        }
    }
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
}

// ---------------------------------------------------------------------------
// Catalog files (read directly from designer/resources/i18n)
// ---------------------------------------------------------------------------

TEST (i18n_catalog_files_present)
{
    const QDir directory(kI18nDir);
    CHECK(directory.exists());

    QStringList files = directory.entryList(QStringList{QStringLiteral("*.json")}, QDir::Files,
                                            QDir::Name);
    files.sort();
    QStringList expected = {
        QStringLiteral("en.json"), QStringLiteral("ja.json"),
        QStringLiteral("ko.json"), QStringLiteral("zh-CN.json"),
        QStringLiteral("zh-TW.json")
    };
    expected.sort();
    EXPECT_EQ(files, expected);
    CHECK_EQ(static_cast<int>(files.size()), 5);

    for (const QString &locale: kAllLocales)
    {
        const Catalog catalog = loadCatalog(locale);
        if (!catalog.ok)
        {
            vstg_test::recordFailure(__FILE__, __LINE__, catalog.error.toStdString());
            continue;
        }
        if (catalog.entries.isEmpty())
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     QStringLiteral("%1.json is empty").arg(locale).toStdString());
            continue;
        }
        QStringList nonStringKeys;
        for (auto it = catalog.entries.begin(); it != catalog.entries.end(); ++it)
        {
            if (!it.value().isString()) nonStringKeys.append(it.key());
        }
        if (!nonStringKeys.isEmpty())
        {
            vstg_test::recordFailure(
                __FILE__, __LINE__,
                QStringLiteral("%1.json has non-string value(s): %2")
                .arg(locale, abbreviated(nonStringKeys))
                .toStdString());
        }
        // One top-level key per 2-space indented line; a mismatch reveals duplicate
        // JSON keys (QJsonDocument would silently keep the last one).
        if (catalog.topLevelEntryLines > 0)
        {
            EXPECT_EQ(static_cast<int>(catalog.entries.size()), catalog.topLevelEntryLines);
        }
        NOTE(QStringLiteral("%1.json: %2 entries")
            .arg(locale)
            .arg(static_cast<int>(catalog.entries.size()))
            .toStdString());
    }
}

TEST (i18n_english_catalog_structure)
{
    const Catalog english = loadCatalog(QStringLiteral("en"));
    CHECK(english.ok);
    CHECK(!english.entries.isEmpty());
    EXPECT_TRUE(static_cast<int>(english.entries.size()) >= 100);

    QStringList emptyValues;
    QStringList unexpectedCatalogOnly;
    int identityCount = 0;
    static const QRegularExpression dottedKey(
        QStringLiteral("^[A-Za-z0-9_]+(\\.[A-Za-z0-9_]+)+$"));
    for (auto it = english.entries.begin(); it != english.entries.end(); ++it)
    {
        const QString key = it.key();
        const QString value = it.value().toString();
        if (value.trimmed().isEmpty())
        {
            emptyValues.append(key);
            continue;
        }
        if (value == key) { ++identityCount; } else if (!dottedKey.match(key).hasMatch())
        {
            // Catalog-only entries must look like stable i18n keys.
            unexpectedCatalogOnly.append(key);
        }
    }
    if (!emptyValues.isEmpty())
    {
        vstg_test::recordFailure(
            __FILE__, __LINE__,
            QStringLiteral("en.json has empty value(s): %1").arg(abbreviated(emptyValues)).toStdString());
    }
    if (!unexpectedCatalogOnly.isEmpty())
    {
        vstg_test::recordFailure(
            __FILE__, __LINE__,
            QStringLiteral("en.json has non-key catalog entries whose value differs from the key: %1")
            .arg(abbreviated(unexpectedCatalogOnly))
            .toStdString());
    }
    EXPECT_TRUE(identityCount >= 100);
    NOTE(QStringLiteral("en.json: %1 identity (English source) entries, %2 catalog-only entries")
        .arg(identityCount)
        .arg(static_cast<int>(english.entries.size()) - identityCount)
        .toStdString());
}

TEST (i18n_module_titles_resolve)
{
    const Catalog english = loadCatalog(QStringLiteral("en"));
    CHECK(english.ok);

    // MainWindow::moduleTitleFallback() maps module ids to these English labels;
    // the labels double as catalog keys so translate(key, label) localizes them.
    struct ModuleTitle
    {
        const char *id;
        const char *label;
    };
    const ModuleTitle modules[] = {
        {"stage", "Stage Editor"},
        {"danmaku", "Danmaku Editor"},
        {"screens", "Screens & Splash"},
        {"story", "Story & Endings"},
        {"character", "Characters & Portraits"},
        {"background", "Backgrounds"},
        {"audio", "Audio Library"},
        {"fonts", "Game Fonts"},
        {"config", "Game Config"},
        {"bullet", "Bullet Designer"},
    };

    LanguageManager manager;
    const bool catalogsLinked = manager.keyCount(QStringLiteral("en")) > 0;
    QStringList missingManualKeys;
    for (const ModuleTitle &module: modules)
    {
        const QString key = QStringLiteral("module.%1.title").arg(QString::fromLatin1(module.id));
        const QString label = QString::fromUtf8(module.label);
        if (!english.entries.contains(label))
        {
            vstg_test::recordFailure(
                __FILE__, __LINE__,
                QStringLiteral("en.json is missing the module title English label '%1'").arg(label)
                .toStdString());
        }
        if (english.entries.contains(key))
        {
            const QString value = english.entries.value(key).toString();
            if (value.trimmed().isEmpty())
            {
                vstg_test::recordFailure(
                    __FILE__, __LINE__,
                    QStringLiteral("en.json module title '%1' is empty").arg(key).toStdString());
            }
        } else { missingManualKeys.append(key); }
        if (!catalogsLinked) continue;

        // English resolution: the key is not a catalog key, the English label is.
        EXPECT_EQ(manager.translate(key, label), label);
        // Japanese resolution: the label entry in the Japanese catalog is used.
        manager.setLocale(QStringLiteral("ja"));
        const QString japanese = catalogValue(QStringLiteral("ja"), label);
        CHECK(!japanese.isEmpty());
        EXPECT_EQ(manager.translate(key, label), japanese);
        manager.setLocale(QStringLiteral("en"));
    }

    if (!missingManualKeys.isEmpty())
    {
        // Catalog design: module titles are localized through their English label
        // (MainWindow::moduleTitleFallback) instead of manual dotted keys, so the
        // dotted keys are intentionally absent. Informational only.
        NOTE(QStringLiteral("module titles use the English-label fallback path (no dotted keys): %1")
            .arg(abbreviated(missingManualKeys))
            .toStdString());
    }
}

TEST (i18n_locale_key_parity)
{
    const Catalog english = loadCatalog(QStringLiteral("en"));
    CHECK(english.ok);

    const QStringList requiredKeys = identityKeys(english.entries);
    const QStringList catalogOnly = catalogOnlyKeys(english.entries);
    CHECK(!requiredKeys.isEmpty());

    for (const QString &locale: kNonEnglishLocales)
    {
        const Catalog catalog = loadCatalog(locale);
        if (!catalog.ok)
        {
            vstg_test::recordFailure(__FILE__, __LINE__, catalog.error.toStdString());
            continue;
        }
        if (catalog.entries.isEmpty())
        {
            vstg_test::recordFailure(__FILE__, __LINE__,
                                     QStringLiteral("%1.json is empty").arg(locale).toStdString());
            continue;
        }

        // No stale keys: every key must exist in en.json.
        QStringList extraKeys;
        for (auto it = catalog.entries.begin(); it != catalog.entries.end(); ++it)
        {
            if (!english.entries.contains(it.key())) extraKeys.append(it.key());
        }
        if (!extraKeys.isEmpty())
        {
            vstg_test::recordFailure(
                __FILE__, __LINE__,
                QStringLiteral("%1.json defines key(s) that are not in en.json: %2")
                .arg(locale, abbreviated(extraKeys))
                .toStdString());
        }

        // Complete coverage of every generated English source string.
        QStringList missingRequired;
        for (const QString &key: requiredKeys) { if (!catalog.entries.contains(key)) missingRequired.append(key); }
        if (!missingRequired.isEmpty())
        {
            vstg_test::recordFailure(
                __FILE__, __LINE__,
                QStringLiteral("%1.json is missing %2 required English source key(s): %3")
                .arg(locale)
                .arg(static_cast<int>(missingRequired.size()))
                .arg(abbreviated(missingRequired))
                .toStdString());
        }

        // Catalog-only entries (if a future extract script adds them again) may
        // still be pending; tr() falls back to English, so report rather than fail.
        QStringList missingCatalogOnly;
        for (const QString &key: catalogOnly) { if (!catalog.entries.contains(key)) missingCatalogOnly.append(key); }
        if (!missingCatalogOnly.isEmpty())
        {
            NOTE(QStringLiteral("%1.json does not translate catalog-only key(s) yet: %2 "
                    "(allowed; falls back to English)")
                .arg(locale, abbreviated(missingCatalogOnly))
                .toStdString());
        }

        NOTE(QStringLiteral("%1.json: %2 entries (required %3, missing %4)")
            .arg(locale)
            .arg(static_cast<int>(catalog.entries.size()))
            .arg(static_cast<int>(requiredKeys.size()))
            .arg(static_cast<int>(missingRequired.size()))
            .toStdString());
    }
}

TEST (i18n_format_tokens_preserved)
{
    const Catalog english = loadCatalog(QStringLiteral("en"));
    CHECK(english.ok);

    int tokenKeyCount = 0;
    for (auto it = english.entries.begin(); it != english.entries.end(); ++it)
    {
        if (!formatTokens(it.value().toString()).isEmpty()) ++tokenKeyCount;
    }
    EXPECT_TRUE(tokenKeyCount >= 20);
    NOTE(QStringLiteral("en.json: %1 entries carry numbered format tokens")
        .arg(tokenKeyCount)
        .toStdString());

    for (const QString &locale: kNonEnglishLocales)
    {
        const Catalog catalog = loadCatalog(locale);
        if (!catalog.ok)
        {
            vstg_test::recordFailure(__FILE__, __LINE__, catalog.error.toStdString());
            continue;
        }
        int mismatches = 0;
        QStringList details;
        for (auto it = catalog.entries.begin(); it != catalog.entries.end(); ++it)
        {
            const QString key = it.key();
            if (!english.entries.contains(key)) continue;
            const QStringList expectedTokens =
                    formatTokens(english.entries.value(key).toString());
            const QStringList actualTokens = formatTokens(it.value().toString());
            if (expectedTokens == actualTokens) continue;
            ++mismatches;
            if (details.size() < 10)
            {
                details.append(QStringLiteral("'%1' en=[%2] %3=[%4]")
                    .arg(key, expectedTokens.join(QStringLiteral(",")), locale,
                         actualTokens.join(QStringLiteral(","))));
            }
        }
        if (mismatches > 0)
        {
            vstg_test::recordFailure(
                __FILE__, __LINE__,
                QStringLiteral("%1.json: %2 entries changed their numbered format-placeholder "
                    "sequence: %3")
                .arg(locale)
                .arg(mismatches)
                .arg(details.join(QStringLiteral("; ")))
                .toStdString());
        }
        NOTE(QStringLiteral("%1.json: format-token mismatches: %2 (of %3 token entries)")
            .arg(locale)
            .arg(mismatches)
            .arg(tokenKeyCount)
            .toStdString());
    }
}

TEST (i18n_translation_values_non_empty)
{
    const Catalog english = loadCatalog(QStringLiteral("en"));
    CHECK(english.ok);

    for (const QString &locale: kNonEnglishLocales)
    {
        const Catalog catalog = loadCatalog(locale);
        if (!catalog.ok)
        {
            vstg_test::recordFailure(__FILE__, __LINE__, catalog.error.toStdString());
            continue;
        }
        QStringList emptyKeys;
        int checked = 0;
        int identical = 0;
        for (auto it = catalog.entries.begin(); it != catalog.entries.end(); ++it)
        {
            const QString key = it.key();
            if (!english.entries.contains(key)) continue;
            const QString englishValue = english.entries.value(key).toString();
            if (englishValue.trimmed().isEmpty()) continue;
            const QString value = it.value().toString();
            if (value.trimmed().isEmpty())
            {
                emptyKeys.append(key);
                continue;
            }
            ++checked;
            if (value == englishValue) ++identical;
        }
        if (!emptyKeys.isEmpty())
        {
            vstg_test::recordFailure(
                __FILE__, __LINE__,
                QStringLiteral("%1.json has %2 empty translation value(s): %3")
                .arg(locale)
                .arg(static_cast<int>(emptyKeys.size()))
                .arg(abbreviated(emptyKeys))
                .toStdString());
        }
        EXPECT_TRUE(checked > 0);
        NOTE(QStringLiteral("%1.json: %2 of %3 entries still identical to English "
                "(allowed while translation is in progress)")
            .arg(locale)
            .arg(identical)
            .arg(checked)
            .toStdString());
    }
}

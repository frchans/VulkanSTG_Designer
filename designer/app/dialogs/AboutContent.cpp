#include "app/dialogs/AboutContent.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSysInfo>
#include <QStringList>
#include <QUrl>
#include <QtGlobal>

#include "app/DesignerApplication.hpp"
#include "app/dialogs/DialogSupport.hpp"
#include "app/dialogs/MarkdownDocument.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/i18n/LanguageManager.hpp"

namespace vstg::designer::dialogs
{
    namespace
    {
        // A version macro that is absent or blank means the build did not stamp a
        // version: report it as a development build instead of an empty string.
        QString nonEmptyVersion(const char *compileTimeVersion, const LanguageManager &i18n)
        {
            if (compileTimeVersion == nullptr)
            {
                return translatedText(i18n, "dialog.about.developmentBuild", "development build");
            }
            const QString value = QString::fromUtf8(compileTimeVersion).trimmed();
            if (value.isEmpty()) { return translatedText(i18n, "dialog.about.developmentBuild", "development build"); }
            return value;
        }
    } // namespace

    QString aboutTitle(const LanguageManager &i18n)
    {
        return QStringLiteral("%1 %2").arg(
            translatedText(i18n, "dialog.about.productName", "VulkanSTG Designer"),
            aboutDesignerVersion(i18n));
    }

    QString aboutSubtitle(const LanguageManager &i18n)
    {
        return translatedText(
            i18n, "dialog.about.subtitle",
            "An integrated STG creation suite: content editors, a live Vulkan preview, validation, and a build toolchain that produces standalone games.");
    }

    QString aboutDesignerVersion(const LanguageManager &i18n)
    {
#if defined(VSTG_DESIGNER_VERSION)
        return nonEmptyVersion(VSTG_DESIGNER_VERSION, i18n);
#else
        return nonEmptyVersion(nullptr, i18n);
#endif
    }

    QString aboutEngineVersion(const LanguageManager &i18n)
    {
#if defined(VSTG_ENGINE_VERSION_STRING)
        return nonEmptyVersion(VSTG_ENGINE_VERSION_STRING, i18n);
#else
        return nonEmptyVersion(nullptr, i18n);
#endif
    }

    QString aboutToolchainVersion(const LanguageManager &i18n)
    {
#if defined(VSTG_TOOLCHAIN_VERSION)
        return nonEmptyVersion(VSTG_TOOLCHAIN_VERSION, i18n);
#else
        return translatedText(i18n, "dialog.about.toolchainEmbedded", "embedded");
#endif
    }

    QString aboutQtVersion()
    {
        return QStringLiteral("%1 (built with %2)")
                .arg(QString::fromLatin1(qVersion()), QStringLiteral(QT_VERSION_STR));
    }

    QString aboutPlatform()
    {
        return QStringLiteral("%1 (%2)")
                .arg(QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture());
    }

    QString aboutVulkanStatus(const LanguageManager &i18n, CanvasManager *canvas)
    {
        if (canvas == nullptr)
        {
            return translatedText(i18n, "dialog.about.canvasNotCreated", "n/a (canvas not created)");
        }
        if (canvas->vulkanAvailable()) { return translatedText(i18n, "dialog.about.vulkanAvailable", "Available"); }
        const QString error = canvas->errorString().trimmed();
        const QString unavailable = translatedText(i18n, "dialog.about.vulkanUnavailable", "Unavailable");
        return error.isEmpty() ? unavailable : QStringLiteral("%1 - %2").arg(unavailable, error);
    }

    QHash<QString, QString> aboutPlaceholderValues(const LanguageManager &i18n, CanvasManager *canvas)
    {
        return {
            {QStringLiteral("%DESIGNER_VERSION%"), aboutDesignerVersion(i18n)},
            {QStringLiteral("%ENGINE_VERSION%"), aboutEngineVersion(i18n)},
            {QStringLiteral("%TOOLCHAIN_VERSION%"), aboutToolchainVersion(i18n)},
            {QStringLiteral("%QT_VERSION%"), aboutQtVersion()},
            {QStringLiteral("%PLATFORM%"), aboutPlatform()},
            {QStringLiteral("%VULKAN%"), aboutVulkanStatus(i18n, canvas)},
        };
    }

    QString aboutMarkdown(const LanguageManager &i18n, CanvasManager *canvas)
    {
        const QString license = translatedText(
            i18n, "dialog.about.license",
            "Released under the MIT License. See the LICENSE file for the full text.");
        const QString credits = translatedText(
            i18n, "dialog.about.credits",
            "VulkanSTG Designer, the VulkanSTG engine and the embedded build toolchain are created "
            "by the VulkanSTG project.\n"
            "Built with Qt 6, Vulkan (MoltenVK on macOS), stb_truetype, nlohmann/json and miniaudio.\n"
            "Thanks to everyone who reported bugs and contributed content.");
        QString creditsMarkdown = credits;
        creditsMarkdown.replace(QLatin1Char('\n'), QStringLiteral("\n\n"));
        return QStringLiteral(
                   "## %1\n\n"
                   "| | |\n|---|---|\n"
                   "| %2 | %3 |\n| %4 | %5 |\n| %6 | %7 |\n| %8 | %9 |\n"
                   "| %10 | %11 |\n| %12 | %13 |\n\n"
                   "## %14\n\n%15\n\n## %16\n\n%17\n")
            .arg(translatedText(i18n, "dialog.about.information", "Information"),
                 translatedText(i18n, "dialog.about.designerVersion", "Designer version"),
                 aboutDesignerVersion(i18n),
                 translatedText(i18n, "dialog.about.engineVersion", "Engine version"),
                 aboutEngineVersion(i18n),
                 translatedText(i18n, "dialog.about.toolchainVersion", "Toolchain version"),
                 aboutToolchainVersion(i18n),
                 translatedText(i18n, "dialog.about.qtVersion", "Qt version"), aboutQtVersion(),
                 translatedText(i18n, "dialog.about.platform", "Platform"), aboutPlatform(),
                 translatedText(i18n, "dialog.about.vulkanCanvas", "Vulkan canvas"),
                 aboutVulkanStatus(i18n, canvas),
                 translatedText(i18n, "dialog.about.licenseTitle", "License"), license,
                 translatedText(i18n, "dialog.about.creditsTitle", "Credits"), creditsMarkdown);
    }

    AboutPage buildAboutPage(const LanguageManager &i18n, CanvasManager *canvas)
    {
        // Localized page first (docs/ABOUT.<locale>.md), then the shared page
        // (docs/ABOUT.md); the built-in text covers deployed builds without docs/.
        const QString directory = DesignerApplication::documentationDirectory();
        QString path = QDir(directory).filePath(QStringLiteral("ABOUT.%1.md").arg(i18n.locale()));
        if (!QFileInfo::exists(path)) { path = DesignerApplication::aboutPath(); }

        AboutPage page;
        QString markdown;
        if (!path.isEmpty() && QFileInfo::exists(path))
        {
            QFile file(path);
            if (file.open(QIODevice::ReadOnly)) { markdown = QString::fromUtf8(file.readAll()); }
            page.baseUrl = QUrl::fromLocalFile(QFileInfo(path).absolutePath() + QLatin1Char('/'));
            page.searchPaths = {QFileInfo(path).absolutePath()};
        } else
        {
            page.baseUrl = QUrl::fromLocalFile(directory + QLatin1Char('/'));
            page.searchPaths = {directory};
        }
        if (markdown.trimmed().isEmpty()) { markdown = aboutMarkdown(i18n, canvas); }
        markdown = markdown::substitute(markdown, aboutPlaceholderValues(i18n, canvas));
        const markdown::RenderedDocument rendered = markdown::render(markdown, page.baseUrl);
        page.markdown = markdown;
        page.html = rendered.html;
        // The About page may show the application logo (`images/app-icon.png`); the
        // rendered 256 px image is too dominant inside the About dialog and the
        // launcher's help pane, so bound images without an explicit width.
        static const QRegularExpression unboundedImage(
            QStringLiteral(R"(<img\s+(?![^>]*\bwidth=))"));
        page.html.replace(unboundedImage, QStringLiteral("<img width=\"128\" "));
        return page;
    }
} // namespace vstg::designer::dialogs

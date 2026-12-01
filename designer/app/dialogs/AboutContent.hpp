#pragma once

// =============================================================================
// AboutContent — the reusable content of the "About" page.
//
// Help > About renders this page inside AboutDialog; the launcher's embedded
// HelpCenter shows exactly the same page next to the operation manual. Keeping the
// assembly here means both surfaces stay in sync when docs/ABOUT.md, the built-in
// fallback or the version placeholders change.
//
// The page is editable on disk: docs/ABOUT.<locale>.md is preferred, then
// docs/ABOUT.md, and the built-in translated text is used when neither exists.
// The following placeholders are substituted before rendering, so the editable
// file can still show live information:
//   %DESIGNER_VERSION% %ENGINE_VERSION% %TOOLCHAIN_VERSION%
//   %QT_VERSION% %PLATFORM% %VULKAN%
// =============================================================================

#include <QHash>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace vstg::designer
{
    class CanvasManager;
    class LanguageManager;

    namespace dialogs
    {
        // "VulkanSTG Designer <version>": product name plus the Designer version.
        [[nodiscard]] QString aboutTitle(const LanguageManager &i18n);

        // One-line description of the suite, shown below the title.
        [[nodiscard]] QString aboutSubtitle(const LanguageManager &i18n);

        // Version/status values shown by the page (and used for the placeholders).
        [[nodiscard]] QString aboutDesignerVersion(const LanguageManager &i18n);
        [[nodiscard]] QString aboutEngineVersion(const LanguageManager &i18n);
        [[nodiscard]] QString aboutToolchainVersion(const LanguageManager &i18n);
        [[nodiscard]] QString aboutQtVersion();
        [[nodiscard]] QString aboutPlatform();
        [[nodiscard]] QString aboutVulkanStatus(const LanguageManager &i18n, CanvasManager *canvas);

        // Placeholder -> value map passed to markdown::substitute().
        [[nodiscard]] QHash<QString, QString> aboutPlaceholderValues(const LanguageManager &i18n,
                                                                    CanvasManager *canvas);

        // Built-in page used when docs/ABOUT.md is missing (for example a deployed
        // build that only ships the executable): the same information, translated.
        [[nodiscard]] QString aboutMarkdown(const LanguageManager &i18n, CanvasManager *canvas);

        // A fully rendered About page, ready for QTextBrowser::setHtml().
        struct AboutPage
        {
            QString markdown{};        // page source with the placeholders substituted
            QString html{};            // complete HTML document, anchors included
            QUrl baseUrl{};            // directory used for relative images and links
            QStringList searchPaths{}; // QTextBrowser::setSearchPaths() value
        };

        // Reads docs/ABOUT.<locale>.md, then docs/ABOUT.md, falls back to
        // aboutMarkdown(), substitutes the placeholders and renders the Markdown.
        [[nodiscard]] AboutPage buildAboutPage(const LanguageManager &i18n, CanvasManager *canvas);
    } // namespace dialogs
} // namespace vstg::designer

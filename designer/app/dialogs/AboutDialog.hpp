#pragma once

// =============================================================================
// AboutDialog — product, version and credits information (Help > About).
//
// The page body is assembled by AboutContent: it is rendered from docs/ABOUT.md
// when that file exists (Markdown, images relative to docs/, e.g.
// `![](images/logo.png)`), and falls back to a built-in page assembled from the
// translated strings otherwise. The same AboutContent page is embedded in the
// launcher's HelpCenter, so both surfaces always show the same information.
//
// The dialog is modal (call exec()) and null-safe: `canvas` may be nullptr when
// Vulkan could not be initialised. `i18n` and `settings` are optional; without
// them the dialog falls back to an internal English LanguageManager and does not
// persist its geometry.
// =============================================================================

#include <QDialog>

#include <memory>

class QLabel;
class QTextBrowser;

namespace vstg::designer
{
    class CanvasManager;
    class EditorSettings;
    class LanguageManager;

    class AboutDialog final : public QDialog
    {
        Q_OBJECT

    public:
        explicit AboutDialog(CanvasManager *canvas, QWidget *parent = nullptr,
                             LanguageManager *i18n = nullptr, EditorSettings *settings = nullptr);

        ~AboutDialog() override;

    private:
        void buildUi();

        void retranslateUi();

        // Rebuilds the page: docs/ABOUT.md when present, the built-in page otherwise.
        void refreshValues();

        CanvasManager *canvas_{nullptr};
        LanguageManager *i18n_{nullptr};
        std::unique_ptr<LanguageManager> ownedI18n_;
        EditorSettings *settings_{nullptr};

        QLabel *titleLabel_{nullptr};
        QLabel *subtitleLabel_{nullptr};
        QTextBrowser *browser_{nullptr};
    };
} // namespace vstg::designer

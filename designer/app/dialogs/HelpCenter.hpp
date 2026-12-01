#pragma once

// =============================================================================
// HelpCenter — embedded help browser for the launcher's About tab.
//
// Layout: a searchable navigation sidebar on the left, the rendered Markdown on
// the right. The sidebar holds two top-level entries:
//   * Operation Manual — one entry per heading (level 2 and deeper) of
//     docs/OPERATION_MANUAL.md, nested by heading level like ManualDialog;
//   * About — the same editable page Help > About renders (AboutContent).
// The About entry is selected initially so the widget can back the launcher's
// About tab directly; selecting a manual entry switches to the manual page.
//
// The manual is a Markdown file on disk, so editing docs/OPERATION_MANUAL.md needs
// no rebuilt binary: Reload re-reads the file, rebuilds the heading tree and keeps
// the current heading selected. In-page links jump inside the browser, http(s)
// links open in the system browser and relative file links (e.g. ../LICENSE) open
// when they exist.
//
// The widget is a plain QWidget: the launcher embeds it in a tab. It listens to
// LanguageManager::localeChanged() and re-renders both pages for the new locale;
// the connection is dropped in the destructor.
// =============================================================================

#include <QMetaObject>
#include <QString>
#include <QWidget>

#include "app/dialogs/MarkdownDocument.hpp"

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTextBrowser;
class QTreeWidget;
class QTreeWidgetItem;

namespace vstg::designer
{
    class CanvasManager;
    class LanguageManager;

    class HelpCenter final : public QWidget
    {
        Q_OBJECT

    public:
        explicit HelpCenter(LanguageManager &i18n, CanvasManager *canvas, QWidget *parent = nullptr);

        ~HelpCenter() override;

        // Re-applies every localized text and re-renders both pages (locale change).
        void retranslate();

    private:
        void buildUi();

        // Renders the manual from disk, rebuilds the heading tree and the status
        // line, re-applying the active search filter. Returns false when the
        // manual file cannot be read (the page then shows a localized hint).
        bool renderManual();

        // Renders the About page through AboutContent.
        void renderAboutPage();

        void populateManualTree(const QList<markdown::Heading> &headings);

        void filterToc(const QString &needle);

        // Re-reads docs/OPERATION_MANUAL.md (Reload button).
        void reloadManual();

        // Switches to the manual page and scrolls it to the heading anchor.
        void jumpToAnchor(const QString &anchor);

        // Switches the content area to the manual page (footer included) or the
        // About page.
        void showPage(bool manual);

        [[nodiscard]] QTreeWidgetItem *findAnchorItem(const QString &anchor) const;

        [[nodiscard]] QTreeWidgetItem *firstHeadingItem() const;

        [[nodiscard]] QString translated(const QString &key, const QString &fallback) const;

        LanguageManager &i18n_;
        CanvasManager *canvas_{nullptr};
        QMetaObject::Connection localeConnection_{};

        QLineEdit *search_{nullptr};
        QTreeWidget *toc_{nullptr};
        QTreeWidgetItem *manualItem_{nullptr};
        QTreeWidgetItem *aboutItem_{nullptr};
        QStackedWidget *pages_{nullptr};
        QTextBrowser *manualBrowser_{nullptr};
        QTextBrowser *aboutBrowser_{nullptr};
        QWidget *footer_{nullptr};
        QLabel *statusLabel_{nullptr};
        QPushButton *reloadButton_{nullptr};
        QString anchor_{}; // last visited manual heading, kept across reloads
    };
} // namespace vstg::designer

#pragma once

// =============================================================================
// ManualDialog — the Operation Manual browser (Help > Manual).
//
// Layout: a table of contents on the left, the rendered manual on the right.
// The TOC is generated from the Markdown headings, and every heading gets an
// anchor that matches the links authors write in the document, so clicking an
// entry (or an in-page link such as "[1. Product](#1-product)") jumps to it.
//
// Editing the manual needs no rebuilt binary: the dialog reads
// docs/OPERATION_MANUAL.md from disk, images resolve relative to that folder
// (`![shot](images/shot.png)`), and the Reload button re-reads the file.
// =============================================================================

#include <QDialog>
#include <QList>
#include <QString>

#include "app/dialogs/MarkdownDocument.hpp"

class QLabel;
class QLineEdit;
class QPushButton;
class QTextBrowser;
class QTreeWidget;

namespace vstg::designer
{
    class LanguageManager;

    class ManualDialog final : public QDialog
    {
        Q_OBJECT

    public:
        ManualDialog(LanguageManager &i18n, QString markdownPath, QWidget *parent = nullptr);

        ~ManualDialog() override;

        // Scrolls the document to an anchor and selects the matching TOC entry.
        void jumpToAnchor(const QString &anchor);

        // Re-reads the Markdown file from disk (keeps the current anchor when it
        // still exists) and rebuilds the TOC and the document.
        void reload();

    private:
        void buildUi();

        void retranslate();

        void populateToc(const QList<markdown::Heading> &headings);

        void filterToc(const QString &needle);

        [[nodiscard]] QString translated(const QString &key, const QString &fallback) const;

        LanguageManager &i18n_;
        QString path_;
        QString anchor_;
        markdown::RenderedDocument document_{};

        QTreeWidget *toc_{nullptr};
        QLineEdit *search_{nullptr};
        QTextBrowser *browser_{nullptr};
        QLabel *titleLabel_{nullptr};
        QLabel *statusLabel_{nullptr};
        QPushButton *reloadButton_{nullptr};
        QPushButton *closeButton_{nullptr};
    };
} // namespace vstg::designer

#pragma once

// =============================================================================
// MarkdownDocument — Markdown -> HTML rendering shared by the Help manual and the
// About page.
//
// The Designer ships its long-form documentation as Markdown files in docs/
// (docs/OPERATION_MANUAL.md, docs/ABOUT.md) so they can be edited with any text
// editor and kept under version control. Qt can convert Markdown to rich text, but
// a single converted document has no stable anchors: the tables of contents that
// authors write by hand ("[1. Product](#1-product)") would not jump anywhere.
//
// render() therefore splits the file on ATX headings, renders every section with
// QTextDocument::setMarkdown(), and prepends an `<a name="...">` anchor that matches
// GitHub's heading slugs (lowercase, spaces -> '-', punctuation dropped). The link
// targets written in the Markdown therefore resolve inside the QTextBrowser.
//
// Images work as in any Markdown file: `![alt](images/foo.png)` is resolved against
// the URL passed as `baseUrl` (the folder containing the Markdown file).
// =============================================================================

#include <QList>
#include <QString>
#include <QUrl>

namespace vstg::designer::markdown
{
    struct Heading
    {
        int level{0};        // 1..6 (# .. ######)
        QString title;       // heading text without the leading #'s
        QString anchor;      // anchor name used in the HTML and the TOC
    };

    struct RenderedDocument
    {
        QString html{};             // complete HTML document, anchors included
        QList<Heading> headings{};  // document order, for the table of contents
        QString plainTitle{};       // first level-1 heading, or the first heading
    };

    // GitHub-style slug for a heading: "8.1 关卡编辑器 Stage" -> "81-关卡编辑器-stage".
    [[nodiscard]] QString slugify(const QString &title);

    // Renders `markdown` into one HTML document with anchors per heading.
    // `baseUrl` is used for relative image/link resolution.
    [[nodiscard]] RenderedDocument render(const QString &markdown, const QUrl &baseUrl);

    // Replaces %PLACEHOLDER% tokens with the given values (unknown tokens stay).
    [[nodiscard]] QString substitute(const QString &text, const QHash<QString, QString> &values);
} // namespace vstg::designer::markdown

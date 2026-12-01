// =============================================================================
// Markdown rendering tests (Help > Manual and the About page).
//
// The dialogs build a table of contents from the document headings and rely on
// anchors that match the links the authors write by hand. These tests pin the
// slug rules and check the shipped manual really is navigable.
// =============================================================================

#include "TestHarness.hpp"

#include <QFile>
#include <QFileInfo>
#include <QString>

#include "app/dialogs/MarkdownDocument.hpp"

namespace
{
    using vstg::designer::markdown::render;
    using vstg::designer::markdown::slugify;
} // namespace

TEST(markdown_slug_matches_github)
{
    EXPECT_EQ(QStringLiteral("1-产品简介"), slugify(QStringLiteral("1. 产品简介")));
    EXPECT_EQ(QStringLiteral("81-关卡编辑器-stage"), slugify(QStringLiteral("8.1 关卡编辑器 Stage")));
    EXPECT_EQ(QStringLiteral("getting-started"), slugify(QStringLiteral("Getting Started!")));
    EXPECT_EQ(QStringLiteral("a-b_c"), slugify(QStringLiteral("a  b_c")));
}

TEST(markdown_render_creates_navigable_anchors)
{
    const QString source = QStringLiteral(
        "# Title\n\nIntro text.\n\n## 1. 产品简介\n\n- [Jump](#1-产品简介)\n\n"
        "```\n# not a heading\n```\n\n## 1. 产品简介\n\nSecond section.\n");
    const auto document = render(source, QUrl::fromLocalFile(QStringLiteral("/tmp/")));
    EXPECT_EQ(3, document.headings.size());
    EXPECT_EQ(QStringLiteral("Title"), document.plainTitle);
    // The hand-written link target resolves to an anchor, and duplicate headings get
    // the GitHub-style numeric suffix.
    EXPECT(document.html.contains(QStringLiteral("<a name=\"1-产品简介\"></a>")));
    EXPECT(document.html.contains(QStringLiteral("<a name=\"1-产品简介-1\"></a>")));
    // A '#' inside a fenced code block must not become a heading.
    EXPECT_EQ(3, document.headings.size());
}

TEST(markdown_manual_is_navigable)
{
    const QFileInfo manual(
        QStringLiteral(VSTG_DESIGNER_SOURCE_DIR "/../docs/OPERATION_MANUAL.md"));
    if (!manual.exists())
    {
        NOTE("manual not present in this checkout; skipping");
        return;
    }
    QFile file(manual.absoluteFilePath());
    CHECK(file.open(QIODevice::ReadOnly));
    const QString source = QString::fromUtf8(file.readAll());
    const auto document = render(source, QUrl());
    EXPECT(document.headings.size() > 10);
    // Every "#..." link the manual writes must land on an emitted anchor, otherwise the
    // table of contents would be dead.
    qsizetype offset = 0;
    int checked = 0;
    while (true)
    {
        const qsizetype marker = source.indexOf(QStringLiteral("](#"), offset);
        if (marker < 0) { break; }
        const qsizetype end = source.indexOf(QLatin1Char(')'), marker + 3);
        if (end < 0) { break; }
        const QString target = source.mid(marker + 3, end - marker - 3);
        offset = end;
        ++checked;
        EXPECT(document.html.contains(QStringLiteral("<a name=\"%1\">").arg(target)));
    }
    EXPECT(checked > 5);
}

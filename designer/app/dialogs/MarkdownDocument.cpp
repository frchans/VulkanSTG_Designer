#include "app/dialogs/MarkdownDocument.hpp"

#include <QHash>
#include <QRegularExpression>
#include <QStringList>
#include <QTextDocument>

#include <algorithm>

namespace vstg::designer::markdown
{
    namespace
    {
        // Extracts the body content of a QTextDocument::toHtml() dump so several
        // rendered sections can be concatenated into one HTML document.
        QString htmlBody(const QString &html)
        {
            const int bodyStart = html.indexOf(QStringLiteral("<body"), 0, Qt::CaseInsensitive);
            if (bodyStart < 0) { return html; }
            const int contentStart = html.indexOf(QLatin1Char('>'), bodyStart);
            const int bodyEnd = html.lastIndexOf(QStringLiteral("</body>"), -1, Qt::CaseInsensitive);
            if (contentStart < 0 || bodyEnd <= contentStart) { return html; }
            return html.mid(contentStart + 1, bodyEnd - contentStart - 1);
        }

        // Markdown image/link targets that point at another heading, collected so the
        // anchors can also be registered under the exact string the author linked to.
        QSet<QString> linkTargets(const QString &markdown)
        {
            QSet<QString> targets;
            static const QRegularExpression linkPattern(QStringLiteral(R"(\]\(\s*#([^)\s]+)\s*\))"));
            auto it = linkPattern.globalMatch(markdown);
            while (it.hasNext()) { targets.insert(it.next().captured(1)); }
            return targets;
        }
    } // namespace

    QString slugify(const QString &title)
    {
        QString slug;
        slug.reserve(title.size());
        bool pendingSpace = false;
        for (const QChar character: title)
        {
            if (character.isSpace() || character == QChar(0x3000))
            {
                pendingSpace = !slug.isEmpty();
                continue;
            }
            if (character == QLatin1Char('-') || character == QLatin1Char('_'))
            {
                if (!slug.isEmpty()) { slug.append(character); }
                pendingSpace = false;
                continue;
            }
            // GitHub keeps letters and digits (CJK included) and drops punctuation.
            if (character.isLetterOrNumber())
            {
                if (pendingSpace) { slug.append(QLatin1Char('-')); }
                pendingSpace = false;
                slug.append(character.toLower());
            }
        }
        return slug;
    }

    RenderedDocument render(const QString &markdown, const QUrl &baseUrl)
    {
        RenderedDocument result;
        const QStringList lines = markdown.split(QLatin1Char('\n'));
        const QSet<QString> targets = linkTargets(markdown);

        // Split into sections: one heading plus everything up to the next heading.
        struct Section
        {
            Heading heading;
            QString text;
        };
        QList<Section> sections;
        QString preamble;
        bool inFence = false;
        static const QRegularExpression headingPattern(QStringLiteral(R"(^(#{1,6})\s+(.*?)\s*$)"));
        for (const QString &line: lines)
        {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith(QStringLiteral("```")) || trimmed.startsWith(QStringLiteral("~~~")))
            {
                inFence = !inFence;
            }
            QRegularExpressionMatch match;
            if (!inFence) { match = headingPattern.match(line); }
            if (match.hasMatch())
            {
                Section section;
                section.heading.level = static_cast<int>(match.captured(1).size());
                section.heading.title = match.captured(2).trimmed();
                section.heading.anchor = slugify(section.heading.title);
                section.text = line + QLatin1Char('\n');
                sections.append(section);
                continue;
            }
            // A leading #-less preamble carries no anchor: keep it as is.
            if (sections.isEmpty()) { preamble += line + QLatin1Char('\n'); } else
            {
                sections.last().text += line + QLatin1Char('\n');
            }
        }

        // Disambiguate duplicate slugs ("## Notes" twice) the way GitHub does.
        QHash<QString, int> seen;
        for (Section &section: sections)
        {
            if (section.heading.anchor.isEmpty()) { section.heading.anchor = QStringLiteral("section"); }
            const int count = seen.value(section.heading.anchor, 0);
            seen.insert(section.heading.anchor, count + 1);
            if (count > 0) { section.heading.anchor += QStringLiteral("-%1").arg(count); }
        }

        const auto renderSection = [](const QString &text) -> QString
        {
            QTextDocument document;
            document.setMarkdown(text, QTextDocument::MarkdownDialectGitHub);
            return htmlBody(document.toHtml());
        };

        QString body;
        if (!preamble.trimmed().isEmpty()) { body += renderSection(preamble); }
        for (const Section &section: sections)
        {
            // The anchor is emitted before the heading so the browser scrolls the
            // heading into view when the link is followed.
            body += QStringLiteral("<a name=\"%1\"></a>\n").arg(section.heading.anchor);
            // Authors sometimes link to a slightly different spelling of the title;
            // register the author's target too when it is unique in the document.
            for (const QString &target: targets)
            {
                if (target == section.heading.anchor) { continue; }
                if (slugify(target) == section.heading.anchor)
                {
                    body += QStringLiteral("<a name=\"%1\"></a>\n").arg(target);
                }
            }
            body += renderSection(section.text);
            result.headings.append(section.heading);
            if (result.plainTitle.isEmpty() && section.heading.level == 1)
            {
                result.plainTitle = section.heading.title;
            }
        }
        if (result.plainTitle.isEmpty() && !result.headings.isEmpty())
        {
            result.plainTitle = result.headings.first().title;
        }

        const QString base = baseUrl.isValid() ? baseUrl.toString() : QString();
        result.html = QStringLiteral(
                          "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
                          "<base href=\"%1\">\n<style>\n"
                          "body { color: palette(text); font-size: 10.5pt; }\n"
                          "h1 { font-size: 16pt; }\nh2 { font-size: 13.5pt; }\nh3 { font-size: 11.5pt; }\n"
                          "h4 { font-size: 10.5pt; }\n"
                          "code, pre { font-family: 'Consolas', 'Courier New', monospace; }\n"
                          "table { border-collapse: collapse; }\n"
                          "th, td { border: 1px solid palette(mid); padding: 3px 8px; }\n"
                          "img { max-width: 100%; }\n"
                          "</style></head><body>\n%2</body></html>")
                          .arg(base, body);
        return result;
    }

    QString substitute(const QString &text, const QHash<QString, QString> &values)
    {
        QString output = text;
        for (auto it = values.constBegin(); it != values.constEnd(); ++it)
        {
            output.replace(it.key(), it.value());
        }
        return output;
    }
} // namespace vstg::designer::markdown

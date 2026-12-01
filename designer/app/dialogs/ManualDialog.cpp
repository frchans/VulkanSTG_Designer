#include "app/dialogs/ManualDialog.hpp"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUrl>
#include <QVBoxLayout>

#include <functional>
#include <utility>

#include "framework/i18n/LanguageManager.hpp"

namespace vstg::designer
{
    namespace
    {
        constexpr int kAnchorRole = Qt::UserRole + 1;
    } // namespace

    ManualDialog::ManualDialog(LanguageManager &i18n, QString markdownPath, QWidget *parent)
        : QDialog(parent), i18n_(i18n), path_(std::move(markdownPath))
    {
        setObjectName(QStringLiteral("manualDialog"));
        setModal(false);
        setSizeGripEnabled(true);
        buildUi();
        retranslate();
        reload();
        resize(1180, 820);
    }

    ManualDialog::~ManualDialog() = default;

    QString ManualDialog::translated(const QString &key, const QString &fallback) const
    {
        return i18n_.translate(key, fallback);
    }

    void ManualDialog::buildUi()
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 10, 12, 10);
        layout->setSpacing(8);

        titleLabel_ = new QLabel(this);
        QFont titleFont = titleLabel_->font();
        titleFont.setBold(true);
        titleFont.setPointSizeF(titleFont.pointSizeF() * 1.15);
        titleLabel_->setFont(titleFont);
        layout->addWidget(titleLabel_);

        auto *splitter = new QSplitter(Qt::Horizontal, this);
        splitter->setChildrenCollapsible(false);

        auto *tocPanel = new QWidget(splitter);
        auto *tocLayout = new QVBoxLayout(tocPanel);
        tocLayout->setContentsMargins(0, 0, 6, 0);
        tocLayout->setSpacing(6);
        search_ = new QLineEdit(tocPanel);
        search_->setObjectName(QStringLiteral("manualSearch"));
        search_->setClearButtonEnabled(true);
        tocLayout->addWidget(search_);
        toc_ = new QTreeWidget(tocPanel);
        toc_->setObjectName(QStringLiteral("manualToc"));
        toc_->setHeaderHidden(true);
        toc_->setIndentation(14);
        toc_->setUniformRowHeights(true);
        toc_->setSelectionMode(QAbstractItemView::SingleSelection);
        toc_->setMinimumWidth(220);
        tocLayout->addWidget(toc_, 1);
        splitter->addWidget(tocPanel);

        browser_ = new QTextBrowser(splitter);
        browser_->setObjectName(QStringLiteral("manualBrowser"));
        // Link handling happens in anchorClicked() so in-document jumps never reload
        // the document (which would lose the scroll position and the anchors).
        browser_->setOpenLinks(false);
        browser_->setOpenExternalLinks(false);
        browser_->setReadOnly(true);
        browser_->setMinimumWidth(420);
        splitter->addWidget(browser_);
        splitter->setStretchFactor(0, 0);
        splitter->setStretchFactor(1, 1);
        splitter->setSizes({280, 880});
        layout->addWidget(splitter, 1);

        statusLabel_ = new QLabel(this);
        statusLabel_->setWordWrap(true);
        statusLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(statusLabel_);

        auto *buttonRow = new QHBoxLayout();
        reloadButton_ = new QPushButton(this);
        reloadButton_->setObjectName(QStringLiteral("manualReload"));
        buttonRow->addWidget(reloadButton_);
        buttonRow->addStretch(1);
        auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
        closeButton_ = buttonBox->button(QDialogButtonBox::Close);
        if (closeButton_ != nullptr) { closeButton_->setObjectName(QStringLiteral("manualClose")); }
        buttonRow->addWidget(buttonBox);
        layout->addLayout(buttonRow);

        connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::accept);
        connect(reloadButton_, &QPushButton::clicked, this, [this]() { reload(); });
        connect(search_, &QLineEdit::textChanged, this, [this](const QString &text) { filterToc(text); });
        connect(toc_, &QTreeWidget::currentItemChanged, this,
                [this](QTreeWidgetItem *current, QTreeWidgetItem *)
                {
                    if (current == nullptr) { return; }
                    const QString anchor = current->data(0, kAnchorRole).toString();
                    if (!anchor.isEmpty()) { jumpToAnchor(anchor); }
                });
        connect(browser_, &QTextBrowser::anchorClicked, this, [this](const QUrl &url)
        {
            if (url.hasFragment() && url.path().isEmpty() && url.scheme().isEmpty())
            {
                jumpToAnchor(url.fragment());
                return;
            }
            if (url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https"))
            {
                QDesktopServices::openUrl(url);
                return;
            }
            // Relative file links (for example the LICENSE next to the manual) open in
            // the system viewer when they exist.
            const QUrl resolved = browser_->document()->baseUrl().resolved(url);
            if (resolved.isLocalFile() && QFileInfo::exists(resolved.toLocalFile()))
            {
                QDesktopServices::openUrl(resolved);
            }
        });
    }

    void ManualDialog::retranslate()
    {
        const QString title = translated("dialog.manual.title", "Operation Manual");
        setWindowTitle(title);
        titleLabel_->setText(title);
        search_->setPlaceholderText(translated("dialog.manual.search", "Search headings..."));
        reloadButton_->setText(translated("dialog.manual.reload", "Reload"));
        if (closeButton_ != nullptr) { closeButton_->setText(translated("Close", "Close")); }
    }

    void ManualDialog::reload()
    {
        const QString previousAnchor = anchor_;

        QFile file(path_);
        if (!file.open(QIODevice::ReadOnly))
        {
            document_ = markdown::RenderedDocument{};
            toc_->clear();
            const QString missing =
                    QStringLiteral("<html><body><p><b>%1</b></p><p>%2</p><p><code>%3</code></p></body></html>")
                    .arg(translated("dialog.manual.missingTitle",
                                    "The operation manual was not found.").toHtmlEscaped(),
                         translated("dialog.manual.missingHint", "Expected the Markdown file at:")
                         .toHtmlEscaped(),
                         path_.toHtmlEscaped());
            browser_->setHtml(missing);
            statusLabel_->setText(path_);
            return;
        }
        const QString markdown = QString::fromUtf8(file.readAll());
        file.close();

        const QString directory = QFileInfo(path_).absolutePath();
        const QUrl baseUrl = QUrl::fromLocalFile(directory + QLatin1Char('/'));
        document_ = markdown::render(markdown, baseUrl);
        browser_->setSearchPaths({directory});
        browser_->setHtml(document_.html);
        browser_->document()->setBaseUrl(baseUrl);
        populateToc(document_.headings);
        statusLabel_->setText(
            translated("dialog.manual.hint",
                       "Edit %1 (images live in docs/images/), then press Reload. "
                       "Internal links such as [1. Overview](#1-overview) jump here too.")
                .arg(path_));
        if (!previousAnchor.isEmpty() && previousAnchor != document_.headings.value(0).anchor)
        {
            jumpToAnchor(previousAnchor);
        } else if (!document_.headings.isEmpty())
        {
            jumpToAnchor(document_.headings.first().anchor);
        }
    }

    void ManualDialog::populateToc(const QList<markdown::Heading> &headings)
    {
        toc_->clear();
        QList<QPair<int, QTreeWidgetItem *>> stack;
        for (const markdown::Heading &heading: headings)
        {
            while (!stack.isEmpty() && stack.last().first >= heading.level) { stack.removeLast(); }
            auto *item = new QTreeWidgetItem();
            item->setText(0, heading.title);
            item->setData(0, kAnchorRole, heading.anchor);
            if (stack.isEmpty()) { toc_->addTopLevelItem(item); } else { stack.last().second->addChild(item); }
            stack.append({heading.level, item});
        }
        toc_->expandAll();
        filterToc(search_->text());
    }

    void ManualDialog::filterToc(const QString &needle)
    {
        const QString trimmed = needle.trimmed();
        if (toc_->topLevelItemCount() == 0) { return; }
        const auto matches = [&trimmed](const QString &text)
        {
            return trimmed.isEmpty() || text.contains(trimmed, Qt::CaseInsensitive);
        };
        // Bottom-up so a visible child keeps its ancestors visible.
        const std::function<bool(QTreeWidgetItem *)> apply = [&](QTreeWidgetItem *item) -> bool
        {
            bool childVisible = false;
            for (int index = 0; index < item->childCount(); ++index)
            {
                if (apply(item->child(index))) { childVisible = true; }
            }
            const bool visible = childVisible || matches(item->text(0));
            item->setHidden(!visible);
            return visible;
        };
        for (int index = 0; index < toc_->topLevelItemCount(); ++index)
        {
            apply(toc_->topLevelItem(index));
        }
    }

    void ManualDialog::jumpToAnchor(const QString &anchor)
    {
        if (anchor.isEmpty()) { return; }
        anchor_ = anchor;
        browser_->scrollToAnchor(anchor);
        const QSignalBlocker blocker(toc_);
        const std::function<QTreeWidgetItem *(QTreeWidgetItem *)> find =
                [&](QTreeWidgetItem *item) -> QTreeWidgetItem *
        {
            if (item->data(0, kAnchorRole).toString() == anchor) { return item; }
            for (int index = 0; index < item->childCount(); ++index)
            {
                if (QTreeWidgetItem *match = find(item->child(index))) { return match; }
            }
            return nullptr;
        };
        for (int index = 0; index < toc_->topLevelItemCount(); ++index)
        {
            if (QTreeWidgetItem *match = find(toc_->topLevelItem(index)))
            {
                toc_->setCurrentItem(match);
                toc_->scrollToItem(match);
                return;
            }
        }
    }
} // namespace vstg::designer

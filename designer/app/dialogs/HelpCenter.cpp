#include "app/dialogs/HelpCenter.hpp"

#include <QAbstractItemView>
#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPair>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUrl>
#include <QVBoxLayout>

#include <functional>

#include "app/DesignerApplication.hpp"
#include "app/dialogs/AboutContent.hpp"
#include "framework/i18n/LanguageManager.hpp"

namespace vstg::designer
{
    namespace
    {
        // QTreeWidgetItem is not a QObject and therefore has no objectName(); the
        // stable item identifiers requested by the UI tests live in the item data
        // (the tree widget itself is "helpToc").
        constexpr int kItemIdRole = Qt::UserRole;
        constexpr int kAnchorRole = Qt::UserRole + 1;

        // Opens a non-fragment link from a rendered document: http(s) in the system
        // browser, relative files (for example the LICENSE next to the manual) in
        // the system viewer when they exist.
        void openDocumentLink(QTextBrowser *browser, const QUrl &url)
        {
            if (url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https"))
            {
                QDesktopServices::openUrl(url);
                return;
            }
            const QUrl resolved = browser->document()->baseUrl().resolved(url);
            if (resolved.isLocalFile() && QFileInfo::exists(resolved.toLocalFile()))
            {
                QDesktopServices::openUrl(resolved);
            }
        }

        // Error page shown inside a browser when the Markdown file cannot be read.
        QString missingPageHtml(const QString &title, const QString &hint, const QString &path)
        {
            return QStringLiteral(
                       "<html><body><p><b>%1</b></p><p>%2</p><p><code>%3</code></p></body></html>")
                    .arg(title.toHtmlEscaped(), hint.toHtmlEscaped(), path.toHtmlEscaped());
        }
    } // namespace

    HelpCenter::HelpCenter(LanguageManager &i18n, CanvasManager *canvas, QWidget *parent)
        : QWidget(parent), i18n_(i18n), canvas_(canvas)
    {
        buildUi();
        localeConnection_ = connect(&i18n_, &LanguageManager::localeChanged, this,
                                    [this] { retranslate(); });
        retranslate();

        // Open on the About page: the widget backs the launcher's About tab, and the
        // operation manual is one click away in the sidebar.
        toc_->setCurrentItem(aboutItem_);
    }

    HelpCenter::~HelpCenter()
    {
        // The connection uses `this` as its context, so Qt would drop it anyway when
        // the widget is destroyed; disconnect explicitly to make that explicit.
        disconnect(localeConnection_);
    }

    QString HelpCenter::translated(const QString &key, const QString &fallback) const
    {
        return i18n_.translate(key, fallback);
    }

    void HelpCenter::buildUi()
    {
        setObjectName(QStringLiteral("helpCenter"));

        auto *layout = new QHBoxLayout(this);
        // Embedded page margins: the widget is shown inside the launcher's About tab,
        // which spans the full window width.
        layout->setContentsMargins(14, 12, 14, 12);
        layout->setSpacing(10);

        auto *sidebar = new QWidget(this);
        sidebar->setObjectName(QStringLiteral("helpSidebar"));
        sidebar->setFixedWidth(200);
        auto *sidebarLayout = new QVBoxLayout(sidebar);
        sidebarLayout->setContentsMargins(0, 0, 0, 0);
        sidebarLayout->setSpacing(6);

        search_ = new QLineEdit(sidebar);
        search_->setObjectName(QStringLiteral("helpSearch"));
        search_->setClearButtonEnabled(true);
        sidebarLayout->addWidget(search_);

        toc_ = new QTreeWidget(sidebar);
        toc_->setObjectName(QStringLiteral("helpToc"));
        toc_->setHeaderHidden(true);
        toc_->setIndentation(14);
        toc_->setUniformRowHeights(true);
        toc_->setSelectionMode(QAbstractItemView::SingleSelection);
        sidebarLayout->addWidget(toc_, 1);

        manualItem_ = new QTreeWidgetItem(toc_);
        manualItem_->setData(0, kItemIdRole, QStringLiteral("helpManualItem"));
        aboutItem_ = new QTreeWidgetItem(toc_);
        aboutItem_->setData(0, kItemIdRole, QStringLiteral("helpAboutItem"));

        // Content area: the manual and About pages share one stack, and the manual
        // footer (status hint + Reload) is only visible while the manual is shown.
        auto *content = new QWidget(this);
        content->setObjectName(QStringLiteral("helpContent"));
        auto *contentLayout = new QVBoxLayout(content);
        contentLayout->setContentsMargins(0, 0, 0, 0);
        contentLayout->setSpacing(4);

        pages_ = new QStackedWidget(content);
        pages_->setObjectName(QStringLiteral("helpPages"));

        manualBrowser_ = new QTextBrowser(pages_);
        manualBrowser_->setObjectName(QStringLiteral("helpBrowser"));
        // Link handling happens in anchorClicked() so in-document jumps never reload
        // the document (which would lose the scroll position and the anchors).
        manualBrowser_->setOpenLinks(false);
        manualBrowser_->setOpenExternalLinks(false);
        manualBrowser_->setReadOnly(true);
        pages_->addWidget(manualBrowser_);

        aboutBrowser_ = new QTextBrowser(pages_);
        aboutBrowser_->setObjectName(QStringLiteral("helpAboutBrowser"));
        aboutBrowser_->setOpenLinks(false);
        aboutBrowser_->setOpenExternalLinks(false);
        aboutBrowser_->setReadOnly(true);
        pages_->addWidget(aboutBrowser_);
        contentLayout->addWidget(pages_, 1);

        footer_ = new QWidget(content);
        footer_->setObjectName(QStringLiteral("helpManualFooter"));
        auto *footerLayout = new QHBoxLayout(footer_);
        footerLayout->setContentsMargins(0, 0, 0, 0);
        footerLayout->setSpacing(6);
        statusLabel_ = new QLabel(footer_);
        statusLabel_->setObjectName(QStringLiteral("helpStatus"));
        statusLabel_->setWordWrap(true);
        statusLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        footerLayout->addWidget(statusLabel_, 1);
        reloadButton_ = new QPushButton(footer_);
        reloadButton_->setObjectName(QStringLiteral("helpReload"));
        footerLayout->addWidget(reloadButton_);
        contentLayout->addWidget(footer_);

        layout->addWidget(sidebar);
        layout->addWidget(content, 1);

        connect(search_, &QLineEdit::textChanged, this, [this](const QString &text) { filterToc(text); });
        connect(reloadButton_, &QPushButton::clicked, this, [this] { reloadManual(); });
        connect(toc_, &QTreeWidget::currentItemChanged, this,
                [this](QTreeWidgetItem *current, QTreeWidgetItem *)
                {
                    if (current == nullptr) { return; }
                    if (current == aboutItem_)
                    {
                        showPage(false);
                        return;
                    }
                    if (current == manualItem_)
                    {
                        manualItem_->setExpanded(true);
                        showPage(true);
                        return;
                    }
                    const QString anchor = current->data(0, kAnchorRole).toString();
                    if (!anchor.isEmpty()) { jumpToAnchor(anchor); }
                });
        connect(manualBrowser_, &QTextBrowser::anchorClicked, this, [this](const QUrl &url)
        {
            if (url.hasFragment() && url.path().isEmpty() && url.scheme().isEmpty())
            {
                jumpToAnchor(url.fragment());
                return;
            }
            openDocumentLink(manualBrowser_, url);
        });
        connect(aboutBrowser_, &QTextBrowser::anchorClicked, this, [this](const QUrl &url)
        {
            if (url.hasFragment() && url.path().isEmpty() && url.scheme().isEmpty())
            {
                aboutBrowser_->scrollToAnchor(url.fragment());
                return;
            }
            openDocumentLink(aboutBrowser_, url);
        });
    }

    void HelpCenter::showPage(bool manual)
    {
        pages_->setCurrentWidget(manual ? manualBrowser_ : aboutBrowser_);
        footer_->setVisible(manual);
    }

    void HelpCenter::retranslate()
    {
        search_->setPlaceholderText(translated("dialog.manual.search", "Search headings..."));
        reloadButton_->setText(translated("dialog.manual.reload", "Reload"));
        manualItem_->setText(0, translated("dialog.manual.title", "Operation Manual"));
        aboutItem_->setText(0, translated("dialog.help.about", "About"));

        const bool aboutSelected = toc_->currentItem() == aboutItem_;
        const bool manualRootSelected = toc_->currentItem() == manualItem_;
        const QString previousAnchor = anchor_;

        renderManual();
        renderAboutPage();

        // Keep the user on the same page: the heading tree is rebuilt while the
        // pages re-render, so re-select the current entry afterwards.
        if (aboutSelected)
        {
            const QSignalBlocker blocker(toc_);
            toc_->setCurrentItem(aboutItem_);
            showPage(false);
            return;
        }
        if (manualRootSelected)
        {
            const QSignalBlocker blocker(toc_);
            toc_->setCurrentItem(manualItem_);
            showPage(true);
            return;
        }
        if (!previousAnchor.isEmpty() && findAnchorItem(previousAnchor) != nullptr)
        {
            jumpToAnchor(previousAnchor);
        }
    }

    bool HelpCenter::renderManual()
    {
        const QString path = DesignerApplication::manualPath();
        const QString directory = QFileInfo(path).absolutePath();
        const QUrl baseUrl = QUrl::fromLocalFile(directory + QLatin1Char('/'));

        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
        {
            const QSignalBlocker blocker(toc_);
            while (manualItem_->childCount() > 0) { delete manualItem_->takeChild(0); }
            manualBrowser_->setSearchPaths({directory});
            manualBrowser_->setHtml(missingPageHtml(
                translated("dialog.manual.missingTitle", "The operation manual was not found."),
                translated("dialog.manual.missingHint", "Expected the Markdown file at:"),
                path));
            manualBrowser_->document()->setBaseUrl(baseUrl);
            statusLabel_->setText(path);
            return false;
        }
        const QString markdown = QString::fromUtf8(file.readAll());
        file.close();

        const markdown::RenderedDocument rendered = markdown::render(markdown, baseUrl);
        manualBrowser_->setSearchPaths({directory});
        manualBrowser_->setHtml(rendered.html);
        manualBrowser_->document()->setBaseUrl(baseUrl);
        populateManualTree(rendered.headings);
        statusLabel_->setText(
            translated("dialog.manual.hint",
                       "Edit %1 (images live in docs/images/), then press Reload. "
                       "Internal links such as [1. Overview](#1-overview) jump here too.")
                .arg(path));
        return true;
    }

    void HelpCenter::renderAboutPage()
    {
        const dialogs::AboutPage page = dialogs::buildAboutPage(i18n_, canvas_);
        if (page.html.trimmed().isEmpty())
        {
            // AboutContent always falls back to the built-in page; never leave the
            // content area blank if that page ever cannot be rendered.
            aboutBrowser_->setSearchPaths({DesignerApplication::documentationDirectory()});
            aboutBrowser_->setHtml(QStringLiteral("<html><body><p>%1</p></body></html>")
                    .arg(translated("dialog.help.aboutMissing", "The About page is not available.")
                        .toHtmlEscaped()));
            return;
        }
        aboutBrowser_->setSearchPaths(page.searchPaths);
        aboutBrowser_->setHtml(page.html);
        aboutBrowser_->document()->setBaseUrl(page.baseUrl);
    }

    void HelpCenter::populateManualTree(const QList<markdown::Heading> &headings)
    {
        const QSignalBlocker blocker(toc_);
        while (manualItem_->childCount() > 0) { delete manualItem_->takeChild(0); }

        QList<QPair<int, QTreeWidgetItem *>> stack;
        for (const markdown::Heading &heading: headings)
        {
            // The level-1 headings are chapter markers already represented by the
            // "Operation Manual" entry; level 2 and deeper keep the list usable.
            if (heading.level < 2) { continue; }
            while (!stack.isEmpty() && stack.last().first >= heading.level) { stack.removeLast(); }
            auto *item = new QTreeWidgetItem();
            item->setText(0, heading.title);
            item->setData(0, kAnchorRole, heading.anchor);
            if (stack.isEmpty()) { manualItem_->addChild(item); } else { stack.last().second->addChild(item); }
            stack.append({heading.level, item});
        }
        filterToc(search_->text());
    }

    void HelpCenter::filterToc(const QString &needle)
    {
        if (manualItem_ == nullptr) { return; }
        const QString trimmed = needle.trimmed();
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
        for (int index = 0; index < manualItem_->childCount(); ++index)
        {
            apply(manualItem_->child(index));
        }
        // The two top-level entries stay visible: they are the navigation roots.
        manualItem_->setHidden(false);
        if (!trimmed.isEmpty()) { toc_->expandAll(); }
    }

    void HelpCenter::reloadManual()
    {
        const bool manualVisible = pages_->currentWidget() == manualBrowser_;
        const bool rootSelected = toc_->currentItem() == manualItem_;
        const QString previousAnchor = anchor_;

        if (!renderManual()) { return; }
        if (!manualVisible) { return; }

        // Keep the current heading selection when it still exists; otherwise stay at
        // the top of the manual instead of jumping away from the current position.
        if (!rootSelected && !previousAnchor.isEmpty() && findAnchorItem(previousAnchor) != nullptr)
        {
            jumpToAnchor(previousAnchor);
            return;
        }
        if (!rootSelected)
        {
            if (QTreeWidgetItem *first = firstHeadingItem())
            {
                jumpToAnchor(first->data(0, kAnchorRole).toString());
                return;
            }
        }
        const QSignalBlocker blocker(toc_);
        toc_->setCurrentItem(manualItem_);
        toc_->scrollToItem(manualItem_);
        showPage(true);
    }

    void HelpCenter::jumpToAnchor(const QString &anchor)
    {
        if (anchor.isEmpty()) { return; }
        anchor_ = anchor;
        showPage(true);
        manualBrowser_->scrollToAnchor(anchor);
        QTreeWidgetItem *item = findAnchorItem(anchor);
        if (item == nullptr) { return; }
        for (QTreeWidgetItem *parent = item->parent(); parent != nullptr; parent = parent->parent())
        {
            parent->setExpanded(true);
        }
        const QSignalBlocker blocker(toc_);
        toc_->setCurrentItem(item);
        toc_->scrollToItem(item);
    }

    QTreeWidgetItem *HelpCenter::findAnchorItem(const QString &anchor) const
    {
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
        return manualItem_ == nullptr ? nullptr : find(manualItem_);
    }

    QTreeWidgetItem *HelpCenter::firstHeadingItem() const
    {
        if (manualItem_ == nullptr || manualItem_->childCount() == 0) { return nullptr; }
        return manualItem_->child(0);
    }
} // namespace vstg::designer

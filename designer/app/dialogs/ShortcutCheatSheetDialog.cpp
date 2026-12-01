#include "app/dialogs/ShortcutCheatSheetDialog.hpp"

#include <QApplication>
#include <QClipboard>
#include <QAbstractItemView>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPageSize>
#include <QPdfWriter>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextDocument>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

#include <algorithm>

#include "app/dialogs/DialogSupport.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/settings/EditorSettings.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"

namespace vstg::designer
{
    namespace
    {
        // Dialog helpers live in vstg::designer::dialogs (DialogSupport.hpp).
        using namespace dialogs;
    } // namespace

    namespace
    {
        constexpr const char *kGeometryModuleId = "shortcutCheatSheet";
        constexpr int kCommandRole = Qt::UserRole;
        constexpr int kSearchRole = Qt::UserRole + 1;

        QString placeholderShortcut() { return QStringLiteral("-"); }
    } // namespace

    ShortcutCheatSheetDialog::ShortcutCheatSheetDialog(ShortcutManager &shortcuts,
                                                       LanguageManager &i18n, QWidget *parent,
                                                       EditorSettings *settings)
        : QDialog(parent), shortcuts_(shortcuts), i18n_(i18n), settings_(settings)
    {
        binder_ = std::make_unique<dialogs::TranslationBinder>(i18n_);

        setObjectName(QStringLiteral("shortcutCheatSheetDialog"));
        setModal(true);
        buildUi();
        restoreDialogGeometry(*this, settings_, QString::fromLatin1(kGeometryModuleId));

        connect(&shortcuts_, &ShortcutManager::shortcutsChanged, this, &ShortcutCheatSheetDialog::reloadTree);
        connect(&i18n_, &LanguageManager::localeChanged, this, [this] { retranslateUi(); });
        connect(this, &QDialog::finished, this, [this]
        {
            saveDialogGeometry(*this, settings_, QString::fromLatin1(kGeometryModuleId));
        });

        retranslateUi();
    }

    ShortcutCheatSheetDialog::~ShortcutCheatSheetDialog() = default;

    void ShortcutCheatSheetDialog::buildUi()
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 14, 16, 14);
        layout->setSpacing(10);

        auto *filterRow = new QHBoxLayout();
        auto *filterLabel = new QLabel(this);
        binder_->bindLabel(filterLabel, "dialog.shortcuts.search", "Search");
        filterEdit_ = new QLineEdit(this);
        filterEdit_->setObjectName(QStringLiteral("cheatFilter"));
        filterEdit_->setClearButtonEnabled(true);
        binder_->bind([this](const QString &text) { filterEdit_->setPlaceholderText(text); },
                      "dialog.shortcuts.searchPlaceholder",
                      "Filter by command, category or id...");
        filterRow->addWidget(filterLabel);
        filterRow->addWidget(filterEdit_, 1);
        layout->addLayout(filterRow);

        tree_ = new QTreeWidget(this);
        tree_->setObjectName(QStringLiteral("cheatTree"));
        tree_->setColumnCount(2);
        tree_->setRootIsDecorated(true);
        tree_->setAlternatingRowColors(true);
        tree_->setSelectionMode(QAbstractItemView::SingleSelection);
        tree_->setUniformRowHeights(true);
        tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        layout->addWidget(tree_, 1);

        noteLabel_ = new QLabel(this);
        noteLabel_->setObjectName(QStringLiteral("cheatNote"));
        noteLabel_->setWordWrap(true);
        binder_->bindLabel(noteLabel_, "dialog.shortcuts.cheatNote",
                           "Customize any shortcut in Tools > Shortcut Editor. This sheet can be "
                           "copied as text or saved as a PDF and printed.");
        layout->addWidget(noteLabel_);

        auto *bottomRow = new QHBoxLayout();
        statusLabel_ = new QLabel(this);
        statusLabel_->setObjectName(QStringLiteral("cheatStatus"));
        statusLabel_->setWordWrap(true);
        bottomRow->addWidget(statusLabel_, 1);

        copyButton_ = new QPushButton(this);
        copyButton_->setObjectName(QStringLiteral("cheatCopy"));
        binder_->bindButton(copyButton_, "dialog.shortcuts.copyAsText", "Copy as Text");
        pdfButton_ = new QPushButton(this);
        pdfButton_->setObjectName(QStringLiteral("cheatSavePdf"));
        binder_->bindButton(pdfButton_, "dialog.shortcuts.saveAsPdf", "Save as PDF...");
        auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
        connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
        bottomRow->addWidget(copyButton_);
        bottomRow->addWidget(pdfButton_);
        bottomRow->addWidget(buttonBox);
        layout->addLayout(bottomRow);

        connect(filterEdit_, &QLineEdit::textChanged, this, &ShortcutCheatSheetDialog::applyFilter);
        connect(copyButton_, &QPushButton::clicked, this, &ShortcutCheatSheetDialog::copyAsText);
        connect(pdfButton_, &QPushButton::clicked, this, &ShortcutCheatSheetDialog::saveAsPdf);

        setMinimumSize(560, 420);
        resize(760, 640);
    }

    void ShortcutCheatSheetDialog::retranslateUi()
    {
        binder_->retranslate();
        setWindowTitle(
            translatedText(i18n_, "dialog.shortcuts.cheatSheetTitle", "Keyboard Shortcuts"));
        tree_->setHeaderLabels(
            {
                translatedText(i18n_, "dialog.shortcuts.column.command", "Command"),
                translatedText(i18n_, "dialog.shortcuts.column.shortcut", "Shortcut")
            });
        reloadTree();
    }

    void ShortcutCheatSheetDialog::reloadTree()
    {
        const QString filter = filterEdit_ == nullptr ? QString() : filterEdit_->text();
        tree_->clear();

        const QList<ShortcutSpec> specs = shortcuts_.specs();
        QString currentCategory;
        QTreeWidgetItem *categoryItem = nullptr;
        QFont categoryFont = tree_->font();
        categoryFont.setBold(true);
        for (const ShortcutSpec &spec: specs)
        {
            if (categoryItem == nullptr || spec.category != currentCategory)
            {
                currentCategory = spec.category;
                categoryItem = new QTreeWidgetItem(tree_);
                categoryItem->setText(0, dialogs::shortcutCategoryText(i18n_, spec.category));
                categoryItem->setFont(0, categoryFont);
                categoryItem->setFlags(Qt::ItemIsEnabled);
                categoryItem->setData(0, kCommandRole, QString());
            }
            auto *commandItem = new QTreeWidgetItem(categoryItem);
            const QString commandText = i18n_.translate(spec.titleKey, spec.titleFallback);
            commandItem->setText(0, commandText);
            const QString shortcutText = shortcuts_.shortcutText(spec.id);
            commandItem->setText(1, shortcutText.isEmpty() ? placeholderShortcut() : shortcutText);
            if (!spec.descriptionKey.isEmpty())
            {
                commandItem->setToolTip(0, i18n_.translate(spec.descriptionKey, spec.descriptionFallback));
            }
            commandItem->setData(0, kCommandRole, spec.id);
            commandItem->setData(0, kSearchRole, QStringLiteral("%1 %2 %3 %4")
                                 .arg(commandText,
                                      dialogs::shortcutCategoryText(
                                          i18n_, spec.category),
                                      spec.id, shortcutText));
        }

        tree_->expandAll();
        if (!filter.trimmed().isEmpty()) { applyFilter(); } else { refreshStatus(); }
    }

    void ShortcutCheatSheetDialog::applyFilter()
    {
        if (tree_ == nullptr) { return; }
        const QString needle = filterEdit_ == nullptr ? QString() : filterEdit_->text().trimmed();
        for (int i = 0; i < tree_->topLevelItemCount(); ++i)
        {
            QTreeWidgetItem *categoryItem = tree_->topLevelItem(i);
            int visibleChildren = 0;
            for (int childIndex = 0; childIndex < categoryItem->childCount(); ++childIndex)
            {
                QTreeWidgetItem *child = categoryItem->child(childIndex);
                const bool matches =
                        needle.isEmpty() ||
                        child->data(0, kSearchRole).toString().contains(needle, Qt::CaseInsensitive);
                child->setHidden(!matches);
                if (matches) { ++visibleChildren; }
            }
            categoryItem->setHidden(visibleChildren == 0);
        }
        if (!needle.isEmpty()) { tree_->expandAll(); }
        refreshStatus();
    }

    void ShortcutCheatSheetDialog::copyAsText()
    {
        QApplication::clipboard()->setText(cheatSheetPlainText());
        statusOverride_ = translatedText(i18n_, "dialog.shortcuts.copied",
                                         "Copied the shortcut sheet to the clipboard.");
        statusIsError_ = false;
        refreshStatus();
    }

    void ShortcutCheatSheetDialog::saveAsPdf()
    {
        QString directory =
                QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        if (directory.isEmpty()) { directory = QStandardPaths::writableLocation(QStandardPaths::HomeLocation); }
        const QString suggested =
                QDir(directory).filePath(QStringLiteral("vulkanstg-shortcuts.pdf"));
        const QString path = QFileDialog::getSaveFileName(
            this, translatedText(i18n_, "dialog.shortcuts.saveAsPdf", "Save as PDF..."), suggested,
            QStringLiteral("PDF (*.pdf)"));
        if (path.isEmpty()) { return; }
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setResolution(150);
        writer.setTitle(translatedText(i18n_, "dialog.shortcuts.cheatSheetTitle", "Keyboard Shortcuts"));
        QTextDocument document;
        document.setHtml(cheatSheetHtml());
        document.print(&writer);
        if (QFileInfo::exists(path))
        {
            statusOverride_ = translatedText(i18n_, "dialog.shortcuts.pdfSaved",
                                             "Saved the shortcut sheet to %1.")
                    .arg(path);
            statusIsError_ = false;
        } else
        {
            statusOverride_ = translatedText(i18n_, "dialog.shortcuts.pdfFailed",
                                             "Could not write the PDF file: %1")
                    .arg(path);
            statusIsError_ = true;
        }
        refreshStatus();
    }

    void ShortcutCheatSheetDialog::refreshStatus()
    {
        if (statusLabel_ == nullptr) { return; }
        if (!statusOverride_.isEmpty())
        {
            statusLabel_->setStyleSheet(
                statusIsError_
                    ? QStringLiteral("color: %1;").arg(dialogs::dialogErrorColor(*this).name())
                    : QStringLiteral("color: %1;").arg(dialogs::dialogSuccessColor(*this).name()));
            statusLabel_->setText(statusOverride_);
            return;
        }
        statusLabel_->setStyleSheet(QString());
        statusLabel_->setText(
            translatedText(i18n_, "dialog.shortcuts.commandCount", "%1 commands")
            .arg(visibleCommandCount()));
    }

    int ShortcutCheatSheetDialog::visibleCommandCount() const
    {
        int count = 0;
        for (int i = 0; i < tree_->topLevelItemCount(); ++i)
        {
            const QTreeWidgetItem *categoryItem = tree_->topLevelItem(i);
            if (categoryItem->isHidden()) { continue; }
            for (int childIndex = 0; childIndex < categoryItem->childCount(); ++childIndex)
            {
                if (!categoryItem->child(childIndex)->isHidden()) { ++count; }
            }
        }
        return count;
    }

    QString ShortcutCheatSheetDialog::cheatSheetPlainText() const
    {
        QStringList lines;
        lines.append(translatedText(i18n_, "dialog.shortcuts.cheatSheetTitle", "Keyboard Shortcuts"));
        lines.append(QStringLiteral("VulkanSTG Designer"));
        lines.append(QString());

        const QList<ShortcutSpec> specs = shortcuts_.specs();
        QString currentCategory;
        int widest = 8;
        for (const ShortcutSpec &spec: specs)
        {
            widest = std::max(widest, static_cast<int>(i18n_.translate(spec.titleKey, spec.titleFallback).size()));
        }
        widest = std::min(widest, 52);
        for (const ShortcutSpec &spec: specs)
        {
            if (spec.category != currentCategory)
            {
                currentCategory = spec.category;
                if (!lines.isEmpty() && !lines.last().isEmpty()) { lines.append(QString()); }
                lines.append(dialogs::shortcutCategoryText(i18n_, currentCategory));
                lines.append(QString(currentCategory.size() + 8, QLatin1Char('-')));
            }
            const QString shortcut = shortcuts_.shortcutText(spec.id);
            lines.append(QStringLiteral("  %1  %2")
                .arg(i18n_.translate(spec.titleKey, spec.titleFallback).leftJustified(widest),
                     shortcut.isEmpty() ? placeholderShortcut() : shortcut));
        }
        lines.append(QString());
        lines.append(translatedText(i18n_, "dialog.shortcuts.cheatNote",
                                    "Customize any shortcut in Tools > Shortcut Editor."));
        return lines.join(QLatin1Char('\n'));
    }

    QString ShortcutCheatSheetDialog::cheatSheetHtml() const
    {
        QString html;
        html += QStringLiteral("<html><head><meta charset=\"utf-8\"></head><body>");
        html += QStringLiteral("<h1>%1</h1>")
                .arg(translatedText(i18n_, "dialog.shortcuts.cheatSheetTitle",
                                    "Keyboard Shortcuts")
                    .toHtmlEscaped());
        html += QStringLiteral("<p><b>VulkanSTG Designer</b></p>");

        const QList<ShortcutSpec> specs = shortcuts_.specs();
        QString currentCategory;
        html += QStringLiteral("<table cellspacing=\"0\" cellpadding=\"3\" width=\"100%\">");
        for (const ShortcutSpec &spec: specs)
        {
            if (spec.category != currentCategory)
            {
                currentCategory = spec.category;
                html += QStringLiteral("<tr><td colspan=\"2\" style=\"padding-top:10pt;\"><b>%1</b></td></tr>")
                        .arg(dialogs::shortcutCategoryText(i18n_, currentCategory).toHtmlEscaped());
            }
            const QString shortcut = shortcuts_.shortcutText(spec.id);
            html += QStringLiteral("<tr><td>%1</td><td align=\"right\"><code>%2</code></td></tr>")
                    .arg(i18n_.translate(spec.titleKey, spec.titleFallback).toHtmlEscaped(),
                         (shortcut.isEmpty() ? placeholderShortcut() : shortcut).toHtmlEscaped());
        }
        html += QStringLiteral("</table>");
        html += QStringLiteral("<p><i>%1</i></p>")
                .arg(translatedText(i18n_, "dialog.shortcuts.cheatNote",
                                    "Customize any shortcut in Tools > Shortcut Editor.")
                    .toHtmlEscaped());
        html += QStringLiteral("</body></html>");
        return html;
    }
} // namespace vstg::designer

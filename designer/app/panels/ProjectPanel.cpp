#include "app/panels/ProjectPanel.hpp"

#include <QApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QRegularExpression>
#include <QMenu>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"

namespace vstg::designer
{
    namespace
    {
        enum ItemKind { KindCategory = 0, KindDocument = 1, KindTexture = 2, KindAudio = 3, KindFont = 4 };

        constexpr int kKindRole = Qt::UserRole + 1;
        constexpr int kTypeRole = Qt::UserRole + 2;
        constexpr int kIdRole = Qt::UserRole + 3;
    } // namespace

    ProjectPanel::ProjectPanel(LanguageManager *i18n, AssetDatabase *assets, QWidget *parent)
        : QWidget(parent), i18n_(i18n), assets_(assets)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(4, 4, 4, 4);
        layout->setSpacing(4);

        search_ = new QLineEdit(this);
        search_->setPlaceholderText(i18n_->translate("panel.project.search", "Search assets..."));
        search_->setClearButtonEnabled(true);
        layout->addWidget(search_);

        tree_ = new QTreeWidget(this);
        tree_->setColumnCount(2);
        tree_->setHeaderLabels({
            i18n_->translate("panel.project.columnName", "Name"),
            i18n_->translate("panel.project.columnId", "ID")
        });
        tree_->setRootIsDecorated(true);
        tree_->setAlternatingRowColors(true);
        tree_->setUniformRowHeights(true);
        tree_->header()->setStretchLastSection(false);
        tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        tree_->setContextMenuPolicy(Qt::CustomContextMenu);
        layout->addWidget(tree_, 1);

        QObject::connect(search_, &QLineEdit::textChanged, this, &ProjectPanel::filter);
        QObject::connect(tree_, &QTreeWidget::itemDoubleClicked, this,
                         [this](QTreeWidgetItem *item, int)
                         {
                             if (item == nullptr) return;
                             const int kind = item->data(0, kKindRole).toInt();
                             if (kind != KindDocument) return;
                             const auto type =
                                     static_cast<vstg::data::DocumentType>(item->data(0, kTypeRole).toInt());
                             const QString id = item->data(0, kIdRole).toString();
                             emit documentActivated(type, id);
                         });
        QObject::connect(tree_, &QTreeWidget::customContextMenuRequested, this,
                         &ProjectPanel::showContextMenu);

        rebuildTree();
    }

    void ProjectPanel::setAssets(AssetDatabase *assets)
    {
        assets_ = assets;
        rebuildTree();
    }

    QString ProjectPanel::typeLabel(vstg::data::DocumentType type) const
    {
        return i18n_->translate(AssetDatabase::typeTitleKey(type), AssetDatabase::typeEnglishName(type));
    }

    void ProjectPanel::rebuildTree()
    {
        if (tree_ == nullptr) return;
        const QTreeWidgetItem *selected = tree_->currentItem();
        QString selectedKind;
        if (selected != nullptr)
        {
            selectedKind = QStringLiteral("%1/%2")
                    .arg(selected->data(0, kTypeRole).toInt())
                    .arg(selected->data(0, kIdRole).toString());
        }
        tree_->clear();
        if (assets_ == nullptr || assets_->project() == nullptr || !assets_->project()->isOpen()) { return; }
        const QList<vstg::data::DocumentType> types = assets_->documentTypes();
        for (vstg::data::DocumentType type: types)
        {
            const QList<AssetEntry> entries = assets_->entries(type);
            auto *category = new QTreeWidgetItem(tree_);
            category->setText(0, QStringLiteral("%1  (%2)").arg(typeLabel(type)).arg(entries.size()));
            category->setText(1, AssetDatabase::typeIcon(type));
            category->setData(0, kKindRole, KindCategory);
            category->setData(0, kTypeRole, static_cast<int>(type));
            category->setExpanded(entries.size() > 0 && type != vstg::data::DocumentType::BulletMotion);
            for (const AssetEntry &entry: entries)
            {
                auto *item = new QTreeWidgetItem(category);
                item->setText(0, entry.name);
                item->setText(1, entry.id);
                item->setToolTip(0, entry.name);
                item->setToolTip(1, entry.id);
                item->setData(0, kKindRole, KindDocument);
                item->setData(0, kTypeRole, static_cast<int>(type));
                item->setData(0, kIdRole, entry.id);
            }
        }

        // Imported binary assets
        const auto addBinaryCategory = [&](const QString &titleKey, const QString &titleFallback,
                                           const QStringList &files, int kind)
        {
            auto *category = new QTreeWidgetItem(tree_);
            category->setText(0, QStringLiteral("%1  (%2)").arg(i18n_->translate(titleKey, titleFallback))
                              .arg(files.size()));
            category->setData(0, kKindRole, KindCategory);
            category->setExpanded(false);
            for (const QString &file: files)
            {
                auto *item = new QTreeWidgetItem(category);
                item->setText(0, file);
                item->setData(0, kKindRole, kind);
                item->setData(0, kIdRole, file);
            }
        };
        addBinaryCategory(QStringLiteral("asset.type.texture"), QStringLiteral("Textures"),
                          assets_->textures(), KindTexture);
        addBinaryCategory(QStringLiteral("asset.type.audioFile"), QStringLiteral("Audio Files"),
                          assets_->audioFiles(), KindAudio);
        addBinaryCategory(QStringLiteral("asset.type.fontFile"), QStringLiteral("Font Files"),
                          assets_->fontFiles(), KindFont);

        if (!selectedKind.isEmpty())
        {
            for (int index = 0; index < tree_->topLevelItemCount(); ++index)
            {
                auto *category = tree_->topLevelItem(index);
                for (int child = 0; child < category->childCount(); ++child)
                {
                    QTreeWidgetItem *item = category->child(child);
                    const QString key = QStringLiteral("%1/%2")
                            .arg(item->data(0, kTypeRole).toInt())
                            .arg(item->data(0, kIdRole).toString());
                    if (key == selectedKind)
                    {
                        tree_->setCurrentItem(item);
                        break;
                    }
                }
            }
        }
        if (!lastFilter_.isEmpty()) { filter(lastFilter_); }
    }

    void ProjectPanel::refresh()
    {
        if (search_ == nullptr) return;
        rebuildTree();
    }

    void ProjectPanel::retranslate()
    {
        if (search_ == nullptr) return;
        search_->setPlaceholderText(i18n_->translate("panel.project.search", "Search assets..."));
        tree_->setHeaderLabels({
            i18n_->translate("panel.project.columnName", "Name"),
            i18n_->translate("panel.project.columnId", "ID")
        });
        rebuildTree();
    }

    void ProjectPanel::expandAll() { tree_->expandAll(); }

    void ProjectPanel::selectDocument(vstg::data::DocumentType type, const QString &id)
    {
        for (int index = 0; index < tree_->topLevelItemCount(); ++index)
        {
            QTreeWidgetItem *category = tree_->topLevelItem(index);
            for (int child = 0; child < category->childCount(); ++child)
            {
                QTreeWidgetItem *item = category->child(child);
                if (item->data(0, kKindRole).toInt() == KindDocument &&
                    item->data(0, kTypeRole).toInt() == static_cast<int>(type) &&
                    item->data(0, kIdRole).toString() == id)
                {
                    category->setExpanded(true);
                    tree_->setCurrentItem(item);
                    tree_->scrollToItem(item);
                    return;
                }
            }
        }
    }

    void ProjectPanel::filter(const QString &text)
    {
        lastFilter_ = text;
        const QString needle = text.trimmed();
        for (int index = 0; index < tree_->topLevelItemCount(); ++index)
        {
            QTreeWidgetItem *category = tree_->topLevelItem(index);
            int visibleChildren = 0;
            for (int child = 0; child < category->childCount(); ++child)
            {
                QTreeWidgetItem *item = category->child(child);
                const bool matches = needle.isEmpty() || item->text(0).contains(needle, Qt::CaseInsensitive) ||
                                     item->text(1).contains(needle, Qt::CaseInsensitive);
                item->setHidden(!matches);
                if (matches) ++visibleChildren;
            }
            category->setHidden(!needle.isEmpty() && visibleChildren == 0);
            if (!needle.isEmpty() && visibleChildren > 0) category->setExpanded(true);
        }
    }

    void ProjectPanel::renameDocument(vstg::data::DocumentType type, const QString &id)
    {
        if (assets_ == nullptr || assets_->project() == nullptr) { return; }
        bool accepted = false;
        const QString suggestion = id;
        const QString newId =
                QInputDialog::getText(this, i18n_->translate("panel.project.rename", "Rename..."),
                                      i18n_->translate("panel.project.renamePrompt",
                                                       "New id (a-z, 0-9, '-' and '_'):"),
                                      QLineEdit::Normal, suggestion, &accepted)
                .trimmed();
        if (!accepted || newId.isEmpty() || newId == id) { return; }
        static const QRegularExpression pattern(QStringLiteral("^[a-z0-9][a-z0-9_-]{0,63}$"));
        if (!pattern.match(newId).hasMatch())
        {
            QMessageBox::warning(this, i18n_->translate("panel.project.rename", "Rename..."),
                                 i18n_->translate("panel.project.renameInvalid",
                                                  "Ids may only contain a-z, 0-9, '-' and '_'."));
            return;
        }
        const QStringList usages = assets_->usagesOf(type, id);
        if (!usages.isEmpty())
        {
            const auto answer = QMessageBox::question(
                this, i18n_->translate("panel.project.rename", "Rename..."),
                i18n_->translate("panel.project.renameReferenced",
                                 "\"%1\" is referenced by:\n%2\n\nRename it and update all "
                                 "references?")
                .arg(id, usages.join(QLatin1Char('\n'))));
            if (answer != QMessageBox::Yes) { return; }
        }
        QString error;
        if (!assets_->project()->renameContentDocument(type, id, newId, &error))
        {
            QMessageBox::critical(this, i18n_->translate("panel.project.rename", "Rename..."), error);
            return;
        }
        refresh();
        emit documentRenamed(type, id, newId);
        emit documentActivated(type, newId);
    }

    void ProjectPanel::showContextMenu(const QPoint &position)
    {
        QTreeWidgetItem *item = tree_->itemAt(position);
        QMenu menu(this);
        if (item == nullptr) { return; }
        const int kind = item->data(0, kKindRole).toInt();
        if (kind == KindCategory)
        {
            const QVariant typeValue = item->data(0, kTypeRole);
            if (typeValue.isValid())
            {
                const auto type = static_cast<vstg::data::DocumentType>(typeValue.toInt());
                QAction *create = menu.addAction(i18n_->translate("panel.project.newDocument", "New..."));
                QObject::connect(create, &QAction::triggered, this,
                                 [this, type]() { emit createDocumentRequested(type); });
            } else
            {
                QAction *import = menu.addAction(i18n_->translate("panel.project.import", "Import..."));
                QObject::connect(import, &QAction::triggered, this, [this, item]()
                {
                    const QString text = item->text(0);
                    if (text.startsWith(i18n_->translate("asset.type.texture", "Textures")))
                        emit importRequested(QStringLiteral("texture"));
                    else if (text.startsWith(i18n_->translate("asset.type.audioFile", "Audio Files")))
                        emit importRequested(QStringLiteral("audio"));
                    else if (text.startsWith(i18n_->translate("asset.type.fontFile", "Font Files")))
                        emit importRequested(QStringLiteral("font"));
                });
            }
        } else if (kind == KindDocument)
        {
            const auto type = static_cast<vstg::data::DocumentType>(item->data(0, kTypeRole).toInt());
            const QString id = item->data(0, kIdRole).toString();
            QAction *edit = menu.addAction(i18n_->translate("panel.project.edit", "Edit"));
            QObject::connect(edit, &QAction::triggered, this,
                             [this, type, id]() { emit documentActivated(type, id); });
            QAction *open = menu.addAction(i18n_->translate("panel.project.open", "Open"));
            QObject::connect(open, &QAction::triggered, this,
                             [this, type, id]() { emit documentActivated(type, id); });
            QAction *rename = menu.addAction(i18n_->translate("panel.project.rename", "Rename..."));
            QObject::connect(rename, &QAction::triggered, this,
                             [this, type, id]() { renameDocument(type, id); });
            menu.addSeparator();
            QAction *copy = menu.addAction(i18n_->translate("panel.project.copyId", "Copy ID"));
            QObject::connect(copy, &QAction::triggered, this, [this, id]()
            {
                QApplication::clipboard()->setText(id);
                emit copyIdRequested(id);
            });
            QAction *duplicate = menu.addAction(i18n_->translate("panel.project.duplicate", "Duplicate"));
            QObject::connect(duplicate, &QAction::triggered, this,
                             [this, type, id]() { emit duplicateDocumentRequested(type, id); });
            QAction *remove = menu.addAction(i18n_->translate("panel.project.delete", "Delete"));
            QObject::connect(remove, &QAction::triggered, this,
                             [this, type, id]() { emit deleteDocumentRequested(type, id); });
        } else
        {
            const QString id = item->data(0, kIdRole).toString();
            QAction *copy = menu.addAction(i18n_->translate("panel.project.copyPath", "Copy path"));
            QObject::connect(copy, &QAction::triggered, this, [id]() { QApplication::clipboard()->setText(id); });
            QAction *import = menu.addAction(i18n_->translate("panel.project.importMore", "Import more..."));
            QObject::connect(import, &QAction::triggered, this, [this, kind]()
            {
                if (kind == KindTexture) emit importRequested(QStringLiteral("texture"));
                else if (kind == KindAudio) emit importRequested(QStringLiteral("audio"));
                else emit importRequested(QStringLiteral("font"));
            });
        }
        menu.exec(tree_->viewport()->mapToGlobal(position));
    }
} // namespace vstg::designer

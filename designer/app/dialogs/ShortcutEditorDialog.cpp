#include "app/dialogs/ShortcutEditorDialog.hpp"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QtGlobal>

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
        constexpr const char *kGeometryModuleId = "shortcutEditor";

        constexpr int kCommandColumn = 0;
        constexpr int kCategoryColumn = 1;
        constexpr int kShortcutColumn = 2;
        constexpr int kDefaultColumn = 3;
        constexpr int kStatusColumn = 4;
    } // namespace

    ShortcutEditorDialog::ShortcutEditorDialog(ShortcutManager &shortcuts, LanguageManager &i18n,
                                               EditorSettings &settings, QWidget *parent)
        : QDialog(parent), shortcuts_(shortcuts), i18n_(i18n), settings_(settings)
    {
        binder_ = std::make_unique<dialogs::TranslationBinder>(i18n_);

        setObjectName(QStringLiteral("shortcutEditorDialog"));
        setModal(true);
        buildUi();
        restoreDialogGeometry(*this, &settings_, QString::fromLatin1(kGeometryModuleId));

        connect(&shortcuts_, &ShortcutManager::shortcutsChanged, this, &ShortcutEditorDialog::refreshRows);
        connect(&i18n_, &LanguageManager::localeChanged, this, [this] { retranslateUi(); });
        connect(this, &QDialog::finished, this, [this]
        {
            saveDialogGeometry(*this, &settings_, QString::fromLatin1(kGeometryModuleId));
        });

        retranslateUi();
    }

    ShortcutEditorDialog::~ShortcutEditorDialog() = default;

    void ShortcutEditorDialog::buildUi()
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 14, 16, 14);
        layout->setSpacing(10);

        auto *searchRow = new QHBoxLayout();
        auto *searchLabel = new QLabel(this);
        binder_->bindLabel(searchLabel, "dialog.shortcuts.search", "Search");
        searchLabel->setBuddy(nullptr);
        searchEdit_ = new QLineEdit(this);
        searchEdit_->setObjectName(QStringLiteral("shortcutSearch"));
        searchEdit_->setClearButtonEnabled(true);
        binder_->bind([this](const QString &text) { searchEdit_->setPlaceholderText(text); },
                      "dialog.shortcuts.searchPlaceholder",
                      "Filter by command, category or id...");
        searchRow->addWidget(searchLabel);
        searchRow->addWidget(searchEdit_, 1);
        layout->addLayout(searchRow);

        feedbackLabel_ = new QLabel(this);
        feedbackLabel_->setObjectName(QStringLiteral("shortcutError"));
        feedbackLabel_->setWordWrap(true);
        feedbackLabel_->hide();
        layout->addWidget(feedbackLabel_);

        table_ = new QTableWidget(this);
        table_->setObjectName(QStringLiteral("shortcutTable"));
        table_->setColumnCount(5);
        table_->setSelectionBehavior(QAbstractItemView::SelectRows);
        table_->setSelectionMode(QAbstractItemView::SingleSelection);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table_->setAlternatingRowColors(true);
        table_->setWordWrap(false);
        table_->verticalHeader()->setVisible(false);
        table_->verticalHeader()->setDefaultSectionSize(30);
        table_->horizontalHeader()->setSectionResizeMode(kCommandColumn, QHeaderView::Stretch);
        table_->horizontalHeader()->setSectionResizeMode(kCategoryColumn, QHeaderView::ResizeToContents);
        table_->horizontalHeader()->setSectionResizeMode(kShortcutColumn, QHeaderView::Fixed);
        table_->setColumnWidth(kShortcutColumn, 230);
        table_->horizontalHeader()->setSectionResizeMode(kDefaultColumn, QHeaderView::ResizeToContents);
        table_->horizontalHeader()->setSectionResizeMode(kStatusColumn, QHeaderView::ResizeToContents);
        layout->addWidget(table_, 1);

        noteLabel_ = new QLabel(this);
        noteLabel_->setWordWrap(true);
        binder_->bindLabel(noteLabel_, "dialog.shortcuts.note",
                           "Shortcuts apply and are saved immediately. Recording a new key replaces "
                           "that command's existing binding.");
        layout->addWidget(noteLabel_);

        auto *buttonRow = new QHBoxLayout();
        resetActionButton_ = new QPushButton(this);
        resetActionButton_->setObjectName(QStringLiteral("shortcutResetAction"));
        binder_->bindButton(resetActionButton_, "dialog.shortcuts.resetAction", "Reset Action");
        resetCategoryButton_ = new QPushButton(this);
        resetCategoryButton_->setObjectName(QStringLiteral("shortcutResetCategory"));
        binder_->bindButton(resetCategoryButton_, "dialog.shortcuts.resetCategory", "Reset Category");
        resetAllButton_ = new QPushButton(this);
        resetAllButton_->setObjectName(QStringLiteral("shortcutResetAll"));
        binder_->bindButton(resetAllButton_, "dialog.shortcuts.restoreDefaults",
                            "Restore Default Shortcuts");
        buttonRow->addWidget(resetActionButton_);
        buttonRow->addWidget(resetCategoryButton_);
        buttonRow->addWidget(resetAllButton_);
        buttonRow->addStretch(1);
        auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
        connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
        buttonRow->addWidget(buttonBox);
        layout->addLayout(buttonRow);

        connect(searchEdit_, &QLineEdit::textChanged, this, [this]
        {
            applyFilter();
            updateButtons();
        });
        connect(table_, &QTableWidget::itemSelectionChanged, this, &ShortcutEditorDialog::updateButtons);
        connect(resetActionButton_, &QPushButton::clicked, this,
                &ShortcutEditorDialog::resetSelectedAction);
        connect(resetCategoryButton_, &QPushButton::clicked, this,
                &ShortcutEditorDialog::resetSelectedCategory);
        connect(resetAllButton_, &QPushButton::clicked, this,
                &ShortcutEditorDialog::resetAllWithConfirmation);

        setMinimumSize(760, 420);
        resize(960, 620);
    }

    void ShortcutEditorDialog::retranslateUi()
    {
        binder_->retranslate();
        setWindowTitle(translatedText(i18n_, "dialog.shortcuts.title", "Keyboard Shortcuts"));
        table_->setHorizontalHeaderLabels(
            {
                translatedText(i18n_, "dialog.shortcuts.column.command", "Command"),
                translatedText(i18n_, "dialog.shortcuts.column.category", "Category"),
                translatedText(i18n_, "dialog.shortcuts.column.shortcut", "Shortcut"),
                translatedText(i18n_, "dialog.shortcuts.column.default", "Default"),
                translatedText(i18n_, "dialog.shortcuts.column.status", "Status")
            });
        reloadTable();
    }

    void ShortcutEditorDialog::reloadTable()
    {
        const QString previousId = selectedId();
        QSignalBlocker blocker(table_);
        table_->clearContents();
        table_->setRowCount(0);
        rowById_.clear();

        const QList<ShortcutSpec> specs = shortcuts_.specs();
        table_->setRowCount(specs.size());
        int row = 0;
        for (const ShortcutSpec &spec: specs)
        {
            rowById_.insert(spec.id, row);

            auto *commandItem = new QTableWidgetItem(i18n_.translate(spec.titleKey, spec.titleFallback));
            commandItem->setData(Qt::UserRole, spec.id);
            commandItem->setToolTip(spec.descriptionKey.isEmpty()
                                        ? QString()
                                        : i18n_.translate(spec.descriptionKey, spec.descriptionFallback));
            commandItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            table_->setItem(row, kCommandColumn, commandItem);

            auto *categoryItem = new QTableWidgetItem(
                dialogs::shortcutCategoryText(i18n_, spec.category));
            categoryItem->setData(Qt::UserRole, spec.category);
            categoryItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            table_->setItem(row, kCategoryColumn, categoryItem);

            auto *shortcutEdit = new QKeySequenceEdit(table_);
            shortcutEdit->setObjectName(QStringLiteral("shortcutEdit:%1").arg(spec.id));
            shortcutEdit->setProperty("actionId", spec.id);
            shortcutEdit->setClearButtonEnabled(true);
            if (!spec.current.isEmpty())
            {
                shortcutEdit->setKeySequence(
                    QKeySequence::fromString(spec.current.first(), QKeySequence::PortableText));
            }
            connect(shortcutEdit, &QKeySequenceEdit::editingFinished, this,
                    [this, shortcutEdit, id = spec.id] { commitShortcut(id, shortcutEdit->keySequence()); });
            table_->setCellWidget(row, kShortcutColumn, shortcutEdit);

            auto *defaultItem = new QTableWidgetItem(nativeShortcutText(spec.defaults));
            defaultItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            table_->setItem(row, kDefaultColumn, defaultItem);

            auto *statusItem = new QTableWidgetItem();
            statusItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            table_->setItem(row, kStatusColumn, statusItem);

            ++row;
        }
        table_->clearSelection();
        refreshRows();
        applyFilter();

        int selectionRow = -1;
        if (!previousId.isEmpty()) { selectionRow = rowById_.value(previousId, -1); }
        if (selectionRow < 0 || table_->isRowHidden(selectionRow))
        {
            for (int candidate = 0; candidate < table_->rowCount(); ++candidate)
            {
                if (!table_->isRowHidden(candidate))
                {
                    selectionRow = candidate;
                    break;
                }
            }
        }
        if (selectionRow >= 0) { table_->selectRow(selectionRow); }
        updateButtons();
    }

    void ShortcutEditorDialog::refreshRows()
    {
        const QList<ShortcutConflict> conflicts = shortcuts_.conflicts();
        QHash<QString, QString> conflictSequenceById;
        for (const ShortcutConflict &conflict: conflicts)
        {
            conflictSequenceById.insert(conflict.firstId, conflict.sequence);
            conflictSequenceById.insert(conflict.secondId, conflict.sequence);
        }

        const QColor conflictBackground = dialogs::dialogConflictBackground(*table_);
        const QColor errorColor = dialogs::dialogErrorColor(*table_);
        const QString primaryHint = translatedText(
            i18n_, "dialog.shortcuts.primaryHint",
            "Record a key combination to replace this command's current binding.");

        const QList<ShortcutSpec> specs = shortcuts_.specs();
        for (const ShortcutSpec &spec: specs)
        {
            const int row = rowById_.value(spec.id, -1);
            if (row < 0) { continue; }
            QTableWidgetItem *commandItem = table_->item(row, kCommandColumn);
            if (commandItem != nullptr) { commandItem->setText(i18n_.translate(spec.titleKey, spec.titleFallback)); }
            QTableWidgetItem *categoryItem = table_->item(row, kCategoryColumn);
            if (categoryItem != nullptr) { categoryItem->setText(dialogs::shortcutCategoryText(i18n_, spec.category)); }
            QTableWidgetItem *defaultItem = table_->item(row, kDefaultColumn);
            if (defaultItem != nullptr)
            {
                const QString defaults = nativeShortcutText(spec.defaults);
                defaultItem->setText(defaults.isEmpty() ? QStringLiteral("-") : defaults);
            }

            const bool conflicting = conflictSequenceById.contains(spec.id);
            const bool custom = spec.current != spec.defaults;
            QString statusText;
            if (conflicting)
            {
                statusText = translatedText(i18n_, "dialog.shortcuts.status.conflict", "Conflict");
            } else if (spec.current.isEmpty())
            {
                statusText = translatedText(i18n_, "dialog.shortcuts.status.unbound", "Unbound");
            } else if (custom) { statusText = translatedText(i18n_, "dialog.shortcuts.status.custom", "Custom"); } else
            {
                statusText = translatedText(i18n_, "dialog.shortcuts.status.default", "Default");
            }
            QTableWidgetItem *statusItem = table_->item(row, kStatusColumn);
            if (statusItem != nullptr)
            {
                statusItem->setText(statusText);
                statusItem->setToolTip(conflicting
                                           ? translatedText(i18n_, "dialog.shortcuts.conflictTooltip",
                                                            "This shortcut is assigned to more than one "
                                                            "command.")
                                           : QString());
            }

            for (int column = 0; column < table_->columnCount(); ++column)
            {
                QTableWidgetItem *item = table_->item(row, column);
                if (item == nullptr) { continue; }
                item->setBackground(conflicting ? QBrush(conflictBackground) : QBrush());
                item->setForeground(conflicting ? QBrush(errorColor) : QBrush());
            }

            if (auto *shortcutEdit = qobject_cast<QKeySequenceEdit *>(
                table_->cellWidget(row, kShortcutColumn)))
            {
                const QSignalBlocker blocker(shortcutEdit);
                shortcutEdit->setKeySequence(
                    spec.current.isEmpty()
                        ? QKeySequence()
                        : QKeySequence::fromString(spec.current.first(), QKeySequence::PortableText));
                shortcutEdit->setToolTip(conflicting
                                             ? translatedText(i18n_, "dialog.shortcuts.conflictTooltip",
                                                              "This shortcut is assigned to more than "
                                                              "one command.")
                                             : primaryHint);
                shortcutEdit->setStyleSheet(
                    conflicting
                        ? QStringLiteral("QKeySequenceEdit { border: 1px solid %1; }")
                        .arg(errorColor.name())
                        : QString());
            }
        }
        updateFeedback();
    }

    void ShortcutEditorDialog::applyFilter()
    {
        if (table_ == nullptr) { return; }
        const QString needle = searchEdit_ == nullptr ? QString() : searchEdit_->text().trimmed();
        for (int row = 0; row < table_->rowCount(); ++row)
        {
            if (needle.isEmpty())
            {
                table_->setRowHidden(row, false);
                continue;
            }
            QString haystack;
            for (int column = 0; column < table_->columnCount(); ++column)
            {
                QTableWidgetItem *item = table_->item(row, column);
                if (item != nullptr)
                {
                    haystack += item->text();
                    haystack += QLatin1Char(' ');
                }
            }
            if (QTableWidgetItem *commandItem = table_->item(row, kCommandColumn))
            {
                haystack += commandItem->data(Qt::UserRole).toString();
                haystack += QLatin1Char(' ');
            }
            if (auto *shortcutEdit = qobject_cast<QKeySequenceEdit *>(
                table_->cellWidget(row, kShortcutColumn)))
            {
                haystack += shortcutEdit->keySequence().toString(QKeySequence::NativeText);
                haystack += QLatin1Char(' ');
                haystack += shortcutEdit->keySequence().toString(QKeySequence::PortableText);
            }
            table_->setRowHidden(row, !haystack.contains(needle, Qt::CaseInsensitive));
        }
        if (QTableWidgetItem *current = table_->currentItem())
        {
            if (table_->isRowHidden(current->row()))
            {
                for (int candidate = 0; candidate < table_->rowCount(); ++candidate)
                {
                    if (!table_->isRowHidden(candidate))
                    {
                        table_->selectRow(candidate);
                        break;
                    }
                }
            }
        }
        updateButtons();
    }

    void ShortcutEditorDialog::updateButtons()
    {
        const QString id = selectedId();
        const bool hasSelection = !id.isEmpty();
        if (resetActionButton_ != nullptr) { resetActionButton_->setEnabled(hasSelection); }
        if (resetCategoryButton_ != nullptr) { resetCategoryButton_->setEnabled(hasSelection); }
        if (resetAllButton_ != nullptr) { resetAllButton_->setEnabled(shortcuts_.categories().size() > 0); }
    }

    void ShortcutEditorDialog::updateFeedback()
    {
        if (feedbackLabel_ == nullptr) { return; }
        if (!lastError_.isEmpty())
        {
            feedbackLabel_->setStyleSheet(
                QStringLiteral("color: %1;").arg(dialogs::dialogErrorColor(*this).name()));
            feedbackLabel_->setText(lastError_);
            feedbackLabel_->show();
            return;
        }
        if (!infoMessage_.isEmpty())
        {
            feedbackLabel_->setStyleSheet(
                QStringLiteral("color: %1;").arg(dialogs::dialogSuccessColor(*this).name()));
            feedbackLabel_->setText(infoMessage_);
            feedbackLabel_->show();
            return;
        }
        const QList<ShortcutConflict> conflicts = shortcuts_.conflicts();
        if (!conflicts.isEmpty())
        {
            feedbackLabel_->setStyleSheet(
                QStringLiteral("color: %1;").arg(dialogs::dialogWarningColor(*this).name()));
            feedbackLabel_->setText(
                translatedText(i18n_, "dialog.shortcuts.conflictsPresent",
                               "%1 shortcut conflict(s) exist. Reassign one of the highlighted "
                               "actions.")
                .arg(conflicts.size()));
            feedbackLabel_->show();
            return;
        }
        feedbackLabel_->hide();
    }

    void ShortcutEditorDialog::commitShortcut(const QString &id, const QKeySequence &sequence)
    {
        if (sequence == shortcuts_.primary(id))
        {
            clearError();
            refreshRows();
            return;
        }
        const QString portable = dialogs::portableShortcutText(sequence).trimmed();
        if (portable.isEmpty())
        {
            shortcuts_.clearShortcuts(id);
            clearError();
            refreshRows();
            emit shortcutsEdited();
            return;
        }

        // Pre-check locally so the refusal message is fully translated; the manager
        // performs the authoritative check below and persists the override.
        const QList<ShortcutSpec> specs = shortcuts_.specs();
        for (const ShortcutSpec &other: specs)
        {
            if (other.id == id || !other.current.contains(portable)) { continue; }
            showError(translatedText(i18n_, "dialog.shortcuts.conflictWith",
                                     "\"%1\" is already assigned to %2.")
                .arg(dialogs::nativeShortcutText(QStringList{portable}),
                     i18n_.translate(other.titleKey, other.titleFallback)));
            refreshRows();
            return;
        }

        QString managerError;
        if (!shortcuts_.setShortcuts(id, QStringList{portable}, &managerError))
        {
            showError(translatedText(i18n_, "dialog.shortcuts.assignFailed",
                                     "Shortcut not applied: %1")
                .arg(managerError));
            refreshRows();
            return;
        }
        clearError();
        showInfo(translatedText(i18n_, "dialog.shortcuts.applied", "Shortcut applied."));
        refreshRows();
        emit shortcutsEdited();
    }

    void ShortcutEditorDialog::resetSelectedAction()
    {
        const QString id = selectedId();
        if (id.isEmpty()) { return; }
        shortcuts_.resetAction(id);
        clearError();
        showInfo(translatedText(i18n_, "dialog.shortcuts.actionReset",
                                "Action reset to its default shortcut."));
        refreshRows();
        emit shortcutsEdited();
    }

    void ShortcutEditorDialog::resetSelectedCategory()
    {
        const QString id = selectedId();
        if (id.isEmpty()) { return; }
        QString category;
        const QList<ShortcutSpec> specs = shortcuts_.specs();
        for (const ShortcutSpec &spec: specs)
        {
            if (spec.id == id)
            {
                category = spec.category;
                break;
            }
        }
        if (category.isEmpty()) { return; }
        shortcuts_.resetCategory(category);
        clearError();
        showInfo(translatedText(i18n_, "dialog.shortcuts.categoryReset",
                                "Category reset to its default shortcuts."));
        refreshRows();
        emit shortcutsEdited();
    }

    void ShortcutEditorDialog::resetAllWithConfirmation()
    {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, translatedText(i18n_, "dialog.shortcuts.resetAllTitle", "Restore Default Shortcuts?"),
            translatedText(i18n_, "dialog.shortcuts.resetAllQuestion",
                           "All custom shortcuts will be replaced by the built-in defaults. Continue?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) { return; }
        shortcuts_.resetAll();
        clearError();
        showInfo(translatedText(i18n_, "dialog.shortcuts.restored", "Default shortcuts restored."));
        refreshRows();
        emit shortcutsEdited();
    }

    void ShortcutEditorDialog::showError(const QString &message)
    {
        lastError_ = message;
        infoMessage_.clear();
        updateFeedback();
    }

    void ShortcutEditorDialog::showInfo(const QString &message)
    {
        infoMessage_ = message;
        lastError_.clear();
        updateFeedback();
    }

    void ShortcutEditorDialog::clearError()
    {
        lastError_.clear();
        infoMessage_.clear();
        updateFeedback();
    }

    QString ShortcutEditorDialog::selectedId() const
    {
        if (table_ == nullptr) { return {}; }
        const int row = table_->currentRow();
        if (row < 0) { return {}; }
        const QTableWidgetItem *item = table_->item(row, kCommandColumn);
        if (item == nullptr) { return {}; }
        return item->data(Qt::UserRole).toString();
    }
} // namespace vstg::designer

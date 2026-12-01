#include "app/panels/ValidationPanel.hpp"

#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"

namespace vstg::designer
{
    ValidationPanel::ValidationPanel(LanguageManager *i18n, QWidget *parent)
        : QWidget(parent), i18n_(i18n)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(4, 4, 4, 4);
        layout->setSpacing(4);

        auto *toolbar = new QHBoxLayout();
        toolbar->setContentsMargins(0, 0, 0, 0);
        auto *validateButton = new QPushButton(i18n_->translate("panel.validation.run", "Validate now"), this);
        toolbar->addWidget(validateButton);
        summary_ = new QLabel(i18n_->translate("panel.validation.idle", "No validation run yet."), this);
        toolbar->addWidget(summary_, 1);
        layout->addLayout(toolbar);

        table_ = new QTableWidget(0, 3, this);
        table_->setHorizontalHeaderLabels({
            i18n_->translate("panel.validation.severity", "Severity"),
            i18n_->translate("panel.validation.file", "File"),
            i18n_->translate("panel.validation.message", "Message")
        });
        table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table_->setSelectionBehavior(QAbstractItemView::SelectRows);
        table_->verticalHeader()->setVisible(false);
        layout->addWidget(table_, 1);

        QObject::connect(validateButton, &QPushButton::clicked, this,
                         [this]() { emit validateRequested(); });
    }

    void ValidationPanel::setProject(Project *project) { project_ = project; }

    void ValidationPanel::showResult(const ValidationResult &result)
    {
        table_->setRowCount(0);
        for (const ValidationIssue &issue: result.issues)
        {
            const int row = table_->rowCount();
            table_->insertRow(row);
            const char *severity = issue.severity == 2
                                       ? "error"
                                       : issue.severity == 1
                                             ? "warning"
                                             : "info";
            auto *severityItem = new QTableWidgetItem(QString::fromLatin1(severity));
            severityItem->setData(Qt::UserRole, issue.severity);
            if (issue.severity == 2) { severityItem->setForeground(QColor(0xff, 0x6b, 0x6b)); } else if (
                issue.severity == 1) { severityItem->setForeground(QColor(0xff, 0xc2, 0x4d)); }
            table_->setItem(row, 0, severityItem);
            table_->setItem(row, 1, new QTableWidgetItem(issue.file));
            table_->setItem(row, 2, new QTableWidgetItem(issue.message));
        }
        if (result.valid)
        {
            summary_->setText(i18n_->translate("panel.validation.ok", "Valid · %1 files · %2 warnings")
                .arg(result.filesChecked)
                .arg(result.warningCount));
            summary_->setStyleSheet(QStringLiteral("color: #54d68a;"));
        } else
        {
            summary_->setText(i18n_->translate("panel.validation.errors", "Invalid · %1 errors · %2 warnings")
                .arg(result.errorCount)
                .arg(result.warningCount));
            summary_->setStyleSheet(QStringLiteral("color: #ff6b6b;"));
        }
    }

    void ValidationPanel::clear()
    {
        if (table_ != nullptr) table_->setRowCount(0);
        if (summary_ != nullptr) summary_->setText(i18n_->translate("panel.validation.idle", "No validation run yet."));
    }

    void ValidationPanel::retranslate()
    {
        if (table_ == nullptr) return;
        table_->setHorizontalHeaderLabels({
            i18n_->translate("panel.validation.severity", "Severity"),
            i18n_->translate("panel.validation.file", "File"),
            i18n_->translate("panel.validation.message", "Message")
        });
    }
} // namespace vstg::designer

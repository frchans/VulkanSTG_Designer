#include "framework/widgets/PathActions.hpp"

#include <QCoreApplication>
#include <QCursor>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QUrl>

#include <algorithm>

#include "framework/i18n/LanguageManager.hpp"

namespace vstg::designer
{
    namespace
    {
        QString displayPath(const QString &path)
        {
            if (path.isEmpty()) { return {}; }
            return QDir::toNativeSeparators(QDir::cleanPath(path));
        }
    } // namespace

    void openInFileManager(const QString &path)
    {
        if (path.isEmpty()) { return; }
        const QFileInfo info(path);
        if (!info.exists()) { return; }
        const QString target = info.isFile() ? info.absolutePath() : info.absoluteFilePath();
        if (target.isEmpty()) { return; }
        QDesktopServices::openUrl(QUrl::fromLocalFile(QDir::cleanPath(target)));
    }

    OpenFolderButton::OpenFolderButton(QWidget *parent, LanguageManager *i18n)
        : QToolButton(parent), i18n_(i18n)
    {
        setObjectName(QStringLiteral("pathOpenButton"));
        setAutoRaise(true);
        setCursor(Qt::PointingHandCursor);
        setIconSize(QSize(16, 16));
        setToolButtonStyle(Qt::ToolButtonIconOnly);
        const QIcon folderIcon(QStringLiteral(":/icons/folder.svg"));
        if (!folderIcon.isNull()) { setIcon(folderIcon); } else { setText(QStringLiteral("\u25B8")); }
        connect(this, &QToolButton::clicked, this, [this] { openInFileManager(path_); });
        if (i18n_ != nullptr) { connect(i18n_, &LanguageManager::localeChanged, this, &OpenFolderButton::retranslate); }
        updateState();
        retranslate();
    }

    void OpenFolderButton::setPath(const QString &path)
    {
        path_ = path;
        updateState();
    }

    void OpenFolderButton::setLanguageManager(LanguageManager *i18n)
    {
        if (i18n_ == i18n) { return; }
        if (i18n_ != nullptr)
        {
            disconnect(i18n_, &LanguageManager::localeChanged, this, &OpenFolderButton::retranslate);
        }
        i18n_ = i18n;
        if (i18n_ != nullptr) { connect(i18n_, &LanguageManager::localeChanged, this, &OpenFolderButton::retranslate); }
        retranslate();
    }

    void OpenFolderButton::retranslate()
    {
        const QString label = i18n_ == nullptr
                                  ? QStringLiteral("Open folder")
                                  : i18n_->translate("Open folder", "Open folder");
        setToolTip(path_.isEmpty() ? label : QStringLiteral("%1\n%2").arg(label, displayPath(path_)));
        setAccessibleName(label);
    }

    void OpenFolderButton::updateState()
    {
        const bool usable = !path_.isEmpty() && QFileInfo::exists(path_);
        setEnabled(usable);
        retranslate();
    }

    PathLabel::PathLabel(QWidget *parent, LanguageManager *i18n)
        : QWidget(parent), i18n_(i18n)
    {
        setObjectName(QStringLiteral("pathLabelRow"));
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);

        label_ = new QLabel(this);
        label_->setObjectName(QStringLiteral("pathLabel"));
        label_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        label_->setCursor(Qt::PointingHandCursor);
        label_->installEventFilter(this);
        layout->addWidget(label_, 1);

        openButton_ = new OpenFolderButton(this, i18n_);
        layout->addWidget(openButton_);

        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        if (i18n_ != nullptr) { connect(i18n_, &LanguageManager::localeChanged, this, &PathLabel::retranslate); }
        updateLabel();
    }

    void PathLabel::setPath(const QString &path)
    {
        path_ = path;
        openButton_->setPath(path_);
        updateLabel();
    }

    void PathLabel::setEmptyText(const QString &text)
    {
        emptyText_ = text;
        updateLabel();
    }

    void PathLabel::setLanguageManager(LanguageManager *i18n)
    {
        if (i18n_ == i18n) { return; }
        if (i18n_ != nullptr) { disconnect(i18n_, &LanguageManager::localeChanged, this, &PathLabel::retranslate); }
        i18n_ = i18n;
        if (i18n_ != nullptr) { connect(i18n_, &LanguageManager::localeChanged, this, &PathLabel::retranslate); }
        openButton_->setLanguageManager(i18n_);
        retranslate();
    }

    void PathLabel::retranslate()
    {
        if (emptyText_.isEmpty() && path_.isEmpty())
        {
            emptyText_ = i18n_ == nullptr
                             ? QStringLiteral("No project open")
                             : i18n_->translate("No project open", "No project open");
        }
        openButton_->retranslate();
        updateLabel();
    }

    bool PathLabel::eventFilter(QObject *watched, QEvent *event)
    {
        if (watched == label_ && event->type() == QEvent::MouseButtonRelease)
        {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton && !path_.isEmpty())
            {
                openInFileManager(path_);
                return true;
            }
        }
        return QWidget::eventFilter(watched, event);
    }

    void PathLabel::resizeEvent(QResizeEvent *event)
    {
        QWidget::resizeEvent(event);
        updateLabel();
    }

    void PathLabel::updateLabel()
    {
        if (label_ == nullptr) { return; }
        if (path_.isEmpty())
        {
            const QString empty =
                    emptyText_.isEmpty()
                        ? (i18n_ == nullptr
                               ? QStringLiteral("No project open")
                               : i18n_->translate("No project open", "No project open"))
                        : emptyText_;
            label_->setText(empty);
            label_->setToolTip(QString());
            label_->setCursor(Qt::ArrowCursor);
            openButton_->setPath(QString());
            return;
        }
        const QString native = displayPath(path_);
        const int available = std::max(40, label_->width() - 4);
        label_->setText(label_->fontMetrics().elidedText(native, Qt::ElideMiddle, available));
        const QString openHint =
                i18n_ == nullptr
                    ? QStringLiteral("Open in the system file manager")
                    : i18n_->translate("Open in the system file manager", "Open in the system file manager");
        label_->setToolTip(QStringLiteral("%1\n%2").arg(native, openHint));
        label_->setCursor(Qt::PointingHandCursor);
        openButton_->setPath(path_);
    }

    QWidget *createPathRow(const QString &path, QWidget *parent, LanguageManager *i18n)
    {
        auto *row = new PathLabel(parent, i18n);
        row->setPath(path);
        return row;
    }
} // namespace vstg::designer

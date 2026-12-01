#include "app/dialogs/AboutDialog.hpp"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QTextBrowser>
#include <QTextDocument>
#include <QUrl>
#include <QVBoxLayout>

#include <memory>

#include "app/dialogs/AboutContent.hpp"
#include "app/dialogs/DialogSupport.hpp"
#include "framework/i18n/LanguageManager.hpp"

namespace vstg::designer
{
    namespace
    {
        using namespace dialogs;

        constexpr const char *kGeometryModuleId = "about";
    } // namespace

    AboutDialog::AboutDialog(CanvasManager *canvas, QWidget *parent, LanguageManager *i18n,
                             EditorSettings *settings)
        : QDialog(parent),
          canvas_(canvas),
          i18n_(i18n),
          settings_(settings)
    {
        if (i18n_ == nullptr)
        {
            ownedI18n_ = std::make_unique<LanguageManager>();
            i18n_ = ownedI18n_.get();
        }

        setObjectName(QStringLiteral("aboutDialog"));
        setModal(true);
        buildUi();
        restoreDialogGeometry(*this, settings_, QString::fromLatin1(kGeometryModuleId));

        connect(this, &QDialog::finished, this, [this]
        {
            saveDialogGeometry(*this, settings_, QString::fromLatin1(kGeometryModuleId));
        });
        connect(i18n_, &LanguageManager::localeChanged, this, [this] { retranslateUi(); });
        retranslateUi();
    }

    AboutDialog::~AboutDialog() = default;

    void AboutDialog::buildUi()
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(20, 18, 20, 16);
        layout->setSpacing(10);

        titleLabel_ = new QLabel(this);
        QFont titleFont = titleLabel_->font();
        titleFont.setPointSizeF(titleFont.pointSizeF() * 1.6);
        titleFont.setBold(true);
        titleLabel_->setFont(titleFont);
        layout->addWidget(titleLabel_);

        subtitleLabel_ = new QLabel(this);
        subtitleLabel_->setWordWrap(true);
        subtitleLabel_->setTextFormat(Qt::PlainText);
        layout->addWidget(subtitleLabel_);

        // The page body: rendered from docs/ABOUT.md when present, otherwise from the
        // built-in text. Images resolve relative to the docs folder.
        browser_ = new QTextBrowser(this);
        browser_->setObjectName(QStringLiteral("aboutBrowser"));
        browser_->setOpenLinks(false);
        browser_->setOpenExternalLinks(false);
        browser_->setReadOnly(true);
        browser_->setFrameShape(QFrame::NoFrame);
        layout->addWidget(browser_, 1);

        auto *buttonRow = new QHBoxLayout();
        buttonRow->addStretch(1);
        auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok, this);
        connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
        buttonRow->addWidget(buttonBox);
        layout->addLayout(buttonRow);

        connect(browser_, &QTextBrowser::anchorClicked, this, [this](const QUrl &url)
        {
            if (url.hasFragment() && url.path().isEmpty() && url.scheme().isEmpty())
            {
                browser_->scrollToAnchor(url.fragment());
                return;
            }
            if (url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https"))
            {
                QDesktopServices::openUrl(url);
                return;
            }
            const QUrl resolved = browser_->document()->baseUrl().resolved(url);
            if (resolved.isLocalFile() && QFileInfo::exists(resolved.toLocalFile()))
            {
                QDesktopServices::openUrl(resolved);
            }
        });

        setMinimumWidth(560);
        resize(680, 620);
    }

    void AboutDialog::retranslateUi()
    {
        setWindowTitle(translatedText(*i18n_, "dialog.about.title", "About VulkanSTG Designer"));
        titleLabel_->setText(aboutTitle(*i18n_));
        subtitleLabel_->setText(aboutSubtitle(*i18n_));
        refreshValues();
    }

    void AboutDialog::refreshValues()
    {
        const dialogs::AboutPage page = dialogs::buildAboutPage(*i18n_, canvas_);
        browser_->setSearchPaths(page.searchPaths);
        browser_->setHtml(page.html);
        browser_->document()->setBaseUrl(page.baseUrl);
    }
} // namespace vstg::designer

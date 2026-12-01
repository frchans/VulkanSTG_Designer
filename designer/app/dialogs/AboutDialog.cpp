#include "app/dialogs/AboutDialog.hpp"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QLabel>
#include <QSysInfo>
#include <QVBoxLayout>
#include <QtGlobal>

#include "app/dialogs/DialogSupport.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/settings/EditorSettings.hpp"

namespace vstg::designer
{
    namespace
    {
        // Dialog helpers live in vstg::designer::dialogs (DialogSupport.hpp).
        using namespace dialogs;
    } // namespace

    namespace
    {
        constexpr const char *kGeometryModuleId = "about";

        QString nonEmptyVersion(const char *compileTimeVersion, const LanguageManager &i18n)
        {
            if (compileTimeVersion == nullptr)
            {
                return translatedText(i18n, "dialog.about.developmentBuild", "development build");
            }
            const QString value = QString::fromUtf8(compileTimeVersion).trimmed();
            if (value.isEmpty()) { return translatedText(i18n, "dialog.about.developmentBuild", "development build"); }
            return value;
        }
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
        binder_ = std::make_unique<dialogs::TranslationBinder>(*i18n_);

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
        layout->setSpacing(12);

        titleLabel_ = new QLabel(this);
        QFont titleFont = titleLabel_->font();
        titleFont.setPointSizeF(titleFont.pointSizeF() * 1.6);
        titleFont.setBold(true);
        titleLabel_->setFont(titleFont);
        layout->addWidget(titleLabel_);

        subtitleLabel_ = new QLabel(this);
        subtitleLabel_->setWordWrap(true);
        layout->addWidget(subtitleLabel_);

        auto *separator = new QFrame(this);
        separator->setFrameShape(QFrame::HLine);
        separator->setFrameShadow(QFrame::Sunken);
        layout->addWidget(separator);

        auto *infoForm = new QFormLayout();
        infoForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        infoForm->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        infoForm->setHorizontalSpacing(18);
        infoForm->setVerticalSpacing(6);

        auto *designerVersionLabel = new QLabel(this);
        binder_->bindLabel(designerVersionLabel, "dialog.about.designerVersion", "Designer version");
        designerVersionValue_ = new QLabel(this);
        designerVersionValue_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        infoForm->addRow(designerVersionLabel, designerVersionValue_);

        auto *engineVersionLabel = new QLabel(this);
        binder_->bindLabel(engineVersionLabel, "dialog.about.engineVersion", "Engine version");
        engineVersionValue_ = new QLabel(this);
        engineVersionValue_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        infoForm->addRow(engineVersionLabel, engineVersionValue_);

        auto *toolchainVersionLabel = new QLabel(this);
        binder_->bindLabel(toolchainVersionLabel, "dialog.about.toolchainVersion", "Toolchain version");
        toolchainVersionValue_ = new QLabel(this);
        toolchainVersionValue_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        infoForm->addRow(toolchainVersionLabel, toolchainVersionValue_);

        auto *qtVersionLabel = new QLabel(this);
        binder_->bindLabel(qtVersionLabel, "dialog.about.qtVersion", "Qt version");
        qtVersionValue_ = new QLabel(this);
        qtVersionValue_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        infoForm->addRow(qtVersionLabel, qtVersionValue_);

        auto *platformLabel = new QLabel(this);
        binder_->bindLabel(platformLabel, "dialog.about.platform", "Platform");
        platformValue_ = new QLabel(this);
        platformValue_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        platformValue_->setWordWrap(true);
        infoForm->addRow(platformLabel, platformValue_);

        auto *vulkanLabel = new QLabel(this);
        binder_->bindLabel(vulkanLabel, "dialog.about.vulkanCanvas", "Vulkan canvas");
        vulkanValue_ = new QLabel(this);
        vulkanValue_->setWordWrap(true);
        infoForm->addRow(vulkanLabel, vulkanValue_);

        auto *rendererLabel = new QLabel(this);
        binder_->bindLabel(rendererLabel, "dialog.about.rendererDevice", "Renderer device");
        rendererValue_ = new QLabel(this);
        rendererValue_->setWordWrap(true);
        infoForm->addRow(rendererLabel, rendererValue_);

        layout->addLayout(infoForm);

        licenseLabel_ = new QLabel(this);
        licenseLabel_->setWordWrap(true);
        licenseLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(licenseLabel_);

        auto *creditsBox = new QGroupBox(this);
        binder_->bindGroupBox(creditsBox, "dialog.about.creditsTitle", "Credits");
        auto *creditsLayout = new QVBoxLayout(creditsBox);
        creditsLayout->setContentsMargins(12, 8, 12, 10);
        creditsLabel_ = new QLabel(creditsBox);
        creditsLabel_->setWordWrap(true);
        creditsLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        creditsLayout->addWidget(creditsLabel_);
        layout->addWidget(creditsBox);

        layout->addStretch(1);

        auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok, this);
        connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
        layout->addWidget(buttonBox);

        setMinimumWidth(480);
        resize(520, sizeHint().height());
    }

    void AboutDialog::retranslateUi()
    {
        binder_->retranslate();
        setWindowTitle(translatedText(*i18n_, "dialog.about.title", "About VulkanSTG Designer"));
        refreshValues();
    }

    void AboutDialog::refreshValues()
    {
        designerVersionValue_->setText(designerVersionText());
        engineVersionValue_->setText(engineVersionText());
        toolchainVersionValue_->setText(toolchainVersionText());
        qtVersionValue_->setText(qtVersionText());
        platformValue_->setText(platformText());
        vulkanValue_->setText(vulkanStatusText());
        rendererValue_->setText(rendererDeviceText());
        licenseLabel_->setText(
            translatedText(*i18n_, "dialog.about.license",
                           "Released under the MIT License. See the LICENSE file for the full text."));
        creditsLabel_->setText(translatedText(
            *i18n_, "dialog.about.credits",
            "VulkanSTG Designer, the VulkanSTG engine and the embedded build toolchain are created "
            "by the VulkanSTG project.\n"
            "Built with Qt 6, Vulkan (MoltenVK on macOS), stb_truetype, nlohmann/json and miniaudio.\n"
            "Thanks to everyone who reported bugs and contributed content."));
    }

    QString AboutDialog::designerVersionText() const
    {
#if defined(VSTG_DESIGNER_VERSION)
        return nonEmptyVersion(VSTG_DESIGNER_VERSION, *i18n_);
#else
        return nonEmptyVersion(nullptr, *i18n_);
#endif
    }

    QString AboutDialog::engineVersionText() const
    {
#if defined(VSTG_ENGINE_VERSION_STRING)
        return nonEmptyVersion(VSTG_ENGINE_VERSION_STRING, *i18n_);
#else
        return nonEmptyVersion(nullptr, *i18n_);
#endif
    }

    QString AboutDialog::toolchainVersionText() const
    {
#if defined(VSTG_TOOLCHAIN_VERSION)
        return nonEmptyVersion(VSTG_TOOLCHAIN_VERSION, *i18n_);
#else
        // The Designer target does not define a toolchain version yet; the
        // toolchain is compiled into the binary from VSTG_TOOLCHAIN_SOURCE_DIR.
        return translatedText(*i18n_, "dialog.about.toolchainEmbedded", "embedded");
#endif
    }

    QString AboutDialog::qtVersionText() const
    {
        return QStringLiteral("%1 (built with %2)")
                .arg(QString::fromLatin1(qVersion()), QStringLiteral(QT_VERSION_STR));
    }

    QString AboutDialog::platformText() const
    {
        return QStringLiteral("%1 (%2)")
                .arg(QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture());
    }

    QString AboutDialog::vulkanStatusText() const
    {
        if (canvas_ == nullptr)
        {
            return translatedText(*i18n_, "dialog.about.canvasNotCreated", "n/a (canvas not created)");
        }
        if (canvas_->vulkanAvailable()) { return translatedText(*i18n_, "dialog.about.vulkanAvailable", "Available"); }
        const QString error = canvas_->errorString().trimmed();
        const QString unavailable =
                translatedText(*i18n_, "dialog.about.vulkanUnavailable", "Unavailable");
        return error.isEmpty() ? unavailable : QStringLiteral("%1 — %2").arg(unavailable, error);
    }

    QString AboutDialog::rendererDeviceText() const
    {
        // CanvasManager has no renderer/device query API yet, so report "n/a"
        // instead of guessing. This can be upgraded once the framework exposes it.
        return translatedText(*i18n_, "dialog.about.notAvailable", "n/a");
    }
} // namespace vstg::designer

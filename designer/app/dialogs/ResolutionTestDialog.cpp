#include "app/dialogs/ResolutionTestDialog.hpp"

#include <QAbstractItemView>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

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
        constexpr const char *kGeometryModuleId = "resolutionTest";

        struct ResolutionPreset
        {
            const char *labelKey;
            const char *fallbackLabel;
            int width;
            int height;
        };

        constexpr ResolutionPreset kResolutionPresets[] = {
            {"dialog.resolution.preset.classic", "4:3 Classic", 960, 720},
            {"dialog.resolution.preset.hd", "HD (16:9)", 1280, 720},
            {"dialog.resolution.preset.fullHd", "Full HD (16:9)", 1920, 1080},
            {"dialog.resolution.preset.vga", "VGA (4:3)", 800, 600},
            {"dialog.resolution.preset.xga", "XGA (4:3)", 1024, 768},
        };

        constexpr int kPresetCount = static_cast<int>(sizeof(kResolutionPresets) /
                                                      sizeof(kResolutionPresets[0]));
        constexpr int kCustomRow = kPresetCount;
        constexpr int kPresetColumn = 0;
        constexpr int kSizeColumn = 1;

        QString sizeText(int width, int height) { return QStringLiteral("%1 \u00d7 %2").arg(width).arg(height); }

        QString scalingToString(vstg::gfx::ContentScaling scaling)
        {
            switch (scaling)
            {
                case vstg::gfx::ContentScaling::Stretch:
                    return QStringLiteral("stretch");
                case vstg::gfx::ContentScaling::IntegerScale:
                    return QStringLiteral("integer");
                case vstg::gfx::ContentScaling::Letterbox:
                    break;
            }
            return QStringLiteral("letterbox");
        }

        vstg::gfx::ContentScaling scalingFromString(const QString &value)
        {
            if (value == QStringLiteral("stretch")) { return vstg::gfx::ContentScaling::Stretch; }
            if (value == QStringLiteral("integer")) { return vstg::gfx::ContentScaling::IntegerScale; }
            return vstg::gfx::ContentScaling::Letterbox;
        }

        QString defaultScreenshotDirectory()
        {
            QString directory = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
            if (directory.isEmpty()) { directory = QStandardPaths::writableLocation(QStandardPaths::HomeLocation); }
            return directory;
        }
    } // namespace

    ResolutionTestDialog::ResolutionTestDialog(CanvasManager &canvas, LanguageManager &i18n,
                                               QWidget *parent, EditorSettings *settings)
        : QDialog(parent), canvas_(canvas), i18n_(i18n), settings_(settings)
    {
        binder_ = std::make_unique<dialogs::TranslationBinder>(i18n_);

        setObjectName(QStringLiteral("resolutionTestDialog"));
        setModal(true);
        buildUi();
        restoreDialogGeometry(*this, settings_, QString::fromLatin1(kGeometryModuleId));
        loadFromSettings();
        retranslateUi();
        updateAvailability();
        updateDpiInfo();

        connect(&i18n_, &LanguageManager::localeChanged, this, [this] { retranslateUi(); });
        connect(this, &QDialog::finished, this, [this]
        {
            saveDialogGeometry(*this, settings_, QString::fromLatin1(kGeometryModuleId));
        });
    }

    ResolutionTestDialog::~ResolutionTestDialog() = default;

    void ResolutionTestDialog::buildUi()
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 14, 16, 14);
        layout->setSpacing(10);

        auto *presetsGroup = new QGroupBox(this);
        binder_->bindGroupBox(presetsGroup, "dialog.resolution.presetsGroup", "Resolution presets");
        auto *presetsLayout = new QVBoxLayout(presetsGroup);
        presetsTable_ = new QTableWidget(kPresetCount + 1, 2, presetsGroup);
        presetsTable_->setObjectName(QStringLiteral("resolutionPresets"));
        presetsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
        presetsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
        presetsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        presetsTable_->setAlternatingRowColors(true);
        presetsTable_->verticalHeader()->setVisible(false);
        presetsTable_->verticalHeader()->setDefaultSectionSize(26);
        presetsTable_->horizontalHeader()->setSectionResizeMode(kPresetColumn, QHeaderView::Stretch);
        presetsTable_->horizontalHeader()->setSectionResizeMode(kSizeColumn,
                                                                QHeaderView::ResizeToContents);
        presetsTable_->setMinimumHeight(200);
        presetsLayout->addWidget(presetsTable_);

        auto *customRow = new QHBoxLayout();
        auto *customLabel = new QLabel(presetsGroup);
        binder_->bindLabel(customLabel, "dialog.resolution.customSize", "Custom size:");
        customWidthSpin_ = new QSpinBox(presetsGroup);
        customWidthSpin_->setObjectName(QStringLiteral("resolutionCustomWidth"));
        customWidthSpin_->setRange(320, 7680);
        customWidthSpin_->setSingleStep(16);
        customWidthSpin_->setSuffix(QStringLiteral(" px"));
        customHeightSpin_ = new QSpinBox(presetsGroup);
        customHeightSpin_->setObjectName(QStringLiteral("resolutionCustomHeight"));
        customHeightSpin_->setRange(240, 4320);
        customHeightSpin_->setSingleStep(16);
        customHeightSpin_->setSuffix(QStringLiteral(" px"));
        auto *timesLabel = new QLabel(QStringLiteral("\u00d7"), presetsGroup);
        customRow->addWidget(customLabel);
        customRow->addWidget(customWidthSpin_);
        customRow->addWidget(timesLabel);
        customRow->addWidget(customHeightSpin_);
        customRow->addStretch(1);
        presetsLayout->addLayout(customRow);
        layout->addWidget(presetsGroup);

        auto *scalingGroup = new QGroupBox(this);
        binder_->bindGroupBox(scalingGroup, "dialog.resolution.scalingGroup", "Scaling mode");
        auto *scalingLayout = new QVBoxLayout(scalingGroup);
        letterboxRadio_ = new QRadioButton(scalingGroup);
        letterboxRadio_->setObjectName(QStringLiteral("resolutionLetterbox"));
        binder_->bindButton(letterboxRadio_, "dialog.resolution.scalingLetterbox",
                            "Letterbox (preserve aspect ratio, black bars)");
        stretchRadio_ = new QRadioButton(scalingGroup);
        stretchRadio_->setObjectName(QStringLiteral("resolutionStretch"));
        binder_->bindButton(stretchRadio_, "dialog.resolution.scalingStretch",
                            "Stretch (fill the canvas)");
        integerRadio_ = new QRadioButton(scalingGroup);
        integerRadio_->setObjectName(QStringLiteral("resolutionInteger"));
        binder_->bindButton(integerRadio_, "dialog.resolution.scalingInteger",
                            "Integer scale (pixel-perfect)");
        scalingLayout->addWidget(letterboxRadio_);
        scalingLayout->addWidget(stretchRadio_);
        scalingLayout->addWidget(integerRadio_);
        layout->addWidget(scalingGroup);

        auto *dpiGroup = new QGroupBox(this);
        binder_->bindGroupBox(dpiGroup, "dialog.resolution.dpiGroup", "Display information");
        auto *dpiLayout = new QVBoxLayout(dpiGroup);
        dpiInfoLabel_ = new QLabel(dpiGroup);
        dpiInfoLabel_->setObjectName(QStringLiteral("resolutionDpi"));
        dpiInfoLabel_->setWordWrap(true);
        dpiLayout->addWidget(dpiInfoLabel_);
        layout->addWidget(dpiGroup);

        auto *noteLabel = new QLabel(this);
        noteLabel->setWordWrap(true);
        binder_->bindLabel(
            noteLabel, "dialog.resolution.note",
            "This panel only simulates how the logical playfield is presented inside the Designer "
            "canvas. The authored resolution and the project content are not modified.");
        layout->addWidget(noteLabel);

        feedbackLabel_ = new QLabel(this);
        feedbackLabel_->setObjectName(QStringLiteral("resolutionFeedback"));
        feedbackLabel_->setWordWrap(true);
        feedbackLabel_->hide();
        layout->addWidget(feedbackLabel_);

        auto *buttonRow = new QHBoxLayout();
        applyButton_ = new QPushButton(this);
        applyButton_->setObjectName(QStringLiteral("resolutionApply"));
        binder_->bindButton(applyButton_, "dialog.resolution.apply", "Apply");
        captureButton_ = new QPushButton(this);
        captureButton_->setObjectName(QStringLiteral("resolutionCapture"));
        binder_->bindButton(captureButton_, "dialog.resolution.capture", "Capture Screenshot...");
        auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
        connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
        buttonRow->addWidget(applyButton_);
        buttonRow->addWidget(captureButton_);
        buttonRow->addStretch(1);
        buttonRow->addWidget(buttonBox);
        layout->addLayout(buttonRow);

        connect(presetsTable_, &QTableWidget::itemSelectionChanged, this,
                &ResolutionTestDialog::onSelectionChanged);
        connect(customWidthSpin_, &QSpinBox::valueChanged, this,
                &ResolutionTestDialog::onCustomSizeChanged);
        connect(customHeightSpin_, &QSpinBox::valueChanged, this,
                &ResolutionTestDialog::onCustomSizeChanged);
        connect(applyButton_, &QPushButton::clicked, this, &ResolutionTestDialog::onApply);
        connect(captureButton_, &QPushButton::clicked, this,
                &ResolutionTestDialog::onCaptureScreenshot);

        setMinimumSize(620, 600);
        resize(680, 660);
    }

    void ResolutionTestDialog::retranslateUi()
    {
        binder_->retranslate();
        setWindowTitle(
            translatedText(i18n_, "dialog.resolution.title", "Resolution Test & Simulation"));
        presetsTable_->setHorizontalHeaderLabels(
            {
                translatedText(i18n_, "dialog.resolution.column.preset", "Preset"),
                translatedText(i18n_, "dialog.resolution.column.size", "Logical size")
            });
        // Update the existing items in place so the user's row selection survives a
        // live language change; create them on the first call.
        const auto ensureItem = [this](int row, int column, const QString &text)
        {
            QTableWidgetItem *item = presetsTable_->item(row, column);
            if (item == nullptr)
            {
                item = new QTableWidgetItem(text);
                item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                presetsTable_->setItem(row, column, item);
            } else { item->setText(text); }
        };
        for (int row = 0; row < kPresetCount; ++row)
        {
            ensureItem(row, kPresetColumn,
                       translatedText(i18n_, kResolutionPresets[row].labelKey,
                                      kResolutionPresets[row].fallbackLabel));
            ensureItem(row, kSizeColumn,
                       sizeText(kResolutionPresets[row].width, kResolutionPresets[row].height));
        }
        ensureItem(kCustomRow, kPresetColumn,
                   translatedText(i18n_, "dialog.resolution.custom", "Custom"));
        ensureItem(kCustomRow, kSizeColumn,
                   sizeText(customWidthSpin_->value(), customHeightSpin_->value()));
        updateDpiInfo();
    }

    void ResolutionTestDialog::loadFromSettings()
    {
        loading_ = true;
        int width = canvas_.displaySettings().logicalWidth;
        int height = canvas_.displaySettings().logicalHeight;
        QString scaling = scalingToString(canvas_.displaySettings().scaling);
        if (settings_ != nullptr)
        {
            width = settings_->canvasLogicalWidth();
            height = settings_->canvasLogicalHeight();
            scaling = settings_->canvasScaling();
        }
        customWidthSpin_->setValue(width);
        customHeightSpin_->setValue(height);
        if (scaling == QStringLiteral("stretch")) { stretchRadio_->setChecked(true); } else if (
            scaling == QStringLiteral("integer")) { integerRadio_->setChecked(true); } else
        {
            letterboxRadio_->setChecked(true);
        }
        loading_ = false;
        selectPresetForSize(width, height);
    }

    void ResolutionTestDialog::onSelectionChanged()
    {
        const int row = presetsTable_->currentRow();
        if (row < 0) { return; }
        const bool custom = row >= kPresetCount;
        if (!custom)
        {
            loading_ = true;
            customWidthSpin_->setValue(kResolutionPresets[row].width);
            customHeightSpin_->setValue(kResolutionPresets[row].height);
            loading_ = false;
        }
        customWidthSpin_->setEnabled(custom);
        customHeightSpin_->setEnabled(custom);
        updateDpiInfo();
    }

    void ResolutionTestDialog::onCustomSizeChanged()
    {
        if (loading_) { return; }
        const int row = presetsTable_->currentRow();
        if (row < kPresetCount)
        {
            loading_ = true;
            presetsTable_->selectRow(kCustomRow);
            loading_ = false;
        }
        if (QTableWidgetItem *item = presetsTable_->item(kCustomRow, kSizeColumn))
        {
            item->setText(sizeText(customWidthSpin_->value(), customHeightSpin_->value()));
        }
        updateDpiInfo();
    }

    void ResolutionTestDialog::onApply()
    {
        if (!canvas_.vulkanAvailable())
        {
            showFeedback(translatedText(i18n_, "dialog.resolution.vulkanUnavailable",
                                        "Vulkan is unavailable, so the simulation cannot be "
                                        "applied: %1")
                         .arg(canvas_.errorString()),
                         true);
            return;
        }
        const int width = selectedWidth();
        const int height = selectedHeight();
        const QString scaling = scalingSetting();
        // Pinning the resolution keeps it applied when the user switches editors; the
        // canvas scales the scene into this frame instead of snapping back.
        canvas_.setSimulatedResolution(width, height);
        canvas_.setScaling(scalingFromString(scaling));
        if (settings_ != nullptr)
        {
            settings_->setCanvasLogicalSize(width, height);
            settings_->setCanvasScaling(scaling);
            settings_->setCanvasResolutionOverride(true);
            settings_->save();
        }
        QString scalingName = letterboxRadio_->text();
        if (stretchRadio_->isChecked()) { scalingName = stretchRadio_->text(); } else if (integerRadio_->isChecked())
        {
            scalingName = integerRadio_->text();
        }
        showFeedback(translatedText(i18n_, "dialog.resolution.applied",
                                    "Applied %1 \u00d7 %2 logical pixels (%3).")
                     .arg(width)
                     .arg(height)
                     .arg(scalingName),
                     false);
    }

    void ResolutionTestDialog::onCaptureScreenshot()
    {
        if (!canvas_.vulkanAvailable())
        {
            showFeedback(translatedText(i18n_, "dialog.resolution.vulkanUnavailable",
                                        "Vulkan is unavailable, so the simulation cannot be "
                                        "applied: %1")
                         .arg(canvas_.errorString()),
                         true);
            return;
        }
        const QString suggested = QDir(defaultScreenshotDirectory())
                .filePath(QStringLiteral("vstg-resolution.png"));
        const QString path = QFileDialog::getSaveFileName(
            this, translatedText(i18n_, "dialog.resolution.capture", "Capture Screenshot..."),
            suggested, QStringLiteral("PNG (*.png)"));
        if (path.isEmpty()) { return; }
        const bool ok = canvas_.captureScreenshot(path);
        showFeedback(ok
                         ? translatedText(i18n_, "dialog.resolution.screenshotSaved",
                                          "Screenshot saved to %1.")
                         .arg(path)
                         : translatedText(i18n_, "dialog.resolution.screenshotFailed",
                                          "Could not capture a screenshot."),
                     !ok);
    }

    void ResolutionTestDialog::updateDpiInfo()
    {
        if (dpiInfoLabel_ == nullptr) { return; }
        const QWidget *canvasWidget = canvas_.widget();
        const qreal devicePixelRatio =
                canvasWidget != nullptr ? canvasWidget->devicePixelRatioF() : devicePixelRatioF();
        const int width = selectedWidth();
        const int height = selectedHeight();
        const int framebufferWidth = qRound(width * devicePixelRatio);
        const int framebufferHeight = qRound(height * devicePixelRatio);
        dpiInfoLabel_->setText(
            translatedText(i18n_, "dialog.resolution.dpiInfo",
                           "Device pixel ratio: %1\nLogical playfield: %2 \u00d7 %3\n"
                           "Framebuffer at current DPI: %4 \u00d7 %5")
            .arg(QString::number(devicePixelRatio, 'f', 2))
            .arg(width)
            .arg(height)
            .arg(framebufferWidth)
            .arg(framebufferHeight));
    }

    void ResolutionTestDialog::updateAvailability()
    {
        const bool available = canvas_.vulkanAvailable();
        applyButton_->setEnabled(available);
        captureButton_->setEnabled(available);
        if (!available)
        {
            showFeedback(translatedText(i18n_, "dialog.resolution.vulkanAvailableHint",
                                        "Vulkan is unavailable: %1")
                         .arg(canvas_.errorString()),
                         true);
        }
    }

    void ResolutionTestDialog::showFeedback(const QString &message, bool error)
    {
        if (feedbackLabel_ == nullptr) { return; }
        feedbackLabel_->setStyleSheet(
            QStringLiteral("color: %1;")
            .arg((error ? dialogs::dialogErrorColor(*this) : dialogs::dialogSuccessColor(*this))
                .name()));
        feedbackLabel_->setText(message);
        feedbackLabel_->show();
    }

    void ResolutionTestDialog::selectPresetForSize(int width, int height)
    {
        int match = kCustomRow;
        for (int row = 0; row < kPresetCount; ++row)
        {
            if (kResolutionPresets[row].width == width && kResolutionPresets[row].height == height)
            {
                match = row;
                break;
            }
        }
        loading_ = true;
        presetsTable_->selectRow(match);
        loading_ = false;
        customWidthSpin_->setEnabled(match == kCustomRow);
        customHeightSpin_->setEnabled(match == kCustomRow);
        if (match == kCustomRow)
        {
            loading_ = true;
            customWidthSpin_->setValue(width);
            customHeightSpin_->setValue(height);
            loading_ = false;
            if (QTableWidgetItem *item = presetsTable_->item(kCustomRow, kSizeColumn))
            {
                item->setText(sizeText(width, height));
            }
        }
        updateDpiInfo();
    }

    int ResolutionTestDialog::selectedWidth() const
    {
        return customWidthSpin_ == nullptr ? 960 : customWidthSpin_->value();
    }

    int ResolutionTestDialog::selectedHeight() const
    {
        return customHeightSpin_ == nullptr ? 720 : customHeightSpin_->value();
    }

    QString ResolutionTestDialog::scalingSetting() const
    {
        if (stretchRadio_->isChecked()) { return QStringLiteral("stretch"); }
        if (integerRadio_->isChecked()) { return QStringLiteral("integer"); }
        return QStringLiteral("letterbox");
    }
} // namespace vstg::designer

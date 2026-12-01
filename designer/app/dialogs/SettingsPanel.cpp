#include "app/dialogs/SettingsPanel.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>

#include "app/dialogs/DialogSupport.hpp"
#include "app/dialogs/ShortcutEditorDialog.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/settings/EditorSettings.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "framework/widgets/PathActions.hpp"

namespace vstg::designer
{
    namespace
    {
        // Dialog helpers live in vstg::designer::dialogs (DialogSupport.hpp).
        using namespace dialogs;
    } // namespace

    namespace
    {
        constexpr const char *kSettingsModuleId = "settings";
        constexpr const char *kTabStateKey = "tab";

        constexpr int kAppearanceTab = 0;
        constexpr int kCanvasTab = 1;
        constexpr int kBuildTab = 2;
        constexpr int kShortcutsTab = 3;
        constexpr int kStartupTab = 4;

        // Indexes of the startup behavior combo (data holds the stable code).
        constexpr int kStartupRestore = 0;
        constexpr int kStartupLauncher = 1;

        QString scalingSettingFromCode(const QString &code)
        {
            if (code == QStringLiteral("stretch")) { return QStringLiteral("stretch"); }
            if (code == QStringLiteral("integer")) { return QStringLiteral("integer"); }
            return QStringLiteral("letterbox");
        }

        vstg::gfx::ContentScaling scalingFromSettingCode(const QString &code)
        {
            if (code == QStringLiteral("stretch")) { return vstg::gfx::ContentScaling::Stretch; }
            if (code == QStringLiteral("integer")) { return vstg::gfx::ContentScaling::IntegerScale; }
            return vstg::gfx::ContentScaling::Letterbox;
        }

        QString defaultScreenshotDirectory()
        {
            QString directory = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
            if (directory.isEmpty()) { directory = QStandardPaths::writableLocation(QStandardPaths::HomeLocation); }
            return directory;
        }
    } // namespace

    SettingsPanel::SettingsPanel(EditorSettings &settings, LanguageManager &i18n,
                                 ThemeManager &theme, CanvasManager *canvas, QWidget *parent,
                                 ShortcutManager *shortcuts)
        : QWidget(parent),
          settings_(settings),
          i18n_(i18n),
          theme_(theme),
          canvas_(canvas),
          shortcuts_(shortcuts)
    {
        binder_ = std::make_unique<dialogs::TranslationBinder>(i18n_);

        setObjectName(QStringLiteral("settingsPanel"));
        buildUi();
        reload();
        retranslate();

        connect(&i18n_, &LanguageManager::localeChanged, this, [this] { retranslate(); });
    }

    SettingsPanel::~SettingsPanel()
    {
        saveTabState();
    }

    void SettingsPanel::buildUi()
    {
        auto *layout = new QVBoxLayout(this);
        // The panel is embedded content (the standalone dialog and the launcher
        // tab add their own outer margins), so it has no margins of its own.
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(10);

        tabs_ = new QTabWidget(this);
        tabs_->setObjectName(QStringLiteral("settingsTabs"));
        // Narrow launcher tabs (and longer translations) scroll the tab bar instead
        // of squeezing or eliding the tab labels.
        tabs_->setUsesScrollButtons(true);
        tabs_->addTab(buildAppearanceTab(), QString());
        tabs_->addTab(buildCanvasTab(), QString());
        tabs_->addTab(buildBuildTab(), QString());
        tabs_->addTab(buildShortcutsTab(), QString());
        tabs_->addTab(buildStartupTab(), QString());
        binder_->bindTab(tabs_, kAppearanceTab, "dialog.settings.tab.appearance", "Appearance");
        binder_->bindTab(tabs_, kCanvasTab, "dialog.settings.tab.canvas", "Canvas");
        binder_->bindTab(tabs_, kBuildTab, "dialog.settings.tab.build", "Build");
        binder_->bindTab(tabs_, kShortcutsTab, "dialog.settings.tab.shortcuts", "Shortcuts");
        binder_->bindTab(tabs_, kStartupTab, "dialog.settings.tab.startup", "Startup");
        layout->addWidget(tabs_, 1);

        statusLabel_ = new QLabel(this);
        statusLabel_->setObjectName(QStringLiteral("settingsStatus"));
        statusLabel_->setWordWrap(true);
        statusLabel_->hide();
        layout->addWidget(statusLabel_);

        // No dialog-specific minimum: the panel has to fit a launcher tab of about
        // 540 px and can be hosted by the standalone dialog at its old size.
        setMinimumSize(420, 360);
    }

    QWidget *SettingsPanel::buildAppearanceTab()
    {
        auto *page = new QWidget(this);
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(12, 12, 12, 12);
        layout->setSpacing(12);

        auto *group = new QGroupBox(page);
        binder_->bindGroupBox(group, "dialog.settings.appearanceGroup", "Appearance");
        auto *form = new QFormLayout(group);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

        auto *languageLabel = new QLabel(group);
        binder_->bindLabel(languageLabel, "dialog.settings.language", "Language");
        languageCombo_ = new QComboBox(group);
        languageCombo_->setObjectName(QStringLiteral("settingsLanguageCombo"));
        for (const LanguageInfo &info: LanguageManager::availableLanguages())
        {
            languageCombo_->addItem(info.nativeName, info.code);
        }
        form->addRow(languageLabel, languageCombo_);

        auto *themeLabel = new QLabel(group);
        binder_->bindLabel(themeLabel, "dialog.settings.theme", "Theme");
        themeCombo_ = new QComboBox(group);
        themeCombo_->setObjectName(QStringLiteral("settingsThemeCombo"));
        themeCombo_->addItem(QString(), QStringLiteral("dark"));
        themeCombo_->addItem(QString(), QStringLiteral("light"));
        form->addRow(themeLabel, themeCombo_);
        layout->addWidget(group);

        auto *note = new QLabel(page);
        note->setWordWrap(true);
        binder_->bindLabel(
            note, "dialog.settings.appearanceNote",
            "Language and theme are applied immediately; the other tabs are saved with Apply or OK.");
        layout->addWidget(note);
        layout->addStretch(1);

        connect(languageCombo_, QOverload<int>::of(&QComboBox::activated), this,
                &SettingsPanel::onLanguageActivated);
        connect(themeCombo_, QOverload<int>::of(&QComboBox::activated), this,
                &SettingsPanel::onThemeActivated);
        return page;
    }

    QWidget *SettingsPanel::buildCanvasTab()
    {
        auto *page = new QWidget(this);
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(12, 12, 12, 12);
        layout->setSpacing(12);

        auto *guidesGroup = new QGroupBox(page);
        binder_->bindGroupBox(guidesGroup, "dialog.settings.canvasGuides", "Guides & performance");
        auto *guidesGrid = new QGridLayout(guidesGroup);
        gridCheck_ = new QCheckBox(guidesGroup);
        gridCheck_->setObjectName(QStringLiteral("settingsCanvasGrid"));
        binder_->bindButton(gridCheck_, "dialog.settings.canvasGrid", "Show grid");
        safeAreaCheck_ = new QCheckBox(guidesGroup);
        safeAreaCheck_->setObjectName(QStringLiteral("settingsCanvasSafeArea"));
        binder_->bindButton(safeAreaCheck_, "dialog.settings.canvasSafeArea", "Show safe area");
        fpsCheck_ = new QCheckBox(guidesGroup);
        fpsCheck_->setObjectName(QStringLiteral("settingsCanvasFps"));
        binder_->bindButton(fpsCheck_, "dialog.settings.canvasFps", "Show FPS counter");
        vsyncCheck_ = new QCheckBox(guidesGroup);
        vsyncCheck_->setObjectName(QStringLiteral("settingsCanvasVsync"));
        binder_->bindButton(vsyncCheck_, "dialog.settings.canvasVsync", "Enable V-Sync");
        guidesGrid->addWidget(gridCheck_, 0, 0);
        guidesGrid->addWidget(safeAreaCheck_, 0, 1);
        guidesGrid->addWidget(fpsCheck_, 1, 0);
        guidesGrid->addWidget(vsyncCheck_, 1, 1);
        layout->addWidget(guidesGroup);

        auto *displayGroup = new QGroupBox(page);
        binder_->bindGroupBox(displayGroup, "dialog.settings.canvasDisplay", "Resolution simulation");
        auto *displayForm = new QFormLayout(displayGroup);
        displayForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

        auto *resolutionLabel = new QLabel(displayGroup);
        binder_->bindLabel(resolutionLabel, "dialog.settings.logicalResolution", "Logical resolution");
        auto *resolutionRow = new QHBoxLayout();
        logicalWidthSpin_ = new QSpinBox(displayGroup);
        logicalWidthSpin_->setObjectName(QStringLiteral("settingsLogicalWidth"));
        logicalWidthSpin_->setRange(320, 7680);
        logicalWidthSpin_->setSingleStep(16);
        logicalWidthSpin_->setSuffix(QStringLiteral(" px"));
        logicalHeightSpin_ = new QSpinBox(displayGroup);
        logicalHeightSpin_->setObjectName(QStringLiteral("settingsLogicalHeight"));
        logicalHeightSpin_->setRange(240, 4320);
        logicalHeightSpin_->setSingleStep(16);
        logicalHeightSpin_->setSuffix(QStringLiteral(" px"));
        auto *timesLabel = new QLabel(QStringLiteral("\u00d7"), displayGroup);
        resolutionRow->addWidget(logicalWidthSpin_);
        resolutionRow->addWidget(timesLabel);
        resolutionRow->addWidget(logicalHeightSpin_);
        resolutionRow->addStretch(1);
        displayForm->addRow(resolutionLabel, resolutionRow);

        auto *scalingLabel = new QLabel(displayGroup);
        binder_->bindLabel(scalingLabel, "dialog.settings.scaling", "Scaling");
        scalingCombo_ = new QComboBox(displayGroup);
        scalingCombo_->setObjectName(QStringLiteral("settingsScalingCombo"));
        scalingCombo_->addItem(QString(), QStringLiteral("letterbox"));
        scalingCombo_->addItem(QString(), QStringLiteral("stretch"));
        scalingCombo_->addItem(QString(), QStringLiteral("integer"));
        displayForm->addRow(scalingLabel, scalingCombo_);
        layout->addWidget(displayGroup);

        auto *screenshotRow = new QHBoxLayout();
        screenshotButton_ = new QPushButton(page);
        screenshotButton_->setObjectName(QStringLiteral("settingsCaptureScreenshot"));
        binder_->bindButton(screenshotButton_, "dialog.settings.captureScreenshot",
                            "Capture Screenshot...");
        screenshotStatusLabel_ = new QLabel(page);
        screenshotStatusLabel_->setWordWrap(true);
        screenshotStatusLabel_->hide();
        screenshotRow->addWidget(screenshotButton_);
        screenshotRow->addWidget(screenshotStatusLabel_, 1);
        screenshotRow->addStretch(1);
        layout->addLayout(screenshotRow);

        canvasStatusLabel_ = new QLabel(page);
        canvasStatusLabel_->setObjectName(QStringLiteral("settingsCanvasStatus"));
        canvasStatusLabel_->setWordWrap(true);
        layout->addWidget(canvasStatusLabel_);

        auto *note = new QLabel(page);
        note->setWordWrap(true);
        binder_->bindLabel(
            note, "dialog.settings.canvasNote",
            "The logical resolution is the authored playfield size; scaling controls how it is mapped "
            "onto the canvas. Changes are applied to the open canvas and stored in the editor "
            "preferences.");
        layout->addWidget(note);
        layout->addStretch(1);

        connect(screenshotButton_, &QPushButton::clicked, this, &SettingsPanel::onScreenshot);
        return page;
    }

    QWidget *SettingsPanel::buildBuildTab()
    {
        auto *page = new QWidget(this);
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(12, 12, 12, 12);
        layout->setSpacing(12);

        auto *group = new QGroupBox(page);
        binder_->bindGroupBox(group, "dialog.settings.buildGroup", "Build");
        auto *form = new QFormLayout(group);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

        auto *presetLabel = new QLabel(group);
        binder_->bindLabel(presetLabel, "dialog.settings.buildPreset", "Build preset");
        presetCombo_ = new QComboBox(group);
        presetCombo_->setObjectName(QStringLiteral("settingsBuildPreset"));
        for (const char *preset: {"Debug", "Release", "RelWithDebInfo", "MinSizeRel"})
        {
            presetCombo_->addItem(QString::fromLatin1(preset), QString::fromLatin1(preset));
        }
        form->addRow(presetLabel, presetCombo_);

        auto *jobsLabel = new QLabel(group);
        binder_->bindLabel(jobsLabel, "dialog.settings.buildJobs", "Parallel jobs");
        jobsSpin_ = new QSpinBox(group);
        jobsSpin_->setObjectName(QStringLiteral("settingsBuildJobs"));
        jobsSpin_->setRange(0, 128);
        jobsSpin_->setValue(0);
        form->addRow(jobsLabel, jobsSpin_);

        validateCheck_ = new QCheckBox(group);
        validateCheck_->setObjectName(QStringLiteral("settingsValidateBeforeBuild"));
        binder_->bindButton(validateCheck_, "dialog.settings.validateBeforeBuild",
                            "Validate content before building");
        form->addRow(QString(), validateCheck_);

        auto *engineLabel = new QLabel(group);
        binder_->bindLabel(engineLabel, "dialog.settings.engineSourceDir", "Engine source directory");
        auto *engineRow = new QHBoxLayout();
        engineDirEdit_ = new QLineEdit(group);
        engineDirEdit_->setObjectName(QStringLiteral("settingsEngineSourceDir"));
        engineDirBrowseButton_ = new QPushButton(group);
        engineDirBrowseButton_->setObjectName(QStringLiteral("settingsEngineSourceBrowse"));
        binder_->bindButton(engineDirBrowseButton_, "dialog.settings.browse", "Browse...");
        engineDirOpenButton_ = new OpenFolderButton(group, &i18n_);
        engineDirOpenButton_->setObjectName(QStringLiteral("settingsEngineSourceOpen"));
        engineRow->addWidget(engineDirEdit_, 1);
        engineRow->addWidget(engineDirBrowseButton_);
        engineRow->addWidget(engineDirOpenButton_);
        form->addRow(engineLabel, engineRow);
        QObject::connect(engineDirEdit_, &QLineEdit::textChanged, this, [this](const QString &text)
        {
            if (engineDirOpenButton_ != nullptr) { engineDirOpenButton_->setPath(text.trimmed()); }
        });
        layout->addWidget(group);

        auto *note = new QLabel(page);
        note->setWordWrap(true);
        binder_->bindLabel(
            note, "dialog.settings.buildNote",
            "The preset and job count are used by the build runner. The engine source directory is "
            "used when a project is generated or built without a vendored engine.");
        layout->addWidget(note);
        layout->addStretch(1);

        connect(engineDirBrowseButton_, &QPushButton::clicked, this,
                &SettingsPanel::onBrowseEngineDirectory);
        return page;
    }

    QWidget *SettingsPanel::buildShortcutsTab()
    {
        auto *page = new QWidget(this);
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(12, 12, 12, 12);
        layout->setSpacing(12);

        shortcutsNoteLabel_ = new QLabel(page);
        shortcutsNoteLabel_->setObjectName(QStringLiteral("settingsShortcutsNote"));
        shortcutsNoteLabel_->setWordWrap(true);
        layout->addWidget(shortcutsNoteLabel_);

        auto *row = new QHBoxLayout();
        customizeShortcutsButton_ = new QPushButton(page);
        customizeShortcutsButton_->setObjectName(QStringLiteral("settingsCustomizeShortcuts"));
        binder_->bindButton(customizeShortcutsButton_, "dialog.settings.customizeShortcuts",
                            "Customize Shortcuts...");
        restoreShortcutsButton_ = new QPushButton(page);
        restoreShortcutsButton_->setObjectName(QStringLiteral("settingsRestoreDefaultShortcuts"));
        binder_->bindButton(restoreShortcutsButton_, "dialog.settings.restoreDefaultShortcuts",
                            "Restore Default Shortcuts");
        row->addWidget(customizeShortcutsButton_);
        row->addWidget(restoreShortcutsButton_);
        row->addStretch(1);
        layout->addLayout(row);
        layout->addStretch(1);

        connect(customizeShortcutsButton_, &QPushButton::clicked, this,
                &SettingsPanel::onCustomizeShortcuts);
        connect(restoreShortcutsButton_, &QPushButton::clicked, this,
                &SettingsPanel::onRestoreDefaultShortcuts);
        return page;
    }

    QWidget *SettingsPanel::buildStartupTab()
    {
        auto *page = new QWidget(this);
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(12, 12, 12, 12);
        layout->setSpacing(12);

        auto *group = new QGroupBox(page);
        binder_->bindGroupBox(group, "dialog.settings.startupGroup", "Startup");
        auto *groupLayout = new QVBoxLayout(group);
        startupBehaviorCombo_ = new QComboBox(group);
        startupBehaviorCombo_->setObjectName(QStringLiteral("settingsStartupBehavior"));
        startupBehaviorCombo_->addItem(QString(), QStringLiteral("restore"));
        startupBehaviorCombo_->addItem(QString(), QStringLiteral("launcher"));
        groupLayout->addWidget(startupBehaviorCombo_);
        layout->addWidget(group);

        auto *note = new QLabel(page);
        note->setWordWrap(true);
        binder_->bindLabel(note, "dialog.settings.startupNote",
                           "Startup behavior is applied the next time the Designer launches.");
        layout->addWidget(note);
        layout->addStretch(1);
        return page;
    }

    void SettingsPanel::reload()
    {
        loading_ = true;

        const int languageIndex =
                std::max(0, languageCombo_->findData(settings_.language()));
        languageCombo_->setCurrentIndex(languageIndex);

        int themeIndex = themeCombo_->findData(settings_.theme());
        if (themeIndex < 0) { themeIndex = themeCombo_->findData(theme_.theme()); }
        themeCombo_->setCurrentIndex(std::max(0, themeIndex));

        gridCheck_->setChecked(settings_.canvasGrid());
        safeAreaCheck_->setChecked(settings_.canvasSafeArea());
        fpsCheck_->setChecked(settings_.canvasFps());
        vsyncCheck_->setChecked(settings_.canvasVsync());
        logicalWidthSpin_->setValue(settings_.canvasLogicalWidth());
        logicalHeightSpin_->setValue(settings_.canvasLogicalHeight());
        const int scalingIndex = scalingCombo_->findData(settings_.canvasScaling());
        scalingCombo_->setCurrentIndex(std::max(0, scalingIndex));

        int presetIndex = presetCombo_->findData(settings_.buildPreset());
        if (presetIndex < 0) { presetIndex = presetCombo_->findData(QStringLiteral("RelWithDebInfo")); }
        presetCombo_->setCurrentIndex(std::max(0, presetIndex));
        jobsSpin_->setValue(std::clamp(settings_.buildJobs(), jobsSpin_->minimum(),
                                       jobsSpin_->maximum()));
        validateCheck_->setChecked(settings_.autoValidateBeforeBuild());
        engineDirEdit_->setText(settings_.engineSourceDir());
        if (engineDirOpenButton_ != nullptr) { engineDirOpenButton_->setPath(settings_.engineSourceDir()); }

        startupBehaviorCombo_->setCurrentIndex(settings_.openLastProject() ? kStartupRestore
                                                                           : kStartupLauncher);

        // The remembered tab lives in the same module state as the dialog geometry.
        if (tabs_->count() > 0)
        {
            const QJsonObject state = settings_.moduleState(QString::fromLatin1(kSettingsModuleId));
            if (state.contains(QString::fromLatin1(kTabStateKey)))
            {
                const int tab = std::clamp(
                    state.value(QString::fromLatin1(kTabStateKey)).toInt(kAppearanceTab), 0,
                    tabs_->count() - 1);
                tabs_->setCurrentIndex(tab);
            }
        }

        loading_ = false;
    }

    void SettingsPanel::retranslate()
    {
        binder_->retranslate();

        themeCombo_->setItemText(0, translatedText(i18n_, "dialog.settings.themeDark", "Dark"));
        themeCombo_->setItemText(1, translatedText(i18n_, "dialog.settings.themeLight", "Light"));

        scalingCombo_->setItemText(
            0, translatedText(i18n_, "dialog.settings.scalingLetterbox",
                              "Letterbox (preserve aspect)"));
        scalingCombo_->setItemText(
            1, translatedText(i18n_, "dialog.settings.scalingStretch", "Stretch (fill the canvas)"));
        scalingCombo_->setItemText(
            2, translatedText(i18n_, "dialog.settings.scalingInteger",
                              "Integer scale (pixel-perfect)"));

        startupBehaviorCombo_->setItemText(
            kStartupRestore,
            translatedText(i18n_, "dialog.settings.startupRestore", "Restore the last project"));
        startupBehaviorCombo_->setItemText(
            kStartupLauncher,
            translatedText(i18n_, "dialog.settings.startupLauncher", "Always show the launcher"));

        jobsSpin_->setSpecialValueText(
            translatedText(i18n_, "dialog.settings.buildJobsAuto", "Auto (all cores)"));

        if (shortcuts_ != nullptr)
        {
            shortcutsNoteLabel_->setText(translatedText(
                i18n_, "dialog.settings.shortcutsNote",
                "Customize the key binding of every command in the Shortcut Editor. Changes are "
                "applied immediately and saved; conflicting assignments are refused."));
        } else
        {
            shortcutsNoteLabel_->setText(translatedText(
                i18n_, "dialog.settings.shortcutsUnavailable",
                "Shortcut management is not available in this session."));
        }
        customizeShortcutsButton_->setEnabled(shortcuts_ != nullptr);
        restoreShortcutsButton_->setEnabled(shortcuts_ != nullptr);
        if (engineDirOpenButton_ != nullptr) { engineDirOpenButton_->retranslate(); }

        updateCanvasStatus();
    }

    void SettingsPanel::apply()
    {
        settings_.setCanvasGrid(gridCheck_->isChecked());
        settings_.setCanvasSafeArea(safeAreaCheck_->isChecked());
        settings_.setCanvasFps(fpsCheck_->isChecked());
        settings_.setCanvasVsync(vsyncCheck_->isChecked());
        settings_.setCanvasLogicalSize(logicalWidthSpin_->value(), logicalHeightSpin_->value());
        settings_.setCanvasScaling(scalingSetting());
        // Pinned only when the chosen size differs from the scene's authored size;
        // otherwise the canvas frame keeps following the active editor.
        settings_.setCanvasResolutionOverride(
            canvas_ != nullptr &&
            QSize(logicalWidthSpin_->value(), logicalHeightSpin_->value()) != canvas_->contentSize());

        settings_.setBuildPreset(presetCombo_->currentData().toString());
        settings_.setBuildJobs(jobsSpin_->value());
        settings_.setAutoValidateBeforeBuild(validateCheck_->isChecked());
        settings_.setEngineSourceDir(engineDirEdit_->text().trimmed());

        // One startup choice drives the single EditorSettings flag: "restore" keeps
        // reopening the last project, "launcher" always goes through the launcher.
        const bool alwaysLauncher =
                startupBehaviorCombo_->currentData().toString() == QStringLiteral("launcher");
        settings_.setOpenLastProject(!alwaysLauncher);
        settings_.save();

        applyCanvasSettingsToManager();
        updateCanvasStatus();
        showFeedback(translatedText(i18n_, "dialog.settings.saved", "Settings saved."), false);
        emit settingsApplied();
    }

    void SettingsPanel::onLanguageActivated(int index)
    {
        if (loading_) { return; }
        const QString code = languageCombo_->itemData(index).toString();
        if (code.isEmpty()) { return; }
        i18n_.setLocale(code);
        settings_.setLanguage(code);
        settings_.save();
        showFeedback(translatedText(i18n_, "dialog.settings.languageApplied", "Language applied."),
                     false);
        emit settingsApplied();
    }

    void SettingsPanel::onThemeActivated(int index)
    {
        if (loading_) { return; }
        const QString name = themeCombo_->itemData(index).toString();
        if (name.isEmpty()) { return; }
        if (auto *app = qobject_cast<QApplication *>(QCoreApplication::instance())) { theme_.apply(*app, name); }
        settings_.setTheme(name);
        settings_.save();
        showFeedback(translatedText(i18n_, "dialog.settings.themeApplied", "Theme applied."), false);
        emit settingsApplied();
    }

    void SettingsPanel::onScreenshot()
    {
        if (canvas_ == nullptr)
        {
            showFeedback(translatedText(i18n_, "dialog.settings.canvasNotAvailable",
                                        "The canvas is not available in this session."),
                         true);
            return;
        }
        if (!canvas_->vulkanAvailable())
        {
            showFeedback(translatedText(i18n_, "dialog.settings.vulkanUnavailable",
                                        "Vulkan is unavailable: %1")
                         .arg(canvas_->errorString()),
                         true);
            return;
        }
        const QString suggested =
                QDir(defaultScreenshotDirectory()).filePath(QStringLiteral("vstg-canvas.png"));
        const QString path = QFileDialog::getSaveFileName(
            this, translatedText(i18n_, "dialog.settings.captureScreenshot",
                                 "Capture Screenshot..."),
            suggested, QStringLiteral("PNG (*.png)"));
        if (path.isEmpty()) { return; }
        const bool ok = canvas_->captureScreenshot(path);
        screenshotStatusLabel_->setText(
            ok
                ? translatedText(i18n_, "dialog.settings.screenshotSaved",
                                 "Screenshot saved to %1.")
                .arg(path)
                : translatedText(i18n_, "dialog.settings.screenshotFailed",
                                 "Could not capture a screenshot."));
        screenshotStatusLabel_->setStyleSheet(
            QStringLiteral("color: %1;")
            .arg((ok ? dialogs::dialogSuccessColor(*this) : dialogs::dialogErrorColor(*this))
                .name()));
        screenshotStatusLabel_->show();
    }

    void SettingsPanel::onBrowseEngineDirectory()
    {
        const QString directory = QFileDialog::getExistingDirectory(
            this,
            translatedText(i18n_, "dialog.settings.engineSourceDir", "Engine source directory"),
            engineDirEdit_->text(), QFileDialog::ShowDirsOnly);
        if (!directory.isEmpty()) { engineDirEdit_->setText(directory); }
    }

    void SettingsPanel::onCustomizeShortcuts()
    {
        if (shortcuts_ == nullptr) { return; }
        ShortcutEditorDialog dialog(*shortcuts_, i18n_, settings_, this);
        dialog.exec();
        showFeedback(translatedText(i18n_, "dialog.settings.shortcutsUpdated",
                                    "Shortcut changes are applied immediately and saved."),
                     false);
        emit settingsApplied();
    }

    void SettingsPanel::onRestoreDefaultShortcuts()
    {
        if (shortcuts_ == nullptr) { return; }
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this,
            translatedText(i18n_, "dialog.settings.restoreDefaultShortcuts",
                           "Restore Default Shortcuts"),
            translatedText(i18n_, "dialog.settings.restoreDefaultShortcutsQuestion",
                           "All custom shortcuts will be replaced by the built-in defaults. Continue?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) { return; }
        shortcuts_->resetAll();
        showFeedback(
            translatedText(i18n_, "dialog.settings.shortcutsRestored", "Default shortcuts restored."),
            false);
        emit settingsApplied();
    }

    void SettingsPanel::updateCanvasStatus()
    {
        if (canvasStatusLabel_ == nullptr) { return; }
        QString text;
        QColor colour;
        if (canvas_ == nullptr)
        {
            text = translatedText(i18n_, "dialog.settings.canvasNotAvailable",
                                  "The canvas is not available in this session.");
            colour = dialogs::dialogWarningColor(*this);
        } else if (!canvas_->vulkanAvailable())
        {
            text = translatedText(i18n_, "dialog.settings.vulkanUnavailable",
                                  "Vulkan is unavailable: %1")
                    .arg(canvas_->errorString());
            colour = dialogs::dialogErrorColor(*this);
        } else
        {
            text = translatedText(i18n_, "dialog.settings.canvasReady", "Vulkan canvas is ready.");
            colour = dialogs::dialogSuccessColor(*this);
        }
        canvasStatusLabel_->setText(text);
        canvasStatusLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(colour.name()));
        screenshotButton_->setEnabled(canvas_ != nullptr);
    }

    void SettingsPanel::applyCanvasSettingsToManager()
    {
        if (canvas_ == nullptr) { return; }
        CanvasDisplaySettings display = canvas_->displaySettings();
        display.scaling = scalingFromSettingCode(scalingSetting());
        display.showGrid = gridCheck_->isChecked();
        display.showSafeArea = safeAreaCheck_->isChecked();
        display.showFps = fpsCheck_->isChecked();
        display.vsync = vsyncCheck_->isChecked();
        canvas_->setDisplaySettings(display);
        // The resolution spin boxes are an explicit user choice. Matching the scene's
        // authored size keeps the frame following the content; anything else pins the
        // simulated resolution (and survives editor switches).
        const QSize chosen(logicalWidthSpin_->value(), logicalHeightSpin_->value());
        if (chosen == canvas_->contentSize()) { canvas_->clearSimulatedResolution(); } else
        {
            canvas_->setSimulatedResolution(chosen.width(), chosen.height());
        }
    }

    void SettingsPanel::showFeedback(const QString &message, bool error)
    {
        if (statusLabel_ == nullptr) { return; }
        statusLabel_->setStyleSheet(
            QStringLiteral("color: %1;")
            .arg((error ? dialogs::dialogErrorColor(*this) : dialogs::dialogSuccessColor(*this))
                .name()));
        statusLabel_->setText(message);
        statusLabel_->show();
    }

    QString SettingsPanel::scalingSetting() const
    {
        return scalingSettingFromCode(scalingCombo_->currentData().toString());
    }

    void SettingsPanel::saveTabState()
    {
        if (tabs_ == nullptr) { return; }
        QJsonObject state = settings_.moduleState(QString::fromLatin1(kSettingsModuleId));
        state.insert(QString::fromLatin1(kTabStateKey), tabs_->currentIndex());
        settings_.setModuleState(QString::fromLatin1(kSettingsModuleId), state);
        settings_.save();
    }
} // namespace vstg::designer

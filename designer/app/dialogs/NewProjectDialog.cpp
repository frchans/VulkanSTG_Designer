#include "app/dialogs/NewProjectDialog.hpp"

#include <QAbstractButton>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSize>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>
#include <numeric>

#include "app/dialogs/DialogSupport.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/settings/EditorSettings.hpp"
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
        constexpr const char *kGeometryModuleId = "newProject";

        struct ResolutionPreset
        {
            int width;
            int height;
        };

        // Classic STG-friendly logical resolutions offered at creation time.
        constexpr ResolutionPreset kResolutionPresets[] = {
            {960, 720}, {1280, 720}, {1920, 1080}, {800, 600}, {1024, 768},
        };

        QString resolutionLabel(int width, int height)
        {
            const int divisor = std::gcd(width, height);
            return QStringLiteral("%1 \u00d7 %2  (%3:%4)")
                    .arg(width)
                    .arg(height)
                    .arg(width / divisor)
                    .arg(height / divisor);
        }

        bool usableDirectory(const QString &path) { return !path.isEmpty() && QFileInfo(path).isDir(); }

        QString defaultParentDirectory()
        {
            const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
            if (usableDirectory(documents)) { return documents; }
            const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
            if (usableDirectory(home)) { return home; }
            return QDir::homePath();
        }
    } // namespace

    NewProjectDialog::NewProjectDialog(LanguageManager &i18n, QWidget *parent,
                                       EditorSettings *settings)
        : QDialog(parent), i18n_(i18n), settings_(settings)
    {
        binder_ = std::make_unique<dialogs::TranslationBinder>(i18n_);

        setObjectName(QStringLiteral("newProjectDialog"));
        setModal(true);
        buildUi();
        restoreDialogGeometry(*this, settings_, QString::fromLatin1(kGeometryModuleId));
        loadState();
        retranslateUi();
        validate();

        // A persisted geometry can be smaller than the current content (older
        // build, different UI font/DPI or a different locale) and used to squeeze
        // the form rows into the group box borders. The layout's own minimum is
        // authoritative: remember it as the window minimum and grow the restored
        // size up to it, so the dialog stays clean on a fresh install and after
        // restoring an old geometry. No hard-coded minimum is used.
        //
        // minimumSizeHint() budgets only one line for a word-wrapped label, so the
        // initial height is additionally taken from the layout's height-for-width
        // at the width we actually use; otherwise the template hints and notes
        // would be clipped even though the rows themselves fit.
        const QSize contentMinimum = minimumSizeHint();
        setMinimumSize(contentMinimum);
        const int targetWidth = std::max(width(), contentMinimum.width());
        int targetHeight = std::max(height(), contentMinimum.height());
        if (layout() != nullptr && layout()->hasHeightForWidth())
        {
            targetHeight = std::max(targetHeight, layout()->totalHeightForWidth(targetWidth));
        }
        resize(targetWidth, targetHeight);

        connect(&i18n_, &LanguageManager::localeChanged, this, [this] { retranslateUi(); });
        connect(this, &QDialog::finished, this, [this] { saveState(); });
    }

    NewProjectDialog::~NewProjectDialog() = default;

    void NewProjectDialog::buildUi()
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 14, 16, 14);
        layout->setSpacing(12);

        // Identity: exactly one display name (used for every UI locale) plus the
        // derived, editable project id. The id doubles as the target folder name,
        // so it stays restricted to filesystem- and URL-friendly characters.
        auto *identityGroup = new QGroupBox(this);
        binder_->bindGroupBox(identityGroup, "dialog.newProject.identityGroup", "Project name");
        auto *identityForm = new QFormLayout(identityGroup);
        identityForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto *nameLabel = new QLabel(identityGroup);
        binder_->bindLabel(nameLabel, "dialog.newProject.name", "Name");
        nameEdit_ = new QLineEdit(identityGroup);
        nameEdit_->setObjectName(QStringLiteral("npName"));
        binder_->bind([this](const QString &text) { nameEdit_->setPlaceholderText(text); },
                      "dialog.newProject.namePlaceholder", "My STG Project");
        connect(nameEdit_, &QLineEdit::textChanged, this, &NewProjectDialog::onNameEdited);
        identityForm->addRow(nameLabel, nameEdit_);

        auto *projectIdLabel = new QLabel(identityGroup);
        binder_->bindLabel(projectIdLabel, "dialog.newProject.projectId", "Project ID");
        projectIdEdit_ = new QLineEdit(identityGroup);
        projectIdEdit_->setObjectName(QStringLiteral("npProjectId"));
        binder_->bind([this](const QString &text) { projectIdEdit_->setPlaceholderText(text); },
                      "dialog.newProject.projectIdPlaceholder", "my_stg_project");
        connect(projectIdEdit_, &QLineEdit::textChanged, this, &NewProjectDialog::onProjectIdEdited);
        identityForm->addRow(projectIdLabel, projectIdEdit_);
        layout->addWidget(identityGroup);

        // Template choice: a playable example versus a blank content tree. The
        // radio buttons live in one group box so Qt makes them exclusive.
        auto *templateGroup = new QGroupBox(this);
        templateGroup->setObjectName(QStringLiteral("npTemplateGroup"));
        binder_->bindGroupBox(templateGroup, "dialog.newProject.templateGroup", "Project template");
        auto *templateLayout = new QVBoxLayout(templateGroup);
        templateLayout->setSpacing(4);
        starterTemplateRadio_ = new QRadioButton(templateGroup);
        starterTemplateRadio_->setObjectName(QStringLiteral("npTemplateStarter"));
        starterTemplateRadio_->setChecked(true);
        binder_->bindButton(starterTemplateRadio_, "dialog.newProject.templateStarter",
                            "Example project (with demo content)");
        emptyTemplateRadio_ = new QRadioButton(templateGroup);
        emptyTemplateRadio_->setObjectName(QStringLiteral("npTemplateEmpty"));
        binder_->bindButton(emptyTemplateRadio_, "dialog.newProject.templateEmpty",
                            "Blank project (start from scratch)");
        templateHintLabel_ = new QLabel(templateGroup);
        templateHintLabel_->setObjectName(QStringLiteral("npTemplateHint"));
        templateHintLabel_->setWordWrap(true);
        templateHintLabel_->setContentsMargins(22, 0, 0, 0);
        templateLayout->addWidget(starterTemplateRadio_);
        templateLayout->addWidget(emptyTemplateRadio_);
        templateLayout->addWidget(templateHintLabel_);
        layout->addWidget(templateGroup);
        connect(starterTemplateRadio_, &QRadioButton::toggled, this,
                &NewProjectDialog::onTemplateChanged);
        connect(emptyTemplateRadio_, &QRadioButton::toggled, this,
                &NewProjectDialog::onTemplateChanged);

        auto *locationGroup = new QGroupBox(this);
        binder_->bindGroupBox(locationGroup, "dialog.newProject.locationGroup", "Location");
        auto *locationForm = new QFormLayout(locationGroup);
        locationForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto *parentLabel = new QLabel(locationGroup);
        binder_->bindLabel(parentLabel, "dialog.newProject.parentDirectory", "Parent folder");
        auto *parentRow = new QHBoxLayout();
        parentDirectoryEdit_ = new QLineEdit(locationGroup);
        parentDirectoryEdit_->setObjectName(QStringLiteral("npParentDir"));
        browseButton_ = new QPushButton(locationGroup);
        browseButton_->setObjectName(QStringLiteral("npBrowse"));
        binder_->bindButton(browseButton_, "dialog.newProject.browse", "Browse...");
        parentDirectoryOpenButton_ = new OpenFolderButton(locationGroup, &i18n_);
        parentDirectoryOpenButton_->setObjectName(QStringLiteral("npParentDirOpen"));
        parentRow->addWidget(parentDirectoryEdit_, 1);
        parentRow->addWidget(browseButton_);
        parentRow->addWidget(parentDirectoryOpenButton_);
        locationForm->addRow(parentLabel, parentRow);
        QObject::connect(parentDirectoryEdit_, &QLineEdit::textChanged, this,
                         [this](const QString &text)
                         {
                             if (parentDirectoryOpenButton_ != nullptr)
                             {
                                 parentDirectoryOpenButton_->setPath(text.trimmed());
                             }
                         });
        previewLabel_ = new QLabel(locationGroup);
        previewLabel_->setObjectName(QStringLiteral("npPreview"));
        previewLabel_->setWordWrap(true);
        locationForm->addRow(QString(), previewLabel_);
        layout->addWidget(locationGroup);

        auto *optionsGroup = new QGroupBox(this);
        binder_->bindGroupBox(optionsGroup, "dialog.newProject.optionsGroup", "Options");
        auto *optionsForm = new QFormLayout(optionsGroup);
        optionsForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        vendorEngineCheck_ = new QCheckBox(optionsGroup);
        vendorEngineCheck_->setObjectName(QStringLiteral("npVendorEngine"));
        vendorEngineCheck_->setChecked(true);
        binder_->bindButton(vendorEngineCheck_, "dialog.newProject.vendorEngine",
                            "Bundle engine sources");
        optionsForm->addRow(QString(), vendorEngineCheck_);
        auto *vendorHint = new QLabel(optionsGroup);
        vendorHint->setWordWrap(true);
        binder_->bindLabel(vendorHint, "dialog.newProject.vendorEngineHint",
                           "Copies the engine source tree into the project so it builds without the Designer installation. Recommended for standalone builds.");
        optionsForm->addRow(QString(), vendorHint);

        auto *resolutionLabel = new QLabel(optionsGroup);
        binder_->bindLabel(resolutionLabel, "dialog.newProject.logicalResolution",
                           "Logical resolution");
        resolutionCombo_ = new QComboBox(optionsGroup);
        resolutionCombo_->setObjectName(QStringLiteral("npResolution"));
        for (const ResolutionPreset &preset: kResolutionPresets)
        {
            resolutionCombo_->addItem(QString(), QSize(preset.width, preset.height));
        }
        optionsForm->addRow(resolutionLabel, resolutionCombo_);
        layout->addWidget(optionsGroup);

        templateNoteLabel_ = new QLabel(this);
        templateNoteLabel_->setObjectName(QStringLiteral("npTemplateNote"));
        templateNoteLabel_->setWordWrap(true);
        layout->addWidget(templateNoteLabel_);

        errorLabel_ = new QLabel(this);
        errorLabel_->setObjectName(QStringLiteral("npError"));
        errorLabel_->setWordWrap(true);
        errorLabel_->hide();
        layout->addWidget(errorLabel_);

        layout->addStretch(1);

        auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        createButton_ = buttonBox->button(QDialogButtonBox::Ok);
        if (createButton_ != nullptr)
        {
            createButton_->setObjectName(QStringLiteral("npCreate"));
            binder_->bindButton(createButton_, "dialog.newProject.create", "Create Project");
        }
        if (QAbstractButton *cancelButton = buttonBox->button(QDialogButtonBox::Cancel))
        {
            cancelButton->setObjectName(QStringLiteral("npCancel"));
            binder_->bindButton(cancelButton, "dialog.common.cancel", "Cancel");
        }
        connect(buttonBox, &QDialogButtonBox::accepted, this, &NewProjectDialog::accept);
        connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addWidget(buttonBox);

        connect(browseButton_, &QPushButton::clicked, this,
                &NewProjectDialog::onBrowseParentDirectory);
        connect(parentDirectoryEdit_, &QLineEdit::textChanged, this, [this] { validate(); });
    }

    void NewProjectDialog::retranslateUi()
    {
        binder_->retranslate();
        setWindowTitle(translatedText(i18n_, "dialog.newProject.title", "New Project"));
        for (int index = 0; index < resolutionCombo_->count(); ++index)
        {
            const QSize size = resolutionCombo_->itemData(index).toSize();
            resolutionCombo_->setItemText(index, resolutionLabel(size.width(), size.height()));
        }
        updateTemplateNotes();
        validate();
    }

    void NewProjectDialog::onTemplateChanged() { updateTemplateNotes(); }

    void NewProjectDialog::updateTemplateNotes()
    {
        const bool empty = emptyTemplateRadio_ != nullptr && emptyTemplateRadio_->isChecked();
        if (templateHintLabel_ != nullptr)
        {
            // The fallback strings stay on one line: the i18n extractor keys
            // catalogs by the exact English source text.
            templateHintLabel_->setText(
                empty
                    ? translatedText(i18n_, "dialog.newProject.templateEmptyHint",
                                     "Minimal project: project manifest, game config, one background, splash/title screens and the main font. No stages, characters, story, danmaku or audio content.")
                    : translatedText(i18n_, "dialog.newProject.templateStarterHint",
                                     "Complete playable example: splash, title menu, story prologue, one stage with a boss and spell card, dialogue and an ending."));
        }
        if (templateNoteLabel_ != nullptr)
        {
            templateNoteLabel_->setText(
                empty
                    ? translatedText(i18n_, "dialog.newProject.templateNoteEmpty",
                                     "Generated as a blank project: project.vstg.json, a minimal Content/ tree (game.json, config, one background, splash/title screens, main font), a Source/ runtime, CMakeLists.txt and build scripts. Add your own stages, characters and screens in the Designer.")
                    : translatedText(i18n_, "dialog.newProject.templateNote",
                                     "Generated from the standard STG template: project.vstg.json, a Content/ tree with a starter game.json/config/stage, a Source/ runtime, CMakeLists.txt and build scripts. The Designer opens the generated folder directly."));
        }
    }

    void NewProjectDialog::loadState()
    {
        QString parentDirectory;
        QString templateId = QStringLiteral("starter");
        if (settings_ != nullptr)
        {
            const QJsonObject state =
                    settings_->moduleState(QString::fromLatin1(kGeometryModuleId));
            parentDirectory = state.value(QStringLiteral("lastParentDirectory")).toString();
            templateId = state.value(QStringLiteral("lastTemplate")).toString(templateId);
        }
        if (!usableDirectory(parentDirectory)) { parentDirectory = defaultParentDirectory(); }
        parentDirectoryEdit_->setText(parentDirectory);
        if (resolutionCombo_->count() > 0) { resolutionCombo_->setCurrentIndex(0); }
        if (templateId == QStringLiteral("empty") && emptyTemplateRadio_ != nullptr)
        {
            emptyTemplateRadio_->setChecked(true);
        } else if (starterTemplateRadio_ != nullptr)
        {
            starterTemplateRadio_->setChecked(true);
        }
        updateTemplateNotes();
    }

    void NewProjectDialog::saveState()
    {
        if (settings_ == nullptr) { return; }
        QJsonObject state = settings_->moduleState(QString::fromLatin1(kGeometryModuleId));
        state.insert(QStringLiteral("lastParentDirectory"), projectDirectory());
        state.insert(QStringLiteral("lastTemplate"), templateId());
        settings_->setModuleState(QString::fromLatin1(kGeometryModuleId), state);
        saveDialogGeometry(*this, settings_, QString::fromLatin1(kGeometryModuleId));
    }

    void NewProjectDialog::validate()
    {
        const QString name = projectName();
        const QString id = projectId();
        const QString parent = projectDirectory();
        const QString path = projectPath();

        QString error;
        if (name.isEmpty())
        {
            error = translatedText(i18n_, "dialog.newProject.nameRequired",
                                   "Enter a project name.");
        } else if (id.isEmpty())
        {
            error = translatedText(i18n_, "dialog.newProject.idRequired", "Enter a project ID.");
        } else if (!QRegularExpression(QStringLiteral("^[a-z0-9_-]+$")).match(id).hasMatch())
        {
            error = translatedText(i18n_, "dialog.newProject.idInvalid",
                                   "The project ID may only contain a-z, 0-9, '_' and '-'.");
        } else if (parent.isEmpty())
        {
            error = translatedText(i18n_, "dialog.newProject.parentRequired",
                                   "Choose a parent folder.");
        } else
        {
            const QFileInfo parentInfo(parent);
            if (!parentInfo.exists() || !parentInfo.isDir())
            {
                error = translatedText(i18n_, "dialog.newProject.parentMissing",
                                       "The selected parent folder does not exist.");
            } else if (!path.isEmpty() && QFileInfo::exists(path))
            {
                error = translatedText(i18n_, "dialog.newProject.folderExists",
                                       "A folder named \"%1\" already exists in that directory.")
                        .arg(id);
            }
        }

        valid_ = error.isEmpty();
        if (errorLabel_ != nullptr)
        {
            errorLabel_->setText(error);
            errorLabel_->setVisible(!error.isEmpty());
            errorLabel_->setStyleSheet(
                QStringLiteral("color: %1;").arg(dialogs::dialogErrorColor(*this).name()));
        }
        if (createButton_ != nullptr) { createButton_->setEnabled(valid_); }
        updatePreview();
    }

    void NewProjectDialog::updatePreview()
    {
        if (previewLabel_ == nullptr) { return; }
        const QString path = projectPath();
        if (path.isEmpty())
        {
            previewLabel_->setText(translatedText(
                i18n_, "dialog.newProject.previewEmpty",
                "Choose a parent folder and a project id to see the project location."));
            return;
        }
        previewLabel_->setText(translatedText(i18n_, "dialog.newProject.preview",
                                              "Project folder: %1")
            .arg(QDir::toNativeSeparators(path)));
    }

    void NewProjectDialog::onNameEdited(const QString &text)
    {
        if (idEditedManually_ || updatingId_) { return; }
        updatingId_ = true;
        projectIdEdit_->setText(derivedProjectId(text));
        updatingId_ = false;
        validate();
    }

    void NewProjectDialog::onProjectIdEdited(const QString &)
    {
        if (updatingId_) { return; }
        idEditedManually_ = true;
        validate();
    }

    void NewProjectDialog::onBrowseParentDirectory()
    {
        const QString directory = QFileDialog::getExistingDirectory(
            this,
            translatedText(i18n_, "dialog.newProject.parentDirectory", "Parent folder"),
            parentDirectoryEdit_->text(), QFileDialog::ShowDirsOnly);
        if (!directory.isEmpty()) { parentDirectoryEdit_->setText(directory); }
    }

    QString NewProjectDialog::derivedProjectId(const QString &name) const
    {
        QString id;
        id.reserve(name.size());
        for (const QChar character: name)
        {
            const QChar lower = character.toLower();
            if (lower.isLetterOrNumber() && lower.unicode() < 0x80) { id.append(lower); } else if (
                lower == QLatin1Char('-') || lower == QLatin1Char('_')) { id.append(lower); } else if (lower.isSpace())
            {
                id.append(QLatin1Char('_'));
            }
        }
        while (id.startsWith(QLatin1Char('_'))) { id.remove(0, 1); }
        while (id.endsWith(QLatin1Char('_'))) { id.chop(1); }
        if (id.isEmpty()) { return QStringLiteral("project"); }
        return id;
    }

    void NewProjectDialog::accept()
    {
        validate();
        if (!valid_) { return; }
        saveState();
        QDialog::accept();
    }

    QString NewProjectDialog::projectDirectory() const
    {
        return parentDirectoryEdit_ == nullptr ? QString() : parentDirectoryEdit_->text().trimmed();
    }

    QString NewProjectDialog::projectPath() const
    {
        const QString directory = projectDirectory();
        const QString id = projectId();
        if (directory.isEmpty() || id.isEmpty()) { return {}; }
        return QDir(directory).filePath(id);
    }

    QString NewProjectDialog::projectName() const
    {
        return nameEdit_ == nullptr ? QString() : nameEdit_->text().trimmed();
    }

    QString NewProjectDialog::projectId() const
    {
        return projectIdEdit_ == nullptr ? QString() : projectIdEdit_->text().trimmed();
    }

    bool NewProjectDialog::vendorEngine() const
    {
        return vendorEngineCheck_ != nullptr && vendorEngineCheck_->isChecked();
    }

    int NewProjectDialog::logicalWidth() const
    {
        if (resolutionCombo_ == nullptr) { return 960; }
        return resolutionCombo_->currentData().toSize().width();
    }

    int NewProjectDialog::logicalHeight() const
    {
        if (resolutionCombo_ == nullptr) { return 720; }
        return resolutionCombo_->currentData().toSize().height();
    }

    QString NewProjectDialog::templateId() const
    {
        return emptyTemplateRadio_ != nullptr && emptyTemplateRadio_->isChecked()
                   ? QStringLiteral("empty")
                   : QStringLiteral("starter");
    }

    bool NewProjectDialog::isValid() const { return valid_; }
} // namespace vstg::designer

#include "app/dialogs/NewProjectDialog.hpp"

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
#include <QRegularExpression>
#include <QSize>
#include <QStandardPaths>
#include <QVBoxLayout>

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

        connect(&i18n_, &LanguageManager::localeChanged, this, [this] { retranslateUi(); });
        connect(this, &QDialog::finished, this, [this] { saveState(); });
    }

    NewProjectDialog::~NewProjectDialog() = default;

    void NewProjectDialog::buildUi()
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 14, 16, 14);
        layout->setSpacing(12);

        auto *identityGroup = new QGroupBox(this);
        binder_->bindGroupBox(identityGroup, "dialog.newProject.identityGroup", "Project name");
        auto *identityForm = new QFormLayout(identityGroup);
        identityForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        const QList<LanguageInfo> languages = LanguageManager::availableLanguages();
        for (const LanguageInfo &info: languages)
        {
            auto *nameEdit = new QLineEdit(identityGroup);
            nameEdit->setObjectName(QStringLiteral("npName:%1").arg(info.code));
            nameEdit->setPlaceholderText(info.nativeName);
            if (info.code == QStringLiteral("en"))
            {
                englishNameEdit_ = nameEdit;
                englishNameEdit_->setObjectName(QStringLiteral("npEnglishName"));
                connect(englishNameEdit_, &QLineEdit::textChanged, this,
                        &NewProjectDialog::onEnglishNameEdited);
            }
            localizedNameEdits_.insert(info.code, nameEdit);
            auto *nameLabel = new QLabel(info.nativeName, identityGroup);
            identityForm->addRow(nameLabel, nameEdit);
        }

        auto *projectIdLabel = new QLabel(identityGroup);
        binder_->bindLabel(projectIdLabel, "dialog.newProject.projectId", "Project ID");
        projectIdEdit_ = new QLineEdit(identityGroup);
        projectIdEdit_->setObjectName(QStringLiteral("npProjectId"));
        binder_->bind([this](const QString &text) { projectIdEdit_->setPlaceholderText(text); },
                      "dialog.newProject.projectIdPlaceholder", "lowercase-id");
        connect(projectIdEdit_, &QLineEdit::textChanged, this, &NewProjectDialog::onProjectIdEdited);
        identityForm->addRow(projectIdLabel, projectIdEdit_);
        layout->addWidget(identityGroup);

        auto *locationGroup = new QGroupBox(this);
        binder_->bindGroupBox(locationGroup, "dialog.newProject.locationGroup", "Location");
        auto *locationForm = new QFormLayout(locationGroup);
        locationForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto *parentLabel = new QLabel(locationGroup);
        binder_->bindLabel(parentLabel, "dialog.newProject.parentDirectory", "Parent directory");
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
                            "Vendor engine sources (self-building project)");
        optionsForm->addRow(QString(), vendorEngineCheck_);
        auto *vendorHint = new QLabel(optionsGroup);
        vendorHint->setWordWrap(true);
        binder_->bindLabel(vendorHint, "dialog.newProject.vendorEngineHint",
                           "Copies the engine sources into the project so it builds without the "
                           "Designer installation. Recommended for standalone builds.");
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
        binder_->bindLabel(
            templateNoteLabel_, "dialog.newProject.templateNote",
            "The project is generated from the standard STG template: project.vstg.json, a Content/ "
            "tree with a starter game.json/config/stage, a Source/ runtime, CMakeLists.txt and build "
            "scripts. The Designer opens the generated folder directly.");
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
        connect(buttonBox, &QDialogButtonBox::accepted, this, &NewProjectDialog::accept);
        connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addWidget(buttonBox);

        connect(browseButton_, &QPushButton::clicked, this,
                &NewProjectDialog::onBrowseParentDirectory);
        connect(parentDirectoryEdit_, &QLineEdit::textChanged, this, [this] { validate(); });

        setMinimumSize(620, 560);
        resize(680, 660);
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
        validate();
    }

    void NewProjectDialog::loadState()
    {
        QString parentDirectory;
        if (settings_ != nullptr)
        {
            const QJsonObject state =
                    settings_->moduleState(QString::fromLatin1(kGeometryModuleId));
            parentDirectory = state.value(QStringLiteral("lastParentDirectory")).toString();
        }
        if (!usableDirectory(parentDirectory)) { parentDirectory = defaultParentDirectory(); }
        parentDirectoryEdit_->setText(parentDirectory);
        if (resolutionCombo_->count() > 0) { resolutionCombo_->setCurrentIndex(0); }
    }

    void NewProjectDialog::saveState()
    {
        if (settings_ == nullptr) { return; }
        QJsonObject state = settings_->moduleState(QString::fromLatin1(kGeometryModuleId));
        state.insert(QStringLiteral("lastParentDirectory"), projectDirectory());
        settings_->setModuleState(QString::fromLatin1(kGeometryModuleId), state);
        saveDialogGeometry(*this, settings_, QString::fromLatin1(kGeometryModuleId));
    }

    void NewProjectDialog::validate()
    {
        const QString englishName = projectName();
        const QString id = projectId();
        const QString parent = projectDirectory();
        const QString path = projectPath();

        QString error;
        if (englishName.isEmpty())
        {
            error = translatedText(i18n_, "dialog.newProject.nameRequired",
                                   "Enter an English project name.");
        } else if (id.isEmpty())
        {
            error = translatedText(i18n_, "dialog.newProject.idRequired", "Enter a project id.");
        } else if (!QRegularExpression(QStringLiteral("^[a-z0-9_-]+$")).match(id).hasMatch())
        {
            error = translatedText(i18n_, "dialog.newProject.idInvalid",
                                   "The project id may only contain a-z, 0-9, '_' and '-'.");
        } else if (parent.isEmpty())
        {
            error = translatedText(i18n_, "dialog.newProject.parentRequired",
                                   "Choose a parent directory.");
        } else
        {
            const QFileInfo parentInfo(parent);
            if (!parentInfo.exists() || !parentInfo.isDir())
            {
                error = translatedText(i18n_, "dialog.newProject.parentMissing",
                                       "The selected parent directory does not exist.");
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
                "Choose a parent directory and a project id to see the project location."));
            return;
        }
        previewLabel_->setText(translatedText(i18n_, "dialog.newProject.preview",
                                              "Project folder: %1")
            .arg(QDir::toNativeSeparators(path)));
    }

    void NewProjectDialog::onEnglishNameEdited(const QString &text)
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
            translatedText(i18n_, "dialog.newProject.parentDirectory", "Parent directory"),
            parentDirectoryEdit_->text(), QFileDialog::ShowDirsOnly);
        if (!directory.isEmpty()) { parentDirectoryEdit_->setText(directory); }
    }

    QString NewProjectDialog::derivedProjectId(const QString &englishName) const
    {
        QString id;
        id.reserve(englishName.size());
        for (const QChar character: englishName)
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
        return englishNameEdit_ == nullptr ? QString() : englishNameEdit_->text().trimmed();
    }

    QString NewProjectDialog::projectId() const
    {
        return projectIdEdit_ == nullptr ? QString() : projectIdEdit_->text().trimmed();
    }

    QString NewProjectDialog::localizedName(const QString &locale) const
    {
        const QLineEdit *edit = localizedNameEdits_.value(locale, nullptr);
        return edit == nullptr ? QString() : edit->text().trimmed();
    }

    QMap<QString, QString> NewProjectDialog::localizedNames() const
    {
        QMap<QString, QString> names;
        const QList<LanguageInfo> languages = LanguageManager::availableLanguages();
        for (const LanguageInfo &info: languages)
        {
            const QString name = localizedName(info.code);
            if (!name.isEmpty() || info.code == QStringLiteral("en")) { names.insert(info.code, name); }
        }
        return names;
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

    QString NewProjectDialog::templateId() const { return QStringLiteral("standard"); }

    bool NewProjectDialog::isValid() const { return valid_; }
} // namespace vstg::designer

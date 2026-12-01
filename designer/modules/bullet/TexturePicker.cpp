#include "modules/bullet/TexturePicker.hpp"

#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QStringList>

#include "framework/canvas/CanvasManager.hpp"
#include "modules/bullet/BulletEditorSupport.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        constexpr const char *kTexturePrefix = "textures/";

        QString toContentPath(const QString &importedName)
        {
            if (importedName.isEmpty()) return {};
            if (importedName.startsWith(QLatin1String(kTexturePrefix))) return importedName;
            return QString::fromLatin1(kTexturePrefix) + importedName;
        }
    } // namespace

    QStringList importTexturesDialog(QWidget *dialogParent, const BulletEditorHost &host,
                                     QString *error)
    {
        if (!host.projectOpen())
        {
            const QString message = host.tr("bullet.texture.noProject",
                                            "Open a project before importing textures.");
            if (error != nullptr) *error = message;
            host.showStatus(message);
            return {};
        }
        const QString startDirectory = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        const QStringList files = QFileDialog::getOpenFileNames(
            dialogParent,
            host.tr("bullet.texture.importTitle", "Import bullet textures"),
            startDirectory,
            host.tr("bullet.texture.importFilter",
                    "Images (*.png *.jpg *.jpeg *.bmp *.tga)"));
        if (files.isEmpty()) return {};

        QStringList importedNames;
        QString importError;
        if (!host.project->importTexture(files, &importedNames, &importError))
        {
            if (error != nullptr) *error = importError;
            host.showError(host.tr("bullet.texture.importFailed", "Texture import failed"),
                           importError);
            return {};
        }
        if (host.assets != nullptr) host.assets->rebuild();
        if (host.canvas != nullptr) host.canvas->refreshProject();

        QStringList importedPaths;
        for (const QString &name: importedNames) { importedPaths.append(toContentPath(name)); }
        host.showStatus(host.tr("bullet.texture.imported", "Imported %1 texture(s).")
            .arg(importedPaths.size()));
        return importedPaths;
    }

    TexturePicker::TexturePicker(const BulletEditorHost &host, QWidget *parent)
        : QWidget(parent), host_(&host)
    {
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);

        combo_ = new QComboBox(this);
        combo_->setObjectName(QStringLiteral("bulletTextureCombo"));
        combo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo_->setMinimumContentsLength(14);
        layout->addWidget(combo_, 1);

        importButton_ = new QPushButton(this);
        importButton_->setObjectName(QStringLiteral("bulletTextureImport"));
        layout->addWidget(importButton_);

        connect(importButton_, &QPushButton::clicked, this, &TexturePicker::importTextures);
        connect(combo_, &QComboBox::currentIndexChanged, this, [this](int index)
        {
            Q_UNUSED(index);
            emit textureChanged(texture());
        });
        refresh();
    }

    TexturePicker::~TexturePicker() = default;

    void TexturePicker::refresh()
    {
        if (combo_ == nullptr) return;
        const QString previous = texture();
        const QSignalBlocker blocker(combo_);
        combo_->clear();
        combo_->addItem(host_ != nullptr
                            ? host_->tr("bullet.common.none", "(none)")
                            : QStringLiteral("(none)"),
                        QString());
        const QStringList textures =
                host_ != nullptr && host_->assets != nullptr ? host_->assets->textures() : QStringList();
        for (const QString &path: textures) { combo_->addItem(QDir::toNativeSeparators(path), path); }
        // Keep the previous selection when it still exists; otherwise keep it as a
        // manual entry so a stored path is never silently lost.
        int index = previous.isEmpty() ? 0 : -1;
        for (int i = 1; i < combo_->count(); ++i)
        {
            if (combo_->itemData(i).toString() == previous)
            {
                index = i;
                break;
            }
        }
        if (index < 0 && !previous.isEmpty())
        {
            combo_->addItem(previous, previous);
            index = combo_->count() - 1;
        }
        combo_->setCurrentIndex(index >= 0 ? index : 0);
        importButton_->setText(host_ != nullptr
                                   ? host_->tr("bullet.texture.import",
                                               "Import texture...")
                                   : QStringLiteral("Import texture..."));
    }

    QString TexturePicker::texture() const
    {
        if (combo_ == nullptr || combo_->currentIndex() < 0) return {};
        return combo_->currentData().toString();
    }

    void TexturePicker::setTexture(const QString &texture)
    {
        if (combo_ == nullptr) return;
        const QSignalBlocker blocker(combo_);
        if (texture.isEmpty())
        {
            combo_->setCurrentIndex(0);
            return;
        }
        for (int i = 0; i < combo_->count(); ++i)
        {
            if (combo_->itemData(i).toString() == texture)
            {
                combo_->setCurrentIndex(i);
                return;
            }
        }
        combo_->addItem(texture, texture);
        combo_->setCurrentIndex(combo_->count() - 1);
    }

    void TexturePicker::importTextures()
    {
        QString error;
        const QStringList imported = importTexturesDialog(this, host_ != nullptr ? *host_ : BulletEditorHost{},
                                                          &error);
        if (!error.isEmpty() || host_ == nullptr) return;
        refresh();
        if (!imported.isEmpty())
        {
            // Select the last imported texture so the import is immediately usable.
            setTexture(imported.last());
            emit texturesImported();
            emit textureChanged(texture());
        }
    }
} // namespace vstg::designer::bullet

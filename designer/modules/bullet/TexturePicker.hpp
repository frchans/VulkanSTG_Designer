#pragma once

// =============================================================================
// TexturePicker — content texture combo + "Import texture..." button.
//
// Lists the project's imported textures (AssetDatabase::textures(), which holds
// content-relative paths) and imports new files with a QFileDialog through
// Project::importTexture(), then refreshes the asset index and every open
// picker. The stored value is the content-relative path the engine loads.
// =============================================================================

#include <QString>
#include <QStringList>
#include <QWidget>

class QComboBox;
class QPushButton;

namespace vstg::designer::bullet
{
    struct BulletEditorHost;

    class TexturePicker : public QWidget
    {
        Q_OBJECT

    public:
        explicit TexturePicker(const BulletEditorHost &host, QWidget *parent = nullptr);

        ~TexturePicker() override;

        // Reloads the combo from the project's asset index (keeping the selection).
        void refresh();

        // Current content-relative texture path (empty when none).
        [[nodiscard]] QString texture() const;

        // Selects a texture without emitting textureChanged().
        void setTexture(const QString &texture);

        signals:
        // Emitted for user selection and after an import selected a new texture.


        void textureChanged(const QString &texture);

        // Emitted after one or more files were imported (asset lists were refreshed).
        void texturesImported();

    public
        slots:


        void importTextures();

    private:
        const BulletEditorHost *host_{nullptr};
        QComboBox *combo_{nullptr};
        QPushButton *importButton_{nullptr};
    };

    // Convenience: shared import routine used by TexturePicker and other panels.
    // Opens a file dialog, imports every chosen file into Content/textures and
    // returns the trimmed, sorted list of imported content-relative paths.
    QStringList importTexturesDialog(QWidget *dialogParent, const BulletEditorHost &host,
                                     QString *error = nullptr);
} // namespace vstg::designer::bullet

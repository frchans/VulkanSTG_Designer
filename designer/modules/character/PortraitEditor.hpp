#pragma once

// =============================================================================
// PortraitEditor — portrait and portrait-animation editing of the Character
// module ("character portrait editing").
//
//   * portraits list (expression id + localized label) with add / remove,
//   * expression inspector: id, localized label (5 locales), texture picker,
//     loop, scale, offset, anchorX / anchorY,
//   * frame animation editor: ordered frames of {texture, durationTicks} with
//     add / remove / reorder and a duration editor (an animation timeline strip),
//   * preview backdrop picker for the canvas portrait preview.
//
// The portrait itself is drawn by CharacterPreviewScene inside the single
// central Canvas; this widget never paints game content.
// =============================================================================

#include <QList>
#include <QString>
#include <QWidget>

#include "vstg/data/Types.hpp"

class QComboBox;
class QGroupBox;
class QListWidget;
class QPushButton;
class QSpinBox;

namespace vstg::designer
{
    struct EditorContext;
    class Project;
    class PropertyGrid;

    class PortraitEditor final : public QWidget
    {
        Q_OBJECT

    public:
        explicit PortraitEditor(EditorContext &context, QWidget *parent = nullptr);

        ~PortraitEditor() override;

        void setProject(Project *project);

        void setCharacter(const QString &characterId);

        void refresh();

        void retranslate();

        void setPortrait(int index);

        // Raises/focuses this panel (canvas click on the portrait).
        void focusExpression();

        [[nodiscard]] int currentIndex() const { return portraitIndex_; }

        void setPreviewBackdrop(const QString &backgroundId);

        [[nodiscard]] QString previewBackdrop() const { return backdropId_; }

        [[nodiscard]] QString currentTexture() const;

        // Used after an imported texture is copied into the project.
        void setCurrentTexture(const QString &texture);

        // Operations shared by the buttons and the module actions.
        void addPortrait();

        void addFrame();

        signals:


        void edited();

        void structureChanged();

        void portraitSelected(int index);

        void previewBackdropChanged(const QString &backgroundId);

        void importTextureRequested();

    private:
        [[nodiscard]] vstg::data::Character *character() const;

        [[nodiscard]] vstg::data::PortraitExpression *expression() const;

        [[nodiscard]] vstg::data::PortraitFrame *frame() const;

        void rebuildPortraitList();

        void rebuildGrid();

        void rebuildFrames();

        void updateFrameEditor();

        void rebuildFrameTextureCombo();

        void removePortrait();

        void removeFrame();

        void moveFrameUp();

        void moveFrameDown();

        void updateButtons();

        EditorContext *context_{nullptr};
        Project *project_{nullptr};
        QString characterId_{};
        QString backdropId_{};
        int portraitIndex_{-1};
        int frameIndex_{-1};
        QListWidget *portraitList_{nullptr};
        QPushButton *addPortraitButton_{nullptr};
        QPushButton *removePortraitButton_{nullptr};
        PropertyGrid *grid_{nullptr};
        QGroupBox *framesGroup_{nullptr};
        QListWidget *frameList_{nullptr};
        QPushButton *addFrameButton_{nullptr};
        QPushButton *removeFrameButton_{nullptr};
        QPushButton *upButton_{nullptr};
        QPushButton *downButton_{nullptr};
        QSpinBox *frameDuration_{nullptr};
        QComboBox *frameTexture_{nullptr};
        bool updating_{false};
    };
} // namespace vstg::designer

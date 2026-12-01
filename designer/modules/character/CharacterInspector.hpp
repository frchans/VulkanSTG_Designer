#pragma once

// =============================================================================
// CharacterInspector — the character-document inspector of the Character module.
//
// Character selector plus the document-wide fields: localized name (5 locales),
// role, player sprite / focus sprite textures, speed / focus speed / hitbox /
// lives / bombs, default in-game font and HUD name colour. Portrait editing
// lives in the PortraitEditor module panel.
// =============================================================================

#include <QString>
#include <QWidget>

#include "vstg/data/Types.hpp"

class QComboBox;

namespace vstg::designer
{
    struct EditorContext;
    class Project;
    class PropertyGrid;

    class CharacterInspector final : public QWidget
    {
        Q_OBJECT

    public:
        explicit CharacterInspector(EditorContext &context, QWidget *parent = nullptr);

        ~CharacterInspector() override;

        void setProject(Project *project);

        void setCharacter(const QString &characterId);

        void refresh();

        void retranslate();

        signals:


        void edited();

        void characterActivated(const QString &characterId);

    private:
        [[nodiscard]] vstg::data::Character *character() const;

        void rebuild();

        EditorContext *context_{nullptr};
        Project *project_{nullptr};
        QString characterId_{};
        QComboBox *characterCombo_{nullptr};
        PropertyGrid *grid_{nullptr};
        bool updating_{false};
    };
} // namespace vstg::designer

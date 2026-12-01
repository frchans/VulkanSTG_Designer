#pragma once

// =============================================================================
// ResolutionPresetTable — editor for GameConfig::resolutionPresets.
//
// One compact card per preset: localizable label (all five locales via the "…"
// dialog), logical width/height, simulateHighDpi flag and move/remove buttons.
// Every edit reports the complete new list through onChanged; the inspector
// writes it back into the GameConfig document (no parallel config format).
// =============================================================================

#include <QString>
#include <QWidget>

#include <functional>
#include <vector>

#include "vstg/data/Types.hpp"

class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace vstg::designer
{
    struct EditorContext;

    class ResolutionPresetTable final : public QWidget
    {
    public:
        explicit ResolutionPresetTable(EditorContext &context, QWidget *parent = nullptr);

        void retranslate();

        void setPresets(const std::vector<vstg::data::ResolutionPreset> &presets);

        [[nodiscard]] const std::vector<vstg::data::ResolutionPreset> &presets() const { return presets_; }

        std::function<void(const std::vector<vstg::data::ResolutionPreset> &)> onChanged;

    private:
        void rebuild();

        void emitChanged();

        void addPreset();

        void removePreset(int index);

        void movePreset(int index, int delta);

        void editLabel(int index);

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        EditorContext &context_;
        std::vector<vstg::data::ResolutionPreset> presets_;
        QScrollArea *scroll_{nullptr};
        QWidget *rowsHost_{nullptr};
        QVBoxLayout *rows_{nullptr};
        QPushButton *addButton_{nullptr};
        bool updating_{false};
    };
} // namespace vstg::designer

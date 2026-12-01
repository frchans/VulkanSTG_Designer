#pragma once

// =============================================================================
// ScreenLayoutEditor — Game Config tab for the game screen layout.
//
// A GameConfig layout composes the logical canvas out of the game playfield and
// an optional sidebar/HUD panel (Touhou-style right sidebar or PC-98-style bottom
// info bar). This editor offers
//   * the built-in preset chooser with painted preview swatches (the swatch and
//     its derived canvas size come from data::layoutMetrics),
//   * the full custom geometry editor: playfield rect, sidebar visibility/rect,
//     sidebar colour/texture/title, HUD overlay screen, default sidebar HUD and
//     frame border toggles.
//
// Editing any geometry switches the preset to "custom" and immediately re-detects
// an exact built-in match; applying a preset only changes geometry (via
// data::applyScreenLayoutPreset), so colours/title/overlay are kept.
//
// The editor works on a copy of GameScreenLayout and reports the full new layout
// through onChanged(); ConfigInspector writes it into the GameConfig document so
// dirty/save/undo integration stays in one place.
// =============================================================================

#include <QString>
#include <QWidget>

#include <functional>

#include "vstg/data/Types.hpp"

class QLabel;
class QPushButton;

namespace vstg::designer
{
    struct EditorContext;
    class ConfigLocalizedTextEdit;
    class LayoutPresetButton;
    class PropertyGrid;

    class ScreenLayoutEditor final : public QWidget
    {
    public:
        explicit ScreenLayoutEditor(EditorContext &context, QWidget *parent = nullptr);

        void retranslate();

        void setLayout(const vstg::data::GameScreenLayout &layout);

        [[nodiscard]] const vstg::data::GameScreenLayout &layout() const { return layout_; }

        std::function<void(const vstg::data::GameScreenLayout &)> onChanged;
        // "Sync the authored logical resolution to the playfield" button: the caller
        // updates GameConfig::logicalWidth/Height and rebuilds the panel.
        std::function<void()> onSyncLogicalRequested;

    private:
        enum PresetIndex
        {
            PresetFullCanvas = 0,
            PresetTouhouClassic,
            PresetTouhouWide,
            PresetPc98Classic,
            PresetCustom,
            PresetCount,
        };

        void buildUi();

        void rebuild();

        void rebuildGeometryGrid();

        void applyPreset(const QString &presetId);

        void mutate(const std::function<void(vstg::data::GameScreenLayout &)> &mutator);

        void normalizePreset();

        void refreshPresetSelection();

        void refreshInfoLabel();

        void refreshSidebarEnables();

        [[nodiscard]] int effectivePresetIndex() const;

        [[nodiscard]] QString presetIdForIndex(int index) const;

        [[nodiscard]] QString presetLabel(const QString &presetId) const;

        [[nodiscard]] QString presetDetail(const QString &presetId) const;

        [[nodiscard]] QStringList sidebarTextureChoices() const;

        [[nodiscard]] QStringList hudScreenChoices() const;

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        EditorContext &context_;
        vstg::data::GameScreenLayout layout_{};
        LayoutPresetButton *presetButtons_[PresetCount]{};
        QLabel *canvasInfo_{nullptr};
        QLabel *canvasDetail_{nullptr};
        PropertyGrid *geometryGrid_{nullptr};
        ConfigLocalizedTextEdit *titleEditor_{nullptr};
        QPushButton *syncLogicalButton_{nullptr};
        // Sidebar rows that are disabled while the sidebar is hidden.
        QWidget *sidebarEditors_[8]{};
        int sidebarEditorCount_{0};
        bool updating_{false};
    };
} // namespace vstg::designer

#pragma once

// =============================================================================
// ConfigInspector — the Game Config module's dock panel.
//
// Edits one GameConfig document at a time (normally "default"), grouped in five
// tabs:
//   Display   logical size, resolution mode + preset list, vsync, frame limit,
//             integer scaling,
//   Audio     master/music/sfx/voice volumes, BGM crossfade + fade ticks and the
//             BGM style switching rule table,
//   Input     allowPlayerRebinding, arrowKeyMode and the KeyBinding table with
//             the KeyCaptureButton primary/secondary slots,
//   Gameplay  lives / bombs / difficulty / hitbox / continues,
//   Startup   splash/title/story/stage/ending entry points and default font.
//
// Project level commands (create configuration, generate runtime summary) are
// emitted as signals and executed by ConfigModule.
// =============================================================================

#include <QString>
#include <QWidget>

#include <functional>
#include <vector>

class QComboBox;
class QLabel;
class QPushButton;
class QTabWidget;

namespace vstg::data
{
    struct GameConfig;
    class ContentDatabase;
}

namespace vstg::designer
{
    struct EditorContext;
    class BgmStyleTable;
    class KeyBindingTable;
    class PropertyGrid;
    class ResolutionPresetTable;
    class ScreenLayoutEditor;

    class ConfigInspector final : public QWidget
    {
        Q_OBJECT

    public:
        explicit ConfigInspector(EditorContext &context, QWidget *parent = nullptr);

        void retranslate();

        // Rebuilds the configuration combo from the ContentDatabase.
        void refreshDocuments();

        // Selects a configuration without emitting documentSelected().
        void selectDocument(const QString &id);

        // Rebuilds the tabs from the current document (call after external changes).
        void rebuild();

        // Status line under the tabs (runtime summary / errors).
        void setRuntimeStatus(const QString &text);

        [[nodiscard]] QString currentId() const { return currentId_; }

        signals:


        void documentSelected(const QString &id);

        void documentEdited(const QString &id);

        void createRequested();

        void generateRuntimeRequested();

    private:
        void buildUi();

        void clearTabs();

        void applyEdit(const std::function<void(vstg::data::GameConfig &)> &mutator);

        [[nodiscard]] vstg::data::GameConfig *current();

        [[nodiscard]] vstg::data::ContentDatabase *content();

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        void addHint(PropertyGrid *grid, const QString &text) const;

        EditorContext &context_;
        QComboBox *documentCombo_{nullptr};
        QPushButton *newButton_{nullptr};
        QTabWidget *tabs_{nullptr};
        QPushButton *generateButton_{nullptr};
        QLabel *statusLabel_{nullptr};
        ResolutionPresetTable *presets_{nullptr};
        ScreenLayoutEditor *layoutEditor_{nullptr};
        BgmStyleTable *bgmStyles_{nullptr};
        KeyBindingTable *bindings_{nullptr};
        QString currentId_{};
        bool updating_{false};
    };
} // namespace vstg::designer

#pragma once

// =============================================================================
// Shared widgets / helpers for the narrative feature modules
// (Screens 30, Story 40, Character 50).
//
// The three narrative editors all edit vstg::data documents whose user-visible
// strings are LocalizedText with the five shipped content locales. This header
// keeps that workflow in one place so every localized field in the Designer is
// authorable in en / zh-CN / zh-TW / ja / ko and looks the same everywhere.
//
// The header lives with the Screens module (the first narrative module in the
// registry) and is included by the Story and Character modules; it deliberately
// depends only on the frozen framework and engine headers.
// =============================================================================

#include <QColor>
#include <QList>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QUndoCommand>
#include <QWidget>

#include <array>
#include <functional>
#include <map>

#include "vstg/data/Types.hpp"

class QComboBox;
class QLineEdit;
class QTabWidget;
class QTextEdit;
class QDockWidget;

namespace vstg::designer
{
    class AssetDatabase;
    class LanguageManager;
    class Project;

    // -----------------------------------------------------------------------------
    // Constants and small conversions
    // -----------------------------------------------------------------------------

    // Content locale codes in editor display order (en, zh-CN, zh-TW, ja, ko).
    [[nodiscard]] QStringList contentLocales();

    // All five shipped content locales as std::string (same order as kLocales).
    [[nodiscard]] const std::array<std::string, 5> &contentLocaleCodes();

    // Resolve LocalizedText with the engine fallback rules (locale -> en -> first).
    [[nodiscard]] QString localizedText(const vstg::data::LocalizedText &text,
                                        const QString &locale);

    // Engine colour <-> QColor (float RGBA, alpha preserved).
    [[nodiscard]] QColor toQColor(const vstg::Color &color);

    [[nodiscard]] vstg::Color fromQColor(const QColor &color);

    // "main_menu" -> "Main menu" for combo fallbacks.
    [[nodiscard]] QString humanizeId(const QString &id);

    // Native locale name, e.g. "简体中文". Localized through the UI catalog first.
    [[nodiscard]] QString localeDisplayName(LanguageManager &i18n, const QString &code);

    // Very short native locale tag for compact tab strips: EN / 简 / 繁 / 日 / 한.
    [[nodiscard]] QString localeShortName(const QString &code);

    // -----------------------------------------------------------------------------
    // LocalizedTextEditor — tabbed editor for one LocalizedText value.
    //
    // Every shipped locale gets a tab, so all five are authorable even when the
    // document currently only carries English. Empty entries are dropped when the
    // value is read back (the engine falls back to English then to the first
    // authored entry); authored extra locales are preserved.
    //
    // setValue() is silent (no edited()); only user edits emit edited().
    // -----------------------------------------------------------------------------
    class LocalizedTextEditor : public QWidget
    {
        Q_OBJECT

    public:
        enum class Mode
        {
            Compact, // 5 tabs holding single-line edits, short locale tags
            SingleLine, // 5 tabs holding single-line edits, native locale names
            MultiLine, // 5 tabs holding multi-line text edits (story writing)
        };

        LocalizedTextEditor(LanguageManager &i18n, Mode mode, QWidget *parent = nullptr);

        ~LocalizedTextEditor() override;

        // Loads a value without emitting edited().
        void setValue(const vstg::data::LocalizedText &text);

        [[nodiscard]] vstg::data::LocalizedText value() const;

        void retranslate();

        // MultiLine only: minimum editor height in pixels (default 140).
        void setEditorHeight(int pixels);

        // Focuses the tab of `locale` (no-op when the locale is not shipped).
        void setActiveLocale(const QString &locale);

        // Focuses the editable widget of the current locale tab.
        void focusEditor();

        signals:


        void edited();

    private:
        void emitEdited();

        [[nodiscard]] QString tabLabel(const QString &code) const;

        LanguageManager *i18n_{nullptr};
        Mode mode_{Mode::SingleLine};
        QTabWidget *tabs_{nullptr};
        std::array<QLineEdit *, 5> lines_{};
        std::array<QTextEdit *, 5> texts_{};
        std::map<std::string, std::string> extras_{};
        bool updating_{false};
    };

    // -----------------------------------------------------------------------------
    // Reference pickers (content ids with localized display names)
    // -----------------------------------------------------------------------------
    struct RefEntry
    {
        QString id{};
        QString label{};
    };

    // Combo with a leading "(none)" entry (id "") followed by entries. Item data is
    // the content id, so ids never need parsing from the display text.
    QComboBox *makeReferenceCombo(QWidget *parent, const QList<RefEntry> &entries,
                                  const QString &current, const QString &emptyLabel);

    // Current content id selected in a combo built by makeReferenceCombo().
    [[nodiscard]] QString referenceComboId(const QComboBox *combo);

    // Editable reference combo for texture ids / content-relative texture paths:
    // selecting an indexed entry yields its path, typing free text yields the text.
    QComboBox *makeTextureCombo(QWidget *parent, const QList<RefEntry> &textures,
                                const QString &current, const QString &emptyLabel);

    [[nodiscard]] QString textureComboValue(const QComboBox *combo);

    // Content-derived entry lists (alphabetical by id, localized labels).
    [[nodiscard]] QList<RefEntry> backgroundEntries(const Project &project, const QString &locale);

    [[nodiscard]] QList<RefEntry> audioEntries(const Project &project, const QString &locale,
                                               const QList<vstg::data::AudioCategory> &categories,
                                               bool includeAllWhenEmpty);

    [[nodiscard]] QList<RefEntry> fontEntries(const Project &project, const QString &locale);

    [[nodiscard]] QList<RefEntry> textureEntries(AssetDatabase &assets);

    [[nodiscard]] QList<RefEntry> screenEntries(const Project &project, const QString &locale,
                                                int onlyKind = -1);

    [[nodiscard]] QList<RefEntry> storyEntries(const Project &project, const QString &locale);

    [[nodiscard]] QList<RefEntry> characterEntries(const Project &project, const QString &locale);

    // Authored logical playfield size: GameConfig (manifest.gameConfig, else the
    // first config) falling back to the GameManifest values, defaulting to 960x720.
    [[nodiscard]] QSize playfieldSize(const Project &project);

    // Active GameConfig (manifest.gameConfig, else the first config, else nullptr).
    [[nodiscard]] const vstg::data::GameConfig *activeGameConfig(const Project &project);

    // Canvas size derived from the active GameConfig's GameScreenLayout (bounding
    // box of playfield + visible sidebar); falls back to 960x720.
    [[nodiscard]] QSize canvasSize(const Project &project);

    // Active GameScreenLayout; full_canvas defaults when there is no GameConfig.
    [[nodiscard]] vstg::data::GameScreenLayout activeScreenLayout(const Project &project);

    // Playfield size of the active layout. Scenes that do not render the sidebar
    // (story / character previews) work at the authored playfield resolution.
    [[nodiscard]] QSize playfieldCanvasSize(const Project &project);

    // Snap a logical coordinate for canvas drags (1 px, or 10 px when coarse).
    [[nodiscard]] float snapCoordinate(float value, bool coarse);

    // Shows + raises the QDockWidget that hosts `widget` (if any) and focuses it.
    void raiseDockFor(QWidget * widget);

    // True when the keyboard focus is in a text/line/spin editor (so module-level
    // canvas undo must not steal Ctrl+Z from local text editing).
    [[nodiscard]] bool isTextEditingFocus();

    // One-shot undo command using before/after closures. Used by canvas drags so a
    // whole gesture commits as a single undo step (the shell edit.undo/redo actions
    // are bound to the module's QUndoStack while the module is active).
    class SnapshotCommand : public QUndoCommand
    {
    public:
        SnapshotCommand(const QString &text, std::function<void()> applyBefore,
                        std::function<void()> applyAfter, QUndoCommand *parent = nullptr);

        void undo() override;

        void redo() override;

    private:
        std::function<void()> applyBefore_;
        std::function<void()> applyAfter_;
    };
} // namespace vstg::designer

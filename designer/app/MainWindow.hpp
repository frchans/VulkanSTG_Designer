#pragma once

// =============================================================================
// MainWindow — the unified Designer shell.
//
//   ┌──────────────────────────────────────────────────────────────┐
//   │ Menu bar                                                     │
//   ├────┬─────────────────────────────────────────┬───────────────┤
//   │Rail│  Canvas header: editor · document ·      │  Inspector    │
//   │ 52 │  resolution · fullscreen                 │  (module)     │
//   │ px ├─────────────────────────────────────────┤  ── module    │
//   │    │                                         │  rail on top  │
//   │    │         CENTRAL VULKAN CANVAS           │               │
//   │    │    (the only game render surface)       │               │
//   │    ├─────────────────────────────────────────┤               │
//   │    │  Canvas footer: restart · play · step    │               │
//   ├────┴─────────────────────────────────────────┴───────────────┤
//   │ Timeline (module) │ Log │ Validation                     │
//   └──────────────────────────────────────────────────────────────┘
//
// The module switcher (one glyph button per editor) is docked at the top of the
// right-hand tab column, directly above the inspector docks it belongs with. The
// canvas header keeps the document identity plus the resolution quick picker and
// the fullscreen toggle; the playback transport sits in a slim footer directly
// under the canvas, where a video player would put it. Fullscreen Preview (F11)
// hides all chrome and shows the canvas only; the dedicated view.exitFullscreen
// action (Escape, window-scoped, enabled only in fullscreen) restores the saved
// shell state.
// =============================================================================

#include <QByteArray>
#include <QHash>
#include <QMainWindow>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <map>

#include "vstg/data/ContentDatabase.hpp"

class QAction;
class QActionGroup;
class QComboBox;
class QDockWidget;
class QEvent;
class QLabel;
class QMenu;
class QStackedWidget;
class QToolBar;
class QToolButton;
class QWidget;

namespace vstg::designer
{
    class DesignerApplication;
    class EditorModule;
    class LogPanel;
    class PathLabel;
    class ProjectPanel;
    class ValidationPanel;
    struct ValidationResult;

    class MainWindow : public QMainWindow
    {
        Q_OBJECT

    public:
        explicit MainWindow(DesignerApplication &app, QWidget *parent = nullptr);

        ~MainWindow() override;

        // Builds the shell, then the application finishes module initialization.
        void initialize();

        // Called by DesignerApplication after modules are initialized.
        void finalizeModules();

        // ---- Project lifecycle (delegated to DesignerApplication, which owns the
        // launcher / main-window session switch)
        void newProject();

        bool openProjectDialog();

        bool openProjectPath(const QString &path);

        void closeProject();

        void openRecentProject(const QString &path);

        // Asks for unsaved changes; `dialogParent` overrides the message box parent
        // (the launcher is the parent when the main window is hidden).
        bool confirmDiscardChanges(QWidget *dialogParent = nullptr);

        // Persists window geometry and dock layout (called before quitting).
        void saveShellState();

        // ---- Document routing
        void openDocument(vstg::data::DocumentType type, const QString &id);

        void createDocument(vstg::data::DocumentType type);

        void deleteDocument(vstg::data::DocumentType type, const QString &id);

        void importAssets(const QString &kind);

        // ---- Modules
        void activateModule(const QString &id);

        void refreshModuleSwitcher();

        // ---- Fullscreen preview
        // Toggles the dedicated canvas-only presentation: all docks, toolbars, the
        // menu bar, the status bar and the canvas header are hidden and the previous
        // shell state is restored exactly on exit. The checked state of
        // view.fullscreen stays in sync.
        void setFullscreenPreview(bool enabled);

        [[nodiscard]] bool fullscreenPreview() const { return fullscreenPreview_; }

        // ---- Feedback
        void showStatus(const QString &message, int timeoutMs = 5000);

        void showError(const QString &title, const QString &message);

        void appendLog(const QString &text);

        void retranslate();

    protected:
        void closeEvent(QCloseEvent *event) override;

        void changeEvent(QEvent *event) override;

        void showEvent(QShowEvent *event) override;

    private
        slots:


        void onProjectOpened();

        void onProjectClosed();

        void onProjectContentChanged();

        void onCanvasStatus(const QString &message);

        void onCanvasStats(double fps, int tick);

        void onBuildFinished(bool success, const QString &summary);

        void onValidateRequested();

    private:
        void createServicesContext();

        void createCanvas();

        QWidget *createCanvasHeader(QWidget *parent);

        QWidget *createCanvasFooter(QWidget *parent);

        void updateCanvasHeader();

        void onResolutionQuickActivated(int index);

        void createActions();

        void createMenus();

        void createToolbars();

        void createEditorRail();

        // Places the module switcher dock at the top of the right-hand column, above
        // the inspector tabs (deferred until the restored layout has been applied).
        void placeModuleDock();

        void createDocks();

        void createStatusBar();

        void connectFileActions();

        void connectCanvasActions();

        void connectProjectActions();

        void connectViewActions();

        void connectToolActions();

        void wireModuleActions();

        void updateWindowTitle();

        void updateRecentMenu();

        void updateProjectActionStates();

        void updateDockVisibility();

        void saveWindowState();

        void restoreWindowState();

        void showManual();

        void showQuickSwitch();

        void showResolutionTest();

        void showSettings();

        void showShortcutEditor();

        void showCheatSheet();

        void showAbout();

        // Project > Set game icon...: converts the picked image into the two files the
        // generated game uses (Content/game_icon.png + Source/game_icon.ico).
        void setGameIcon();

        // Module editors create their dock widgets lazily with the main window as
        // parent (EditorModule::inspectorWidget()/timelineWidget()/
        // extraPanelWidget()); only the active module's widgets are reparented into
        // the dock stacks. When a project is opened while the main window is still
        // hidden (launcher flow), Qt would show all those not-yet-docked widgets at
        // the window origin once the window becomes visible. This hides every module
        // widget that is not currently docked.
        void hideInactiveModulePanels();

        [[nodiscard]] QString projectRootForDialogs() const;

        [[nodiscard]] QString sanitizeId(const QString &text) const;

        // Module titles are dotted i18n keys; resolve them with a readable English
        // fallback derived from the module id so a missing catalog entry never shows
        // a raw "module.x.title" string.
        [[nodiscard]] QString localizedModuleTitle(const EditorModule *module) const;

        [[nodiscard]] QString localizedDockTitle(const EditorModule *module, const QString &key) const;

        [[nodiscard]] static QString moduleTitleFallback(const QString &id);

        DesignerApplication &app_;
        ProjectPanel *projectPanel_{nullptr};
        LogPanel *logPanel_{nullptr};
        ValidationPanel *validationPanel_{nullptr};
        QWidget *canvasWidget_{nullptr};
        QWidget *centralPlaceholder_{nullptr};

        QDockWidget *projectDock_{nullptr};
        QDockWidget *moduleDock_{nullptr};
        QDockWidget *inspectorDock_{nullptr};
        QDockWidget *timelineDock_{nullptr};
        QDockWidget *extraDock_{nullptr};
        QDockWidget *logDock_{nullptr};
        QDockWidget *validationDock_{nullptr};
        QStackedWidget *inspectorStack_{nullptr};
        QStackedWidget *timelineStack_{nullptr};
        QStackedWidget *extraStack_{nullptr};

        QToolBar *editorRail_{nullptr};
        QToolBar *canvasToolbar_{nullptr};
        QMenu *fileMenu_{nullptr};
        QMenu *editMenu_{nullptr};
        QMenu *viewMenu_{nullptr};
        QMenu *playbackMenu_{nullptr};
        QMenu *projectMenu_{nullptr};
        QMenu *recentMenu_{nullptr};
        QMenu *toolsMenu_{nullptr};
        QMenu *helpMenu_{nullptr};
        QActionGroup *moduleGroup_{nullptr};
        std::map<QString, QAction *> moduleActions_;

        // Central area: slim canvas header, the single Vulkan canvas and the playback
        // transport footer directly below it.
        QWidget *canvasContainer_{nullptr};
        QWidget *canvasHeader_{nullptr};
        QWidget *canvasFooter_{nullptr};
        QLabel *canvasGlyphLabel_{nullptr};
        QLabel *canvasEditorLabel_{nullptr};
        QLabel *canvasDocumentLabel_{nullptr};
        QLabel *canvasPreviewLabel_{nullptr};
        QToolButton *playPauseButton_{nullptr};
        QToolButton *stepButton_{nullptr};
        QToolButton *restartButton_{nullptr};
        QToolButton *fullscreenButton_{nullptr};
        QComboBox *resolutionQuickCombo_{nullptr};

        // Fullscreen preview state (restored exactly on exit).
        QAction *exitFullscreenAction_{nullptr};
        bool fullscreenPreview_{false};
        bool leavingFullscreen_{false};
        bool menuBarVisibleBeforeFullscreen_{true};
        bool statusBarVisibleBeforeFullscreen_{true};
        bool wasMaximizedBeforeFullscreen_{false};
        QByteArray windowStateBeforeFullscreen_;
        QHash<QDockWidget *, bool> dockVisibilityBeforeFullscreen_;
        QHash<QToolBar *, bool> toolbarVisibilityBeforeFullscreen_;
        QPointer<QWidget> focusBeforeFullscreen_;

        PathLabel *projectStatus_{nullptr};
        QLabel *moduleStatus_{nullptr};
        QLabel *canvasStatus_{nullptr};
        QLabel *fpsStatus_{nullptr};
    };
} // namespace vstg::designer

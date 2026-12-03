#pragma once

// =============================================================================
// LauncherWindow — the project welcome screen shown when no project session is
// open (JetBrains-IDE style: launcher + main editor window).
//
// Layout (960x640, 3:2, like a modern IDE welcome screen):
//
//   ┌────────────┬───────────────────────────────────────────────────────────┐
//   │ brand      │  Projects:  [New Project] [Open Project]                  │
//   │            │             [search projects]                             │
//   │ ▸ Projects │             ┌───────────────────────────────────────────┐  │
//   │   Settings │             │ ▶ project entry   path         ⋯ menu     │  │
//   │   About    │             └───────────────────────────────────────────┘  │
//   │            │  Settings:  embedded SettingsPanel (no second window)     │
//   │            │  About:     HelpCenter (manual + about inner sidebar)     │
//   └────────────┴───────────────────────────────────────────────────────────┘
//
// Behaviour
//   * The sidebar navigation is icon-only line art (SVG resources tinted to the
//     active theme) plus a label; the pages share one QStackedWidget.
//   * Each recent-project entry shows the project's display name, its folder and
//     metadata, and a three-dot context menu (open, reveal in file manager, copy
//     path, rename, remove from recent projects, delete project from disk).
//     Double-click opens.
//   * Delete Project permanently removes the project folder (including the folder
//     itself) after a confirmation; the command is also bound to Cmd+Delete on
//     macOS and Ctrl+D elsewhere while the Projects page is active.
//   * Project work is delegated to DesignerApplication (it owns the project,
//     unsaved-changes prompts and the switch to the main window). Closing the
//     launcher quits the application.
// =============================================================================

#include <QList>
#include <QString>
#include <QWidget>

class QButtonGroup;
class QCloseEvent;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QShortcut;
class QStackedWidget;
class QToolButton;
class QVBoxLayout;

namespace vstg::designer
{
    class DesignerApplication;
    class HelpCenter;
    class SettingsPanel;

    class LauncherWindow final : public QWidget
    {
        Q_OBJECT

    public:
        explicit LauncherWindow(DesignerApplication &app, QWidget *parent = nullptr);

        ~LauncherWindow() override;

        // Re-applies every translated text (locale switch).
        void retranslate();

        // Rebuilds the recent-project list from the persisted settings.
        void refreshProjects();

        // Shows one of the launcher pages by id: "projects", "settings" or "about"
        // (used by automation/documentation captures and by the DesignerApplication
        // startup restore). Unknown ids are ignored.
        void showPage(const QString &pageId);

        // Shows, raises and focuses the launcher. On first show it keeps the left
        // edge of the original 768-wide design and extends to the right (960x640).
        void present();

    protected:
        void closeEvent(QCloseEvent *event) override;

        void showEvent(QShowEvent *event) override;

    private:
        enum Page
        {
            ProjectsPage = 0,
            SettingsPage = 1,
            AboutPage = 2,
        };

        void buildUi();

        QWidget *buildSidebar(QWidget *parent);

        QWidget *buildProjectsPage(QWidget *parent);

        QWidget *buildSettingsPage(QWidget *parent);

        QWidget *buildAboutPage(QWidget *parent);

        void switchPage(int page);

        void rebuildProjectRows();

        void applyProjectFilter(const QString &needle);

        void updateRowSelection();

        void updateNavIcons();

        void updateRowIcons();

        void openProject(const QString &path);

        void showProjectMenu(const QString &path, const QPoint &globalPos);

        void renameProject(const QString &path);

        void revealProject(const QString &path);

        void copyProjectPath(const QString &path);

        void removeProject(const QString &path);

        // Deletes a project folder from disk after the confirmation prompt. The
        // project is also forgotten by the recent-projects list and the session
        // settings, and the launcher is refreshed.
        void deleteProject(const QString &path);

        // The launcher-wide shortcut deletes the selected project; it must not
        // steal the platform text-editing shortcut (Cmd+Delete) from the search
        // field, so it is disabled while a text input has focus and off the
        // Projects page.
        void updateDeleteShortcutState();

        // Places the window on the primary screen: the left edge takes the spot
        // the 768-wide launcher would occupy when centered, so widening only ever
        // grows the window to the right.
        void placeOnScreen();

        DesignerApplication &app_;

        // Sidebar
        QWidget *sidebar_{nullptr};
        QLabel *brandLogo_{nullptr};
        QLabel *brandName_{nullptr};
        QLabel *brandVersion_{nullptr};
        QWidget *navContainer_{nullptr};
        QToolButton *projectsNav_{nullptr};
        QToolButton *settingsNav_{nullptr};
        QToolButton *aboutNav_{nullptr};
        QButtonGroup *navGroup_{nullptr};

        QStackedWidget *pages_{nullptr};

        // Projects page
        QWidget *projectsPage_{nullptr};
        QPushButton *newProjectButton_{nullptr};
        QPushButton *openProjectButton_{nullptr};
        QLineEdit *searchEdit_{nullptr};
        QScrollArea *projectScroll_{nullptr};
        QWidget *projectList_{nullptr};
        QVBoxLayout *projectListLayout_{nullptr};
        QLabel *emptyLabel_{nullptr};
        QList<QWidget *> rows_{};
        QString selectedPath_{};
        QShortcut *deleteShortcut_{nullptr};

        // Settings page
        QWidget *settingsPage_{nullptr};
        SettingsPanel *settingsPanel_{nullptr};
        QPushButton *settingsApplyButton_{nullptr};
        QLabel *settingsStatusLabel_{nullptr};

        // About / help page
        QWidget *aboutPage_{nullptr};
        HelpCenter *helpCenter_{nullptr};

        bool placed_{false};
    };
} // namespace vstg::designer

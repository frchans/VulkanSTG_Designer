#include "app/MainWindow.hpp"

#include <QAction>
#include <QActionGroup>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSize>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTextBrowser>
#include <QTextEdit>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

#include "app/DesignerApplication.hpp"
#include "app/dialogs/AboutDialog.hpp"
#include "app/dialogs/NewProjectDialog.hpp"
#include "app/dialogs/ResolutionTestDialog.hpp"
#include "app/dialogs/SettingsDialog.hpp"
#include "app/dialogs/ShortcutCheatSheetDialog.hpp"
#include "app/dialogs/ShortcutEditorDialog.hpp"
#include "app/panels/LogPanel.hpp"
#include "app/panels/ProjectPanel.hpp"
#include "app/panels/ValidationPanel.hpp"
#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/ModuleRegistry.hpp"
#include "framework/project/BuildRunner.hpp"
#include "framework/project/Project.hpp"
#include "framework/settings/EditorSettings.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "framework/validation/ValidationService.hpp"
#include "framework/widgets/PathActions.hpp"

namespace vstg::designer
{
    namespace
    {
        QString contentTypeLabel(LanguageManager &i18n, vstg::data::DocumentType type)
        {
            return i18n.translate(AssetDatabase::typeTitleKey(type));
        }

        // Sends a standard editing key to the focused widget so Edit menu commands and
        // Edit shortcuts work uniformly in every text field of the application.
        void sendStandardKey(QKeySequence::StandardKey standard)
        {
            QWidget *focus = QApplication::focusWidget();
            if (focus == nullptr) return;
            const QList<QKeySequence> keys = QKeySequence::keyBindings(standard);
            if (keys.isEmpty()) return;
            const QKeySequence primary = keys.first();
            if (primary.isEmpty()) return;
            auto *event = new QKeyEvent(QEvent::KeyPress, primary[0].key(),
                                        primary[0].keyboardModifiers());
            QApplication::sendEvent(focus, event);
            QKeyEvent release(QEvent::KeyRelease, primary[0].key(), primary[0].keyboardModifiers());
            QApplication::sendEvent(focus, &release);
            delete event;
        }
    } // namespace

    MainWindow::MainWindow(DesignerApplication &app, QWidget *parent)
        : QMainWindow(parent), app_(app)
    {
        setObjectName(QStringLiteral("DesignerMainWindow"));
        setDockOptions(QMainWindow::AllowTabbedDocks | QMainWindow::AnimatedDocks |
                       QMainWindow::GroupedDragging);
        setUnifiedTitleAndToolBarOnMac(false);
        setMinimumSize(1100, 720);
        resize(1680, 1020);
        createServicesContext();
    }

    MainWindow::~MainWindow() = default;

    void MainWindow::createServicesContext()
    {
        EditorContext &context = app_.context();
        context.window = this;
        context.project = &app_.project();
        context.assets = &app_.assets();
        context.canvas = &app_.canvas();
        context.documents = &app_.documents();
        context.shortcuts = &app_.shortcuts();
        context.i18n = &app_.i18n();
        context.settings = &app_.settings();
        context.theme = &app_.theme();
        context.modules = &app_.modules();
        context.builder = &app_.builder();
        context.validation = &app_.validation();
        context.status = [this](const QString &message) { showStatus(message); };
        context.error = [this](const QString &title, const QString &message) { showError(title, message); };
        context.executeAction = [this](const QString &actionId)
        {
            if (QAction *action = app_.shortcuts().action(actionId)) { action->trigger(); }
        };
    }

    void MainWindow::initialize()
    {
        createActions();
        createMenus();
        createToolbars();
        createDocks();
        createCanvas();
        createStatusBar();
        connectFileActions();
        connectCanvasActions();
        connectProjectActions();
        connectViewActions();
        connectToolActions();
        QObject::connect(&app_.documents(), &DocumentManager::documentsChanged, this,
                         &MainWindow::updateCanvasHeader);
        QObject::connect(&app_.documents(), &DocumentManager::activeDocumentChanged, this,
                         [this](vstg::data::DocumentType, const QString &) { updateCanvasHeader(); });
        restoreWindowState();
        // The classic canvas toolbar is intentionally hidden (the slim canvas header
        // owns its quick controls); restoring a previously saved QMainWindow state
        // must not bring it back.
        if (canvasToolbar_ != nullptr) { canvasToolbar_->hide(); }
        // The editor rail used to be a vertical left toolbar. A QMainWindow state
        // saved by an older build would restore it there (or float it); re-dock it
        // deterministically as a horizontal top row after restoring the state.
        if (editorRail_ != nullptr)
        {
            removeToolBar(editorRail_);
            addToolBar(Qt::TopToolBarArea, editorRail_);
            editorRail_->setOrientation(Qt::Horizontal);
            editorRail_->setVisible(true);
            editorRail_->raise();
        }
        updateWindowTitle();
        updateDockVisibility();
        updateCanvasHeader();

        // Automation/diagnostic hook used by the GUI smoke test: optionally enter
        // Fullscreen Preview after startup (same path as F11) and leave it later via
        // the Escape action, so a scripted --ui-screenshot run can capture both the
        // fullscreen presentation and the exactly restored shell.
        if (!qEnvironmentVariableIsEmpty("VSTG_UI_FULLSCREEN_PREVIEW"))
        {
            QTimer::singleShot(1200, this, [this]() { setFullscreenPreview(true); });
            const int exitMilliseconds =
                    qEnvironmentVariableIntValue("VSTG_UI_FULLSCREEN_PREVIEW_EXIT_MS");
            if (exitMilliseconds > 0)
            {
                QTimer::singleShot(exitMilliseconds, this, [this]()
                {
                    if (exitFullscreenAction_ != nullptr) { exitFullscreenAction_->trigger(); } else
                    {
                        setFullscreenPreview(false);
                    }
                });
            }
        }
    }

    void MainWindow::createActions()
    {
        // All commands are created through the ShortcutManager so menus, toolbars,
        // shortcut display and customization share one source of truth.
        const QStringList ids = {
            QStringLiteral("file.newProject"), QStringLiteral("file.openProject"),
            QStringLiteral("file.save"), QStringLiteral("file.saveAll"),
            QStringLiteral("file.saveAs"), QStringLiteral("file.closeProject"),
            QStringLiteral("file.quit"), QStringLiteral("edit.undo"),
            QStringLiteral("edit.redo"), QStringLiteral("edit.cut"),
            QStringLiteral("edit.copy"), QStringLiteral("edit.paste"),
            QStringLiteral("edit.delete"), QStringLiteral("edit.find"),
            QStringLiteral("view.projectPanel"), QStringLiteral("view.inspectorPanel"),
            QStringLiteral("view.timelinePanel"), QStringLiteral("view.logPanel"),
            QStringLiteral("view.focusCanvas"), QStringLiteral("view.canvasGrid"),
            QStringLiteral("view.canvasSafeArea"), QStringLiteral("view.canvasScreenshot"),
            QStringLiteral("view.fullscreen"), QStringLiteral("playback.playPause"),
            QStringLiteral("playback.restart"), QStringLiteral("playback.step"),
            QStringLiteral("playback.seekStart"), QStringLiteral("playback.seekEnd"),
            QStringLiteral("project.validate"), QStringLiteral("project.build"),
            QStringLiteral("project.run"), QStringLiteral("project.cleanBuild"),
            QStringLiteral("project.package"), QStringLiteral("project.revealFolder"),
            QStringLiteral("project.importTexture"), QStringLiteral("project.importAudio"),
            QStringLiteral("project.importFont"), QStringLiteral("tools.settings"),
            QStringLiteral("tools.shortcutEditor"), QStringLiteral("tools.quickSwitch"),
            QStringLiteral("tools.resolutionTest"), QStringLiteral("help.manual"),
            QStringLiteral("help.shortcutCheatSheet"), QStringLiteral("help.about"),
        };
        for (const QString &id: ids) { app_.shortcuts().ensureAction(id, this); }
        // Play/pause is a toggle: checked == playing.
        if (QAction *playPause = app_.shortcuts().action(QStringLiteral("playback.playPause")))
        {
            playPause->setCheckable(true);
            playPause->setChecked(false);
        }
        for (const char *toggleId: {
                 "view.projectPanel", "view.inspectorPanel", "view.timelinePanel",
                 "view.logPanel", "view.fullscreen"
             })
        {
            if (QAction *action = app_.shortcuts().action(QString::fromLatin1(toggleId)))
            {
                action->setCheckable(true);
            }
        }
        // Dedicated Escape handler for Fullscreen Preview. Window-scoped and only
        // enabled while fullscreen, so Escape never closes dialogs unexpectedly.
        exitFullscreenAction_ = new QAction(tr("Exit Fullscreen Preview"), this);
        exitFullscreenAction_->setObjectName(QStringLiteral("view.exitFullscreen"));
        exitFullscreenAction_->setShortcut(QKeySequence(Qt::Key_Escape));
        exitFullscreenAction_->setShortcutContext(Qt::WindowShortcut);
        exitFullscreenAction_->setEnabled(false);
        addAction(exitFullscreenAction_);
        QObject::connect(exitFullscreenAction_, &QAction::triggered, this,
                         [this]() { setFullscreenPreview(false); });

        QObject::connect(&app_.shortcuts(), &ShortcutManager::shortcutsChanged, this,
                         [this]() { retranslate(); });
    }

    void MainWindow::createMenus()
    {
        LanguageManager &i18n = app_.i18n();
        fileMenu_ = menuBar()->addMenu(i18n.translate("menu.file", "&File"));
        fileMenu_->addAction(app_.shortcuts().action(QStringLiteral("file.newProject")));
        fileMenu_->addAction(app_.shortcuts().action(QStringLiteral("file.openProject")));
        recentMenu_ = fileMenu_->addMenu(i18n.translate("menu.file.recent", "Open &Recent"));
        updateRecentMenu();
        fileMenu_->addSeparator();
        fileMenu_->addAction(app_.shortcuts().action(QStringLiteral("file.save")));
        fileMenu_->addAction(app_.shortcuts().action(QStringLiteral("file.saveAll")));
        fileMenu_->addAction(app_.shortcuts().action(QStringLiteral("file.saveAs")));
        fileMenu_->addSeparator();
        fileMenu_->addAction(app_.shortcuts().action(QStringLiteral("file.closeProject")));
        fileMenu_->addSeparator();
        fileMenu_->addAction(app_.shortcuts().action(QStringLiteral("file.quit")));

        editMenu_ = menuBar()->addMenu(i18n.translate("menu.edit", "&Edit"));
        editMenu_->addAction(app_.shortcuts().action(QStringLiteral("edit.undo")));
        editMenu_->addAction(app_.shortcuts().action(QStringLiteral("edit.redo")));
        editMenu_->addSeparator();
        editMenu_->addAction(app_.shortcuts().action(QStringLiteral("edit.cut")));
        editMenu_->addAction(app_.shortcuts().action(QStringLiteral("edit.copy")));
        editMenu_->addAction(app_.shortcuts().action(QStringLiteral("edit.paste")));
        editMenu_->addAction(app_.shortcuts().action(QStringLiteral("edit.delete")));
        editMenu_->addSeparator();
        editMenu_->addAction(app_.shortcuts().action(QStringLiteral("edit.find")));

        viewMenu_ = menuBar()->addMenu(i18n.translate("menu.view", "&View"));
        viewMenu_->addAction(app_.shortcuts().action(QStringLiteral("view.projectPanel")));
        viewMenu_->addAction(app_.shortcuts().action(QStringLiteral("view.inspectorPanel")));
        viewMenu_->addAction(app_.shortcuts().action(QStringLiteral("view.timelinePanel")));
        viewMenu_->addAction(app_.shortcuts().action(QStringLiteral("view.logPanel")));
        viewMenu_->addSeparator();
        viewMenu_->addAction(app_.shortcuts().action(QStringLiteral("view.focusCanvas")));
        viewMenu_->addAction(app_.shortcuts().action(QStringLiteral("view.canvasGrid")));
        viewMenu_->addAction(app_.shortcuts().action(QStringLiteral("view.canvasSafeArea")));
        viewMenu_->addAction(app_.shortcuts().action(QStringLiteral("view.canvasScreenshot")));
        viewMenu_->addSeparator();
        viewMenu_->addAction(app_.shortcuts().action(QStringLiteral("view.fullscreen")));

        playbackMenu_ = menuBar()->addMenu(i18n.translate("menu.playback", "&Playback"));
        playbackMenu_->addAction(app_.shortcuts().action(QStringLiteral("playback.playPause")));
        playbackMenu_->addAction(app_.shortcuts().action(QStringLiteral("playback.restart")));
        playbackMenu_->addAction(app_.shortcuts().action(QStringLiteral("playback.step")));
        playbackMenu_->addSeparator();
        playbackMenu_->addAction(app_.shortcuts().action(QStringLiteral("playback.seekStart")));
        playbackMenu_->addAction(app_.shortcuts().action(QStringLiteral("playback.seekEnd")));

        projectMenu_ = menuBar()->addMenu(i18n.translate("menu.project", "&Project"));
        projectMenu_->addAction(app_.shortcuts().action(QStringLiteral("project.validate")));
        projectMenu_->addSeparator();
        projectMenu_->addAction(app_.shortcuts().action(QStringLiteral("project.build")));
        projectMenu_->addAction(app_.shortcuts().action(QStringLiteral("project.run")));
        projectMenu_->addAction(app_.shortcuts().action(QStringLiteral("project.cleanBuild")));
        projectMenu_->addAction(app_.shortcuts().action(QStringLiteral("project.package")));
        projectMenu_->addSeparator();
        projectMenu_->addAction(app_.shortcuts().action(QStringLiteral("project.revealFolder")));
        projectMenu_->addSeparator();
        projectMenu_->addAction(app_.shortcuts().action(QStringLiteral("project.importTexture")));
        projectMenu_->addAction(app_.shortcuts().action(QStringLiteral("project.importAudio")));
        projectMenu_->addAction(app_.shortcuts().action(QStringLiteral("project.importFont")));

        toolsMenu_ = menuBar()->addMenu(i18n.translate("menu.tools", "&Tools"));
        toolsMenu_->addAction(app_.shortcuts().action(QStringLiteral("tools.quickSwitch")));
        toolsMenu_->addAction(app_.shortcuts().action(QStringLiteral("tools.resolutionTest")));
        toolsMenu_->addSeparator();
        toolsMenu_->addAction(app_.shortcuts().action(QStringLiteral("tools.shortcutEditor")));
        toolsMenu_->addAction(app_.shortcuts().action(QStringLiteral("tools.settings")));

        helpMenu_ = menuBar()->addMenu(i18n.translate("menu.help", "&Help"));
        helpMenu_->addAction(app_.shortcuts().action(QStringLiteral("help.manual")));
        helpMenu_->addAction(app_.shortcuts().action(QStringLiteral("help.shortcutCheatSheet")));
        helpMenu_->addSeparator();
        helpMenu_->addAction(app_.shortcuts().action(QStringLiteral("help.about")));
    }

    void MainWindow::createToolbars()
    {
        createEditorRail();

        // The classic canvas toolbar is kept alive (it hosts CanvasManager's
        // resolution combo and the guide toggles) but hidden: the slim canvas header
        // now owns the quick controls. All of its commands remain in the View menu.
        canvasToolbar_ = app_.canvas().createToolbar(this, app_.shortcuts());
        addToolBar(Qt::TopToolBarArea, canvasToolbar_);
        canvasToolbar_->hide();
        QObject::connect(&app_.canvas(), &CanvasManager::settingsChanged, this, [this]()
        {
            if (QAction *grid = app_.shortcuts().action(QStringLiteral("view.canvasGrid")))
            {
                const QSignalBlocker blocker(grid);
                grid->setChecked(app_.canvas().displaySettings().showGrid);
            }
            if (QAction *safe = app_.shortcuts().action(QStringLiteral("view.canvasSafeArea")))
            {
                const QSignalBlocker blocker(safe);
                safe->setChecked(app_.canvas().displaySettings().showSafeArea);
            }
            updateCanvasHeader();
        });
    }

    void MainWindow::createEditorRail()
    {
        // Compact horizontal editor rail, above the central area. One checkable
        // glyph button per module (EditorModule::iconText()), exclusive group,
        // localized tooltip; the selected button gets a subtle accent edge from QSS.
        editorRail_ = new QToolBar(app_.i18n().translate("Editors", "Editors"), this);
        editorRail_->setObjectName(QStringLiteral("editorRail"));
        editorRail_->setMovable(false);
        editorRail_->setFloatable(false);
        editorRail_->setAllowedAreas(Qt::TopToolBarArea);
        editorRail_->setOrientation(Qt::Horizontal);
        editorRail_->setToolButtonStyle(Qt::ToolButtonTextOnly);
        editorRail_->setIconSize(QSize(16, 16));
        editorRail_->setFixedHeight(34);
        addToolBar(Qt::TopToolBarArea, editorRail_);

        moduleGroup_ = new QActionGroup(this);
        moduleGroup_->setExclusive(true);
    }

    void MainWindow::createDocks()
    {
        LanguageManager &i18n = app_.i18n();

        projectDock_ = new QDockWidget(i18n.translate("dock.project", "Project"), this);
        projectDock_->setObjectName(QStringLiteral("projectDock"));
        projectPanel_ = new ProjectPanel(&i18n, &app_.assets(), projectDock_);
        projectDock_->setWidget(projectPanel_);
        addDockWidget(Qt::LeftDockWidgetArea, projectDock_);
        QObject::connect(projectPanel_, &ProjectPanel::documentActivated, this,
                         [this](vstg::data::DocumentType type, const QString &id) { openDocument(type, id); });
        QObject::connect(projectPanel_, &ProjectPanel::createDocumentRequested, this,
                         [this](vstg::data::DocumentType type) { createDocument(type); });
        QObject::connect(projectPanel_, &ProjectPanel::deleteDocumentRequested, this,
                         [this](vstg::data::DocumentType type, const QString &id) { deleteDocument(type, id); });
        QObject::connect(projectPanel_, &ProjectPanel::importRequested, this,
                         [this](const QString &kind) { importAssets(kind); });
        QObject::connect(projectPanel_, &ProjectPanel::copyIdRequested, this,
                         [this](const QString &id) { showStatus(tr("Copied id: %1").arg(id), 2000); });
        QObject::connect(projectPanel_, &ProjectPanel::documentRenamed, this,
                         [this](vstg::data::DocumentType type, const QString &oldId,
                                const QString &newId)
                         {
                             app_.documents().renameDocument(type, oldId, newId, newId);
                             app_.assets().rebuild();
                             app_.canvas().refreshProject();
                             openDocument(type, newId);
                             showStatus(tr("Renamed %1 to %2").arg(oldId, newId), 3000);
                         });

        inspectorDock_ = new QDockWidget(i18n.translate("dock.inspector", "Inspector"), this);
        inspectorDock_->setObjectName(QStringLiteral("inspectorDock"));
        inspectorStack_ = new QStackedWidget(inspectorDock_);
        auto *inspectorPlaceholder = new QLabel(
            i18n.translate("dock.inspector.placeholder", "Select a document to edit its properties."),
            inspectorStack_);
        inspectorPlaceholder->setAlignment(Qt::AlignCenter);
        inspectorPlaceholder->setWordWrap(true);
        inspectorStack_->addWidget(inspectorPlaceholder);
        inspectorDock_->setWidget(inspectorStack_);
        addDockWidget(Qt::RightDockWidgetArea, inspectorDock_);

        extraDock_ = new QDockWidget(i18n.translate("dock.modulePanel", "Module Panel"), this);
        extraDock_->setObjectName(QStringLiteral("extraDock"));
        extraStack_ = new QStackedWidget(extraDock_);
        extraStack_->addWidget(new QLabel(
            i18n.translate("dock.modulePanel.placeholder", "No module panel."), extraStack_));
        extraDock_->setWidget(extraStack_);
        addDockWidget(Qt::RightDockWidgetArea, extraDock_);
        tabifyDockWidget(inspectorDock_, extraDock_);
        extraDock_->hide();

        timelineDock_ = new QDockWidget(i18n.translate("dock.timeline", "Timeline"), this);
        timelineDock_->setObjectName(QStringLiteral("timelineDock"));
        timelineStack_ = new QStackedWidget(timelineDock_);
        timelineStack_->addWidget(new QLabel(
            i18n.translate("dock.timeline.placeholder", "No timeline."), timelineStack_));
        timelineDock_->setWidget(timelineStack_);
        addDockWidget(Qt::BottomDockWidgetArea, timelineDock_);

        logPanel_ = new LogPanel(&i18n, this);
        logDock_ = new QDockWidget(i18n.translate("dock.log", "Build Log"), this);
        logDock_->setObjectName(QStringLiteral("logDock"));
        logDock_->setWidget(logPanel_);
        addDockWidget(Qt::BottomDockWidgetArea, logDock_);
        tabifyDockWidget(timelineDock_, logDock_);

        validationPanel_ = new ValidationPanel(&i18n, this);
        validationDock_ = new QDockWidget(i18n.translate("dock.validation", "Validation"), this);
        validationDock_->setObjectName(QStringLiteral("validationDock"));
        validationDock_->setWidget(validationPanel_);
        addDockWidget(Qt::BottomDockWidgetArea, validationDock_);
        tabifyDockWidget(logDock_, validationDock_);

        QObject::connect(validationPanel_, &ValidationPanel::validateRequested, this,
                         &MainWindow::onValidateRequested);
        QObject::connect(validationDock_, &QDockWidget::visibilityChanged, this, [this](bool visible)
        {
            updateDockVisibility();
            if (visible) validationPanel_->setProject(&app_.project());
        });

        resizeDocks({projectDock_, inspectorDock_}, {300, 380}, Qt::Horizontal);
        resizeDocks({timelineDock_}, {220}, Qt::Vertical);
    }

    void MainWindow::createCanvas()
    {
        app_.canvas().initialize(this);
        canvasWidget_ = app_.canvas().widget();

        // Central area = slim canvas header/tab strip + the single Vulkan canvas.
        canvasContainer_ = new QWidget(this);
        canvasContainer_->setObjectName(QStringLiteral("canvasContainer"));
        auto *centralLayout = new QVBoxLayout(canvasContainer_);
        centralLayout->setContentsMargins(0, 0, 0, 0);
        centralLayout->setSpacing(0);
        canvasHeader_ = createCanvasHeader(canvasContainer_);
        centralLayout->addWidget(canvasHeader_);
        centralLayout->addWidget(canvasWidget_, 1);
        setCentralWidget(canvasContainer_);

        QObject::connect(&app_.canvas(), &CanvasManager::statusMessage, this,
                         &MainWindow::onCanvasStatus);
        QObject::connect(&app_.canvas(), &CanvasManager::statsUpdated, this,
                         &MainWindow::onCanvasStats);
        QObject::connect(&app_.canvas(), &CanvasManager::previewChanged, this,
                         &MainWindow::updateCanvasHeader);
        CanvasDisplaySettings settings;
        settings.showGrid = app_.settings().canvasGrid();
        settings.showSafeArea = app_.settings().canvasSafeArea();
        settings.showFps = app_.settings().canvasFps();
        settings.vsync = app_.settings().canvasVsync();
        settings.logicalWidth = app_.settings().canvasLogicalWidth();
        settings.logicalHeight = app_.settings().canvasLogicalHeight();
        const QString scaling = app_.settings().canvasScaling();
        settings.scaling = scaling == QStringLiteral("stretch")
                               ? vstg::gfx::ContentScaling::Stretch
                               : scaling == QStringLiteral("integer")
                                     ? vstg::gfx::ContentScaling::IntegerScale
                                     : vstg::gfx::ContentScaling::Letterbox;
        app_.canvas().setDisplaySettings(settings);
        app_.canvas().setPaused(true);
        if (!app_.canvas().vulkanAvailable())
        {
            appendLog(tr("Vulkan is unavailable: %1\n").arg(app_.canvas().errorString()));
        }
    }

    QWidget *MainWindow::createCanvasHeader(QWidget *parent)
    {
        auto *header = new QWidget(parent);
        header->setObjectName(QStringLiteral("canvasHeader"));
        header->setFixedHeight(34);

        auto *row = new QHBoxLayout(header);
        row->setContentsMargins(10, 0, 8, 0);
        row->setSpacing(8);

        canvasGlyphLabel_ = new QLabel(header);
        canvasGlyphLabel_->setObjectName(QStringLiteral("canvasEditorGlyph"));
        canvasGlyphLabel_->setAlignment(Qt::AlignCenter);
        canvasGlyphLabel_->setFixedWidth(30);
        row->addWidget(canvasGlyphLabel_);

        canvasEditorLabel_ = new QLabel(header);
        canvasEditorLabel_->setObjectName(QStringLiteral("canvasEditorTitle"));
        canvasEditorLabel_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        row->addWidget(canvasEditorLabel_);

        auto *separator = new QWidget(header);
        separator->setObjectName(QStringLiteral("canvasHeaderSeparator"));
        separator->setFixedWidth(1);
        separator->setFixedHeight(16);
        row->addWidget(separator);

        canvasDocumentLabel_ = new QLabel(header);
        canvasDocumentLabel_->setObjectName(QStringLiteral("canvasDocumentName"));
        canvasDocumentLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        row->addWidget(canvasDocumentLabel_, 1);

        const auto headerButton = [header](const QString &glyph, const char *name)
        {
            auto *button = new QToolButton(header);
            button->setObjectName(QString::fromLatin1(name));
            button->setText(glyph);
            button->setAutoRaise(true);
            button->setCursor(Qt::PointingHandCursor);
            button->setToolButtonStyle(Qt::ToolButtonTextOnly);
            return button;
        };
        const auto actionToolTip = [this](const char *id)
        {
            if (QAction *action = app_.shortcuts().action(QString::fromLatin1(id))) { return action->toolTip(); }
            return QString();
        };

        restartButton_ = headerButton(QStringLiteral("\u21BA"), "canvasRestart");
        restartButton_->setToolTip(actionToolTip("playback.restart"));
        QObject::connect(restartButton_, &QToolButton::clicked, this, [this]()
        {
            if (QAction *action = app_.shortcuts().action(QStringLiteral("playback.restart")))
            {
                action->trigger();
            }
        });
        row->addWidget(restartButton_);

        playPauseButton_ = headerButton(QStringLiteral("\u25B6"), "canvasPlayPause");
        playPauseButton_->setToolTip(actionToolTip("playback.playPause"));
        QObject::connect(playPauseButton_, &QToolButton::clicked, this, [this]()
        {
            if (QAction *action = app_.shortcuts().action(QStringLiteral("playback.playPause")))
            {
                action->trigger();
            }
        });
        row->addWidget(playPauseButton_);

        stepButton_ = headerButton(QStringLiteral("\u23ED"), "canvasStep");
        stepButton_->setToolTip(actionToolTip("playback.step"));
        QObject::connect(stepButton_, &QToolButton::clicked, this, [this]()
        {
            if (QAction *action = app_.shortcuts().action(QStringLiteral("playback.step")))
            {
                action->trigger();
            }
        });
        row->addWidget(stepButton_);

        resolutionQuickCombo_ = new QComboBox(header);
        resolutionQuickCombo_->setObjectName(QStringLiteral("canvasResolutionCombo"));
        resolutionQuickCombo_->setToolTip(
            app_.i18n().translate("Simulated game resolution"));
        resolutionQuickCombo_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        resolutionQuickCombo_->setMinimumContentsLength(10);
        const struct
        {
            int width;
            int height;
        } quickPresets[] = {{960, 720}, {1280, 720}, {1920, 1080}};
        for (const auto &preset: quickPresets)
        {
            resolutionQuickCombo_->addItem(
                QStringLiteral("%1 \u00d7 %2").arg(preset.width).arg(preset.height),
                QSize(preset.width, preset.height));
        }
        resolutionQuickCombo_->addItem(app_.i18n().translate("Custom..."),
                                       QSize());
        QObject::connect(resolutionQuickCombo_, QOverload<int>::of(&QComboBox::activated), this,
                         &MainWindow::onResolutionQuickActivated);
        row->addWidget(resolutionQuickCombo_);

        fullscreenButton_ = headerButton(QStringLiteral("\u26F6"), "canvasFullscreen");
        QObject::connect(fullscreenButton_, &QToolButton::clicked, this, [this]()
        {
            if (QAction *action = app_.shortcuts().action(QStringLiteral("view.fullscreen")))
            {
                action->trigger();
            }
        });
        row->addWidget(fullscreenButton_);

        return header;
    }

    void MainWindow::updateCanvasHeader()
    {
        if (canvasHeader_ == nullptr) { return; }
        LanguageManager &i18n = app_.i18n();
        EditorModule *active = app_.modules().activeModule();
        canvasGlyphLabel_->setText(active == nullptr ? QString() : active->iconText());
        canvasEditorLabel_->setText(active == nullptr
                                        ? i18n.translate("No editor")
                                        : localizedModuleTitle(active));
        QString documentName;
        if (const OpenDocument *document = app_.documents().active())
        {
            documentName = document->name.isEmpty() ? document->id : document->name;
        }
        if (documentName.isEmpty() && active != nullptr) { documentName = active->currentDocumentName(); }
        canvasDocumentLabel_->setText(
            documentName.isEmpty() ? i18n.translate("No document") : documentName);

        const auto syncButton = [this](QToolButton *button, const char *actionId,
                                       const QString &fallbackGlyph)
        {
            if (button == nullptr) { return; }
            QAction *action = app_.shortcuts().action(QString::fromLatin1(actionId));
            if (action == nullptr) { return; }
            QString glyph = fallbackGlyph;
            if (QLatin1String(actionId) == QLatin1String("playback.playPause"))
            {
                glyph = action->isChecked() ? QStringLiteral("\u275A\u275A") : QStringLiteral("\u25B6");
            }
            button->setText(glyph);
            button->setToolTip(action->toolTip());
            button->setAccessibleName(action->text());
            button->setEnabled(action->isEnabled());
        };
        syncButton(playPauseButton_, "playback.playPause", QStringLiteral("\u25B6"));
        syncButton(stepButton_, "playback.step", QStringLiteral("\u23ED"));
        syncButton(restartButton_, "playback.restart", QStringLiteral("\u21BA"));

        if (fullscreenButton_ != nullptr)
        {
            if (QAction *action = app_.shortcuts().action(QStringLiteral("view.fullscreen")))
            {
                fullscreenButton_->setToolTip(action->toolTip());
                fullscreenButton_->setAccessibleName(action->text());
            }
        }

        if (resolutionQuickCombo_ != nullptr)
        {
            const CanvasDisplaySettings &display = app_.canvas().displaySettings();
            const QSignalBlocker blocker(resolutionQuickCombo_);
            int current = resolutionQuickCombo_->count() - 1; // "Custom..."
            for (int index = 0; index < resolutionQuickCombo_->count(); ++index)
            {
                const QSize size = resolutionQuickCombo_->itemData(index).toSize();
                if (size.width() == display.logicalWidth && size.height() == display.logicalHeight)
                {
                    current = index;
                    break;
                }
            }
            resolutionQuickCombo_->setCurrentIndex(current);
        }
    }

    void MainWindow::onResolutionQuickActivated(int index)
    {
        if (resolutionQuickCombo_ == nullptr || index < 0) { return; }
        const QSize size = resolutionQuickCombo_->itemData(index).toSize();
        if (size.isEmpty())
        {
            // "Custom..." opens the full resolution test panel.
            showResolutionTest();
            updateCanvasHeader();
            return;
        }
        CanvasDisplaySettings settings = app_.canvas().displaySettings();
        settings.logicalWidth = size.width();
        settings.logicalHeight = size.height();
        app_.canvas().setDisplaySettings(settings);
        app_.settings().setCanvasLogicalSize(size.width(), size.height());
        app_.settings().save();
        showStatus(tr("Canvas resolution: %1 \u00d7 %2").arg(size.width()).arg(size.height()), 2500);
        updateCanvasHeader();
    }

    void MainWindow::createStatusBar()
    {
        // The project path is a clickable PathLabel with its own open-folder button;
        // the empty state localizes itself on every language change.
        projectStatus_ = new PathLabel(this, &app_.i18n());
        projectStatus_->setObjectName(QStringLiteral("statusProjectPath"));
        moduleStatus_ = new QLabel(this);
        canvasStatus_ = new QLabel(this);
        fpsStatus_ = new QLabel(this);
        statusBar()->addWidget(projectStatus_, 1);
        statusBar()->addPermanentWidget(moduleStatus_);
        statusBar()->addPermanentWidget(canvasStatus_);
        statusBar()->addPermanentWidget(fpsStatus_);
        moduleStatus_->setText(QString());
        canvasStatus_->setText(QString());
        fpsStatus_->setText(QString());
    }

    void MainWindow::connectFileActions()
    {
        auto &shortcuts = app_.shortcuts();
        QObject::connect(shortcuts.action(QStringLiteral("file.newProject")), &QAction::triggered, this,
                         &MainWindow::newProject);
        QObject::connect(shortcuts.action(QStringLiteral("file.openProject")), &QAction::triggered, this,
                         [this]() { openProjectDialog(); });
        QObject::connect(shortcuts.action(QStringLiteral("file.save")), &QAction::triggered, this, [this]()
        {
            QString error;
            bool ok = true;
            if (app_.documents().active() != nullptr) { ok = app_.documents().saveActiveDocument(&error); } else if (
                EditorModule *module = app_.modules().activeModule()) { ok = module->saveCurrentDocument(&error); }
            if (!ok)
            {
                showError(tr("Save failed"), error);
                return;
            }
            showStatus(tr("Saved."), 2500);
        });
        QObject::connect(shortcuts.action(QStringLiteral("file.saveAll")), &QAction::triggered, this, [this]()
        {
            QString error;
            if (!app_.documents().saveAll(&error) || !app_.modules().saveAll(&error))
            {
                showError(tr("Save failed"), error);
                return;
            }
            if (!app_.project().saveAll(&error))
            {
                showError(tr("Save failed"), error);
                return;
            }
            showStatus(tr("All documents saved."), 3000);
        });
        QObject::connect(shortcuts.action(QStringLiteral("file.saveAs")), &QAction::triggered, this, [this]()
        {
            showStatus(tr("Documents are saved inside the project folder; use Save All to persist "
                           "every content file."),
                       6000);
        });
        QObject::connect(shortcuts.action(QStringLiteral("file.closeProject")), &QAction::triggered, this,
                         &MainWindow::closeProject);
        QObject::connect(shortcuts.action(QStringLiteral("file.quit")), &QAction::triggered, this,
                         [this]() { close(); });

        QObject::connect(shortcuts.action(QStringLiteral("edit.undo")), &QAction::triggered, this,
                         []() { sendStandardKey(QKeySequence::Undo); });
        QObject::connect(shortcuts.action(QStringLiteral("edit.redo")), &QAction::triggered, this,
                         []() { sendStandardKey(QKeySequence::Redo); });
        QObject::connect(shortcuts.action(QStringLiteral("edit.cut")), &QAction::triggered, this,
                         []() { sendStandardKey(QKeySequence::Cut); });
        QObject::connect(shortcuts.action(QStringLiteral("edit.copy")), &QAction::triggered, this,
                         []() { sendStandardKey(QKeySequence::Copy); });
        QObject::connect(shortcuts.action(QStringLiteral("edit.paste")), &QAction::triggered, this,
                         []() { sendStandardKey(QKeySequence::Paste); });
        QObject::connect(shortcuts.action(QStringLiteral("edit.delete")), &QAction::triggered, this,
                         []() { sendStandardKey(QKeySequence::Delete); });
        QObject::connect(shortcuts.action(QStringLiteral("edit.find")), &QAction::triggered, this, [this]()
        {
            if (projectDock_ != nullptr) projectDock_->raise();
            if (projectPanel_ != nullptr) projectPanel_->setFocus();
        });
    }

    void MainWindow::connectCanvasActions()
    {
        auto &shortcuts = app_.shortcuts();
        QAction *playPause = shortcuts.action(QStringLiteral("playback.playPause"));
        QObject::connect(playPause, &QAction::toggled, this,
                         [this](bool playing) { app_.canvas().setPaused(!playing); });
        QObject::connect(shortcuts.action(QStringLiteral("playback.restart")), &QAction::triggered, this,
                         [this]() { app_.canvas().restart(); });
        QObject::connect(shortcuts.action(QStringLiteral("playback.step")), &QAction::triggered, this,
                         [this]()
                         {
                             if (QAction *playPause = app_.shortcuts().action(
                                 QStringLiteral("playback.playPause"))) { playPause->setChecked(false); }
                             app_.canvas().stepOnce();
                         });
        QObject::connect(shortcuts.action(QStringLiteral("playback.seekStart")), &QAction::triggered,
                         this, [this]() { app_.canvas().seekToTick(0); });
        QObject::connect(shortcuts.action(QStringLiteral("playback.seekEnd")), &QAction::triggered, this,
                         [this]()
                         {
                             PreviewScene *scene = app_.canvas().previewScene();
                             app_.canvas().seekToTick(scene != nullptr ? scene->timelineLength() : 3600);
                         });
        QObject::connect(shortcuts.action(QStringLiteral("view.canvasScreenshot")), &QAction::triggered,
                         this, [this]()
                         {
                             const QString path = QFileDialog::getSaveFileName(
                                 this, tr("Save canvas screenshot"),
                                 QDir(projectRootForDialogs().isEmpty()
                                          ? QDir::homePath()
                                          : projectRootForDialogs())
                                 .filePath(QStringLiteral("canvas_%1.png")
                                     .arg(QDateTime::currentDateTime().toString(
                                         QStringLiteral("yyyyMMdd_hhmmss")))),
                                 QStringLiteral("PNG image (*.png)"));
                             if (path.isEmpty()) return;
                             if (app_.canvas().captureScreenshot(path))
                             {
                                 showStatus(tr("Screenshot saved: %1").arg(path), 4000);
                             } else
                             {
                                 showError(tr("Screenshot failed"),
                                           tr("The Vulkan canvas is not ready yet."));
                             }
                         });
    }

    void MainWindow::connectProjectActions()
    {
        auto &shortcuts = app_.shortcuts();
        QObject::connect(shortcuts.action(QStringLiteral("project.validate")), &QAction::triggered, this,
                         &MainWindow::onValidateRequested);
        QObject::connect(shortcuts.action(QStringLiteral("project.build")), &QAction::triggered, this,
                         [this]()
                         {
                             if (!app_.project().isOpen())
                             {
                                 showError(tr("Build"), tr("Open a project first."));
                                 return;
                             }
                             logDock_->raise();
                             app_.builder().setProject(&app_.project());
                             app_.builder().startBuild();
                         });
        QObject::connect(shortcuts.action(QStringLiteral("project.run")), &QAction::triggered, this,
                         [this]()
                         {
                             if (!app_.project().isOpen())
                             {
                                 showError(tr("Run"), tr("Open a project first."));
                                 return;
                             }
                             logDock_->raise();
                             app_.builder().setProject(&app_.project());
                             app_.builder().startRun();
                         });
        QObject::connect(shortcuts.action(QStringLiteral("project.cleanBuild")), &QAction::triggered,
                         this, [this]()
                         {
                             app_.builder().setProject(&app_.project());
                             app_.builder().startClean();
                         });
        QObject::connect(shortcuts.action(QStringLiteral("project.package")), &QAction::triggered, this,
                         [this]()
                         {
                             if (!app_.project().isOpen()) return;
                             showStatus(tr("Packaging uses the embedded vstg toolchain; run Build "
                                            "first, then use the toolchain CLI to create a .vstgpack."),
                                        7000);
                         });
        QObject::connect(shortcuts.action(QStringLiteral("project.revealFolder")), &QAction::triggered,
                         this, [this]()
                         {
                             const QString path = app_.project().rootPath();
                             if (path.isEmpty()) return;
                             QDesktopServices::openUrl(QUrl::fromLocalFile(path));
                         });
        QObject::connect(shortcuts.action(QStringLiteral("project.importTexture")), &QAction::triggered,
                         this, [this]() { importAssets(QStringLiteral("texture")); });
        QObject::connect(shortcuts.action(QStringLiteral("project.importAudio")), &QAction::triggered,
                         this, [this]() { importAssets(QStringLiteral("audio")); });
        QObject::connect(shortcuts.action(QStringLiteral("project.importFont")), &QAction::triggered,
                         this, [this]() { importAssets(QStringLiteral("font")); });

        QObject::connect(&app_.builder(), &BuildRunner::logAppended, this, &MainWindow::appendLog);
        QObject::connect(&app_.builder(), &BuildRunner::buildFinished, this,
                         &MainWindow::onBuildFinished);
        QObject::connect(&app_.project(), &Project::opened, this, &MainWindow::onProjectOpened);
        QObject::connect(&app_.project(), &Project::closed, this, &MainWindow::onProjectClosed);
        QObject::connect(&app_.project(), &Project::contentChanged, this,
                         &MainWindow::onProjectContentChanged);
    }

    void MainWindow::connectViewActions()
    {
        auto &shortcuts = app_.shortcuts();
        const auto bindDock = [this, &shortcuts](const char *actionId, QDockWidget *dock)
        {
            QAction *action = shortcuts.action(QString::fromLatin1(actionId));
            if (action == nullptr || dock == nullptr) return;
            QObject::connect(action, &QAction::toggled, dock, &QDockWidget::setVisible);
            QObject::connect(dock, &QDockWidget::visibilityChanged, this, [action](bool visible)
            {
                const QSignalBlocker blocker(action);
                action->setChecked(visible);
            });
        };
        bindDock("view.projectPanel", projectDock_);
        bindDock("view.inspectorPanel", inspectorDock_);
        bindDock("view.timelinePanel", timelineDock_);
        bindDock("view.logPanel", logDock_);

        QObject::connect(shortcuts.action(QStringLiteral("view.focusCanvas")), &QAction::triggered, this,
                         [this]()
                         {
                             if (canvasWidget_ != nullptr)
                             {
                                 canvasWidget_->setFocus();
                                 showStatus(tr("Canvas focused."), 1500);
                             }
                         });
        QObject::connect(shortcuts.action(QStringLiteral("view.canvasGrid")), &QAction::toggled, this,
                         [this](bool enabled)
                         {
                             CanvasDisplaySettings settings = app_.canvas().displaySettings();
                             settings.showGrid = enabled;
                             app_.canvas().setDisplaySettings(settings);
                             app_.settings().setCanvasGrid(enabled);
                         });
        QObject::connect(shortcuts.action(QStringLiteral("view.canvasSafeArea")), &QAction::toggled, this,
                         [this](bool enabled)
                         {
                             CanvasDisplaySettings settings = app_.canvas().displaySettings();
                             settings.showSafeArea = enabled;
                             app_.canvas().setDisplaySettings(settings);
                             app_.settings().setCanvasSafeArea(enabled);
                         });
        if (QAction *grid = shortcuts.action(QStringLiteral("view.canvasGrid")))
        {
            const QSignalBlocker blocker(grid);
            grid->setChecked(app_.settings().canvasGrid());
        }
        if (QAction *safe = shortcuts.action(QStringLiteral("view.canvasSafeArea")))
        {
            const QSignalBlocker blocker(safe);
            safe->setChecked(app_.settings().canvasSafeArea());
        }
        QObject::connect(shortcuts.action(QStringLiteral("view.fullscreen")), &QAction::toggled, this,
                         [this](bool fullscreen) { setFullscreenPreview(fullscreen); });
    }

    void MainWindow::connectToolActions()
    {
        auto &shortcuts = app_.shortcuts();
        QObject::connect(shortcuts.action(QStringLiteral("tools.settings")), &QAction::triggered, this,
                         &MainWindow::showSettings);
        QObject::connect(shortcuts.action(QStringLiteral("tools.shortcutEditor")), &QAction::triggered,
                         this, &MainWindow::showShortcutEditor);
        QObject::connect(shortcuts.action(QStringLiteral("tools.quickSwitch")), &QAction::triggered, this,
                         &MainWindow::showQuickSwitch);
        QObject::connect(shortcuts.action(QStringLiteral("tools.resolutionTest")), &QAction::triggered,
                         this, &MainWindow::showResolutionTest);
        QObject::connect(shortcuts.action(QStringLiteral("help.manual")), &QAction::triggered, this,
                         &MainWindow::showManual);
        QObject::connect(shortcuts.action(QStringLiteral("help.shortcutCheatSheet")),
                         &QAction::triggered, this, &MainWindow::showCheatSheet);
        QObject::connect(shortcuts.action(QStringLiteral("help.about")), &QAction::triggered, this,
                         &MainWindow::showAbout);
        QObject::connect(&app_.i18n(), &LanguageManager::localeChanged, this,
                         [this](const QString &) { retranslate(); });
    }

    void MainWindow::finalizeModules()
    {
        refreshModuleSwitcher();
        wireModuleActions();
        if (app_.project().isOpen()) { onProjectOpened(); }
        if (!app_.modules().modules().isEmpty()) { activateModule(app_.modules().modules().first()->id()); }
    }

    void MainWindow::refreshModuleSwitcher()
    {
        if (editorRail_ == nullptr || moduleGroup_ == nullptr) return;
        editorRail_->clear();
        moduleActions_.clear();
        for (QAction *action: moduleGroup_->actions())
        {
            moduleGroup_->removeAction(action);
            delete action;
        }
        for (EditorModule *module: app_.modules().modules())
        {
            const QString title = localizedModuleTitle(module);
            // Module identity glyph for the rail (EditorModule::iconText()); fall back
            // to an acronym of the localized title when a module supplies none.
            QString glyph = module->iconText().trimmed();
            if (glyph.isEmpty()) { glyph = moduleTitleFallback(module->id()).left(3).toUpper(); }
            auto *action = new QAction(glyph, this);
            action->setCheckable(true);
            action->setData(module->id());
            action->setToolTip(title);
            action->setStatusTip(title);
            moduleGroup_->addAction(action);
            editorRail_->addAction(action);
            moduleActions_[module->id()] = action;
            QObject::connect(action, &QAction::triggered, this, [this, id = module->id()]() { activateModule(id); });
        }
        if (EditorModule *active = app_.modules().activeModule())
        {
            const auto it = moduleActions_.find(active->id());
            if (it != moduleActions_.end())
            {
                const QSignalBlocker blocker(it->second);
                it->second->setChecked(true);
            }
        }
    }

    void MainWindow::wireModuleActions()
    {
        if (toolsMenu_ == nullptr) return;
        QMenu *modulesMenu = toolsMenu_->addMenu(app_.i18n().translate("menu.tools.modules", "Editor Tools"));
        for (EditorModule *module: app_.modules().modules())
        {
            const QList<QAction *> actions = module->moduleActions();
            if (actions.isEmpty()) continue;
            QMenu *menu = modulesMenu->addMenu(localizedModuleTitle(module));
            for (QAction *action: actions) { menu->addAction(action); }
        }
        if (modulesMenu->isEmpty()) modulesMenu->setEnabled(false);
    }

    void MainWindow::activateModule(const QString &id)
    {
        EditorModule *next = app_.modules().moduleById(id);
        if (next == nullptr) return;
        EditorModule *previous = app_.modules().activeModule();
        if (previous == next)
        {
            if (moduleActions_.count(id) > 0) moduleActions_[id]->setChecked(true);
            return;
        }
        if (previous != nullptr)
        {
            previous->onDeactivated();
            auto previousIt = moduleActions_.find(previous->id());
            if (auto *previousAction = previousIt == moduleActions_.end() ? nullptr : previousIt->second)
            {
                const QSignalBlocker blocker(previousAction);
                previousAction->setChecked(false);
            }
        }
        app_.modules().setActiveModule(next);
        // Swap dock content. Modules own their widgets; the QStackedWidget containers
        // only reparent them, so switching editors never deletes module state.
        if (inspectorDock_ != nullptr && inspectorStack_ != nullptr)
        {
            QWidget *inspector = next->inspectorWidget();
            if (inspector != nullptr)
            {
                if (inspectorStack_->indexOf(inspector) < 0) { inspectorStack_->addWidget(inspector); }
                inspectorStack_->setCurrentWidget(inspector);
                inspectorDock_->setWindowTitle(localizedDockTitle(next, next->inspectorTitleKey()));
                inspectorDock_->show();
                if (QAction *action = app_.shortcuts().action(QStringLiteral("view.inspectorPanel")))
                {
                    action->setChecked(true);
                }
            } else { inspectorStack_->setCurrentIndex(0); }
        }
        if (timelineDock_ != nullptr && timelineStack_ != nullptr)
        {
            QWidget *timeline = next->timelineWidget();
            if (timeline != nullptr)
            {
                if (timelineStack_->indexOf(timeline) < 0) { timelineStack_->addWidget(timeline); }
                timelineStack_->setCurrentWidget(timeline);
                timelineDock_->setWindowTitle(localizedDockTitle(next, next->timelineTitleKey()));
                timelineDock_->show();
                timelineDock_->raise();
                if (QAction *action = app_.shortcuts().action(QStringLiteral("view.timelinePanel")))
                {
                    action->setChecked(true);
                }
            } else { timelineDock_->hide(); }
        }
        if (extraDock_ != nullptr && extraStack_ != nullptr)
        {
            QWidget *extra = next->extraPanelWidget();
            if (extra != nullptr)
            {
                if (extraStack_->indexOf(extra) < 0) { extraStack_->addWidget(extra); }
                extraStack_->setCurrentWidget(extra);
                extraDock_->setWindowTitle(localizedDockTitle(next, next->extraPanelTitleKey()));
                extraDock_->show();
                extraDock_->raise();
            } else { extraDock_->hide(); }
        }
        if (moduleActions_.count(id) > 0)
        {
            const QSignalBlocker blocker(moduleActions_[id]);
            moduleActions_[id]->setChecked(true);
        }
        app_.canvas().setPreviewScene(next->previewScene());
        next->onActivated();
        moduleStatus_->setText(localizedModuleTitle(next));
        updateCanvasHeader();
        updateWindowTitle();
    }

    void MainWindow::updateDockVisibility()
    {
        if (QAction *action = app_.shortcuts().action(QStringLiteral("view.logPanel")))
        {
            const QSignalBlocker blocker(action);
            action->setChecked(logDock_ != nullptr && logDock_->isVisible());
        }
    }

    void MainWindow::newProject()
    {
        if (!confirmDiscardChanges()) return;
        NewProjectDialog dialog(app_.i18n(), this, &app_.settings());
        if (dialog.exec() != QDialog::Accepted) return;
        const QString parent = dialog.projectDirectory();
        const QString name = dialog.projectName();
        if (parent.isEmpty() || name.isEmpty()) return;
        QString directory = dialog.projectPath();
        if (directory.isEmpty()) { directory = QDir(parent).filePath(sanitizeId(name)); }
        if (QDir(directory).exists() && !QDir(directory).isEmpty())
        {
            const auto answer = QMessageBox::question(
                this, tr("Project exists"),
                tr("The folder already exists:\n%1\n\nCreate the project inside it anyway?").arg(directory));
            if (answer != QMessageBox::Yes) return;
        }
        logDock_->raise();
        appendLog(tr("Creating project: %1\n").arg(directory));
        QString error;
        if (!app_.project().create(directory, name, dialog.vendorEngine(), &error))
        {
            showError(tr("Project creation failed"), error);
            return;
        }
        app_.settings().addRecentProject(directory);
        app_.settings().save();
        updateRecentMenu();
        showStatus(tr("Project created: %1").arg(directory), 5000);
        onProjectOpened();
    }

    bool MainWindow::openProjectDialog()
    {
        const QString start = projectRootForDialogs().isEmpty()
                                  ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                                  : projectRootForDialogs();
        const QString directory = QFileDialog::getExistingDirectory(
            this, tr("Open VulkanSTG project"), start);
        if (directory.isEmpty()) return false;
        return openProjectPath(directory);
    }

    bool MainWindow::openProjectPath(const QString &path)
    {
        if (!confirmDiscardChanges()) return false;
        QString error;
        if (!app_.project().open(path, &error))
        {
            showError(tr("Could not open project"), error);
            return false;
        }
        app_.settings().addRecentProject(app_.project().rootPath());
        app_.settings().save();
        updateRecentMenu();
        onProjectOpened();
        return true;
    }

    void MainWindow::openRecentProject(const QString &path)
    {
        if (QFileInfo::exists(path)) { openProjectPath(path); } else
        {
            app_.settings().removeRecentProject(path);
            app_.settings().save();
            updateRecentMenu();
            showError(tr("Project not found"), path);
        }
    }

    void MainWindow::updateRecentMenu()
    {
        if (recentMenu_ == nullptr) return;
        recentMenu_->clear();
        const QStringList recent = app_.settings().recentProjects();
        if (recent.isEmpty())
        {
            QAction *empty = recentMenu_->addAction(tr("(no recent projects)"));
            empty->setEnabled(false);
            return;
        }
        for (const QString &path: recent)
        {
            QAction *action = recentMenu_->addAction(path);
            QObject::connect(action, &QAction::triggered, this,
                             [this, path]() { openRecentProject(path); });
        }
        recentMenu_->addSeparator();
        QAction *clear = recentMenu_->addAction(tr("Clear recent list"));
        QObject::connect(clear, &QAction::triggered, this, [this]()
        {
            for (const QString &path: app_.settings().recentProjects()) { app_.settings().removeRecentProject(path); }
            app_.settings().save();
            updateRecentMenu();
        });
    }

    void MainWindow::onProjectOpened()
    {
        Project &project = app_.project();
        app_.assets().setProject(&project);
        projectPanel_->refresh();
        validationPanel_->setProject(&project);
        app_.canvas().setProjectServices(&project.content(), project.contentRootPath(),
                                         app_.i18n().locale());
        app_.builder().setProject(&project);
        for (EditorModule *module: app_.modules().modules()) { module->onProjectOpened(); }
        app_.documents().closeAll();
        updateWindowTitle();
        updateRecentMenu();
        updateProjectActionStates();
        projectStatus_->setPath(project.rootPath());
        showStatus(tr("Project opened: %1").arg(project.name()), 4000);
        refreshModuleSwitcher();
        // Select the first stage (or the first document) so the canvas shows content.
        const QList<AssetEntry> stages =
                app_.assets().entries(vstg::data::DocumentType::Stage);
        if (!stages.isEmpty()) { openDocument(vstg::data::DocumentType::Stage, stages.first().id); } else
        {
            const QList<EditorModule *> modules = app_.modules().modules();
            if (!modules.isEmpty()) activateModule(modules.first()->id());
        }
    }

    void MainWindow::onProjectClosed()
    {
        for (EditorModule *module: app_.modules().modules()) { module->onProjectClosed(); }
        app_.documents().closeAll();
        app_.canvas().setProjectServices(nullptr, QString(), app_.i18n().locale());
        projectPanel_->refresh();
        validationPanel_->clear();
        updateWindowTitle();
        updateProjectActionStates();
        projectStatus_->setPath(QString());
        showStatus(tr("Project closed."), 2500);
    }

    void MainWindow::onProjectContentChanged()
    {
        app_.assets().rebuild();
        projectPanel_->refresh();
        app_.canvas().refreshProject();
        updateWindowTitle();
    }

    void MainWindow::updateProjectActionStates()
    {
        const bool open = app_.project().isOpen();
        static const char *projectIds[] = {
            "file.save", "file.saveAll", "file.closeProject", "project.validate",
            "project.build", "project.run", "project.cleanBuild", "project.package",
            "project.revealFolder", "project.importTexture", "project.importAudio",
            "project.importFont", "playback.playPause", "playback.restart", "playback.step",
            "playback.seekStart", "playback.seekEnd", "view.canvasScreenshot",
        };
        for (const char *id: projectIds)
        {
            if (QAction *action = app_.shortcuts().action(QString::fromLatin1(id))) { action->setEnabled(open); }
        }
    }

    void MainWindow::closeProject()
    {
        if (!confirmDiscardChanges()) return;
        app_.project().close();
    }

    bool MainWindow::confirmDiscardChanges()
    {
        if (closingAfterPrompt_) return true;
        const bool dirtyDocuments = app_.documents().hasUnsavedChanges();
        const bool dirtyModules = app_.modules().hasUnsavedChanges();
        if (!dirtyDocuments && !dirtyModules) return true;
        const auto answer = QMessageBox::warning(
            this, tr("Unsaved changes"),
            tr("There are unsaved changes in the open project.\n\nSave them before continuing?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (answer == QMessageBox::Cancel) return false;
        if (answer == QMessageBox::Discard) return true;
        QString error;
        if (!app_.documents().saveAll(&error) || !app_.modules().saveAll(&error) ||
            !app_.project().saveAll(&error))
        {
            showError(tr("Save failed"), error);
            return false;
        }
        return true;
    }

    void MainWindow::openDocument(vstg::data::DocumentType type, const QString &id)
    {
        if (!app_.project().isOpen()) return;
        EditorModule *module = app_.modules().moduleForDocument(type);
        if (module == nullptr)
        {
            showError(tr("No editor"), tr("No module can edit this document type."));
            return;
        }
        if (!module->openDocument(type, id))
        {
            showError(tr("Open failed"),
                      tr("The document could not be opened:\n%1 / %2")
                      .arg(contentTypeLabel(app_.i18n(), type), id));
            return;
        }
        activateModule(module->id());
        app_.documents().openDocument(type, id,
                                      app_.assets().displayName(type, id, app_.i18n().locale()),
                                      module, [module](QString *error) { return module->saveCurrentDocument(error); });
        projectPanel_->selectDocument(type, id);
        app_.canvas().setPreviewScene(module->previewScene());
        app_.canvas().refreshProject();
        updateCanvasHeader();
    }

    void MainWindow::createDocument(vstg::data::DocumentType type)
    {
        if (!app_.project().isOpen()) return;
        const QString id = app_.assets().suggestNewId(type);
        QString error;
        if (!app_.project().createContentDocument(type, id, &error))
        {
            showError(tr("Could not create document"), error);
            return;
        }
        onProjectContentChanged();
        openDocument(type, id);
        showStatus(tr("Created %1: %2").arg(contentTypeLabel(app_.i18n(), type), id), 3000);
    }

    void MainWindow::deleteDocument(vstg::data::DocumentType type, const QString &id)
    {
        if (!app_.project().isOpen()) return;
        const QStringList usages = app_.assets().usagesOf(type, id);
        QString message = tr("Delete \"%1\"?\n\nThis removes the document file from the project.")
                .arg(id);
        if (!usages.isEmpty())
        {
            message += tr("\n\nIt is still referenced by:\n%1").arg(usages.join(QLatin1Char('\n')));
        }
        if (QMessageBox::question(this, tr("Delete document"), message) != QMessageBox::Yes) { return; }
        QString error;
        if (!app_.project().deleteContentDocument(type, id, &error))
        {
            showError(tr("Delete failed"), error);
            return;
        }
        app_.documents().closeDocument(type, id);
        onProjectContentChanged();
        showStatus(tr("Deleted %1").arg(id), 3000);
    }

    void MainWindow::importAssets(const QString &kind)
    {
        if (!app_.project().isOpen())
        {
            showError(tr("Import"), tr("Open a project first."));
            return;
        }
        QString filter;
        QString title;
        if (kind == QStringLiteral("texture"))
        {
            filter = tr("Images (*.png *.jpg *.jpeg *.bmp *.tga)");
            title = tr("Import textures");
        } else if (kind == QStringLiteral("audio"))
        {
            filter = tr("Audio (*.wav *.mp3 *.ogg *.flac)");
            title = tr("Import audio");
        } else
        {
            filter = tr("Fonts (*.ttf *.otf *.ttc)");
            title = tr("Import fonts");
        }
        const QStringList files = QFileDialog::getOpenFileNames(this, title, QDir::homePath(), filter);
        if (files.isEmpty()) return;
        QStringList imported;
        QString error;
        bool ok = false;
        if (kind == QStringLiteral("texture")) { ok = app_.project().importTexture(files, &imported, &error); } else if
        (kind == QStringLiteral("audio")) { ok = app_.project().importAudio(files, true, &imported, &error); } else
        {
            ok = app_.project().importFont(files, &imported, &error);
        }
        if (!ok)
        {
            showError(tr("Import failed"), error);
            return;
        }
        onProjectContentChanged();
        showStatus(tr("Imported: %1").arg(imported.join(QStringLiteral(", "))), 5000);
    }

    void MainWindow::onValidateRequested()
    {
        if (!app_.project().isOpen())
        {
            showError(tr("Validate"), tr("Open a project first."));
            return;
        }
        const ValidationResult result = app_.validation().validateProject(&app_.project());
        validationPanel_->setProject(&app_.project());
        validationPanel_->showResult(result);
        validationDock_->raise();
        if (result.valid)
        {
            showStatus(tr("Content is valid (%1 files checked).").arg(result.filesChecked), 4000);
        } else { showStatus(tr("Validation found %1 errors.").arg(result.errorCount), 6000); }
    }

    void MainWindow::onBuildFinished(bool success, const QString &summary)
    {
        appendLog(summary + QLatin1Char('\n'));
        if (success) { showStatus(summary, 6000); } else { showError(tr("Build failed"), summary); }
    }

    void MainWindow::onCanvasStatus(const QString &message)
    {
        if (canvasStatus_ != nullptr) canvasStatus_->setText(message);
    }

    void MainWindow::onCanvasStats(double fps, int tick)
    {
        if (fpsStatus_ != nullptr) { fpsStatus_->setText(tr("%1 fps · tick %2").arg(fps, 0, 'f', 0).arg(tick)); }
    }

    void MainWindow::showStatus(const QString &message, int timeoutMs) { statusBar()->showMessage(message, timeoutMs); }

    void MainWindow::showError(const QString &title, const QString &message)
    {
        QMessageBox::critical(this, title, message.isEmpty() ? tr("Unknown error.") : message);
    }

    void MainWindow::appendLog(const QString &text) { if (logPanel_ != nullptr) { logPanel_->append(text); } }

    void MainWindow::showManual()
    {
        const QString path = DesignerApplication::manualPath();
        QFile file(path);
        QString markdown;
        if (file.open(QIODevice::ReadOnly)) { markdown = QString::fromUtf8(file.readAll()); } else
        {
            markdown = tr("# Operation Manual\n\nThe manual was not found at:\n\n`%1`\n\n"
                        "Build the project from a full checkout to include `docs/OPERATION_MANUAL.md`.")
                    .arg(path);
        }
        auto *dialog = new QDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(tr("VulkanSTG Designer — Operation Manual"));
        dialog->resize(1000, 760);
        auto *layout = new QVBoxLayout(dialog);
        auto *browser = new QTextBrowser(dialog);
        browser->setOpenExternalLinks(true);
        browser->setMarkdown(markdown);
        layout->addWidget(browser, 1);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
        layout->addWidget(buttons);
        QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
        dialog->show();
    }

    void MainWindow::showQuickSwitch()
    {
        auto *dialog = new QDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(tr("Quick switch"));
        dialog->resize(560, 520);
        auto *layout = new QVBoxLayout(dialog);
        auto *search = new QLineEdit(dialog);
        search->setPlaceholderText(tr("Type to filter documents..."));
        layout->addWidget(search);
        auto *list = new QListWidget(dialog);
        list->setUniformItemSizes(true);
        layout->addWidget(list, 1);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dialog);
        layout->addWidget(buttons);
        QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
        QObject::connect(list, &QListWidget::itemActivated, dialog, &QDialog::accept);
        for (vstg::data::DocumentType type: app_.assets().documentTypes())
        {
            for (const AssetEntry &entry: app_.assets().entries(type))
            {
                auto *item = new QListWidgetItem(
                    QStringLiteral("%1  ·  %2  (%3)")
                    .arg(contentTypeLabel(app_.i18n(), type), entry.name, entry.id));
                item->setData(Qt::UserRole, static_cast<int>(type));
                item->setData(Qt::UserRole + 1, entry.id);
                list->addItem(item);
            }
        }
        QObject::connect(search, &QLineEdit::textChanged, dialog, [list](const QString &text)
        {
            for (int index = 0; index < list->count(); ++index)
            {
                QListWidgetItem *item = list->item(index);
                item->setHidden(!item->text().contains(text, Qt::CaseInsensitive));
            }
        });
        if (list->count() > 0) list->setCurrentRow(0);
        dialog->show();
        dialog->setFocus();
        search->setFocus();
        QObject::connect(dialog, &QDialog::accepted, this, [this, list]()
        {
            QListWidgetItem *item = list->currentItem();
            if (item == nullptr) return;
            const auto type = static_cast<vstg::data::DocumentType>(item->data(Qt::UserRole).toInt());
            const QString id = item->data(Qt::UserRole + 1).toString();
            openDocument(type, id);
        });
    }

    void MainWindow::showResolutionTest()
    {
        ResolutionTestDialog dialog(app_.canvas(), app_.i18n(), this, &app_.settings());
        dialog.exec();
        CanvasDisplaySettings settings = app_.canvas().displaySettings();
        app_.settings().setCanvasLogicalSize(settings.logicalWidth, settings.logicalHeight);
        switch (settings.scaling)
        {
            case vstg::gfx::ContentScaling::Stretch: app_.settings().setCanvasScaling(QStringLiteral("stretch"));
                break;
            case vstg::gfx::ContentScaling::IntegerScale: app_.settings().setCanvasScaling(QStringLiteral("integer"));
                break;
            case vstg::gfx::ContentScaling::Letterbox: default: app_.settings().setCanvasScaling(
                    QStringLiteral("letterbox"));
                break;
        }
        app_.settings().save();
    }

    void MainWindow::showSettings()
    {
        SettingsDialog dialog(app_.settings(), app_.i18n(), app_.theme(), &app_.canvas(), this,
                              &app_.shortcuts());
        if (dialog.exec() != QDialog::Accepted) return;
        app_.settings().save();
        app_.i18n().setLocale(app_.settings().language());
        app_.theme().apply(*qApp, app_.settings().theme());
        CanvasDisplaySettings settings = app_.canvas().displaySettings();
        settings.showGrid = app_.settings().canvasGrid();
        settings.showSafeArea = app_.settings().canvasSafeArea();
        settings.showFps = app_.settings().canvasFps();
        settings.vsync = app_.settings().canvasVsync();
        app_.canvas().setDisplaySettings(settings);
        retranslate();
        showStatus(tr("Settings applied."), 3000);
    }

    void MainWindow::showShortcutEditor()
    {
        ShortcutEditorDialog dialog(app_.shortcuts(), app_.i18n(), app_.settings(), this);
        dialog.exec();
        retranslate();
    }

    void MainWindow::showCheatSheet()
    {
        ShortcutCheatSheetDialog dialog(app_.shortcuts(), app_.i18n(), this, &app_.settings());
        dialog.exec();
    }

    void MainWindow::showAbout()
    {
        AboutDialog dialog(&app_.canvas(), this, &app_.i18n(), &app_.settings());
        dialog.exec();
    }

    QString MainWindow::projectRootForDialogs() const { return app_.project().rootPath(); }

    QString MainWindow::sanitizeId(const QString &text) const
    {
        QString result;
        for (const QChar character: text)
        {
            if (character.isLetterOrNumber()) { result.append(character); } else if (
                character == QLatin1Char(' ') || character == QLatin1Char('-') ||
                character == QLatin1Char('_')) { result.append(QLatin1Char('_')); }
        }
        result = result.toLower();
        while (result.contains(QStringLiteral("__"))) { result.replace(QStringLiteral("__"), QStringLiteral("_")); }
        while (result.startsWith(QLatin1Char('_')) || result.endsWith(QLatin1Char('_')))
        {
            if (result.startsWith(QLatin1Char('_'))) result.remove(0, 1);
            if (result.endsWith(QLatin1Char('_'))) result.chop(1);
        }
        return result.isEmpty() ? QStringLiteral("untitled_project") : result;
    }

    QString MainWindow::moduleTitleFallback(const QString &id)
    {
        static const std::map<QString, QString> names = {
            {QStringLiteral("stage"), QStringLiteral("Stage Editor")},
            {QStringLiteral("danmaku"), QStringLiteral("Danmaku Editor")},
            {QStringLiteral("screens"), QStringLiteral("Screens & Splash")},
            {QStringLiteral("story"), QStringLiteral("Story & Endings")},
            {QStringLiteral("character"), QStringLiteral("Characters & Portraits")},
            {QStringLiteral("audio"), QStringLiteral("Audio Library")},
            {QStringLiteral("fonts"), QStringLiteral("Game Fonts")},
            {QStringLiteral("config"), QStringLiteral("Game Config")},
            {QStringLiteral("bullet"), QStringLiteral("Bullet Designer")},
        };
        const auto it = names.find(id);
        return it == names.end() ? id : it->second;
    }

    QString MainWindow::localizedModuleTitle(const EditorModule *module) const
    {
        if (module == nullptr) return {};
        return app_.i18n().translate(module->titleKey(), moduleTitleFallback(module->id()));
    }

    QString MainWindow::localizedDockTitle(const EditorModule *module, const QString &key) const
    {
        if (module == nullptr || key.isEmpty()) return {};
        return app_.i18n().translate(key, localizedModuleTitle(module));
    }

    void MainWindow::updateWindowTitle()
    {
        QString title = tr("VulkanSTG Designer");
        if (app_.project().isOpen())
        {
            title = tr("%1 — VulkanSTG Designer").arg(app_.project().name());
            if (app_.documents().hasUnsavedChanges()) title.prepend(QStringLiteral("* "));
        }
        setWindowTitle(title);
        updateCanvasHeader();
    }

    void MainWindow::retranslate()
    {
        app_.shortcuts().retranslateActions();
        if (moduleGroup_ != nullptr) { moduleGroup_->setExclusive(true); }
        LanguageManager &i18n = app_.i18n();
        if (fileMenu_ != nullptr) fileMenu_->setTitle(i18n.translate("menu.file", "&File"));
        if (editMenu_ != nullptr) editMenu_->setTitle(i18n.translate("menu.edit", "&Edit"));
        if (viewMenu_ != nullptr) viewMenu_->setTitle(i18n.translate("menu.view", "&View"));
        if (playbackMenu_ != nullptr)
            playbackMenu_->setTitle(i18n.translate("menu.playback", "&Playback"));
        if (projectMenu_ != nullptr)
            projectMenu_->setTitle(i18n.translate("menu.project", "&Project"));
        if (toolsMenu_ != nullptr) toolsMenu_->setTitle(i18n.translate("menu.tools", "&Tools"));
        if (helpMenu_ != nullptr) helpMenu_->setTitle(i18n.translate("menu.help", "&Help"));
        if (projectDock_ != nullptr) projectDock_->setWindowTitle(i18n.translate("dock.project", "Project"));
        if (inspectorDock_ != nullptr)
            inspectorDock_->setWindowTitle(i18n.translate("dock.inspector", "Inspector"));
        if (timelineDock_ != nullptr)
            timelineDock_->setWindowTitle(i18n.translate("dock.timeline", "Timeline"));
        if (logDock_ != nullptr) logDock_->setWindowTitle(i18n.translate("dock.log", "Build Log"));
        if (validationDock_ != nullptr)
            validationDock_->setWindowTitle(i18n.translate("dock.validation", "Validation"));
        if (extraDock_ != nullptr)
            extraDock_->setWindowTitle(i18n.translate("dock.modulePanel", "Module Panel"));
        if (projectPanel_ != nullptr) projectPanel_->retranslate();
        if (validationPanel_ != nullptr) validationPanel_->retranslate();
        refreshModuleSwitcher();
        updateWindowTitle();
        if (moduleStatus_ != nullptr) { moduleStatus_->setText(localizedModuleTitle(app_.modules().activeModule())); }
        // Fullscreen Preview label: the action id is "action.fullscreen", whose
        // derived English label is "Fullscreen"; the shell exposes the clearer
        // "Fullscreen Preview" wording (localized via the catalogs).
        if (QAction *fullscreen = app_.shortcuts().action(QStringLiteral("view.fullscreen")))
        {
            const QString previewLabel =
                    i18n.translate("Fullscreen Preview", "Fullscreen Preview");
            fullscreen->setText(previewLabel);
            const QString hint = app_.shortcuts().shortcutText(QStringLiteral("view.fullscreen"));
            fullscreen->setToolTip(hint.isEmpty()
                                       ? previewLabel
                                       : QStringLiteral("%1 (%2)").arg(previewLabel, hint));
        }
        if (exitFullscreenAction_ != nullptr)
        {
            exitFullscreenAction_->setText(
                i18n.translate("Exit Fullscreen Preview", "Exit Fullscreen Preview"));
        }
        if (EditorModule *active = app_.modules().activeModule()) { activateModule(active->id()); }
        updateCanvasHeader();
    }

    void MainWindow::restoreWindowState()
    {
        QSettings settings;
        settings.beginGroup(QStringLiteral("window"));
        const QByteArray geometry = settings.value(QStringLiteral("geometry")).toByteArray();
        if (!geometry.isEmpty()) restoreGeometry(geometry);
        const QByteArray state = settings.value(QStringLiteral("state")).toByteArray();
        if (!state.isEmpty()) restoreState(state);
        settings.endGroup();
    }

    void MainWindow::saveWindowState()
    {
        QSettings settings;
        settings.beginGroup(QStringLiteral("window"));
        settings.setValue(QStringLiteral("geometry"), saveGeometry());
        // If the shell is somehow still fullscreen (closeEvent leaves it first), keep
        // the pre-fullscreen dock/toolbar layout instead of persisting the bare
        // canvas-only one.
        settings.setValue(QStringLiteral("state"),
                          fullscreenPreview_ ? windowStateBeforeFullscreen_ : saveState());
        settings.endGroup();
    }

    void MainWindow::setFullscreenPreview(bool enabled)
    {
        QAction *fullscreenAction = app_.shortcuts().action(QStringLiteral("view.fullscreen"));
        if (enabled == fullscreenPreview_)
        {
            // Keep the menu/toolbar action in sync when the state already matches.
            if (fullscreenAction != nullptr)
            {
                const QSignalBlocker blocker(fullscreenAction);
                fullscreenAction->setChecked(enabled);
            }
            return;
        }
        if (enabled)
        {
            // Remember the exact chrome state: docks, toolbars, menu/status bar,
            // maximized state, dock layout and keyboard focus.
            windowStateBeforeFullscreen_ = saveState();
            dockVisibilityBeforeFullscreen_.clear();
            for (QDockWidget *dock: findChildren<QDockWidget *>())
            {
                dockVisibilityBeforeFullscreen_.insert(dock, dock->isVisible());
            }
            toolbarVisibilityBeforeFullscreen_.clear();
            for (QToolBar *toolbar: findChildren<QToolBar *>())
            {
                toolbarVisibilityBeforeFullscreen_.insert(toolbar, toolbar->isVisible());
            }
            menuBarVisibleBeforeFullscreen_ = menuBar() != nullptr && menuBar()->isVisible();
            statusBarVisibleBeforeFullscreen_ = statusBar() != nullptr && statusBar()->isVisible();
            wasMaximizedBeforeFullscreen_ = isMaximized();
            focusBeforeFullscreen_ = QApplication::focusWidget();

            fullscreenPreview_ = true;
            if (fullscreenAction != nullptr)
            {
                const QSignalBlocker blocker(fullscreenAction);
                fullscreenAction->setChecked(true);
            }
            if (exitFullscreenAction_ != nullptr) { exitFullscreenAction_->setEnabled(true); }
            for (auto it = dockVisibilityBeforeFullscreen_.cbegin();
                 it != dockVisibilityBeforeFullscreen_.cend(); ++it) { it.key()->hide(); }
            for (auto it = toolbarVisibilityBeforeFullscreen_.cbegin();
                 it != toolbarVisibilityBeforeFullscreen_.cend(); ++it) { it.key()->hide(); }
            if (menuBar() != nullptr) menuBar()->hide();
            if (statusBar() != nullptr) statusBar()->hide();
            if (canvasHeader_ != nullptr) canvasHeader_->hide();
            showFullScreen();
            if (canvasWidget_ != nullptr) canvasWidget_->setFocus(Qt::OtherFocusReason);
        } else
        {
            fullscreenPreview_ = false;
            leavingFullscreen_ = true;
            if (exitFullscreenAction_ != nullptr) { exitFullscreenAction_->setEnabled(false); }
            showNormal();
            if (wasMaximizedBeforeFullscreen_) { showMaximized(); }
            restoreState(windowStateBeforeFullscreen_);
            for (auto it = dockVisibilityBeforeFullscreen_.cbegin();
                 it != dockVisibilityBeforeFullscreen_.cend(); ++it) { it.key()->setVisible(it.value()); }
            for (auto it = toolbarVisibilityBeforeFullscreen_.cbegin();
                 it != toolbarVisibilityBeforeFullscreen_.cend(); ++it) { it.key()->setVisible(it.value()); }
            if (menuBar() != nullptr) menuBar()->setVisible(menuBarVisibleBeforeFullscreen_);
            if (statusBar() != nullptr) statusBar()->setVisible(statusBarVisibleBeforeFullscreen_);
            if (canvasHeader_ != nullptr) canvasHeader_->show();
            leavingFullscreen_ = false;
            if (fullscreenAction != nullptr)
            {
                const QSignalBlocker blocker(fullscreenAction);
                fullscreenAction->setChecked(false);
            }
            if (focusBeforeFullscreen_) { focusBeforeFullscreen_->setFocus(Qt::OtherFocusReason); }
            focusBeforeFullscreen_.clear();
            updateCanvasHeader();
        }
    }

    void MainWindow::changeEvent(QEvent *event)
    {
        QMainWindow::changeEvent(event);
        if (event != nullptr && event->type() == QEvent::WindowStateChange && fullscreenPreview_ &&
            !leavingFullscreen_ && !isFullScreen())
        {
            // The window system can leave native fullscreen (macOS green button /
            // Ctrl+Cmd+F). Restore the shell once the window state has settled.
            QTimer::singleShot(0, this, [this]()
            {
                if (fullscreenPreview_ && !isFullScreen()) { setFullscreenPreview(false); }
            });
        }
    }

    void MainWindow::closeEvent(QCloseEvent *event)
    {
        if (!confirmDiscardChanges())
        {
            event->ignore();
            return;
        }
        closingAfterPrompt_ = true;
        if (fullscreenPreview_) { setFullscreenPreview(false); }
        saveWindowState();
        app_.settings().save();
        app_.shutdown();
        event->accept();
    }
} // namespace vstg::designer

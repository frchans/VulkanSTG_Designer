#include "app/DesignerApplication.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHash>
#include <QMessageBox>
#include <QRadioButton>
#include <QStandardPaths>
#include <QTimer>
#include <cstdio>

#include "app/LauncherWindow.hpp"
#include "app/MainWindow.hpp"
#include "app/dialogs/NewProjectDialog.hpp"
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

namespace vstg::designer
{
    DesignerApplication::DesignerApplication(QApplication &app, QObject *parent)
        : QObject(parent), app_(app)
    {
        settings_ = std::make_unique<EditorSettings>(this);
        settings_->load();

        i18n_ = std::make_unique<LanguageManager>(this);
        i18n_->setLocale(settings_->language());

        theme_ = std::make_unique<ThemeManager>(this);
        theme_->apply(app_, settings_->theme());

        shortcuts_ = std::make_unique<ShortcutManager>(*settings_, *i18n_, this);
        shortcuts_->defineStandardActions();

        canvas_ = std::make_unique<CanvasManager>(this);
        project_ = std::make_unique<Project>(this);
        assets_ = std::make_unique<AssetDatabase>(this);
        documents_ = std::make_unique<DocumentManager>(this);
        modules_ = std::make_unique<ModuleRegistry>(this);
        modules_->registerBuiltinModules();
        builder_ = std::make_unique<BuildRunner>(this);
        validation_ = std::make_unique<ValidationService>(this);
    }

    DesignerApplication::~DesignerApplication()
    {
        shutdown();
        delete launcher_;
        launcher_ = nullptr;
        delete window_;
        window_ = nullptr;
    }

    void DesignerApplication::prepareVulkanEnvironment()
    {
#if defined(Q_OS_MACOS)
        if (!qEnvironmentVariableIsEmpty("QT_VULKAN_LIB")) { return; }
        QStringList candidates;
#ifdef VSTG_QT_VULKAN_LIB
        candidates << QString::fromUtf8(VSTG_QT_VULKAN_LIB);
#endif
        candidates << QStringLiteral("/opt/homebrew/lib/libvulkan.1.dylib")
                << QStringLiteral("/opt/homebrew/lib/libvulkan.dylib")
                << QStringLiteral("/usr/local/lib/libvulkan.1.dylib")
                << QStringLiteral("/usr/local/lib/libvulkan.dylib");
        for (const QString &candidate: candidates)
        {
            if (QFileInfo::exists(candidate))
            {
                qputenv("QT_VULKAN_LIB", candidate.toUtf8());
                return;
            }
        }
#endif
    }

    bool DesignerApplication::initialize(QString *error)
    {
        if (initialized_) { return true; }
        prepareVulkanEnvironment();
        initialized_ = true;
        // The main window creates the single Vulkan canvas and all editor docks. It
        // is created hidden: the launcher decides whether a project session starts.
        window_ = new MainWindow(*this);
        window_->initialize();
        // Modules receive the fully-built context (window, canvas, services).
        modules_->initializeAll(context_);
        window_->finalizeModules();
        // The launcher and the main window take turns being visible.
        launcher_ = new LauncherWindow(*this);

        // Language/theme changes from dialogs are applied to the whole shell.
        QObject::connect(i18n_.get(), &LanguageManager::localeChanged, this,
                         [this](const QString &locale)
                         {
                             settings_->setLanguage(locale);
                             settings_->save();
                             emit languageChanged(locale);
                             retranslate();
                         });
        QObject::connect(theme_.get(), &ThemeManager::themeChanged, this,
                         [this](const QString &) { settings_->save(); });
        QObject::connect(project_.get(), &Project::opened, this, [this]()
        {
            settings_->setLastProject(project_->rootPath());
            settings_->setLastProjectWasOpen(true);
            settings_->save();
        });
        (void) error;
        return true;
    }

    bool DesignerApplication::shouldRestoreLastProject() const
    {
        if (settings_ == nullptr || project_ == nullptr) { return false; }
        if (!settings_->openLastProject()) { return false; }
        if (!settings_->lastProjectWasOpen()) { return false; }
        const QString path = settings_->lastProject();
        if (path.isEmpty()) { return false; }
        // A readable manifest is the minimum; a startup must never pop an error
        // dialog for a project that was moved or deleted while the app was closed.
        return QFileInfo::exists(QDir(path).filePath(QStringLiteral("project.vstg.json")));
    }

    void DesignerApplication::persistSession()
    {
        if (settings_ == nullptr || project_ == nullptr) { return; }
        if (project_->isOpen())
        {
            settings_->setLastProject(project_->rootPath());
            settings_->setLastProjectWasOpen(true);
        } else { settings_->setLastProjectWasOpen(false); }
    }

    void DesignerApplication::start()
    {
        if (window_ == nullptr) { return; }

        // Automation/diagnostic switches (also used by CI and documentation captures):
        //   --project <folder>    open a project folder on startup
        //   --new-project <dir>   create a starter project in <dir> and open it
        //   --new-project-template <id>  content template for --new-project
        //                         ("starter" or "empty"; default starter)
        //   --screenshot <png>    capture the canvas after warm-up, then quit
        //   --ui-screenshot <png> capture the front window (or a dialog) after warm-up
        //   --launcher            show the welcome launcher instead of restoring the
        //                         last project (used for documentation captures)
        //   --launcher-page <id>  launcher page for --launcher: projects|settings|about
        //   --open-project <dir>  open a project from the launcher (tests the
        //                         launcher -> main window session switch)
        //   --open-dialog <id>    open a dialog from the automation run
        //   --rename-project <dir> --rename-to <name>
        //                         rename a project folder's display name (smoke tests)
        //   --exit-after <ms>     quit automatically after <ms> milliseconds
        const QStringList arguments = QCoreApplication::arguments();
        const auto argumentValue = [&arguments](const QString &name) -> QString
        {
            const int index = arguments.indexOf(name);
            if (index >= 0 && index + 1 < arguments.size()) { return arguments.at(index + 1); }
            return {};
        };
        const QString projectArgument = argumentValue(QStringLiteral("--project"));
        const QString newProjectArgument = argumentValue(QStringLiteral("--new-project"));
        const QString newProjectTemplateArgument =
                argumentValue(QStringLiteral("--new-project-template"));
        const QString screenshotArgument = argumentValue(QStringLiteral("--screenshot"));
        const QString uiScreenshotArgument = argumentValue(QStringLiteral("--ui-screenshot"));
        const QString moduleArgument = argumentValue(QStringLiteral("--module"));
        const QString documentArgument = argumentValue(QStringLiteral("--document"));
        const QString languageArgument = argumentValue(QStringLiteral("--language"));
        const QString exitAfterArgument = argumentValue(QStringLiteral("--exit-after"));
        const QString dialogArgument = argumentValue(QStringLiteral("--open-dialog"));
        const QString renameProjectArgument = argumentValue(QStringLiteral("--rename-project"));
        const QString renameToArgument = argumentValue(QStringLiteral("--rename-to"));
        const QString openProjectArgument = argumentValue(QStringLiteral("--open-project"));
        const QString launcherPageArgument = argumentValue(QStringLiteral("--launcher-page"));
        const bool launcherRequested = arguments.contains(QStringLiteral("--launcher"));
        // Runs that drive the editor itself (as opposed to just the launcher).
        const bool projectAutomation = !projectArgument.isEmpty() ||
                                       !newProjectArgument.isEmpty() ||
                                       !screenshotArgument.isEmpty();

        if (!languageArgument.isEmpty() && languageArgument != i18n_->locale())
        {
            i18n_->setLocale(languageArgument);
            settings_->setLanguage(languageArgument);
        }

        if (arguments.contains(QStringLiteral("--dump-i18n")))
        {
            std::printf("[i18n] resource en.json exists: %d\n",
                        QFile::exists(QStringLiteral(":/i18n/en.json")) ? 1 : 0);
            std::printf("[i18n] locale=%s tr(key,fallback)='%s' tr(english)='%s'\n",
                        qPrintable(i18n_->locale()),
                        qPrintable(i18n_->translate(QStringLiteral("panel.project.search"),
                                                    QStringLiteral("Search assets..."))),
                        qPrintable(i18n_->translate(QStringLiteral("Search assets..."))));
        }

        // Startup window: the launcher, the main window (automation runs that need a
        // project) or the project that was open at the previous exit.
        const bool mainWindowRun = projectAutomation && !launcherRequested;
        if (launcherRequested)
        {
            showLauncher();
            if (!launcherPageArgument.isEmpty() && launcher_ != nullptr)
            {
                launcher_->showPage(launcherPageArgument);
            }
            if (!openProjectArgument.isEmpty())
            {
                // Exercise the launcher -> main window session switch from a script:
                // the project is opened while the launcher is visible, exactly like a
                // double-click on the recent-project row.
                const QString projectPath = openProjectArgument;
                QTimer::singleShot(600, this, [this, projectPath]()
                {
                    openProject(projectPath, launcher_ != nullptr
                                                  ? static_cast<QWidget *>(launcher_)
                                                  : static_cast<QWidget *>(window_));
                });
            }
        } else if (mainWindowRun)
        {
            showMainWindow();
        } else
        {
            restoringSession_ = shouldRestoreLastProject();
            if (restoringSession_)
            {
                const bool opened = openProject(settings_->lastProject(), nullptr);
                restoringSession_ = false;
                if (!opened) { showLauncher(); }
            } else
            {
                restoringSession_ = false;
                showLauncher();
            }
        }

        if (!uiScreenshotArgument.isEmpty())
        {
            const QString path = uiScreenshotArgument;
            QTimer::singleShot(3000, window_, [this, path]()
            {
                // Capture whatever is in front: a dialog opened by --open-dialog, the
                // launcher or the main window otherwise. The launcher is preferred over
                // the (hidden) main window when no window is active, which is the case
                // for scripted runs that do not take the foreground.
                QWidget *target = QApplication::activeWindow();
                if (target == nullptr || !target->isVisible())
                {
                    target = launcher_ != nullptr && launcher_->isVisible()
                                 ? static_cast<QWidget *>(launcher_)
                                 : static_cast<QWidget *>(window_);
                }
                const bool saved = target->grab().save(path);
                window_->showStatus(saved
                                        ? tr("UI screenshot saved: %1").arg(path)
                                        : tr("UI screenshot failed: %1").arg(path),
                                    4000);
            });
        }
        // Documentation captures: open a dialog from the automation run, e.g.
        //   vstg_designer --open-dialog manual --ui-screenshot manual.png --exit-after 6000
        // Accepted ids: manual, about, settings, resolution, cheatSheet, newProject,
        // closeProject (returns to the launcher, used by the launcher screenshot runs).
        if (!dialogArgument.isEmpty() && !launcherRequested)
        {
            const auto actionFor = [](const QString &id) -> QString
            {
                if (id == QStringLiteral("manual")) { return QStringLiteral("help.manual"); }
                if (id == QStringLiteral("about")) { return QStringLiteral("help.about"); }
                if (id == QStringLiteral("cheatSheet")) { return QStringLiteral("help.shortcutCheatSheet"); }
                if (id == QStringLiteral("settings")) { return QStringLiteral("tools.settings"); }
                if (id == QStringLiteral("resolution")) { return QStringLiteral("tools.resolutionTest"); }
                if (id == QStringLiteral("newProject")) { return QStringLiteral("file.newProject"); }
                if (id == QStringLiteral("closeProject")) { return QStringLiteral("file.closeProject"); }
                return {};
            };
            const QString actionId = actionFor(dialogArgument);
            if (!actionId.isEmpty())
            {
                QTimer::singleShot(1200, window_, [this, actionId]()
                {
                    if (QAction *action = shortcuts_->action(actionId)) { action->trigger(); }
                });
            }
            // Documentation captures of a particular dialog state, e.g.
            //   --open-dialog newProject --dialog-template empty
            // preselects the empty-project template before the screenshot timer fires.
            const QString dialogTemplate = argumentValue(QStringLiteral("--dialog-template"));
            if (!dialogTemplate.isEmpty())
            {
                QTimer::singleShot(1600, window_, [dialogTemplate]()
                {
                    QWidget *dialog = QApplication::activeWindow();
                    if (dialog == nullptr) { return; }
                    const QString objectName = dialogTemplate == QStringLiteral("empty")
                                                   ? QStringLiteral("npTemplateEmpty")
                                                   : QStringLiteral("npTemplateStarter");
                    if (auto *radio = dialog->findChild<QRadioButton *>(objectName))
                    {
                        radio->setChecked(true);
                    }
                });
            }
        }
        if (!screenshotArgument.isEmpty())
        {
            const QString path = screenshotArgument;
            QTimer::singleShot(2500, window_, [this, path]()
            {
                if (!canvas_->captureScreenshot(path))
                {
                    window_->showStatus(tr("Screenshot failed: the canvas is not ready."), 4000);
                } else { window_->showStatus(tr("Screenshot saved: %1").arg(path), 4000); }
            });
        }
        if (!exitAfterArgument.isEmpty())
        {
            bool ok = false;
            const int milliseconds = exitAfterArgument.toInt(&ok);
            if (ok && milliseconds > 0)
            {
                QTimer::singleShot(milliseconds, this, []() { QCoreApplication::quit(); });
            }
        }
        if (!renameProjectArgument.isEmpty() && !renameToArgument.isEmpty())
        {
            const QString directory = renameProjectArgument;
            const QString newName = renameToArgument;
            QTimer::singleShot(0, window_, [this, directory, newName]()
            {
                QString error;
                if (!Project::renameProjectFolder(directory, newName, &error))
                {
                    window_->showError(tr("Rename failed"), error);
                    return;
                }
                window_->showStatus(tr("Project renamed."), 4000);
            });
        }
        if (!newProjectArgument.isEmpty())
        {
            const QString directory = newProjectArgument;
            const QString templateId = newProjectTemplateArgument.isEmpty()
                                           ? QStringLiteral("starter")
                                           : newProjectTemplateArgument;
            QTimer::singleShot(0, window_, [this, directory, templateId]()
            {
                QString error;
                ProjectCreationOptions options;
                options.directory = directory;
                options.name = QFileInfo(directory).fileName();
                options.vendorEngine = true;
                options.templateId = templateId;
                if (!project().create(options, &error))
                {
                    window_->showError(tr("Project creation failed"), error);
                    return;
                }
                openProject(directory, window_);
            });
        } else if (!projectArgument.isEmpty())
        {
            QTimer::singleShot(0, window_, [this, projectArgument]()
            {
                openProject(projectArgument, window_);
            });
        }
        if (!moduleArgument.isEmpty() || !documentArgument.isEmpty())
        {
            // Automation for documentation captures and smoke tests: activate an
            // editor (and optionally open a document) once the project has loaded.
            const QString moduleId = moduleArgument;
            const QString documentSpec = documentArgument;
            QTimer::singleShot(900, window_, [this, moduleId, documentSpec]()
            {
                if (!moduleId.isEmpty()) { window_->activateModule(moduleId); }
                if (!documentSpec.isEmpty())
                {
                    QString typeName = documentSpec;
                    QString id = documentSpec;
                    const qsizetype separator = documentSpec.indexOf(QLatin1Char(':'));
                    if (separator > 0)
                    {
                        typeName = documentSpec.left(separator);
                        id = documentSpec.mid(separator + 1);
                    }
                    using vstg::data::DocumentType;
                    static const QHash<QString, DocumentType> types = {
                        {QStringLiteral("stage"), DocumentType::Stage},
                        {QStringLiteral("danmaku"), DocumentType::Pattern},
                        {QStringLiteral("screens"), DocumentType::Screen},
                        {QStringLiteral("story"), DocumentType::Story},
                        {QStringLiteral("character"), DocumentType::Character},
                        {QStringLiteral("dialogue"), DocumentType::Dialogue},
                        {QStringLiteral("background"), DocumentType::Background},
                        {QStringLiteral("audio"), DocumentType::Audio},
                        {QStringLiteral("fonts"), DocumentType::Font},
                        {QStringLiteral("config"), DocumentType::GameConfig},
                        {QStringLiteral("shape"), DocumentType::BulletShape},
                        {QStringLiteral("motion"), DocumentType::BulletMotion},
                        {QStringLiteral("laser"), DocumentType::Laser},
                        {QStringLiteral("advanced"), DocumentType::AdvancedBullet},
                        {QStringLiteral("spellcard"), DocumentType::SpellCard},
                    };
                    const auto found = types.find(typeName);
                    if (found != types.end()) { window_->openDocument(found.value(), id); }
                }
            });
        }
    }

    void DesignerApplication::shutdown()
    {
        if (!initialized_) { return; }
        initialized_ = false;
        shuttingDown_ = true;
        // Remember the session *before* the project is closed.
        if (window_ != nullptr) { window_->saveShellState(); }
        persistSession();
        if (settings_ != nullptr) { settings_->save(); }
        // Order matters: stop the canvas before the modules that own the preview
        // scenes are destroyed (a frame rendered from a QWindow event during
        // teardown would otherwise dereference a destroyed scene and crash with
        // 0xC0000005), then destroy the windows before releasing the Vulkan
        // instance the canvas widget was created from.
        if (canvas_ != nullptr) { canvas_->prepareShutdown(); }
        if (modules_ != nullptr) { modules_->shutdownAll(); }
        if (project_ != nullptr && project_->isOpen()) { project_->close(); }
        delete launcher_;
        launcher_ = nullptr;
        delete window_;
        window_ = nullptr;
        if (canvas_ != nullptr) { canvas_->finalizeShutdown(); }
        if (settings_ != nullptr) { settings_->save(); }
        shuttingDown_ = false;
    }

    void DesignerApplication::showLauncher()
    {
        if (launcher_ == nullptr || window_ == nullptr) { return; }
        if (window_->isVisible()) { window_->hide(); }
        launcher_->refreshProjects();
        launcher_->present();
    }

    void DesignerApplication::showMainWindow()
    {
        if (window_ == nullptr) { return; }
        if (launcher_ != nullptr && launcher_->isVisible()) { launcher_->hide(); }
        if (!window_->isVisible()) { window_->show(); }
        window_->raise();
        window_->activateWindow();
    }

    void DesignerApplication::newProject(QWidget *dialogParent)
    {
        if (window_ == nullptr) { return; }
        QWidget *parent = dialogParent != nullptr ? dialogParent : static_cast<QWidget *>(window_);
        if (!window_->confirmDiscardChanges(parent)) { return; }
        NewProjectDialog dialog(*i18n_, parent, settings_.get());
        if (dialog.exec() != QDialog::Accepted) { return; }
        const QString directory = dialog.projectPath();
        const QString name = dialog.projectName();
        if (directory.isEmpty() || name.isEmpty()) { return; }
        if (QDir(directory).exists() && !QDir(directory).isEmpty())
        {
            const auto answer = QMessageBox::question(
                parent, tr("Project exists"),
                tr("The folder already exists:\n%1\n\nCreate the project inside it anyway?")
                .arg(directory));
            if (answer != QMessageBox::Yes) { return; }
        }
        window_->appendLog(tr("Creating project: %1\n").arg(directory));
        QString error;
        ProjectCreationOptions options;
        options.directory = directory;
        options.name = name;
        options.vendorEngine = dialog.vendorEngine();
        options.templateId = dialog.templateId();
        options.logicalWidth = dialog.logicalWidth();
        options.logicalHeight = dialog.logicalHeight();
        if (!project_->create(options, &error))
        {
            QMessageBox::critical(parent, tr("Project creation failed"),
                                  error.isEmpty() ? tr("Unknown error.") : error);
            return;
        }
        const QString root = project_->rootPath();
        settings_->addRecentProject(root);
        settings_->setLastProject(root);
        settings_->setLastProjectWasOpen(true);
        settings_->save();
        showMainWindow();
        if (launcher_ != nullptr) { launcher_->refreshProjects(); }
        window_->showStatus(tr("Project created: %1").arg(root), 5000);
    }

    bool DesignerApplication::openProjectDialog(QWidget *dialogParent)
    {
        QWidget *parent = dialogParent != nullptr ? dialogParent : static_cast<QWidget *>(window_);
        const QString start = project_ != nullptr && project_->isOpen()
                                  ? project_->rootPath()
                                  : QStandardPaths::writableLocation(
                                      QStandardPaths::DocumentsLocation);
        const QString directory = QFileDialog::getExistingDirectory(
            parent, tr("Open VulkanSTG project"), start);
        if (directory.isEmpty()) { return false; }
        return openProject(directory, parent);
    }

    bool DesignerApplication::openProject(const QString &path, QWidget *dialogParent)
    {
        if (window_ == nullptr) { return false; }
        QWidget *parent = dialogParent != nullptr
                              ? dialogParent
                              : (launcher_ != nullptr && launcher_->isVisible()
                                     ? static_cast<QWidget *>(launcher_)
                                     : static_cast<QWidget *>(window_));
        if (!window_->confirmDiscardChanges(parent)) { return false; }
        QString error;
        if (!project_->open(path, &error))
        {
            QMessageBox::critical(parent, tr("Could not open project"),
                                  error.isEmpty() ? tr("Unknown error.") : error);
            return false;
        }
        const QString root = project_->rootPath();
        settings_->addRecentProject(root);
        settings_->setLastProject(root);
        settings_->setLastProjectWasOpen(true);
        settings_->save();
        showMainWindow();
        window_->showStatus(tr("Project opened: %1").arg(project_->name()), 4000);
        if (launcher_ != nullptr) { launcher_->refreshProjects(); }
        return true;
    }

    void DesignerApplication::closeProjectToLauncher()
    {
        if (window_ == nullptr) { return; }
        if (!window_->confirmDiscardChanges()) { return; }
        if (project_ != nullptr && project_->isOpen()) { project_->close(); }
        settings_->setLastProjectWasOpen(false);
        settings_->save();
        showLauncher();
    }

    bool DesignerApplication::requestQuit(QWidget *dialogParent)
    {
        if (quitting_) { return true; }
        QWidget *parent = dialogParent != nullptr ? dialogParent : static_cast<QWidget *>(window_);
        if (window_ != nullptr && !window_->confirmDiscardChanges(parent)) { return false; }
        quitting_ = true;
        if (window_ != nullptr) { window_->saveShellState(); }
        persistSession();
        settings_->save();
        QCoreApplication::quit();
        return true;
    }

    void DesignerApplication::retranslate()
    {
        if (window_ != nullptr) { window_->retranslate(); }
        if (launcher_ != nullptr) { launcher_->retranslate(); }
    }

    QString DesignerApplication::documentationDirectory()
    {
#ifdef VSTG_DESIGNER_SOURCE_DIR
        const QString sourceDocs =
                QDir(QString::fromUtf8(VSTG_DESIGNER_SOURCE_DIR)).filePath(QStringLiteral("docs"));
        if (QFileInfo::exists(sourceDocs)) { return sourceDocs; }
#endif
        const QString appDocs = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("docs"));
        return appDocs;
    }

    QString DesignerApplication::manualPath()
    {
        return QDir(documentationDirectory()).filePath(QStringLiteral("OPERATION_MANUAL.md"));
    }

    QString DesignerApplication::aboutPath()
    {
        const QString path = QDir(documentationDirectory()).filePath(QStringLiteral("ABOUT.md"));
        return QFileInfo::exists(path) ? path : QString();
    }
} // namespace vstg::designer

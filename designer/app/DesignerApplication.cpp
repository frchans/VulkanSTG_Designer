#include "app/DesignerApplication.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <cstdio>
#include <QTimer>

#include "app/MainWindow.hpp"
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

        QObject::connect(i18n_.get(), &LanguageManager::localeChanged, this,
                         [this](const QString &locale) { emit languageChanged(locale); });
    }

    DesignerApplication::~DesignerApplication() = default;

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
        // The main window creates the single Vulkan canvas and all editor docks.
        window_ = new MainWindow(*this);
        window_->initialize();
        // Modules receive the fully-built context (window, canvas, services).
        modules_->initializeAll(context_);
        window_->finalizeModules();

        // Language/theme changes from dialogs are applied to the whole shell.
        QObject::connect(i18n_.get(), &LanguageManager::localeChanged, this,
                         [this](const QString &locale)
                         {
                             settings_->setLanguage(locale);
                             settings_->save();
                         });
        QObject::connect(theme_.get(), &ThemeManager::themeChanged, this,
                         [this](const QString &) { settings_->save(); });
        (void) error;
        return true;
    }

    void DesignerApplication::start()
    {
        if (window_ == nullptr) { return; }
        window_->show();

        // Automation/diagnostic switches (also used by CI and documentation captures):
        //   --project <folder>    open a project folder on startup
        //   --new-project <dir>   create a starter project in <dir> and open it
        //   --screenshot <png>    capture the canvas after warm-up, then quit
        //   --exit-after <ms>     quit automatically after <ms> milliseconds
        const QStringList arguments = QCoreApplication::arguments();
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
        const auto argumentValue = [&arguments](const QString &name) -> QString
        {
            const int index = arguments.indexOf(name);
            if (index >= 0 && index + 1 < arguments.size()) { return arguments.at(index + 1); }
            return {};
        };
        const QString projectArgument = argumentValue(QStringLiteral("--project"));
        const QString newProjectArgument = argumentValue(QStringLiteral("--new-project"));
        const QString screenshotArgument = argumentValue(QStringLiteral("--screenshot"));
        const QString uiScreenshotArgument = argumentValue(QStringLiteral("--ui-screenshot"));
        const QString moduleArgument = argumentValue(QStringLiteral("--module"));
        const QString documentArgument = argumentValue(QStringLiteral("--document"));
        const QString languageArgument = argumentValue(QStringLiteral("--language"));
        if (!languageArgument.isEmpty() && languageArgument != i18n_->locale())
        {
            i18n_->setLocale(languageArgument);
            settings_->setLanguage(languageArgument);
        }
        const QString exitAfterArgument = argumentValue(QStringLiteral("--exit-after"));
        const bool automation = !projectArgument.isEmpty() || !newProjectArgument.isEmpty() ||
                                !screenshotArgument.isEmpty() || !exitAfterArgument.isEmpty();

        if (!uiScreenshotArgument.isEmpty())
        {
            const QString path = uiScreenshotArgument;
            QTimer::singleShot(3000, window_, [this, path]()
            {
                const bool saved = window_->grab().save(path);
                window_->showStatus(saved
                                        ? tr("UI screenshot saved: %1").arg(path)
                                        : tr("UI screenshot failed: %1").arg(path),
                                    4000);
            });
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
            if (ok && milliseconds > 0) { QTimer::singleShot(milliseconds, this, []() { QCoreApplication::quit(); }); }
        }
        if (!newProjectArgument.isEmpty())
        {
            const QString directory = newProjectArgument;
            QTimer::singleShot(0, window_, [this, directory]()
            {
                QString error;
                if (!project().create(directory, QFileInfo(directory).fileName(),
                                      true, &error))
                {
                    window_->showError(tr("Project creation failed"), error);
                    return;
                }
                window_->openProjectPath(directory);
            });
        } else if (!projectArgument.isEmpty())
        {
            QTimer::singleShot(0, window_, [this, projectArgument]() { window_->openProjectPath(projectArgument); });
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
        if (automation) { return; }
        const QString lastProject = settings_->lastProject();
        if (settings_->openLastProject() && !lastProject.isEmpty() &&
            QFileInfo::exists(QDir(lastProject).filePath(QStringLiteral("project.vstg.json"))))
        {
            window_->openProjectPath(lastProject);
            return;
        }
        if (settings_->recentProjects().isEmpty())
        {
            // First run: guide the user straight into project creation.
            QTimer::singleShot(250, window_, [this]() { window_->newProject(); });
        } else { window_->showStatus(tr("Open a project to start creating: File > Open Project."), 8000); }
    }

    void DesignerApplication::shutdown()
    {
        if (!initialized_) { return; }
        if (modules_ != nullptr) { modules_->shutdownAll(); }
        if (settings_ != nullptr) { settings_->save(); }
        initialized_ = false;
    }

    void DesignerApplication::retranslate() { if (window_ != nullptr) { window_->retranslate(); } }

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
} // namespace vstg::designer

#include "modules/config/ConfigModule.hpp"

#include <QAction>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QMainWindow>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "modules/config/ConfigInspector.hpp"
#include "modules/config/ConfigPreviewScene.hpp"
#include "modules/config/ConfigSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::DocumentType;
        using vstg::data::GameConfig;
        using vstg::data::GameManifest;
        using vstg::data::KeyBinding;

        // Replaces the asset id with a fallback when documents reference nothing.
        QString idOrNone(const std::string &id)
        {
            return id.empty() ? QStringLiteral("(none)") : QString::fromStdString(id);
        }

        // Human readable float (0.8999999 -> 0.9) for the runtime summary.
        double readable(double value) { return std::round(value * 1000.0) / 1000.0; }
    } // namespace

    ConfigModule::ConfigModule(QObject *parent) : EditorModule(parent) {}

    ConfigModule::~ConfigModule() = default;

    // =============================================================================
    // Lifecycle
    // =============================================================================

    void ConfigModule::initialize(EditorContext &ctx)
    {
        (void) ctx;
        scene_ = std::make_unique<ConfigPreviewScene>(context().i18n);
        createActions();

        if (ctx.i18n != nullptr)
        {
            QObject::connect(ctx.i18n, &LanguageManager::localeChanged, this,
                             [this](const QString &) { retranslate(); });
        }
        if (ctx.assets != nullptr)
        {
            QObject::connect(ctx.assets, &AssetDatabase::rebuilt, this, [this]()
            {
                if (inspector_ != nullptr)
                {
                    inspector_->refreshDocuments();
                    inspector_->rebuild();
                }
            });
        }
        if (ctx.shortcuts != nullptr)
        {
            QObject::connect(ctx.shortcuts, &ShortcutManager::shortcutsChanged, this,
                             [this]() { refreshActionTexts(); });
        }
        refreshActionTexts();
    }

    void ConfigModule::shutdown() {}

    void ConfigModule::createActions()
    {
        ShortcutManager *shortcuts = context().shortcuts;
        if (shortcuts == nullptr) { return; }
        shortcuts->defineAction(QStringLiteral("config.generateRuntime"), QStringLiteral("tools"),
                                QStringLiteral("action.config.generateRuntime"),
                                QKeySequence(QStringLiteral("Ctrl+Alt+G")),
                                QStringLiteral("action.config.generateRuntime.desc"));
        shortcuts->defineAction(QStringLiteral("config.resetKeybindings"), QStringLiteral("tools"),
                                QStringLiteral("action.config.resetKeybindings"), QStringList(),
                                QStringLiteral("action.config.resetKeybindings.desc"));
        generateAction_ = shortcuts->ensureAction(QStringLiteral("config.generateRuntime"), this);
        resetBindingsAction_ = shortcuts->ensureAction(QStringLiteral("config.resetKeybindings"), this);
        if (generateAction_ != nullptr)
        {
            QObject::connect(generateAction_, &QAction::triggered, this,
                             &ConfigModule::generateRuntimeConfig);
        }
        if (resetBindingsAction_ != nullptr)
        {
            QObject::connect(resetBindingsAction_, &QAction::triggered, this,
                             &ConfigModule::resetKeybindings);
        }
    }

    void ConfigModule::refreshActionTexts()
    {
        if (context().i18n == nullptr) { return; }
        const auto apply = [this](QAction *action, const char *key, const char *fallback)
        {
            if (action == nullptr) { return; }
            const QString text = translateKey(key, fallback);
            action->setText(text);
            QString hint;
            if (context().shortcuts != nullptr) { hint = context().shortcuts->shortcutText(action->objectName()); }
            action->setToolTip(hint.isEmpty() ? text : QStringLiteral("%1 (%2)").arg(text, hint));
        };
        apply(generateAction_, "config.action.generateRuntime",
              "Generate Runtime Config Summary");
        apply(resetBindingsAction_, "config.action.resetKeybindings", "Reset Key Bindings");
    }

    void ConfigModule::updateActionStates()
    {
        const bool projectOpen = context().project != nullptr && context().project->isOpen();
        const bool hasConfig = currentConfig() != nullptr;
        if (generateAction_ != nullptr) generateAction_->setEnabled(hasConfig && projectOpen);
        if (resetBindingsAction_ != nullptr) resetBindingsAction_->setEnabled(hasConfig);
    }

    void ConfigModule::retranslate()
    {
        if (inspector_ != nullptr) { inspector_->retranslate(); }
        refreshActionTexts();
    }

    // =============================================================================
    // Module contract
    // =============================================================================

    void ConfigModule::ensureWidgets()
    {
        if (inspector_ != nullptr || context().window == nullptr) { return; }
        inspector_ = new ConfigInspector(context(), context().window);
        QObject::connect(inspector_, &ConfigInspector::documentSelected, this,
                         &ConfigModule::onDocumentSelected);
        QObject::connect(inspector_, &ConfigInspector::documentEdited, this,
                         &ConfigModule::onDocumentEdited);
        QObject::connect(inspector_, &ConfigInspector::createRequested, this,
                         &ConfigModule::createConfiguration);
        QObject::connect(inspector_, &ConfigInspector::generateRuntimeRequested, this,
                         &ConfigModule::generateRuntimeConfig);
    }

    QWidget *ConfigModule::inspectorWidget()
    {
        ensureWidgets();
        if (inspector_ != nullptr) { inspector_->refreshDocuments(); }
        return inspector_;
    }

    PreviewScene *ConfigModule::previewScene() { return scene_.get(); }

    QList<QAction *> ConfigModule::moduleActions() { return {generateAction_, resetBindingsAction_}; }

    QList<DocumentType> ConfigModule::documentTypes() const { return {DocumentType::GameConfig}; }

    void ConfigModule::onActivated()
    {
        ensureWidgets();
        if (inspector_ != nullptr)
        {
            inspector_->refreshDocuments();
            inspector_->selectDocument(currentId_);
        }
        updatePreview();
        updateActionStates();
    }

    // =============================================================================
    // Document state
    // =============================================================================

    vstg::data::ContentDatabase *ConfigModule::mutableContent()
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    const vstg::data::ContentDatabase *ConfigModule::content() const
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    vstg::data::GameConfig *ConfigModule::currentConfig()
    {
        auto *db = mutableContent();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findGameConfig(currentId_.toStdString());
    }

    const vstg::data::GameConfig *ConfigModule::currentConfig() const
    {
        const auto *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findGameConfig(currentId_.toStdString());
    }

    void ConfigModule::registerDocument(const QString &id)
    {
        if (context().documents == nullptr || id.isEmpty() || currentConfig() == nullptr) { return; }
        context().documents->openDocument(DocumentType::GameConfig, id, id, this,
                                          [this](QString *error) { return saveCurrentDocument(error); });
        context().documents->setActive(DocumentType::GameConfig, id);
    }

    bool ConfigModule::openDocument(DocumentType type, const QString &id)
    {
        if (type != DocumentType::GameConfig) { return false; }
        if (mutableContent() == nullptr || mutableContent()->findGameConfig(id.toStdString()) == nullptr)
        {
            return false;
        }
        currentId_ = id;
        if (inspector_ != nullptr) { inspector_->selectDocument(id); }
        registerDocument(id);
        currentDirty_ = false;
        updatePreview();
        updateActionStates();
        return true;
    }

    void ConfigModule::selectDefaultDocument()
    {
        auto *db = mutableContent();
        if (db == nullptr || db->gameConfigIds().empty())
        {
            currentId_.clear();
            if (inspector_ != nullptr)
            {
                inspector_->refreshDocuments();
                inspector_->selectDocument(QString());
            }
            updatePreview();
            updateActionStates();
            return;
        }
        const GameConfig *active = activeGameConfig(db);
        const QString id = active != nullptr
                               ? QString::fromStdString(active->id)
                               : QString::fromStdString(db->gameConfigIds().front());
        openDocument(DocumentType::GameConfig, id);
    }

    bool ConfigModule::saveCurrentDocument(QString *error)
    {
        if (context().project == nullptr || !context().project->isOpen() || currentId_.isEmpty()) { return true; }
        QString message;
        if (!context().project->saveContentDocument(DocumentType::GameConfig, currentId_, &message))
        {
            if (error != nullptr) { *error = message; }
            return false;
        }
        QString manifestError;
        if (!syncGameManifest(&manifestError))
        {
            if (error != nullptr) { *error = manifestError; }
            return false;
        }
        if (context().documents != nullptr)
        {
            context().documents->markDirty(DocumentType::GameConfig, currentId_, false);
        }
        currentDirty_ = false;
        updateActionStates();
        return true;
    }

    bool ConfigModule::syncGameManifest(QString *error)
    {
        auto *db = mutableContent();
        if (db == nullptr)
        {
            if (error != nullptr) { *error = translateKey("config.error.noProject", "Open a project first."); }
            return false;
        }
        const GameConfig *config = currentConfig();
        if (config == nullptr) { return true; }
        GameManifest &manifest = db->manifest();
        manifest.gameConfig = config->id;
        manifest.splashScreen = config->splashScreen;
        manifest.titleScreen = config->titleScreen;
        manifest.story = config->story;
        manifest.startupStage = config->startupStage;
        QString manifestError;
        if (!context().project->saveContentDocument(DocumentType::Manifest, QString(),
                                                    &manifestError))
        {
            if (error != nullptr)
            {
                *error = translateKey("config.error.saveManifest",
                                      "Could not save Content/game.json: %1")
                        .arg(manifestError);
            }
            return false;
        }
        return true;
    }

    bool ConfigModule::hasUnsavedChanges() const { return currentDirty_; }

    QString ConfigModule::currentDocumentName() const
    {
        const GameConfig *config = currentConfig();
        return config != nullptr ? QString::fromStdString(config->id) : QString();
    }

    void ConfigModule::updatePreview()
    {
        if (scene_ == nullptr) { return; }
        const GameConfig *config = currentConfig();
        if (config == nullptr)
        {
            scene_->clear();
            return;
        }
        scene_->setConfig(*config);
    }

    void ConfigModule::onDocumentSelected(const QString &id)
    {
        if (id == currentId_) { return; }
        currentId_ = id;
        currentDirty_ = false;
        registerDocument(id);
        updatePreview();
        updateActionStates();
    }

    void ConfigModule::onDocumentEdited(const QString &id)
    {
        if (id == currentId_) { currentDirty_ = true; }
        updatePreview();
        // Screen-layout edits change the derived canvas size, so the canvas must
        // re-attach the preview scene to pick up the new logical resolution.
        if (context().canvas != nullptr) { context().canvas->refreshProject(); }
        updateActionStates();
    }

    void ConfigModule::onProjectOpened()
    {
        if (inspector_ != nullptr) { inspector_->refreshDocuments(); }
        if (currentConfig() == nullptr) { selectDefaultDocument(); } else
        {
            if (inspector_ != nullptr) { inspector_->selectDocument(currentId_); }
            updatePreview();
        }
        updateActionStates();
    }

    void ConfigModule::onProjectClosed()
    {
        currentId_.clear();
        currentDirty_ = false;
        if (scene_ != nullptr) { scene_->clear(); }
        if (inspector_ != nullptr)
        {
            inspector_->refreshDocuments();
            inspector_->selectDocument(QString());
            inspector_->setRuntimeStatus(QString());
        }
        updateActionStates();
    }

    void ConfigModule::onProjectSaved()
    {
        currentDirty_ = false;
        updateActionStates();
    }

    // =============================================================================
    // Commands
    // =============================================================================

    void ConfigModule::createConfiguration()
    {
        auto *db = mutableContent();
        if (db == nullptr)
        {
            setStatus(translateKey("config.status.noProject", "Open a project first."));
            return;
        }
        QString id = QStringLiteral("default");
        if (db->findGameConfig("default") != nullptr)
        {
            id = context().assets != nullptr
                     ? context().assets->suggestNewId(DocumentType::GameConfig)
                     : QStringLiteral("config_01");
        }
        QString error;
        if (!context().project->createContentDocument(DocumentType::GameConfig, id, &error))
        {
            showError(translateKey("config.error.create", "Could not create the game configuration"),
                      error);
            return;
        }
        // ContentDatabase::makeDefaultGameConfig() still writes legacy logical-button
        // masks for key bindings; normalise a newly created configuration to the
        // platform-independent key codes the project generator uses.
        if (GameConfig *created = mutableContent() != nullptr
                                      ? mutableContent()->findGameConfig(id.toStdString())
                                      : nullptr;
            created != nullptr)
        {
            created->keyBindings = defaultKeyBindings();
            QString saveError;
            if (!context().project->saveContentDocument(DocumentType::GameConfig, id, &saveError))
            {
                showError(translateKey("config.error.save", "Could not persist the configuration"),
                          saveError);
            }
        }
        if (inspector_ != nullptr) { inspector_->refreshDocuments(); }
        openDocument(DocumentType::GameConfig, id);
        setStatus(translateKey("config.status.created", "Created game configuration %1").arg(id));
    }

    void ConfigModule::resetKeybindings()
    {
        GameConfig *config = currentConfig();
        if (config == nullptr)
        {
            setStatus(translateKey("config.status.noDocument", "Select a game configuration first."));
            return;
        }
        config->keyBindings = defaultKeyBindings();
        if (context().documents != nullptr)
        {
            context().documents->markDirty(DocumentType::GameConfig,
                                           QString::fromStdString(config->id), true);
        }
        currentDirty_ = true;
        if (inspector_ != nullptr) { inspector_->rebuild(); }
        updatePreview();
        setStatus(translateKey("config.status.bindingsReset",
                               "Key bindings reset to the engine defaults."));
    }

    void ConfigModule::generateRuntimeConfig()
    {
        auto *db = mutableContent();
        if (db == nullptr)
        {
            setStatus(translateKey("config.status.noProject", "Open a project first."));
            return;
        }
        GameConfig *config = currentConfig();
        if (config == nullptr)
        {
            setStatus(translateKey("config.status.noDocument", "Select a game configuration first."));
            return;
        }
        QString error;
        if (!saveCurrentDocument(&error))
        {
            showError(translateKey("config.error.save", "Could not persist the configuration"), error);
            return;
        }
        if (!writeRuntimeSummary(&error))
        {
            showError(translateKey("config.error.summary", "Could not write the runtime summary"),
                      error);
            return;
        }
        const QString summaryPath = QDir(context().project->contentRootPath())
                .filePath(QStringLiteral("config/runtime_summary.json"));
        const QString message =
                translateKey("config.status.runtimeWritten", "Runtime summary written: %1").arg(summaryPath);
        if (inspector_ != nullptr) { inspector_->setRuntimeStatus(message); }
        setStatus(message);
    }

    bool ConfigModule::writeRuntimeSummary(QString *error)
    {
        const GameConfig *config = currentConfig();
        if (config == nullptr || context().project == nullptr)
        {
            if (error != nullptr)
            {
                *error = translateKey("config.error.noDocument",
                                      "There is no game configuration to summarise.");
            }
            return false;
        }
        const QString contentRoot = context().project->contentRootPath();
        const QString configDirectory = QDir(contentRoot).filePath(QStringLiteral("config"));
        if (!QDir().mkpath(configDirectory))
        {
            if (error != nullptr)
            {
                *error = translateKey("config.error.summaryDirectory",
                                      "Could not create the directory %1")
                        .arg(configDirectory);
            }
            return false;
        }
        const QString filePath = QDir(configDirectory).filePath(QStringLiteral("runtime_summary.json"));

        QJsonObject root;
        root[QStringLiteral("generatedAt")] =
                QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        root[QStringLiteral("project")] = context().project->name();
        root[QStringLiteral("contentRoot")] = QStringLiteral("Content");
        root[QStringLiteral("configDocument")] =
                QStringLiteral("config/%1.json").arg(QString::fromStdString(config->id));
        root[QStringLiteral("gameManifest")] = QStringLiteral("game.json");
        root[QStringLiteral("gameConfigId")] = QString::fromStdString(config->id);

        QJsonObject display;
        display[QStringLiteral("logicalWidth")] = config->logicalWidth;
        display[QStringLiteral("logicalHeight")] = config->logicalHeight;
        display[QStringLiteral("resolutionMode")] =
                QString::fromStdString(std::string(vstg::data::toString(config->resolutionMode)));
        display[QStringLiteral("vsync")] = config->vsync;
        display[QStringLiteral("frameRateLimit")] = config->frameRateLimit;
        display[QStringLiteral("integerScaling")] = config->integerScaling;
        QJsonArray presets;
        for (const vstg::data::ResolutionPreset &preset: config->resolutionPresets)
        {
            QJsonObject entry;
            entry[QStringLiteral("label")] =
                    QString::fromStdString(preset.label.resolve("en"));
            entry[QStringLiteral("width")] = preset.width;
            entry[QStringLiteral("height")] = preset.height;
            entry[QStringLiteral("simulateHighDpi")] = preset.simulateHighDpi;
            presets.append(entry);
        }
        display[QStringLiteral("presets")] = presets;
        root[QStringLiteral("display")] = display;

        QJsonObject audio;
        audio[QStringLiteral("masterVolume")] = readable(config->masterVolume);
        audio[QStringLiteral("musicVolume")] = readable(config->musicVolume);
        audio[QStringLiteral("sfxVolume")] = readable(config->sfxVolume);
        audio[QStringLiteral("voiceVolume")] = readable(config->voiceVolume);
        audio[QStringLiteral("bgmCrossFade")] = config->bgmCrossFade;
        audio[QStringLiteral("bgmFadeTicks")] = config->bgmFadeTicks;
        root[QStringLiteral("audio")] = audio;

        QJsonArray bgmStyles;
        const auto *contentDb = content();
        for (const vstg::data::BgmStyleRule &rule: config->bgmStyles)
        {
            QJsonObject entry;
            entry[QStringLiteral("style")] = QString::fromStdString(rule.style);
            entry[QStringLiteral("trackId")] = QString::fromStdString(rule.trackId);
            if (contentDb != nullptr && !rule.trackId.empty())
            {
                if (const vstg::data::AudioAsset *asset = contentDb->findAudio(rule.trackId))
                {
                    entry[QStringLiteral("trackTitle")] =
                            QString::fromStdString(asset->title.resolve("en"));
                    entry[QStringLiteral("path")] = QString::fromStdString(asset->path);
                }
            }
            entry[QStringLiteral("fadeTicks")] = rule.fadeTicks;
            entry[QStringLiteral("priority")] = rule.priority;
            entry[QStringLiteral("requireFlag")] = QString::fromStdString(rule.requireFlag);
            bgmStyles.append(entry);
        }
        root[QStringLiteral("bgmStyles")] = bgmStyles;
        root[QStringLiteral("bgmStyleResolution")] =
                translateKey("config.summary.bgmNote",
                             "The runtime plays the highest-priority rule whose style matches and whose requireFlag is set; with no matching rule it falls back to the first Music asset tagged with that style.");

        QJsonObject input;
        input[QStringLiteral("allowPlayerRebinding")] = config->allowPlayerRebinding;
        input[QStringLiteral("arrowKeyMode")] = config->arrowKeyMode;
        QJsonArray bindings;
        for (const KeyBinding &binding: config->keyBindings)
        {
            QJsonObject entry;
            entry[QStringLiteral("action")] = QString::fromStdString(binding.action);
            entry[QStringLiteral("actionLabel")] =
                    gameplayActionLabel(*context().i18n,
                                        QString::fromStdString(binding.action));
            QJsonObject primary;
            primary[QStringLiteral("code")] = binding.primary;
            primary[QStringLiteral("keyName")] = keyCodeName(binding.primary);
            entry[QStringLiteral("primary")] = primary;
            QJsonObject secondary;
            secondary[QStringLiteral("code")] = binding.secondary;
            secondary[QStringLiteral("keyName")] = keyCodeName(binding.secondary);
            entry[QStringLiteral("secondary")] = secondary;
            bindings.append(entry);
        }
        input[QStringLiteral("bindings")] = bindings;
        root[QStringLiteral("input")] = input;

        QJsonObject gameplay;
        gameplay[QStringLiteral("startingLives")] = config->startingLives;
        gameplay[QStringLiteral("startingBombs")] = config->startingBombs;
        gameplay[QStringLiteral("defaultDifficulty")] =
                QString::fromStdString(std::string(vstg::data::toString(config->defaultDifficulty)));
        gameplay[QStringLiteral("showHitbox")] = config->showHitbox;
        gameplay[QStringLiteral("hitboxVisualScale")] = readable(config->hitboxVisualScale);
        gameplay[QStringLiteral("continueCount")] = config->continueCount;
        root[QStringLiteral("gameplay")] = gameplay;

        QJsonObject startup;
        startup[QStringLiteral("splashScreen")] = idOrNone(config->splashScreen);
        startup[QStringLiteral("titleScreen")] = idOrNone(config->titleScreen);
        startup[QStringLiteral("story")] = idOrNone(config->story);
        startup[QStringLiteral("startupStage")] = idOrNone(config->startupStage);
        startup[QStringLiteral("endingScreen")] = idOrNone(config->endingScreen);
        startup[QStringLiteral("defaultFont")] = idOrNone(config->defaultFont);
        const vstg::data::ScreenLayoutMetrics layoutMetrics =
                vstg::data::layoutMetrics(config->layout);
        QJsonObject layout;
        layout[QStringLiteral("preset")] = QString::fromStdString(config->layout.preset);
        layout[QStringLiteral("canvasWidth")] = layoutMetrics.canvasWidth;
        layout[QStringLiteral("canvasHeight")] = layoutMetrics.canvasHeight;
        QJsonObject playfieldRect;
        playfieldRect[QStringLiteral("x")] = config->layout.playfield.x;
        playfieldRect[QStringLiteral("y")] = config->layout.playfield.y;
        playfieldRect[QStringLiteral("width")] = config->layout.playfield.width;
        playfieldRect[QStringLiteral("height")] = config->layout.playfield.height;
        layout[QStringLiteral("playfield")] = playfieldRect;
        layout[QStringLiteral("sidebarVisible")] = config->layout.sidebarVisible;
        QJsonObject sidebarRect;
        sidebarRect[QStringLiteral("x")] = config->layout.sidebar.x;
        sidebarRect[QStringLiteral("y")] = config->layout.sidebar.y;
        sidebarRect[QStringLiteral("width")] = config->layout.sidebar.width;
        sidebarRect[QStringLiteral("height")] = config->layout.sidebar.height;
        layout[QStringLiteral("sidebar")] = sidebarRect;
        QJsonObject sidebarColor;
        sidebarColor[QStringLiteral("r")] = readable(config->layout.sidebarColor.r);
        sidebarColor[QStringLiteral("g")] = readable(config->layout.sidebarColor.g);
        sidebarColor[QStringLiteral("b")] = readable(config->layout.sidebarColor.b);
        sidebarColor[QStringLiteral("a")] = readable(config->layout.sidebarColor.a);
        layout[QStringLiteral("sidebarColor")] = sidebarColor;
        layout[QStringLiteral("sidebarTexture")] =
                QString::fromStdString(config->layout.sidebarTexture);
        layout[QStringLiteral("sidebarTitle")] =
                QString::fromStdString(config->layout.sidebarTitle.resolve("en"));
        layout[QStringLiteral("hudOverlayScreen")] = idOrNone(config->layout.hudOverlayScreen);
        layout[QStringLiteral("drawSidebarHud")] = config->layout.drawSidebarHud;
        layout[QStringLiteral("showFrameBorder")] = config->layout.showFrameBorder;
        root[QStringLiteral("layout")] = layout;
        root[QStringLiteral("layoutNote")] =
                translateKey("config.summary.layoutNote",
                             "The runtime canvas is the bounding box of the playfield and the sidebar; the playfield must match the authored logical resolution.");

        root[QStringLiteral("startup")] = startup;
        root[QStringLiteral("startupSyncNote")] =
                translateKey("config.summary.startupNote",
                             "These entry points are also written to Content/game.json (splashScreen/titleScreen/story/startupStage/gameConfig).");

        QFile file(filePath);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            if (error != nullptr)
            {
                *error = translateKey("config.error.summaryWrite", "Could not write %1")
                        .arg(filePath);
            }
            return false;
        }
        const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Indented);
        if (file.write(json) != json.size())
        {
            if (error != nullptr)
            {
                *error = translateKey("config.error.summaryWrite", "Could not write %1")
                        .arg(filePath);
            }
            return false;
        }
        file.close();
        return true;
    }

    // =============================================================================
    // Helpers
    // =============================================================================

    void ConfigModule::setStatus(const QString &text) { if (context().status) { context().status(text); } }

    void ConfigModule::showError(const QString &title, const QString &message)
    {
        if (context().error) { context().error(title, message); } else { setStatus(message); }
    }

    QString ConfigModule::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context().i18n == nullptr) { return english; }
        return context().i18n->translate(QString::fromUtf8(key), english);
    }

    std::unique_ptr<EditorModule> createConfigModule() { return std::make_unique<ConfigModule>(); }
} // namespace vstg::designer

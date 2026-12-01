#include "modules/fonts/FontsModule.hpp"

#include <QAction>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QMainWindow>
#include <QMessageBox>
#include <QStandardPaths>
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
#include "modules/fonts/FontPreviewScene.hpp"
#include "modules/fonts/FontsInspector.hpp"
#include "modules/fonts/FontsSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::ContentDatabase;
        using vstg::data::DocumentType;
        using vstg::data::FontSpec;
        using vstg::data::GameConfig;

        QString sanitizeFontId(const QString &text)
        {
            QString result;
            for (const QChar character: text)
            {
                if (character.isLetterOrNumber()) { result.append(character.toLower()); } else if (
                    character == QLatin1Char(' ') || character == QLatin1Char('-') ||
                    character == QLatin1Char('_')) { result.append(QLatin1Char('_')); }
            }
            while (result.contains(QStringLiteral("__"))) { result.replace(QStringLiteral("__"), QStringLiteral("_")); }
            while (result.startsWith(QLatin1Char('_')) || result.endsWith(QLatin1Char('_')))
            {
                if (result.startsWith(QLatin1Char('_'))) result.remove(0, 1);
                if (result.endsWith(QLatin1Char('_'))) result.chop(1);
            }
            if (result.isEmpty()) { return {}; }
            if (result.at(0).isDigit()) { result.prepend(QStringLiteral("font_")); }
            return result;
        }
    } // namespace

    FontsModule::FontsModule(QObject *parent) : EditorModule(parent) {}

    FontsModule::~FontsModule() = default;

    // =============================================================================
    // Lifecycle
    // =============================================================================

    void FontsModule::initialize(EditorContext &ctx)
    {
        (void) ctx;
        scene_ = std::make_unique<FontPreviewScene>(context().i18n);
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
                if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
            });
        }
        if (ctx.shortcuts != nullptr)
        {
            QObject::connect(ctx.shortcuts, &ShortcutManager::shortcutsChanged, this,
                             [this]() { refreshActionTexts(); });
        }
        refreshActionTexts();
    }

    void FontsModule::shutdown() {}

    void FontsModule::createActions()
    {
        ShortcutManager *shortcuts = context().shortcuts;
        if (shortcuts == nullptr) { return; }
        shortcuts->defineAction(QStringLiteral("fonts.import"), QStringLiteral("tools"),
                                QStringLiteral("action.fonts.import"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+F")),
                                QStringLiteral("action.fonts.import.desc"));
        shortcuts->defineAction(QStringLiteral("fonts.setDefaultUI"), QStringLiteral("tools"),
                                QStringLiteral("action.fonts.setDefaultUI"), QStringList(),
                                QStringLiteral("action.fonts.setDefaultUI.desc"));
        importAction_ = shortcuts->ensureAction(QStringLiteral("fonts.import"), this);
        setDefaultAction_ = shortcuts->ensureAction(QStringLiteral("fonts.setDefaultUI"), this);
        if (importAction_ != nullptr)
        {
            QObject::connect(importAction_, &QAction::triggered, this, &FontsModule::importFonts);
        }
        if (setDefaultAction_ != nullptr)
        {
            QObject::connect(setDefaultAction_, &QAction::triggered, this,
                             &FontsModule::setAsDefaultUiFont);
        }
    }

    void FontsModule::refreshActionTexts()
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
        apply(importAction_, "fonts.action.import", "Import In-Game Fonts…");
        apply(setDefaultAction_, "fonts.action.setDefaultUi", "Set as Default UI Font");
    }

    void FontsModule::updateActionStates()
    {
        const bool projectOpen = context().project != nullptr && context().project->isOpen();
        const bool hasFont = currentFont() != nullptr;
        if (importAction_ != nullptr) importAction_->setEnabled(projectOpen);
        if (setDefaultAction_ != nullptr) setDefaultAction_->setEnabled(hasFont);
    }

    void FontsModule::retranslate()
    {
        if (inspector_ != nullptr) { inspector_->retranslate(); }
        refreshActionTexts();
    }

    // =============================================================================
    // Module contract
    // =============================================================================

    void FontsModule::ensureWidgets()
    {
        if (inspector_ != nullptr || context().window == nullptr) { return; }
        inspector_ = new FontsInspector(context(), context().window);
        QObject::connect(inspector_, &FontsInspector::documentSelected, this,
                         &FontsModule::onDocumentSelected);
        QObject::connect(inspector_, &FontsInspector::documentEdited, this,
                         &FontsModule::onDocumentEdited);
        QObject::connect(inspector_, &FontsInspector::createRequested, this, &FontsModule::createFont);
        QObject::connect(inspector_, &FontsInspector::importRequested, this, &FontsModule::importFonts);
        QObject::connect(inspector_, &FontsInspector::deleteRequested, this,
                         &FontsModule::deleteCurrent);
        QObject::connect(inspector_, &FontsInspector::setDefaultUiRequested, this,
                         &FontsModule::setAsDefaultUiFont);
    }

    QWidget *FontsModule::inspectorWidget()
    {
        ensureWidgets();
        if (inspector_ != nullptr && currentId_.isEmpty()) { inspector_->refreshLibrary(); }
        return inspector_;
    }

    PreviewScene *FontsModule::previewScene() { return scene_.get(); }

    QList<QAction *> FontsModule::moduleActions() { return {importAction_, setDefaultAction_}; }

    QList<DocumentType> FontsModule::documentTypes() const { return {DocumentType::Font}; }

    void FontsModule::onActivated()
    {
        ensureWidgets();
        if (inspector_ != nullptr)
        {
            inspector_->refreshLibrary();
            inspector_->selectDocument(currentId_);
        }
        updatePreview();
        updateActionStates();
    }

    // =============================================================================
    // Document state
    // =============================================================================

    vstg::data::ContentDatabase *FontsModule::mutableContent()
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    const vstg::data::ContentDatabase *FontsModule::content() const
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    vstg::data::FontSpec *FontsModule::currentFont()
    {
        auto *db = mutableContent();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findFont(currentId_.toStdString());
    }

    const vstg::data::FontSpec *FontsModule::currentFont() const
    {
        const auto *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findFont(currentId_.toStdString());
    }

    void FontsModule::registerDocument(const QString &id)
    {
        if (context().documents == nullptr || id.isEmpty() || currentFont() == nullptr) { return; }
        const QString locale = context().i18n != nullptr
                                   ? context().i18n->locale()
                                   : QStringLiteral("en");
        const QString name = fontDisplayName(*currentFont(), locale);
        context().documents->openDocument(DocumentType::Font, id, name, this,
                                          [this](QString *error) { return saveCurrentDocument(error); });
        context().documents->setActive(DocumentType::Font, id);
    }

    bool FontsModule::openDocument(DocumentType type, const QString &id)
    {
        if (type != DocumentType::Font) { return false; }
        if (mutableContent() == nullptr || mutableContent()->findFont(id.toStdString()) == nullptr) { return false; }
        currentId_ = id;
        if (inspector_ != nullptr) { inspector_->selectDocument(id); }
        registerDocument(id);
        currentDirty_ = false;
        updatePreview();
        updateActionStates();
        return true;
    }

    void FontsModule::selectFirstDocument()
    {
        const auto *db = content();
        if (db == nullptr || db->fontIds().empty())
        {
            currentId_.clear();
            if (inspector_ != nullptr) { inspector_->selectDocument(QString()); }
            updatePreview();
            updateActionStates();
            return;
        }
        openDocument(DocumentType::Font, QString::fromStdString(db->fontIds().front()));
    }

    bool FontsModule::saveCurrentDocument(QString *error)
    {
        if (context().project == nullptr || !context().project->isOpen() || currentId_.isEmpty()) { return true; }
        QString message;
        if (!context().project->saveContentDocument(DocumentType::Font, currentId_, &message))
        {
            if (error != nullptr) { *error = message; }
            return false;
        }
        if (context().documents != nullptr) { context().documents->markDirty(DocumentType::Font, currentId_, false); }
        currentDirty_ = false;
        updateActionStates();
        return true;
    }

    bool FontsModule::hasUnsavedChanges() const { return currentDirty_; }

    QString FontsModule::currentDocumentName() const
    {
        const FontSpec *font = currentFont();
        if (font == nullptr) { return {}; }
        const QString locale = context().i18n != nullptr
                                   ? context().i18n->locale()
                                   : QStringLiteral("en");
        return fontDisplayName(*font, locale);
    }

    void FontsModule::updatePreview()
    {
        if (scene_ == nullptr) { return; }
        const FontSpec *font = currentFont();
        if (font == nullptr)
        {
            scene_->clear();
            return;
        }
        const QString absolute =
                fontAbsolutePath(context().project, QString::fromStdString(font->file));
        const bool exists = !absolute.isEmpty() && QFileInfo::exists(absolute);
        scene_->setFont(*font, absolute, exists);
        if (inspector_ != nullptr)
        {
            if (!exists)
            {
                inspector_->setFileStatus(
                    translateKey("fonts.status.missingFile",
                                 "Font file missing: the canvas shows the embedded fallback specimen."));
            }
        }
    }

    void FontsModule::onDocumentSelected(const QString &id)
    {
        if (id == currentId_) { return; }
        currentId_ = id;
        currentDirty_ = false;
        registerDocument(id);
        updatePreview();
        updateActionStates();
    }

    void FontsModule::onDocumentEdited(const QString &id)
    {
        if (id == currentId_) { currentDirty_ = true; }
        updatePreview();
        updateActionStates();
    }

    void FontsModule::onProjectOpened()
    {
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        if (currentFont() == nullptr) { selectFirstDocument(); } else
        {
            if (inspector_ != nullptr) { inspector_->selectDocument(currentId_); }
            updatePreview();
        }
        updateActionStates();
    }

    void FontsModule::onProjectClosed()
    {
        currentId_.clear();
        currentDirty_ = false;
        if (scene_ != nullptr) { scene_->clear(); }
        if (inspector_ != nullptr)
        {
            inspector_->refreshLibrary();
            inspector_->selectDocument(QString());
            inspector_->setFileStatus(QString());
        }
        updateActionStates();
    }

    void FontsModule::onProjectSaved()
    {
        currentDirty_ = false;
        updateActionStates();
    }

    // =============================================================================
    // Library commands
    // =============================================================================

    void FontsModule::createFont()
    {
        if (mutableContent() == nullptr)
        {
            setStatus(translateKey("fonts.status.noProject", "Open a project first."));
            return;
        }
        const QString id = context().assets != nullptr
                               ? context().assets->suggestNewId(DocumentType::Font)
                               : QStringLiteral("font_01");
        QString error;
        if (!context().project->createContentDocument(DocumentType::Font, id, &error))
        {
            showError(translateKey("fonts.error.create", "Could not create the font"), error);
            return;
        }
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        openDocument(DocumentType::Font, id);
        setStatus(translateKey("fonts.status.created", "Created in-game font %1").arg(id));
    }

    void FontsModule::importFonts()
    {
        if (context().project == nullptr || !context().project->isOpen())
        {
            setStatus(translateKey("fonts.status.noProject", "Open a project first."));
            return;
        }
        const QString startDirectory = context().project->rootPath().isEmpty()
                                           ? QStandardPaths::writableLocation(
                                               QStandardPaths::DocumentsLocation)
                                           : context().project->rootPath();
        const QStringList files = QFileDialog::getOpenFileNames(
            context().window, translateKey("fonts.import.title", "Import in-game fonts"),
            startDirectory,
            translateKey("fonts.import.filter", "Font files (*.ttf *.otf *.ttc)"));
        if (files.isEmpty()) { return; }
        QStringList imported;
        QString error;
        if (!context().project->importFont(files, &imported, &error))
        {
            showError(translateKey("fonts.error.import", "Import failed"), error);
            return;
        }
        ContentDatabase *db = mutableContent();
        QString firstId;
        int created = 0;
        for (const QString &name: imported)
        {
            if (db == nullptr) { break; }
            const QString stem = QFileInfo(name).completeBaseName();
            QString base = sanitizeFontId(stem);
            if (base.isEmpty()) { base = QStringLiteral("font_asset"); }
            QString id = base;
            for (int suffix = 2; db->findFont(id.toStdString()) != nullptr; ++suffix)
            {
                id = QStringLiteral("%1_%2").arg(base).arg(suffix);
            }
            if (!context().project->createContentDocument(DocumentType::Font, id, &error))
            {
                showError(translateKey("fonts.error.create", "Could not create the font"), error);
                continue;
            }
            FontSpec *font = db->findFont(id.toStdString());
            if (font == nullptr) { continue; }
            font->name = vstg::data::LocalizedText(stem.toStdString());
            font->family = stem.toStdString();
            font->file = QStringLiteral("fonts/%1").arg(name).toStdString();
            font->locales = {"en", "zh-CN", "zh-TW", "ja", "ko"};
            font->usages = {"ui"};
            font->fallbackId.clear();
            QString saveError;
            if (!context().project->saveContentDocument(DocumentType::Font, id, &saveError))
            {
                showError(translateKey("fonts.error.save", "Could not save the imported font"),
                          saveError);
            }
            ++created;
            if (firstId.isEmpty()) { firstId = id; }
        }
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        if (!firstId.isEmpty()) { openDocument(DocumentType::Font, firstId); }
        setStatus(translateKey("fonts.status.imported", "Imported %1 in-game font(s).").arg(created));
    }

    void FontsModule::deleteCurrent()
    {
        const FontSpec *font = currentFont();
        if (font == nullptr)
        {
            setStatus(translateKey("fonts.status.noSelection", "Select an in-game font first."));
            return;
        }
        const QString id = currentId_;
        const QStringList usages = context().assets != nullptr
                                       ? context().assets->usagesOf(DocumentType::Font, id)
                                       : QStringList();
        QString message =
                translateKey("fonts.delete.confirm", "Delete the in-game font \"%1\"?\n\nThis removes %2 "
                             "from the project.")
                .arg(id, QString::fromStdString(font->file));
        if (!usages.isEmpty())
        {
            message += translateKey("fonts.delete.used", "\n\nIt is still referenced by:\n%1")
                    .arg(usages.join(QLatin1Char('\n')));
        }
        if (QMessageBox::question(context().window,
                                  translateKey("fonts.delete.title", "Delete in-game font"),
                                  message) != QMessageBox::Yes) { return; }
        QString error;
        if (!context().project->deleteContentDocument(DocumentType::Font, id, &error))
        {
            showError(translateKey("fonts.error.delete", "Delete failed"), error);
            return;
        }
        if (context().documents != nullptr) { context().documents->closeDocument(DocumentType::Font, id); }
        currentId_.clear();
        currentDirty_ = false;
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        selectFirstDocument();
        setStatus(translateKey("fonts.status.deleted", "Deleted in-game font %1").arg(id));
    }

    void FontsModule::setAsDefaultUiFont()
    {
        const FontSpec *font = currentFont();
        if (font == nullptr)
        {
            setStatus(translateKey("fonts.status.noSelection", "Select an in-game font first."));
            return;
        }
        ContentDatabase *db = mutableContent();
        if (db == nullptr)
        {
            setStatus(translateKey("fonts.status.noProject", "Open a project first."));
            return;
        }
        GameConfig *config = nullptr;
        std::string configId = db->manifest().gameConfig;
        if (!configId.empty()) { config = db->findGameConfig(configId); }
        if (config == nullptr && !db->gameConfigIds().empty())
        {
            configId = db->gameConfigIds().front();
            config = db->findGameConfig(configId);
        }
        if (config == nullptr)
        {
            showError(translateKey("fonts.error.noConfig", "No game configuration"),
                      translateKey("fonts.error.noConfigText",
                                   "This project has no GameConfig document. Create one in the Game "
                                   "Config module first, then set the default UI font again."));
            return;
        }
        const QString fontId = QString::fromStdString(font->id);
        config->defaultFont = font->id;
        QString error;
        if (!context().project->saveContentDocument(DocumentType::GameConfig,
                                                    QString::fromStdString(configId), &error))
        {
            showError(translateKey("fonts.error.saveConfig", "Could not save the game configuration"),
                      error);
            return;
        }
        // The game manifest is the entry point the runtime reads: keep it pointing at
        // the configuration that now carries the new default font.
        vstg::data::GameManifest &manifest = db->manifest();
        if (manifest.gameConfig != configId)
        {
            manifest.gameConfig = configId;
            QString manifestError;
            if (!context().project->saveContentDocument(DocumentType::Manifest, QString(),
                                                        &manifestError))
            {
                showError(translateKey("fonts.error.saveManifest",
                                       "Could not save the game manifest"),
                          manifestError);
            }
        }
        if (inspector_ != nullptr) { inspector_->selectDocument(currentId_); }
        setStatus(translateKey("fonts.status.defaultUiSet",
                               "Default UI font set to %1 (GameConfig %2).")
            .arg(fontId, QString::fromStdString(configId)));
    }

    // =============================================================================
    // Helpers
    // =============================================================================

    void FontsModule::setStatus(const QString &text) { if (context().status) { context().status(text); } }

    void FontsModule::showError(const QString &title, const QString &message)
    {
        if (context().error) { context().error(title, message); } else { setStatus(message); }
    }

    QString FontsModule::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context().i18n == nullptr) { return english; }
        return context().i18n->translate(QString::fromUtf8(key), english);
    }

    std::unique_ptr<EditorModule> createFontsModule() { return std::make_unique<FontsModule>(); }
} // namespace vstg::designer

#include "modules/background/BackgroundModule.hpp"

#include <QAction>
#include <QKeySequence>
#include <QMainWindow>
#include <QMessageBox>
#include <QWidget>

#include <algorithm>
#include <string>
#include <utility>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "modules/background/BackgroundInspector.hpp"
#include "modules/background/BackgroundPreviewScene.hpp"
#include "modules/background/BackgroundSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::Background;
        using vstg::data::ContentDatabase;
        using vstg::data::DocumentType;
    } // namespace

    BackgroundModule::BackgroundModule(QObject *parent) : EditorModule(parent) {}

    BackgroundModule::~BackgroundModule() = default;

    // =============================================================================
    // Lifecycle
    // =============================================================================

    void BackgroundModule::initialize(EditorContext &context)
    {
        scene_ = std::make_unique<BackgroundPreviewScene>(context.i18n);
        createActions();

        if (context.i18n != nullptr)
        {
            QObject::connect(context.i18n, &LanguageManager::localeChanged, this,
                             [this](const QString &) { retranslate(); });
        }
        if (context.assets != nullptr)
        {
            QObject::connect(context.assets, &AssetDatabase::rebuilt, this,
                             [this]()
                             {
                                 if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
                             });
        }
        if (context.shortcuts != nullptr)
        {
            QObject::connect(context.shortcuts, &ShortcutManager::shortcutsChanged, this,
                             [this]() { refreshActionTexts(); });
        }
        refreshActionTexts();
        updateActionStates();
    }

    void BackgroundModule::shutdown() {}

    void BackgroundModule::createActions()
    {
        ShortcutManager *shortcuts = context().shortcuts;
        if (shortcuts == nullptr) { return; }
        shortcuts->defineAction(QStringLiteral("background.create"), QStringLiteral("tools"),
                                QStringLiteral("action.background.create"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+B")),
                                QStringLiteral("action.background.create.desc"));
        shortcuts->defineAction(QStringLiteral("background.delete"), QStringLiteral("tools"),
                                QStringLiteral("action.background.delete"), QStringList(),
                                QStringLiteral("action.background.delete.desc"));
        createAction_ = shortcuts->ensureAction(QStringLiteral("background.create"), this);
        deleteAction_ = shortcuts->ensureAction(QStringLiteral("background.delete"), this);
        if (createAction_ != nullptr)
        {
            QObject::connect(createAction_, &QAction::triggered, this,
                             &BackgroundModule::createBackground);
        }
        if (deleteAction_ != nullptr)
        {
            QObject::connect(deleteAction_, &QAction::triggered, this,
                             &BackgroundModule::deleteCurrent);
        }
    }

    void BackgroundModule::refreshActionTexts()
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
        apply(createAction_, "background.action.create", "New Background…");
        apply(deleteAction_, "background.action.delete", "Delete Background");
    }

    void BackgroundModule::updateActionStates()
    {
        const bool projectOpen = context().project != nullptr && context().project->isOpen();
        if (createAction_ != nullptr) createAction_->setEnabled(projectOpen);
        if (deleteAction_ != nullptr) deleteAction_->setEnabled(currentBackground() != nullptr);
    }

    void BackgroundModule::retranslate()
    {
        if (inspector_ != nullptr) { inspector_->retranslate(); }
        refreshActionTexts();
    }

    // =============================================================================
    // Module contract
    // =============================================================================

    void BackgroundModule::ensureWidgets()
    {
        if (inspector_ != nullptr || context().window == nullptr) { return; }
        inspector_ = new BackgroundInspector(context(), context().window);
        QObject::connect(inspector_, &BackgroundInspector::documentSelected, this,
                         &BackgroundModule::onDocumentSelected);
        QObject::connect(inspector_, &BackgroundInspector::documentEdited, this,
                         &BackgroundModule::onDocumentEdited);
        QObject::connect(inspector_, &BackgroundInspector::createRequested, this,
                         &BackgroundModule::createBackground);
        QObject::connect(inspector_, &BackgroundInspector::deleteRequested, this,
                         &BackgroundModule::deleteCurrent);
    }

    QWidget *BackgroundModule::inspectorWidget()
    {
        ensureWidgets();
        if (inspector_ != nullptr && currentId_.isEmpty()) { inspector_->refreshLibrary(); }
        return inspector_;
    }

    PreviewScene *BackgroundModule::previewScene() { return scene_.get(); }

    QList<QAction *> BackgroundModule::moduleActions() { return {createAction_, deleteAction_}; }

    QList<DocumentType> BackgroundModule::documentTypes() const { return {DocumentType::Background}; }

    void BackgroundModule::onActivated()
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

    vstg::data::ContentDatabase *BackgroundModule::mutableContent()
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    const vstg::data::ContentDatabase *BackgroundModule::content() const
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    vstg::data::Background *BackgroundModule::currentBackground()
    {
        auto *db = mutableContent();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findBackground(currentId_.toStdString());
    }

    const vstg::data::Background *BackgroundModule::currentBackground() const
    {
        const auto *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findBackground(currentId_.toStdString());
    }

    void BackgroundModule::registerDocument(const QString &id)
    {
        if (context().documents == nullptr || id.isEmpty() || currentBackground() == nullptr) { return; }
        const QString locale = context().i18n != nullptr
                                   ? context().i18n->locale()
                                   : QStringLiteral("en");
        const QString name = backgroundeditor::displayName(*currentBackground(), locale);
        context().documents->openDocument(DocumentType::Background, id, name, this,
                                          [this](QString *error) { return saveCurrentDocument(error); });
        context().documents->setActive(DocumentType::Background, id);
    }

    bool BackgroundModule::openDocument(DocumentType type, const QString &id)
    {
        if (type != DocumentType::Background) { return false; }
        if (mutableContent() == nullptr || mutableContent()->findBackground(id.toStdString()) == nullptr)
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

    void BackgroundModule::selectFirstDocument()
    {
        const auto *db = content();
        if (db == nullptr || db->backgroundIds().empty())
        {
            currentId_.clear();
            if (inspector_ != nullptr) { inspector_->selectDocument(QString()); }
            updatePreview();
            updateActionStates();
            return;
        }
        openDocument(DocumentType::Background,
                     QString::fromStdString(db->backgroundIds().front()));
    }

    bool BackgroundModule::saveCurrentDocument(QString *error)
    {
        if (context().project == nullptr || !context().project->isOpen() || currentId_.isEmpty())
        {
            return true;
        }
        QString message;
        if (!context().project->saveContentDocument(DocumentType::Background, currentId_, &message))
        {
            if (error != nullptr) { *error = message; }
            return false;
        }
        if (context().documents != nullptr)
        {
            context().documents->markDirty(DocumentType::Background, currentId_, false);
        }
        currentDirty_ = false;
        updateActionStates();
        return true;
    }

    bool BackgroundModule::hasUnsavedChanges() const { return currentDirty_; }

    QString BackgroundModule::currentDocumentName() const
    {
        const Background *background = currentBackground();
        if (background == nullptr) { return {}; }
        const QString locale = context().i18n != nullptr
                                   ? context().i18n->locale()
                                   : QStringLiteral("en");
        return backgroundeditor::displayName(*background, locale);
    }

    void BackgroundModule::updatePreview()
    {
        if (scene_ == nullptr) { return; }
        const Background *background = currentBackground();
        if (background == nullptr)
        {
            scene_->clear();
            return;
        }
        scene_->setBackground(*background);
    }

    void BackgroundModule::onDocumentSelected(const QString &id)
    {
        if (id == currentId_) { return; }
        currentId_ = id;
        currentDirty_ = false;
        registerDocument(id);
        updatePreview();
        updateActionStates();
    }

    void BackgroundModule::onDocumentEdited(const QString &id)
    {
        if (id == currentId_) { currentDirty_ = true; }
        updatePreview();
        updateActionStates();
    }

    void BackgroundModule::onProjectOpened()
    {
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        if (currentBackground() == nullptr) { selectFirstDocument(); } else
        {
            if (inspector_ != nullptr) { inspector_->selectDocument(currentId_); }
            updatePreview();
        }
        updateActionStates();
    }

    void BackgroundModule::onProjectClosed()
    {
        currentId_.clear();
        currentDirty_ = false;
        if (scene_ != nullptr) { scene_->clear(); }
        if (inspector_ != nullptr)
        {
            inspector_->refreshLibrary();
            inspector_->selectDocument(QString());
        }
        updateActionStates();
    }

    void BackgroundModule::onProjectSaved()
    {
        currentDirty_ = false;
        updateActionStates();
    }

    // =============================================================================
    // Library commands
    // =============================================================================

    void BackgroundModule::createBackground()
    {
        if (mutableContent() == nullptr)
        {
            setStatus(translateKey("background.status.noProject", "Open a project first."));
            return;
        }
        const QString id = context().assets != nullptr
                               ? context().assets->suggestNewId(DocumentType::Background)
                               : QStringLiteral("bg_01");
        QString error;
        if (!context().project->createContentDocument(DocumentType::Background, id, &error))
        {
            showError(translateKey("background.error.create", "Could not create the background"),
                      error);
            return;
        }
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        openDocument(DocumentType::Background, id);
        setStatus(translateKey("background.status.created", "Created background %1").arg(id));
    }

    void BackgroundModule::deleteCurrent()
    {
        const Background *background = currentBackground();
        if (background == nullptr)
        {
            setStatus(translateKey("background.status.noSelection", "Select a background first."));
            return;
        }
        const QString id = currentId_;
        const QStringList usages = context().assets != nullptr
                                       ? context().assets->usagesOf(DocumentType::Background, id)
                                       : QStringList();
        QString message = translateKey("background.delete.confirm",
                                       "Delete the background \"%1\"?\n\nThis removes the document file from the project.")
                .arg(id);
        if (!usages.isEmpty())
        {
            message += translateKey("background.delete.used",
                                    "\n\nIt is still referenced by:\n%1")
                    .arg(usages.join(QLatin1Char('\n')));
        }
        if (QMessageBox::question(context().window,
                                  translateKey("background.delete.title", "Delete background"),
                                  message) != QMessageBox::Yes)
        {
            return;
        }
        QString error;
        if (!context().project->deleteContentDocument(DocumentType::Background, id, &error))
        {
            showError(translateKey("background.error.delete", "Delete failed"), error);
            return;
        }
        if (context().documents != nullptr)
        {
            context().documents->closeDocument(DocumentType::Background, id);
        }
        currentId_.clear();
        currentDirty_ = false;
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        selectFirstDocument();
        setStatus(translateKey("background.status.deleted", "Deleted background %1").arg(id));
    }

    // =============================================================================
    // Helpers
    // =============================================================================

    void BackgroundModule::setStatus(const QString &text)
    {
        if (context().status) { context().status(text); }
    }

    void BackgroundModule::showError(const QString &title, const QString &message)
    {
        if (context().error) { context().error(title, message); } else { setStatus(message); }
    }

    QString BackgroundModule::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context().i18n == nullptr) { return english; }
        return context().i18n->translate(QString::fromUtf8(key), english);
    }

    std::unique_ptr<EditorModule> createBackgroundModule()
    {
        return std::make_unique<BackgroundModule>();
    }
} // namespace vstg::designer

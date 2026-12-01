#include "modules/config/ConfigInspector.hpp"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <string>
#include <utility>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/config/BgmStyleTable.hpp"
#include "modules/config/ConfigLocalizedTextEdit.hpp"
#include "modules/config/ConfigSupport.hpp"
#include "modules/config/KeyBindingTable.hpp"
#include "modules/config/ResolutionPresetTable.hpp"
#include "modules/config/ScreenLayoutEditor.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::DocumentType;
        using vstg::data::GameConfig;
        using vstg::data::KeyBinding;
        using vstg::data::ResolutionPreset;
        using vstg::data::BgmStyleRule;
    } // namespace

    ConfigInspector::ConfigInspector(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(context)
    {
        setObjectName(QStringLiteral("configInspector"));
        buildUi();
        refreshDocuments();
        rebuild();
    }

    QString ConfigInspector::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context_.i18n == nullptr) { return english; }
        return context_.i18n->translate(QString::fromUtf8(key), english);
    }

    void ConfigInspector::addHint(PropertyGrid *grid, const QString &text) const
    {
        if (grid == nullptr) { return; }
        auto *label = new QLabel(grid);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        label->setText(text);
        label->setStyleSheet(QStringLiteral("color: palette(mid);"));
        grid->addWidgetRow(QString(), label);
    }

    void ConfigInspector::buildUi()
    {
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(8, 8, 8, 8);
        root->setSpacing(6);

        auto *header = new QHBoxLayout();
        header->setSpacing(6);
        documentCombo_ = new QComboBox(this);
        newButton_ = new QPushButton(this);
        header->addWidget(documentCombo_, 1);
        header->addWidget(newButton_);
        root->addLayout(header);

        tabs_ = new QTabWidget(this);
        tabs_->setDocumentMode(true);
        root->addWidget(tabs_, 1);

        auto *footer = new QHBoxLayout();
        generateButton_ = new QPushButton(this);
        statusLabel_ = new QLabel(this);
        statusLabel_->setWordWrap(true);
        statusLabel_->setTextFormat(Qt::PlainText);
        footer->addWidget(generateButton_);
        footer->addWidget(statusLabel_, 1);
        root->addLayout(footer);

        connect(newButton_, &QPushButton::clicked, this, &ConfigInspector::createRequested);
        connect(generateButton_, &QPushButton::clicked, this,
                &ConfigInspector::generateRuntimeRequested);
        connect(documentCombo_, &QComboBox::currentIndexChanged, this, [this](int)
        {
            if (updating_) { return; }
            const QString id = documentCombo_->currentData().toString();
            if (id.isEmpty() || id == currentId_) { return; }
            currentId_ = id;
            rebuild();
            emit documentSelected(id);
        });
    }

    vstg::data::ContentDatabase *ConfigInspector::content()
    {
        if (context_.project == nullptr || !context_.project->isOpen()) { return nullptr; }
        return &context_.project->content();
    }

    vstg::data::GameConfig *ConfigInspector::current()
    {
        auto *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findGameConfig(currentId_.toStdString());
    }

    void ConfigInspector::refreshDocuments()
    {
        const QString previousId = currentId_;
        updating_ = true;
        documentCombo_->clear();
        auto *db = content();
        if (db != nullptr)
        {
            const QString locale = context_.i18n != nullptr
                                       ? context_.i18n->locale()
                                       : QStringLiteral("en");
            for (const std::string &id: db->gameConfigIds())
            {
                const QString qid = QString::fromStdString(id);
                QString title;
                if (context_.project != nullptr)
                {
                    title = context_.project->localizedName(DocumentType::GameConfig, qid, locale);
                }
                documentCombo_->addItem(title.isEmpty() || title == qid
                                            ? qid
                                            : QStringLiteral("%1 — %2").arg(qid, title),
                                        qid);
            }
        }
        // Prefer the configuration the game manifest points at.
        QString desired = currentId_;
        if (desired.isEmpty() && db != nullptr)
        {
            const vstg::data::GameConfig *active = activeGameConfig(db);
            if (active != nullptr) { desired = QString::fromStdString(active->id); }
        }
        int desiredIndex = -1;
        for (int index = 0; index < documentCombo_->count(); ++index)
        {
            if (documentCombo_->itemData(index).toString() == desired)
            {
                desiredIndex = index;
                break;
            }
        }
        if (desiredIndex >= 0)
        {
            documentCombo_->setCurrentIndex(desiredIndex);
            currentId_ = documentCombo_->itemData(desiredIndex).toString();
        } else if (documentCombo_->count() > 0)
        {
            documentCombo_->setCurrentIndex(0);
            currentId_ = documentCombo_->itemData(0).toString();
        } else { currentId_.clear(); }
        updating_ = false;
        if (currentId_ != previousId)
        {
            rebuild();
            emit documentSelected(currentId_);
        }
    }

    void ConfigInspector::selectDocument(const QString &id)
    {
        currentId_ = id;
        if (!id.isEmpty() && documentCombo_->count() > 0)
        {
            const int index = documentCombo_->findData(id);
            if (index >= 0)
            {
                updating_ = true;
                documentCombo_->setCurrentIndex(index);
                updating_ = false;
            }
        }
        rebuild();
    }

    void ConfigInspector::clearTabs()
    {
        if (tabs_ == nullptr) { return; }
        while (tabs_->count() > 0)
        {
            QWidget *page = tabs_->widget(0);
            tabs_->removeTab(0);
            if (page != nullptr) { page->deleteLater(); }
        }
        presets_ = nullptr;
        layoutEditor_ = nullptr;
        bgmStyles_ = nullptr;
        bindings_ = nullptr;
    }

    void ConfigInspector::retranslate()
    {
        newButton_->setText(translateKey("config.panel.new", "New Configuration"));
        documentCombo_->setToolTip(translateKey("config.panel.documentHint",
                                                "GameConfig document the runtime reads"));
        generateButton_->setText(translateKey("config.panel.generateRuntime",
                                              "Generate Runtime Config Summary"));
        refreshDocuments();
        rebuild();
    }

    void ConfigInspector::setRuntimeStatus(const QString &text) { statusLabel_->setText(text); }

    void ConfigInspector::applyEdit(const std::function < void(GameConfig &) > &mutator)
    {
        GameConfig *config = current();
        if (config == nullptr || !mutator) { return; }
        mutator(*config);
        const QString id = QString::fromStdString(config->id);
        if (context_.documents != nullptr) { context_.documents->markDirty(DocumentType::GameConfig, id, true); }
        emit documentEdited(id);
    }

    void ConfigInspector::rebuild()
    {
        const int previousTab = tabs_ != nullptr ? tabs_->currentIndex() : 0;
        clearTabs();
        vstg::data::ContentDatabase *db = content();
        GameConfig *config = current();
        if (db == nullptr)
        {
            auto *page = new QWidget(tabs_);
            auto *layout = new QVBoxLayout(page);
            auto *label = new QLabel(translateKey("config.panel.noProject",
                                                  "Open a project to edit its game configuration."),
                                     page);
            label->setWordWrap(true);
            label->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            layout->addWidget(label);
            layout->addStretch(1);
            tabs_->addTab(page, translateKey("config.tab.display", "Display"));
            generateButton_->setEnabled(false);
            return;
        }
        if (config == nullptr)
        {
            auto *page = new QWidget(tabs_);
            auto *layout = new QVBoxLayout(page);
            auto *label = new QLabel(
                translateKey("config.panel.noDocument",
                             "This project has no GameConfig document yet. Use \"New Configuration\" to create Content/config/default.json."),
                page);
            label->setWordWrap(true);
            label->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            layout->addWidget(label);
            layout->addStretch(1);
            tabs_->addTab(page, translateKey("config.tab.display", "Display"));
            generateButton_->setEnabled(false);
            return;
        }
        generateButton_->setEnabled(true);
        if (context_.i18n == nullptr)
        {
            auto *page = new QWidget(tabs_);
            auto *layout = new QVBoxLayout(page);
            auto *label = new QLabel(translateKey("config.panel.noI18n",
                                                  "The editor language service is not available."),
                                     page);
            layout->addWidget(label);
            layout->addStretch(1);
            tabs_->addTab(page, translateKey("config.tab.display", "Display"));
            generateButton_->setEnabled(false);
            return;
        }

        // ---- Screen layout -----------------------------------------------------
        {
            auto *page = new QWidget(tabs_);
            auto *layout = new QVBoxLayout(page);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(6);
            layoutEditor_ = new ScreenLayoutEditor(context_, page);
            layoutEditor_->setLayout(config->layout);
            layoutEditor_->retranslate();
            layoutEditor_->onChanged = [this](const vstg::data::GameScreenLayout &screenLayout)
            {
                applyEdit([&screenLayout](GameConfig &doc) { doc.layout = screenLayout; });
            };
            layoutEditor_->onSyncLogicalRequested = [this]()
            {
                const vstg::data::GameScreenLayout screenLayout = layoutEditor_ != nullptr
                                                                      ? layoutEditor_->layout()
                                                                      : vstg::data::GameScreenLayout{};
                applyEdit([&screenLayout](GameConfig &doc)
                {
                    doc.logicalWidth = std::max(1, screenLayout.playfield.width);
                    doc.logicalHeight = std::max(1, screenLayout.playfield.height);
                });
                // The Display tab shows the authored logical resolution: rebuild so
                // both tabs display the newly synced values.
                rebuild();
            };
            layout->addWidget(layoutEditor_, 1);
            tabs_->addTab(page, translateKey("config.tab.layout", "Screen Layout"));
        }

        // ---- Display -----------------------------------------------------------
        {
            auto *page = new QWidget(tabs_);
            auto *layout = new QVBoxLayout(page);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(6);
            auto *grid = new PropertyGrid(page);

            grid->addSection(translateKey("config.display.section.resolution", "Logical resolution"));
            grid->addSpinBox(translateKey("config.display.width", "Logical width"),
                             config->logicalWidth, 320, 7680, [this](int value)
                             {
                                 applyEdit([value](GameConfig &doc) { doc.logicalWidth = value; });
                             },
                             translateKey("config.display.px", " px"));
            grid->addSpinBox(translateKey("config.display.height", "Logical height"),
                             config->logicalHeight, 240, 4320, [this](int value)
                             {
                                 applyEdit([value](GameConfig &doc) { doc.logicalHeight = value; });
                             },
                             translateKey("config.display.px", " px"));
            grid->addComboBox(translateKey("config.display.mode", "Resolution mode"),
                              resolutionModeLabels(*context_.i18n),
                              std::clamp(static_cast<int>(config->resolutionMode), 0, 2),
                              [this](int selected)
                              {
                                  applyEdit([selected](GameConfig &doc)
                                  {
                                      doc.resolutionMode = static_cast<vstg::data::ResolutionMode>(
                                          std::clamp(selected, 0, 2));
                                  });
                              });
            grid->addSection(translateKey("config.display.section.window", "Window"));
            grid->addCheckBox(translateKey("config.display.vsync", "Vertical sync (vsync)"),
                              config->vsync, [this](bool checked)
                              {
                                  applyEdit([checked](GameConfig &doc) { doc.vsync = checked; });
                              });
            grid->addSpinBox(translateKey("config.display.frameRateLimit", "Frame rate limit"),
                             config->frameRateLimit, 0, 480, [this](int value)
                             {
                                 applyEdit([value](GameConfig &doc) { doc.frameRateLimit = value; });
                             },
                             translateKey("config.display.fps", " fps"));
            addHint(grid, translateKey("config.display.frameRateHint",
                                       "0 = unlimited (follow the display refresh rate)."));
            grid->addCheckBox(translateKey("config.display.integerScaling", "Integer scaling"),
                              config->integerScaling, [this](bool checked)
                              {
                                  applyEdit([checked](GameConfig &doc) { doc.integerScaling = checked; });
                              });
            addHint(grid, translateKey("config.display.previewHint",
                                       "The canvas preview uses the screen layout's derived canvas size (Screen Layout tab). This logical resolution is the game playfield size and should match the layout playfield."));
            layout->addWidget(grid, 1);

            presets_ = new ResolutionPresetTable(context_, page);
            presets_->setPresets(config->resolutionPresets);
            presets_->onChanged = [this](const std::vector<ResolutionPreset> &presets)
            {
                applyEdit([&presets](GameConfig &doc) { doc.resolutionPresets = presets; });
            };
            layout->addWidget(presets_, 2);
            tabs_->addTab(page, translateKey("config.tab.display", "Display"));
        }

        // ---- Audio / BGM -------------------------------------------------------
        {
            auto *page = new QWidget(tabs_);
            auto *layout = new QVBoxLayout(page);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(6);
            auto *grid = new PropertyGrid(page);

            grid->addSection(translateKey("config.audio.section.volumes", "Volumes"));
            grid->addDoubleSpinBox(translateKey("config.audio.master", "Master volume"),
                                   config->masterVolume, 0.0, 1.0, 2, [this](double value)
                                   {
                                       applyEdit([value](GameConfig &doc)
                                       {
                                           doc.masterVolume = static_cast<float>(value);
                                       });
                                   });
            grid->addDoubleSpinBox(translateKey("config.audio.music", "Music volume"),
                                   config->musicVolume, 0.0, 1.0, 2, [this](double value)
                                   {
                                       applyEdit([value](GameConfig &doc)
                                       {
                                           doc.musicVolume = static_cast<float>(value);
                                       });
                                   });
            grid->addDoubleSpinBox(translateKey("config.audio.sfx", "SFX volume"),
                                   config->sfxVolume, 0.0, 1.0, 2, [this](double value)
                                   {
                                       applyEdit([value](GameConfig &doc)
                                       {
                                           doc.sfxVolume = static_cast<float>(value);
                                       });
                                   });
            grid->addDoubleSpinBox(translateKey("config.audio.voice", "Voice volume"),
                                   config->voiceVolume, 0.0, 1.0, 2, [this](double value)
                                   {
                                       applyEdit([value](GameConfig &doc)
                                       {
                                           doc.voiceVolume = static_cast<float>(value);
                                       });
                                   });
            grid->addCheckBox(translateKey("config.audio.crossFade", "Crossfade BGM changes"),
                              config->bgmCrossFade, [this](bool checked)
                              {
                                  applyEdit([checked](GameConfig &doc) { doc.bgmCrossFade = checked; });
                              });
            grid->addSpinBox(translateKey("config.audio.fadeTicks", "Default BGM fade"),
                             config->bgmFadeTicks, 0, 2400, [this](int value)
                             {
                                 applyEdit([value](GameConfig &doc) { doc.bgmFadeTicks = value; });
                             },
                             translateKey("config.audio.ticks", " ticks"));
            grid->addSection(translateKey("config.audio.section.styles", "BGM style switching"));
            addHint(grid, translateKey("config.audio.styleHint",
                                       "The runtime switches BGM style by picking the highest-priority rule whose style matches and whose require flag is set. When no rule matches it falls back to the first Music asset tagged with that style."));
            layout->addWidget(grid, 1);

            bgmStyles_ = new BgmStyleTable(context_, page);
            bgmStyles_->setRules(config->bgmStyles);
            bgmStyles_->onChanged = [this](const std::vector<BgmStyleRule> &rules)
            {
                applyEdit([&rules](GameConfig &doc) { doc.bgmStyles = rules; });
            };
            layout->addWidget(bgmStyles_, 2);
            tabs_->addTab(page, translateKey("config.tab.audio", "Audio & BGM"));
        }

        // ---- Input -------------------------------------------------------------
        {
            auto *page = new QWidget(tabs_);
            auto *layout = new QVBoxLayout(page);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(6);
            auto *grid = new PropertyGrid(page);
            grid->addSection(translateKey("config.input.section.options", "Input options"));
            grid->addCheckBox(translateKey("config.input.allowRebinding", "Allow player rebinding"),
                              config->allowPlayerRebinding, [this](bool checked)
                              {
                                  applyEdit([checked](GameConfig &doc) { doc.allowPlayerRebinding = checked; });
                              });
            grid->addComboBox(translateKey("config.input.arrowKeys", "Arrow keys"),
                              arrowKeyModeLabels(*context_.i18n),
                              std::clamp(config->arrowKeyMode, 0, 1), [this](int selected)
                              {
                                  applyEdit([selected](GameConfig &doc)
                                  {
                                      doc.arrowKeyMode = std::clamp(selected, 0, 1);
                                  });
                              });
            addHint(grid, translateKey("config.input.captureHint",
                                       "Bindings store platform-independent key codes (WASD move, Z/X shoot/bomb, Shift focus, Esc pause, Enter confirm). Click a slot and press a key to assign it; right-click a slot to clear it."));
            layout->addWidget(grid, 0);

            bindings_ = new KeyBindingTable(context_, page);
            bindings_->setBindings(config->keyBindings);
            bindings_->onChanged = [this](const std::vector<KeyBinding> &bindings)
            {
                applyEdit([&bindings](GameConfig &doc) { doc.keyBindings = bindings; });
            };
            layout->addWidget(bindings_, 1);
            tabs_->addTab(page, translateKey("config.tab.input", "Input"));
        }

        // ---- Gameplay ----------------------------------------------------------
        {
            auto *page = new QWidget(tabs_);
            auto *layout = new QVBoxLayout(page);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(6);
            auto *grid = new PropertyGrid(page);
            grid->addSection(translateKey("config.gameplay.section.start", "Starting state"));
            grid->addSpinBox(translateKey("config.gameplay.startingLives", "Starting lives"),
                             config->startingLives, 0, 99, [this](int value)
                             {
                                 applyEdit([value](GameConfig &doc) { doc.startingLives = value; });
                             });
            grid->addSpinBox(translateKey("config.gameplay.startingBombs", "Starting bombs"),
                             config->startingBombs, 0, 99, [this](int value)
                             {
                                 applyEdit([value](GameConfig &doc) { doc.startingBombs = value; });
                             });
            grid->addComboBox(translateKey("config.gameplay.difficulty", "Default difficulty"),
                              difficultyLabels(*context_.i18n),
                              std::clamp(static_cast<int>(config->defaultDifficulty), 0, 3),
                              [this](int selected)
                              {
                                  applyEdit([selected](GameConfig &doc)
                                  {
                                      doc.defaultDifficulty = static_cast<vstg::data::Difficulty>(
                                          std::clamp(selected, 0, 3));
                                  });
                              });
            grid->addSpinBox(translateKey("config.gameplay.continues", "Continues"),
                             config->continueCount, 0, 99, [this](int value)
                             {
                                 applyEdit([value](GameConfig &doc) { doc.continueCount = value; });
                             });
            grid->addSection(translateKey("config.gameplay.section.hitbox", "Hitbox"));
            grid->addCheckBox(translateKey("config.gameplay.showHitbox", "Show player hitbox"),
                              config->showHitbox, [this](bool checked)
                              {
                                  applyEdit([checked](GameConfig &doc) { doc.showHitbox = checked; });
                              });
            grid->addDoubleSpinBox(translateKey("config.gameplay.hitboxScale", "Hitbox visual scale"),
                                   config->hitboxVisualScale, 0.1, 5.0, 2, [this](double value)
                                   {
                                       applyEdit([value](GameConfig &doc)
                                       {
                                           doc.hitboxVisualScale = static_cast<float>(value);
                                       });
                                   });
            layout->addWidget(grid, 1);
            tabs_->addTab(page, translateKey("config.tab.gameplay", "Gameplay"));
        }

        // ---- Startup flow ------------------------------------------------------
        {
            auto *page = new QWidget(tabs_);
            auto *layout = new QVBoxLayout(page);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(6);
            auto *grid = new PropertyGrid(page);
            grid->addSection(translateKey("config.startup.section.flow", "Startup flow"));

            const QStringList screenChoices = documentIdChoices(db, DocumentType::Screen);
            const QStringList storyChoices = documentIdChoices(db, DocumentType::Story);
            const QStringList stageChoices = documentIdChoices(db, DocumentType::Stage);
            const QStringList fontChoices = documentIdChoices(db, DocumentType::Font);

            grid->addComboBox(translateKey("config.startup.splash", "Splash screen"), screenChoices,
                              documentIdIndex(screenChoices, config->splashScreen),
                              [this, screenChoices](int selected)
                              {
                                  applyEdit([selected, screenChoices](GameConfig &doc)
                                  {
                                      doc.splashScreen = selected <= 0 || selected >= screenChoices.size()
                                                             ? std::string()
                                                             : screenChoices.at(selected).toStdString();
                                  });
                              });
            grid->addComboBox(translateKey("config.startup.title", "Title screen"), screenChoices,
                              documentIdIndex(screenChoices, config->titleScreen),
                              [this, screenChoices](int selected)
                              {
                                  applyEdit([selected, screenChoices](GameConfig &doc)
                                  {
                                      doc.titleScreen = selected <= 0 || selected >= screenChoices.size()
                                                            ? std::string()
                                                            : screenChoices.at(selected).toStdString();
                                  });
                              });
            grid->addComboBox(translateKey("config.startup.story", "Opening story"), storyChoices,
                              documentIdIndex(storyChoices, config->story),
                              [this, storyChoices](int selected)
                              {
                                  applyEdit([selected, storyChoices](GameConfig &doc)
                                  {
                                      doc.story = selected <= 0 || selected >= storyChoices.size()
                                                      ? std::string()
                                                      : storyChoices.at(selected).toStdString();
                                  });
                              });
            grid->addComboBox(translateKey("config.startup.stage", "Startup stage"), stageChoices,
                              documentIdIndex(stageChoices, config->startupStage),
                              [this, stageChoices](int selected)
                              {
                                  applyEdit([selected, stageChoices](GameConfig &doc)
                                  {
                                      doc.startupStage = selected <= 0 || selected >= stageChoices.size()
                                                             ? std::string()
                                                             : stageChoices.at(selected).toStdString();
                                  });
                              });
            grid->addComboBox(translateKey("config.startup.ending", "Ending screen"), screenChoices,
                              documentIdIndex(screenChoices, config->endingScreen),
                              [this, screenChoices](int selected)
                              {
                                  applyEdit([selected, screenChoices](GameConfig &doc)
                                  {
                                      doc.endingScreen = selected <= 0 || selected >= screenChoices.size()
                                                             ? std::string()
                                                             : screenChoices.at(selected).toStdString();
                                  });
                              });
            grid->addComboBox(translateKey("config.startup.defaultFont", "Default UI font"),
                              fontChoices, documentIdIndex(fontChoices, config->defaultFont),
                              [this, fontChoices](int selected)
                              {
                                  applyEdit([selected, fontChoices](GameConfig &doc)
                                  {
                                      doc.defaultFont = selected <= 0 || selected >= fontChoices.size()
                                                            ? std::string()
                                                            : fontChoices.at(selected).toStdString();
                                  });
                              });
            addHint(grid, translateKey("config.startup.hint",
                                       "These entry points are also written to Content/game.json when the configuration is saved or the runtime summary is generated, so the built game starts from exactly this flow."));
            grid->addSection(translateKey("config.startup.section.identity", "Identity"));
            grid->addLabelRow(translateKey("config.startup.id", "Document id"),
                              QString::fromStdString(config->id));
            auto *titleEdit = new ConfigLocalizedTextEdit(grid);
            titleEdit->setText(config->title);
            titleEdit->onValueChanged = [this](const std::string &localeCode, const std::string &value)
            {
                applyEdit([localeCode, value](GameConfig &doc) { doc.title.set(localeCode, value); });
            };
            grid->addWidgetRow(translateKey("config.startup.titleText", "Display title"), titleEdit);
            layout->addWidget(grid, 1);
            tabs_->addTab(page, translateKey("config.tab.startup", "Startup"));
        }
        if (tabs_->count() > 0) { tabs_->setCurrentIndex(std::clamp(previousTab, 0, tabs_->count() - 1)); }
    }
} // namespace vstg::designer

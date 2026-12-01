#include "modules/background/BackgroundInspector.hpp"

#include <QComboBox>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSplitter>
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
#include "modules/background/BackgroundLocalizedTextEdit.hpp"
#include "modules/background/BackgroundSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::Background;
        using vstg::data::BgLayer;
        using vstg::data::ContentDatabase;
        using vstg::data::DocumentType;
    } // namespace

    BackgroundInspector::BackgroundInspector(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(context)
    {
        setObjectName(QStringLiteral("backgroundInspector"));
        buildUi();
        retranslate();
    }

    QString BackgroundInspector::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context_.i18n == nullptr) { return english; }
        return context_.i18n->translate(QString::fromUtf8(key), english);
    }

    void BackgroundInspector::buildUi()
    {
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(8, 8, 8, 8);
        root->setSpacing(6);

        auto *actions = new QHBoxLayout();
        actions->setSpacing(6);
        newButton_ = new QPushButton(this);
        newButton_->setObjectName(QStringLiteral("backgroundNew"));
        deleteButton_ = new QPushButton(this);
        deleteButton_->setObjectName(QStringLiteral("backgroundDelete"));
        actions->addWidget(newButton_);
        actions->addWidget(deleteButton_);
        actions->addStretch(1);
        root->addLayout(actions);

        search_ = new QLineEdit(this);
        search_->setObjectName(QStringLiteral("backgroundSearch"));
        search_->setClearButtonEnabled(true);
        root->addWidget(search_);

        auto *splitter = new QSplitter(Qt::Vertical, this);
        list_ = new QListWidget(splitter);
        list_->setObjectName(QStringLiteral("backgroundList"));
        list_->setUniformItemSizes(true);
        list_->setAlternatingRowColors(true);
        list_->setSelectionMode(QAbstractItemView::SingleSelection);
        splitter->addWidget(list_);
        grid_ = new PropertyGrid(splitter);
        splitter->addWidget(grid_);
        splitter->setStretchFactor(0, 2);
        splitter->setStretchFactor(1, 4);
        // The property grid is the primary work area; keep the library compact.
        splitter->setSizes({150, 620});
        root->addWidget(splitter, 1);

        connect(newButton_, &QPushButton::clicked, this, &BackgroundInspector::createRequested);
        connect(deleteButton_, &QPushButton::clicked, this, &BackgroundInspector::deleteRequested);
        connect(search_, &QLineEdit::textChanged, this, [this](const QString &text) { filterList(text); });
        connect(list_, &QListWidget::currentItemChanged, this,
                [this](QListWidgetItem *current, QListWidgetItem *) { handleSelection(current); });
    }

    void BackgroundInspector::retranslate()
    {
        newButton_->setText(translateKey("background.panel.new", "New Background"));
        deleteButton_->setText(translateKey("background.panel.delete", "Delete"));
        search_->setPlaceholderText(
            translateKey("background.panel.search", "Search backgrounds by name or id…"));
        refreshLibrary();
        rebuildInspector();
    }

    vstg::data::ContentDatabase *BackgroundInspector::content()
    {
        if (context_.project == nullptr || !context_.project->isOpen()) { return nullptr; }
        return &context_.project->content();
    }

    vstg::data::Background *BackgroundInspector::currentBackground()
    {
        auto *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findBackground(currentId_.toStdString());
    }

    QListWidgetItem *BackgroundInspector::findItem(const QString &id) const
    {
        for (int index = 0; index < list_->count(); ++index)
        {
            QListWidgetItem *item = list_->item(index);
            if (item->data(Qt::UserRole).toString() == id) { return item; }
        }
        return nullptr;
    }

    void BackgroundInspector::refreshLibrary()
    {
        const QString previousId = currentId_;
        updating_ = true;
        list_->clear();
        ContentDatabase *db = content();
        if (db == nullptr)
        {
            updating_ = false;
            currentId_.clear();
            rebuildInspector();
            return;
        }
        const QString locale = context_.i18n != nullptr
                                   ? context_.i18n->locale()
                                   : QStringLiteral("en");
        for (const std::string &id: db->backgroundIds())
        {
            const Background *background = db->findBackground(id);
            if (background == nullptr) { continue; }
            auto *item = new QListWidgetItem(list_);
            item->setData(Qt::UserRole, QString::fromStdString(id));
            item->setText(translateKey("background.panel.itemLabel", "%1  ·  %2 layer(s)")
                .arg(backgroundeditor::displayName(*background, locale))
                .arg(background->layers.size()));
            item->setToolTip(QString::fromStdString(id));
        }
        if (db->backgroundIds().empty())
        {
            auto *info = new QListWidgetItem(
                translateKey("background.panel.empty",
                             "No backgrounds yet — use New Background to create one."));
            info->setFlags(Qt::NoItemFlags);
            info->setData(Qt::UserRole, QString());
        }
        updating_ = false;

        if (!currentId_.isEmpty())
        {
            if (QListWidgetItem *item = findItem(currentId_))
            {
                updating_ = true;
                list_->setCurrentItem(item);
                updating_ = false;
            } else if (db->findBackground(currentId_.toStdString()) == nullptr)
            {
                currentId_.clear();
                rebuildInspector();
            }
        }
        filterList(search_->text());
        if (currentId_ != previousId) { emit documentSelected(currentId_); }
    }

    void BackgroundInspector::updateListLabels()
    {
        ContentDatabase *db = content();
        if (db == nullptr) { return; }
        const QString locale = context_.i18n != nullptr
                                   ? context_.i18n->locale()
                                   : QStringLiteral("en");
        for (int index = 0; index < list_->count(); ++index)
        {
            QListWidgetItem *item = list_->item(index);
            const QString id = item->data(Qt::UserRole).toString();
            if (id.isEmpty()) { continue; }
            const Background *background = db->findBackground(id.toStdString());
            if (background == nullptr) { continue; }
            item->setText(translateKey("background.panel.itemLabel", "%1  ·  %2 layer(s)")
                .arg(backgroundeditor::displayName(*background, locale))
                .arg(background->layers.size()));
        }
    }

    void BackgroundInspector::filterList(const QString &text)
    {
        const QString needle = text.trimmed();
        for (int index = 0; index < list_->count(); ++index)
        {
            QListWidgetItem *item = list_->item(index);
            if (item->data(Qt::UserRole).toString().isEmpty()) { continue; }
            const bool matches = needle.isEmpty() || item->text().contains(needle, Qt::CaseInsensitive) ||
                                 item->toolTip().contains(needle, Qt::CaseInsensitive);
            item->setHidden(!matches);
        }
    }

    void BackgroundInspector::handleSelection(QListWidgetItem *item)
    {
        if (updating_ || item == nullptr) { return; }
        const QString id = item->data(Qt::UserRole).toString();
        if (id.isEmpty() || id == currentId_) { return; }
        currentId_ = id;
        layerIndex_ = 0;
        rebuildInspector();
        emit documentSelected(id);
    }

    void BackgroundInspector::selectDocument(const QString &id)
    {
        currentId_ = id;
        layerIndex_ = 0;
        if (!id.isEmpty())
        {
            QListWidgetItem *item = findItem(id);
            if (item == nullptr)
            {
                refreshLibrary();
                item = findItem(id);
            }
            if (item != nullptr)
            {
                updating_ = true;
                list_->setCurrentItem(item);
                updating_ = false;
            }
        }
        rebuildInspector();
    }

    void BackgroundInspector::applyEdit(
        const std::function<void(vstg::data::Background &)> &mutator)
    {
        Background *background = currentBackground();
        if (background == nullptr || !mutator) { return; }
        mutator(*background);
        const QString id = QString::fromStdString(background->id);
        if (context_.documents != nullptr) { context_.documents->markDirty(DocumentType::Background, id, true); }
        updateListLabels();
        emit documentEdited(id);
    }

    void BackgroundInspector::addLayer()
    {
        Background *background = currentBackground();
        if (background == nullptr) { return; }
        BgLayer layer;
        if (context_.assets != nullptr)
        {
            const QStringList textures = context_.assets->textures();
            if (!textures.isEmpty()) { layer.texture = textures.first().toStdString(); }
        }
        layer.scroll = vstg::Vec2f{0.0f, 0.10f};
        layer.repeat = true;
        layer.alpha = 1.0f;
        layer.tint = vstg::Color{1.0f, 1.0f, 1.0f, 1.0f};
        layer.scale = 1.0f;
        layer.offset = vstg::Vec2f{0.0f, 0.0f};
        const int newIndex = static_cast<int>(background->layers.size());
        applyEdit([layer](Background &document) { document.layers.push_back(layer); });
        layerIndex_ = newIndex;
        rebuildInspector();
    }

    void BackgroundInspector::removeLayer()
    {
        Background *background = currentBackground();
        if (background == nullptr || background->layers.empty()) { return; }
        const int index = std::clamp(layerIndex_, 0, static_cast<int>(background->layers.size()) - 1);
        applyEdit([index](Background &document)
        {
            if (index >= 0 && index < static_cast<int>(document.layers.size()))
            {
                document.layers.erase(document.layers.begin() + index);
            }
        });
        layerIndex_ = std::max(0, std::min(index, static_cast<int>(background->layers.size()) - 1));
        rebuildInspector();
    }

    void BackgroundInspector::rebuildInspector()
    {
        grid_->clear();
        ContentDatabase *db = content();
        if (db == nullptr)
        {
            grid_->addLabelRow(QString(),
                               translateKey("background.panel.noProject",
                                            "Open a project to edit its backgrounds."));
            grid_->setEnabledIf([]() { return false; });
            return;
        }
        Background *background = currentBackground();
        if (background == nullptr)
        {
            grid_->addLabelRow(QString(),
                               translateKey("background.panel.noSelection",
                                            "Select a background in the library."));
            grid_->setEnabledIf([]() { return false; });
            return;
        }
        grid_->setEnabledIf({});
        const QString id = QString::fromStdString(background->id);

        grid_->addSection(translateKey("background.inspector.section.identity", "Background"));
        grid_->addLabelRow(translateKey("background.inspector.id", "ID"), id);

        auto *nameEdit = new BackgroundLocalizedTextEdit(grid_);
        nameEdit->setText(background->name);
        nameEdit->onValueChanged = [this](const std::string &locale, const std::string &value)
        {
            applyEdit([locale, value](Background &document) { document.name.set(locale, value); });
        };
        nameEdit->onEdited = [this]()
        {
            if (list_ != nullptr) { updateListLabels(); }
        };
        grid_->addWidgetRow(translateKey("background.inspector.name", "Name"), nameEdit);

        grid_->addSection(translateKey("background.inspector.section.sky", "Sky & stars"));
        grid_->addColor(translateKey("background.inspector.topColor", "Top colour"),
                        backgroundeditor::toQColor(background->topColor), [this](const QColor &color)
                        {
                            applyEdit([color](Background &document)
                            {
                                document.topColor = backgroundeditor::toColor(color);
                            });
                        });
        grid_->addColor(translateKey("background.inspector.bottomColor", "Bottom colour"),
                        backgroundeditor::toQColor(background->bottomColor), [this](const QColor &color)
                        {
                            applyEdit([color](Background &document)
                            {
                                document.bottomColor = backgroundeditor::toColor(color);
                            });
                        });
        grid_->addSpinBox(translateKey("background.inspector.starCount", "Star count"),
                          std::clamp(background->starCount, 0, 400), 0, 400, [this](int value)
                          {
                              applyEdit([value](Background &document) { document.starCount = value; });
                          });
        grid_->addDoubleSpinBox(translateKey("background.inspector.starSpeed", "Star speed"),
                                background->starSpeed, 0.0, 200.0, 2, [this](double value)
                                {
                                    applyEdit([value](Background &document)
                                    {
                                        document.starSpeed = static_cast<float>(value);
                                    });
                                },
                                translateKey("background.inspector.speedSuffix", " px/s"));
        grid_->addColor(translateKey("background.inspector.starColor", "Star colour"),
                        backgroundeditor::toQColor(background->starColor), [this](const QColor &color)
                        {
                            applyEdit([color](Background &document)
                            {
                                document.starColor = backgroundeditor::toColor(color);
                            });
                        });

        grid_->addSection(translateKey("background.inspector.section.layers", "Scroll layers"));
        auto *layerBox = new QWidget(grid_);
        auto *layerLayout = new QVBoxLayout(layerBox);
        layerLayout->setContentsMargins(0, 0, 0, 0);
        layerLayout->setSpacing(4);
        auto *layerList = new QListWidget(layerBox);
        layerList->setObjectName(QStringLiteral("backgroundLayerList"));
        layerList->setUniformItemSizes(true);
        layerList->setMinimumHeight(84);
        layerList->setMaximumHeight(126);
        const QString noTexture = translateKey("background.inspector.noTexture", "(no texture)");
        const QString repeatSuffix = translateKey("background.inspector.repeatSuffix", "  ·  repeat");
        for (int index = 0; index < static_cast<int>(background->layers.size()); ++index)
        {
            const BgLayer &layer = background->layers[index];
            const QString texture =
                    layer.texture.empty() ? noTexture : QString::fromStdString(layer.texture);
            const QString summary = QStringLiteral("%1. %2  ·  scroll %3, %4%5")
                    .arg(index + 1)
                    .arg(texture)
                    .arg(layer.scroll.x, 0, 'f', 2)
                    .arg(layer.scroll.y, 0, 'f', 2)
                    .arg(layer.repeat ? repeatSuffix : QString());
            auto *item = new QListWidgetItem(summary, layerList);
            item->setData(Qt::UserRole, index);
        }
        if (!background->layers.empty())
        {
            layerIndex_ = std::clamp(layerIndex_, 0, static_cast<int>(background->layers.size()) - 1);
            layerList->setCurrentRow(layerIndex_);
        } else { layerIndex_ = 0; }
        auto *layerButtons = new QHBoxLayout();
        layerButtons->setSpacing(6);
        auto *addButton = new QPushButton(
            translateKey("background.inspector.addLayer", "Add layer"), layerBox);
        auto *removeButton = new QPushButton(
            translateKey("background.inspector.removeLayer", "Remove layer"), layerBox);
        removeButton->setEnabled(!background->layers.empty());
        layerButtons->addWidget(addButton);
        layerButtons->addWidget(removeButton);
        layerButtons->addStretch(1);
        layerLayout->addWidget(layerList);
        layerLayout->addLayout(layerButtons);
        grid_->addWidgetRow(QString(), layerBox);
        connect(addButton, &QPushButton::clicked, this, &BackgroundInspector::addLayer);
        connect(removeButton, &QPushButton::clicked, this, &BackgroundInspector::removeLayer);
        connect(layerList, &QListWidget::currentRowChanged, this,
                [this](int row)
                {
                    if (updating_ || row < 0) { return; }
                    layerIndex_ = row;
                    rebuildInspector();
                });

        if (!background->layers.empty())
        {
            const int layer = std::clamp(layerIndex_, 0,
                                         static_cast<int>(background->layers.size()) - 1);
            const BgLayer &selected = background->layers[layer];

            // Texture picker: all project textures, plus the authored value if it is
            // not a file in Content/textures (e.g. a built-in texture name).
            QStringList textureValues;
            textureValues.append(QString());
            const QStringList textures =
                    context_.assets != nullptr ? context_.assets->textures() : QStringList();
            for (const QString &path: textures) { textureValues.append(path); }
            const QString currentTexture = QString::fromStdString(selected.texture);
            if (!currentTexture.isEmpty() && !textureValues.contains(currentTexture))
            {
                textureValues.append(currentTexture);
            }
            QStringList textureItems;
            textureItems.append(translateKey("background.inspector.noTexture", "(none)"));
            for (int index = 1; index < textureValues.size(); ++index)
            {
                textureItems.append(QDir::toNativeSeparators(textureValues.at(index)));
            }
            grid_->addComboBox(translateKey("background.inspector.texture", "Texture"),
                               textureItems, textureValues.indexOf(currentTexture),
                               [this, layer, textureValues](int index)
                               {
                                   const QString value = textureValues.value(index);
                                   applyEdit([layer, value](Background &document)
                                   {
                                       if (layer >= 0 && layer < static_cast<int>(document.layers.size()))
                                       {
                                           document.layers[layer].texture = value.toStdString();
                                       }
                                   });
                               });
            grid_->addVector2(translateKey("background.inspector.scroll", "Scroll"),
                              QPointF(selected.scroll.x, selected.scroll.y), -64.0, 64.0,
                              [this, layer](const QPointF &value)
                              {
                                  applyEdit([layer, value](Background &document)
                                  {
                                      if (layer >= 0 && layer < static_cast<int>(document.layers.size()))
                                      {
                                          document.layers[layer].scroll = vstg::Vec2f{
                                              static_cast<float>(value.x()),
                                              static_cast<float>(value.y())
                                          };
                                      }
                                  });
                              });
            grid_->addCheckBox(translateKey("background.inspector.repeat", "Repeat (tile)"),
                               selected.repeat, [this, layer](bool checked)
                               {
                                   applyEdit([layer, checked](Background &document)
                                   {
                                       if (layer >= 0 && layer < static_cast<int>(document.layers.size()))
                                       {
                                           document.layers[layer].repeat = checked;
                                       }
                                   });
                               });
            grid_->addDoubleSpinBox(translateKey("background.inspector.alpha", "Alpha"),
                                    selected.alpha, 0.0, 1.0, 2, [this, layer](double value)
                                    {
                                        applyEdit([layer, value](Background &document)
                                        {
                                            if (layer >= 0 &&
                                                layer < static_cast<int>(document.layers.size()))
                                            {
                                                document.layers[layer].alpha =
                                                        static_cast<float>(value);
                                            }
                                        });
                                    });
            grid_->addColor(translateKey("background.inspector.tint", "Tint"),
                            backgroundeditor::toQColor(selected.tint), [this, layer](const QColor &color)
                            {
                                applyEdit([layer, color](Background &document)
                                {
                                    if (layer >= 0 && layer < static_cast<int>(document.layers.size()))
                                    {
                                        document.layers[layer].tint =
                                                backgroundeditor::toColor(color);
                                    }
                                });
                            });
            grid_->addDoubleSpinBox(translateKey("background.inspector.scale", "Scale"),
                                    selected.scale, 0.05, 8.0, 3, [this, layer](double value)
                                    {
                                        applyEdit([layer, value](Background &document)
                                        {
                                            if (layer >= 0 &&
                                                layer < static_cast<int>(document.layers.size()))
                                            {
                                                document.layers[layer].scale =
                                                        static_cast<float>(value);
                                            }
                                        });
                                    },
                                    QStringLiteral(" x"));
            grid_->addVector2(translateKey("background.inspector.offset", "Offset"),
                              QPointF(selected.offset.x, selected.offset.y), -2048.0, 2048.0,
                              [this, layer](const QPointF &value)
                              {
                                  applyEdit([layer, value](Background &document)
                                  {
                                      if (layer >= 0 && layer < static_cast<int>(document.layers.size()))
                                      {
                                          document.layers[layer].offset = vstg::Vec2f{
                                              static_cast<float>(value.x()),
                                              static_cast<float>(value.y())
                                          };
                                      }
                                  });
                              });
        } else
        {
            grid_->addLabelRow(
                QString(),
                translateKey("background.inspector.noLayers",
                             "No layers yet — the background uses the gradient and stars only."));
        }

        grid_->addSection(translateKey("background.inspector.section.usage", "Used by"));
        const QStringList usages = context_.assets != nullptr
                                       ? context_.assets->usagesOf(DocumentType::Background, id)
                                       : QStringList();
        if (usages.isEmpty())
        {
            grid_->addLabelRow(
                QString(),
                translateKey("background.inspector.unused",
                             "Not referenced by any stage, screen, story or ending yet."));
        } else { for (const QString &usage: usages) { grid_->addLabelRow(QString(), usage); } }

        grid_->addStretch();
    }
} // namespace vstg::designer

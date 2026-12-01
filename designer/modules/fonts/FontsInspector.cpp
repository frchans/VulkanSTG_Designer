#include "modules/fonts/FontsInspector.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/fonts/FontLocalizedTextEdit.hpp"
#include "modules/fonts/FontsSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::ContentDatabase;
        using vstg::data::DocumentType;
        using vstg::data::FontSpec;
        using vstg::data::GameConfig;

        // Vertical list of labelled checkboxes that reports the checked ids in their
        // canonical order. Callback driven (no signals/moc needed).
        class CheckListWidget final : public QWidget
        {
        public:
            CheckListWidget(QStringList ids, const QStringList &labels, QWidget *parent = nullptr)
                : QWidget(parent), ids_(std::move(ids))
            {
                auto *layout = new QVBoxLayout(this);
                layout->setContentsMargins(0, 0, 0, 0);
                layout->setSpacing(2);
                for (int index = 0; index < ids_.size(); ++index)
                {
                    auto *box = new QCheckBox(labels.value(index, ids_.at(index)), this);
                    box->setProperty("checkId", ids_.at(index));
                    layout->addWidget(box);
                    boxes_.append(box);
                    connect(box, &QCheckBox::toggled, this, [this](bool) { emitChange(); });
                }
            }

            void setCheckedIds(const QStringList &checked)
            {
                updating_ = true;
                for (QCheckBox *box: boxes_)
                {
                    const QString id = box->property("checkId").toString();
                    box->setChecked(checked.contains(id));
                }
                updating_ = false;
            }

            [[nodiscard]] QStringList checkedIds() const
            {
                QStringList result;
                for (QCheckBox *box: boxes_)
                {
                    if (box->isChecked()) { result.append(box->property("checkId").toString()); }
                }
                return result;
            }

            std::function<void(const QStringList &)> onChanged;

        private:
            void emitChange()
            {
                if (updating_) { return; }
                if (onChanged) { onChanged(checkedIds()); }
            }

            QStringList ids_;
            QList<QCheckBox *> boxes_;
            bool updating_{false};
        };

        constexpr int kWeightValues[] = {100, 200, 300, 400, 500, 600, 700, 800, 900};
    } // namespace

    FontsInspector::FontsInspector(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(context)
    {
        setObjectName(QStringLiteral("fontsInspector"));
        buildUi();
        retranslate();
    }

    QString FontsInspector::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context_.i18n == nullptr) { return english; }
        return context_.i18n->translate(QString::fromUtf8(key), english);
    }

    QString FontsInspector::weightLabel(int weight) const
    {
        const char *key = "fonts.weight.regular";
        const char *name = "Regular";
        switch (weight)
        {
            case 100: key = "fonts.weight.thin";
                name = "Thin";
                break;
            case 200: key = "fonts.weight.extraLight";
                name = "Extra Light";
                break;
            case 300: key = "fonts.weight.light";
                name = "Light";
                break;
            case 400: key = "fonts.weight.regular";
                name = "Regular";
                break;
            case 500: key = "fonts.weight.medium";
                name = "Medium";
                break;
            case 600: key = "fonts.weight.semiBold";
                name = "Semi Bold";
                break;
            case 700: key = "fonts.weight.bold";
                name = "Bold";
                break;
            case 800: key = "fonts.weight.extraBold";
                name = "Extra Bold";
                break;
            case 900: key = "fonts.weight.black";
                name = "Black";
                break;
            default: break;
        }
        return QStringLiteral("%1 %2").arg(weight).arg(translateKey(key, name));
    }

    void FontsInspector::buildUi()
    {
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(8, 8, 8, 8);
        root->setSpacing(6);

        auto *actions = new QHBoxLayout();
        actions->setSpacing(6);
        newButton_ = new QPushButton(this);
        importButton_ = new QPushButton(this);
        deleteButton_ = new QPushButton(this);
        actions->addWidget(newButton_);
        actions->addWidget(importButton_);
        actions->addWidget(deleteButton_);
        actions->addStretch(1);
        root->addLayout(actions);

        search_ = new QLineEdit(this);
        search_->setClearButtonEnabled(true);
        root->addWidget(search_);

        auto *splitter = new QSplitter(Qt::Vertical, this);
        list_ = new QListWidget(splitter);
        list_->setUniformItemSizes(true);
        list_->setAlternatingRowColors(true);
        list_->setSelectionMode(QAbstractItemView::SingleSelection);
        splitter->addWidget(list_);
        grid_ = new PropertyGrid(splitter);
        splitter->addWidget(grid_);
        splitter->setStretchFactor(0, 2);
        splitter->setStretchFactor(1, 3);
        root->addWidget(splitter, 1);

        fileStatus_ = new QLabel(this);
        fileStatus_->setWordWrap(true);
        fileStatus_->setTextFormat(Qt::PlainText);
        root->addWidget(fileStatus_);

        connect(newButton_, &QPushButton::clicked, this, &FontsInspector::createRequested);
        connect(importButton_, &QPushButton::clicked, this, &FontsInspector::importRequested);
        connect(deleteButton_, &QPushButton::clicked, this, &FontsInspector::deleteRequested);
        connect(search_, &QLineEdit::textChanged, this, [this](const QString &text) { filterList(text); });
        connect(list_, &QListWidget::currentItemChanged, this,
                [this](QListWidgetItem *current, QListWidgetItem *) { handleSelection(current); });
    }

    void FontsInspector::retranslate()
    {
        newButton_->setText(translateKey("fonts.panel.new", "New Font"));
        importButton_->setText(translateKey("fonts.panel.import", "Import Font…"));
        deleteButton_->setText(translateKey("fonts.panel.delete", "Delete"));
        search_->setPlaceholderText(translateKey("fonts.panel.search", "Search fonts by name or file…"));
        refreshLibrary();
        rebuildInspector();
    }

    void FontsInspector::setFileStatus(const QString &status) { fileStatus_->setText(status); }

    vstg::data::ContentDatabase *FontsInspector::content()
    {
        if (context_.project == nullptr || !context_.project->isOpen()) { return nullptr; }
        return &context_.project->content();
    }

    vstg::data::FontSpec *FontsInspector::currentFont()
    {
        auto *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findFont(currentId_.toStdString());
    }

    QListWidgetItem *FontsInspector::findItem(const QString &id) const
    {
        for (int index = 0; index < list_->count(); ++index)
        {
            QListWidgetItem *item = list_->item(index);
            if (item->data(Qt::UserRole).toString() == id) { return item; }
        }
        return nullptr;
    }

    void FontsInspector::refreshLibrary()
    {
        const QString previousId = currentId_;
        updating_ = true;
        list_->clear();
        vstg::data::ContentDatabase *db = content();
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
        for (const std::string &id: db->fontIds())
        {
            const FontSpec *font = db->findFont(id);
            if (font == nullptr) { continue; }
            auto *item = new QListWidgetItem(list_);
            item->setData(Qt::UserRole, QString::fromStdString(id));
            item->setText(QStringLiteral("%1  ·  %2 px%3")
                .arg(fontDisplayName(*font, locale))
                .arg(static_cast<int>(std::lround(font->pixelSize)))
                .arg(font->pixelArt ? QStringLiteral(" · pixel") : QString()));
            item->setToolTip(QStringLiteral("%1\n%2")
                .arg(QString::fromStdString(id),
                     QString::fromStdString(font->file)));
        }
        if (db->fontIds().empty())
        {
            auto *info = new QListWidgetItem(
                translateKey("fonts.panel.empty", "No in-game fonts yet — use New Font or Import Font."));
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
            } else if (db->findFont(currentId_.toStdString()) == nullptr)
            {
                currentId_.clear();
                rebuildInspector();
            }
        }
        filterList(search_->text());
        if (currentId_ != previousId) { emit documentSelected(currentId_); }
    }

    void FontsInspector::updateListLabels()
    {
        vstg::data::ContentDatabase *db = content();
        if (db == nullptr) { return; }
        const QString locale = context_.i18n != nullptr
                                   ? context_.i18n->locale()
                                   : QStringLiteral("en");
        for (int index = 0; index < list_->count(); ++index)
        {
            QListWidgetItem *item = list_->item(index);
            const QString id = item->data(Qt::UserRole).toString();
            const FontSpec *font = db->findFont(id.toStdString());
            if (font == nullptr) { continue; }
            item->setText(QStringLiteral("%1  ·  %2 px%3")
                .arg(fontDisplayName(*font, locale))
                .arg(static_cast<int>(std::lround(font->pixelSize)))
                .arg(font->pixelArt ? QStringLiteral(" · pixel") : QString()));
            item->setToolTip(QStringLiteral("%1\n%2")
                .arg(id, QString::fromStdString(font->file)));
        }
    }

    void FontsInspector::filterList(const QString &text)
    {
        const QString needle = text.trimmed();
        for (int index = 0; index < list_->count(); ++index)
        {
            QListWidgetItem *item = list_->item(index);
            if (item->data(Qt::UserRole).toString().isEmpty())
            {
                continue; // information row
            }
            bool matches = needle.isEmpty() || item->text().contains(needle, Qt::CaseInsensitive) ||
                           item->toolTip().contains(needle, Qt::CaseInsensitive);
            item->setHidden(!matches);
        }
    }

    void FontsInspector::handleSelection(QListWidgetItem *item)
    {
        if (updating_ || item == nullptr) { return; }
        const QString id = item->data(Qt::UserRole).toString();
        if (id.isEmpty() || id == currentId_) { return; }
        currentId_ = id;
        rebuildInspector();
        emit documentSelected(id);
    }

    void FontsInspector::selectDocument(const QString &id)
    {
        currentId_ = id;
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

    void FontsInspector::applyEdit(const std::function < void(FontSpec &) > &mutator)
    {
        FontSpec *font = currentFont();
        if (font == nullptr || !mutator) { return; }
        mutator(*font);
        const QString id = QString::fromStdString(font->id);
        if (context_.documents != nullptr) { context_.documents->markDirty(DocumentType::Font, id, true); }
        updateListLabels();
        emit documentEdited(id);
    }

    void FontsInspector::rebuildInspector()
    {
        grid_->clear();
        vstg::data::ContentDatabase *db = content();
        if (db == nullptr)
        {
            grid_->addLabelRow(QString(),
                               translateKey("fonts.panel.noProject",
                                            "Open a project to manage its in-game fonts."));
            grid_->setEnabledIf([]() { return false; });
            setFileStatus(QString());
            return;
        }
        FontSpec *font = currentFont();
        if (font == nullptr)
        {
            grid_->addLabelRow(QString(),
                               translateKey("fonts.panel.noSelection",
                                            "Select an in-game font in the list."));
            grid_->setEnabledIf([]() { return false; });
            setFileStatus(QString());
            return;
        }
        grid_->setEnabledIf({});
        const QString id = QString::fromStdString(font->id);

        grid_->addSection(translateKey("fonts.inspector.section.font", "Font"));
        grid_->addLabelRow(translateKey("fonts.inspector.id", "ID"), id);

        auto *nameEdit = new FontLocalizedTextEdit(grid_);
        nameEdit->setText(font->name);
        nameEdit->onValueChanged = [this](const std::string &locale, const std::string &value)
        {
            applyEdit([locale, value](FontSpec &doc) { doc.name.set(locale, value); });
        };
        grid_->addWidgetRow(translateKey("fonts.inspector.name", "Name"), nameEdit);

        grid_->addLineEdit(translateKey("fonts.inspector.family", "Family"),
                           QString::fromStdString(font->family), [this](const QString &value)
                           {
                               applyEdit([value](FontSpec &doc) { doc.family = value.toStdString(); });
                           });

        // Font file, chosen from the files imported into Content/fonts.
        QStringList files = context_.assets != nullptr ? context_.assets->fontFiles() : QStringList();
        QStringList fileItems;
        fileItems.append(translateKey("fonts.inspector.noFile", "(no file assigned)"));
        fileItems.append(files);
        const QString currentFile = QString::fromStdString(font->file);
        int fileIndex = 0;
        if (!currentFile.isEmpty())
        {
            fileIndex = static_cast<int>(fileItems.indexOf(currentFile));
            if (fileIndex <= 0)
            {
                fileItems.append(currentFile);
                fileIndex = fileItems.size() - 1;
            }
        }
        grid_->addComboBox(translateKey("fonts.inspector.file", "Font file"), fileItems, fileIndex,
                           [this, fileItems](int selected)
                           {
                               const QString value = selected <= 0 || selected >= fileItems.size()
                                                         ? QString()
                                                         : fileItems.at(selected);
                               applyEdit([value](FontSpec &doc) { doc.file = value.toStdString(); });
                           });
        const QString absolute = fontAbsolutePath(context_.project, currentFile);
        const bool exists = !absolute.isEmpty() && QFileInfo::exists(absolute);
        setFileStatus(exists
                          ? translateKey("fonts.inspector.fileFound",
                                         "Font file found in Content/ — live specimen loaded.")
                          : translateKey("fonts.inspector.fileMissing",
                                         "Font file missing — import a TTF/OTF or pick an existing "
                                         "file; the preview falls back to embedded text."));

        grid_->addSection(translateKey("fonts.inspector.section.metrics", "Metrics"));
        grid_->addDoubleSpinBox(translateKey("fonts.inspector.pixelSize", "Pixel size"),
                                font->pixelSize, 4.0, 256.0, 1, [this](double value)
                                {
                                    applyEdit([value](FontSpec &doc) { doc.pixelSize = static_cast<float>(value); });
                                },
                                translateKey("fonts.inspector.px", " px"));
        QStringList weightItems;
        int weightIndex = 3;
        for (int index = 0; index < 9; ++index)
        {
            weightItems.append(weightLabel(kWeightValues[index]));
            if (kWeightValues[index] == font->weight) { weightIndex = index; }
        }
        grid_->addComboBox(translateKey("fonts.inspector.weight", "Weight"), weightItems, weightIndex,
                           [this](int selected)
                           {
                               const int weight = kWeightValues[std::clamp(selected, 0, 8)];
                               applyEdit([weight](FontSpec &doc) { doc.weight = weight; });
                           });
        grid_->addCheckBox(translateKey("fonts.inspector.italic", "Italic"), font->italic,
                           [this](bool checked) { applyEdit([checked](FontSpec &doc) { doc.italic = checked; }); });
        grid_->addCheckBox(translateKey("fonts.inspector.pixelArt", "Pixel art rasterization"),
                           font->pixelArt, [this](bool checked)
                           {
                               applyEdit([checked](FontSpec &doc) { doc.pixelArt = checked; });
                           });
        grid_->addDoubleSpinBox(translateKey("fonts.inspector.lineHeight", "Line height"),
                                font->lineHeight, 0.5, 4.0, 2, [this](double value)
                                {
                                    applyEdit([value](FontSpec &doc) { doc.lineHeight = static_cast<float>(value); });
                                },
                                translateKey("fonts.inspector.lineHeightSuffix", " x"));
        grid_->addDoubleSpinBox(translateKey("fonts.inspector.letterSpacing", "Letter spacing"),
                                font->letterSpacing, -20.0, 40.0, 2, [this](double value)
                                {
                                    applyEdit([value](FontSpec &doc)
                                    {
                                        doc.letterSpacing = static_cast<float>(value);
                                    });
                                },
                                translateKey("fonts.inspector.px", " px"));
        const float lineHeightPx = font->pixelSize * std::max(0.5f, font->lineHeight);
        grid_->addLabelRow(translateKey("fonts.inspector.lineHeightPx", "Line height (pixels)"),
                           QStringLiteral("%1 px").arg(lineHeightPx, 0, 'f', 1));

        grid_->addSection(translateKey("fonts.inspector.section.locales", "Locale coverage"));
        auto *locales = new CheckListWidget(fontLocaleIds(),
                                            [&]()
                                            {
                                                QStringList labels;
                                                for (const QString &code: fontLocaleIds())
                                                {
                                                    labels.append(fontLocaleNativeName(code));
                                                }
                                                return labels;
                                            }(),
                                            grid_);
        QStringList coveredLocales;
        for (const std::string &locale: font->locales) { coveredLocales.append(QString::fromStdString(locale)); }
        locales->setCheckedIds(coveredLocales);
        locales->onChanged = [this](const QStringList &checked)
        {
            applyEdit([checked](FontSpec &doc)
            {
                doc.locales.clear();
                for (const QString &localeId: checked) { doc.locales.push_back(localeId.toStdString()); }
            });
        };
        grid_->addWidgetRow(translateKey("fonts.inspector.locales", "Languages"), locales);

        grid_->addSection(translateKey("fonts.inspector.section.usages", "Usage"));
        auto *usages = new CheckListWidget(fontUsageIds(),
                                           [&]()
                                           {
                                               QStringList labels;
                                               for (const QString &usageId: fontUsageIds())
                                               {
                                                   labels.append(context_.i18n != nullptr
                                                                     ? fontUsageLabel(*context_.i18n, usageId)
                                                                     : usageId);
                                               }
                                               return labels;
                                           }(),
                                           grid_);
        QStringList usedTags;
        for (const std::string &usage: font->usages) { usedTags.append(QString::fromStdString(usage)); }
        usages->setCheckedIds(usedTags);
        usages->onChanged = [this](const QStringList &checked)
        {
            applyEdit([checked](FontSpec &doc)
            {
                doc.usages.clear();
                for (const QString &usageId: checked) { doc.usages.push_back(usageId.toStdString()); }
            });
        };
        grid_->addWidgetRow(translateKey("fonts.inspector.usages", "Used for"), usages);

        grid_->addSection(translateKey("fonts.inspector.section.fallback", "Fallback"));
        QStringList fallbackItems;
        fallbackItems.append(translateKey("fonts.inspector.noFallback", "(none)"));
        int fallbackIndex = 0;
        const QString currentFallback = QString::fromStdString(font->fallbackId);
        for (const std::string &otherId: db->fontIds())
        {
            if (otherId == font->id) { continue; }
            fallbackItems.append(QString::fromStdString(otherId));
            if (QString::fromStdString(otherId) == currentFallback) { fallbackIndex = fallbackItems.size() - 1; }
        }
        grid_->addComboBox(translateKey("fonts.inspector.fallback", "Fallback font"), fallbackItems,
                           fallbackIndex, [this, fallbackItems](int selected)
                           {
                               const QString value = selected <= 0 || selected >= fallbackItems.size()
                                                         ? QString()
                                                         : fallbackItems.at(selected);
                               applyEdit([value](FontSpec &doc) { doc.fallbackId = value.toStdString(); });
                           });

        grid_->addSection(translateKey("fonts.inspector.section.assignments", "Assignments"));
        const QStringList usagesFound = context_.assets != nullptr
                                            ? context_.assets->usagesOf(DocumentType::Font, id)
                                            : QStringList();
        if (usagesFound.isEmpty())
        {
            grid_->addLabelRow(QString(),
                               translateKey("fonts.inspector.unused",
                                            "Not referenced by any screen or story node yet."));
        } else { for (const QString &usage: usagesFound) { grid_->addLabelRow(QString(), usage); } }
        QString defaultFontText =
                translateKey("fonts.inspector.noDefaultFont", "No GameConfig document in this project.");
        const GameConfig *config = nullptr;
        const std::string configId = db->manifest().gameConfig;
        if (!configId.empty()) { config = db->findGameConfig(configId); }
        if (config == nullptr && !db->gameConfigIds().empty())
        {
            config = db->findGameConfig(db->gameConfigIds().front());
        }
        if (config != nullptr)
        {
            defaultFontText = QString::fromStdString(config->defaultFont);
            if (defaultFontText.isEmpty())
            {
                defaultFontText = translateKey("fonts.inspector.emptyDefaultFont", "(not assigned)");
            }
            defaultFontText = QStringLiteral("%1: %2")
                    .arg(translateKey("fonts.inspector.defaultUiFont", "Default UI font"),
                         defaultFontText);
        }
        grid_->addLabelRow(translateKey("fonts.inspector.defaultFont", "Active default"),
                           defaultFontText);
        grid_->addButtonRow(QString(),
                            translateKey("fonts.inspector.setDefaultUi", "Set as default UI font"),
                            [this]() { emit setDefaultUiRequested(); });
        grid_->addStretch();
    }
} // namespace vstg::designer

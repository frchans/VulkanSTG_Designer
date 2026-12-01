#include "modules/audio/AudioInspector.hpp"

#include <QAbstractItemView>
#include <QComboBox>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPaintEvent>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/audio/AudioLocalizedTextEdit.hpp"
#include "modules/audio/AudioSupport.hpp"
#include "modules/audio/AudioTagEditor.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::AudioAsset;
        using vstg::data::AudioCategory;
        using vstg::data::DocumentType;

        constexpr const char *kInfoItemKey = "__audio_info__";

        float hash01(std::uint32_t seed)
        {
            std::uint32_t value = seed + 0x9E3779B9u;
            value ^= value >> 16u;
            value *= 0x7FEB352Du;
            value ^= value >> 15u;
            value *= 0x846CA68Bu;
            value ^= value >> 16u;
            return static_cast<float>(value & 0xFFFFFFu) / static_cast<float>(0xFFFFFF);
        }

        std::uint32_t fnv1a(const std::string &text)
        {
            std::uint32_t hash = 2166136261u;
            for (const char character: text)
            {
                hash ^= static_cast<std::uint8_t>(character);
                hash *= 16777619u;
            }
            return hash;
        }

        QStringList toTagList(const AudioAsset &asset)
        {
            QStringList tags;
            for (const std::string &tag: asset.styleTags) { tags.append(QString::fromStdString(tag)); }
            return tags;
        }

        // Deterministic waveform placeholder; the engine decodes audio lazily and the
        // editor only needs a stable visual envelope plus the authored fade/loop regions.
        class AudioWaveformView final : public QWidget
        {
        public:
            explicit AudioWaveformView(QWidget *parent = nullptr) : QWidget(parent)
            {
                setMinimumHeight(74);
                setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            }

            void setAsset(const AudioAsset &asset)
            {
                asset_ = asset;
                hasAsset_ = true;
                update();
            }

            void clearAsset()
            {
                hasAsset_ = false;
                update();
            }

        protected:
            void paintEvent(QPaintEvent *event) override
            {
                Q_UNUSED(event);
                QPainter painter(this);
                painter.setRenderHint(QPainter::Antialiasing, true);
                const QRectF frame = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
                const QColor base = palette().color(QPalette::Base);
                const QColor border = palette().color(QPalette::Mid);
                painter.setPen(border);
                painter.setBrush(base.darker(118));
                painter.drawRoundedRect(frame, 4.0, 4.0);
                if (!hasAsset_)
                {
                    painter.setPen(palette().color(QPalette::Mid));
                    painter.drawText(frame, Qt::AlignCenter, QStringLiteral("—"));
                    return;
                }

                const QRectF area = frame.adjusted(8.0, 8.0, -8.0, -8.0);
                const qint64 lengthTicks = std::max(1, asset_.durationTicks > 0 ? asset_.durationTicks : 600);
                const double fadeIn = std::clamp(static_cast<double>(asset_.fadeInTicks) / lengthTicks, 0.0, 1.0);
                const double fadeOut = std::clamp(static_cast<double>(asset_.fadeOutTicks) / lengthTicks, 0.0, 1.0);
                if (fadeIn > 0.0)
                {
                    painter.fillRect(QRectF(area.left(), area.top(), area.width() * fadeIn, area.height()),
                                     QColor(255, 170, 70, 40));
                }
                if (fadeOut > 0.0)
                {
                    painter.fillRect(QRectF(area.right() - area.width() * fadeOut, area.top(),
                                            area.width() * fadeOut, area.height()),
                                     QColor(255, 90, 80, 40));
                }
                if (asset_.loopStartTick > 0 || (asset_.durationTicks > 0 && asset_.durationTicks < lengthTicks))
                {
                    const double start = std::clamp(static_cast<double>(asset_.loopStartTick) / lengthTicks, 0.0, 1.0);
                    const double span = asset_.durationTicks > 0
                                            ? std::clamp(static_cast<double>(asset_.durationTicks) / lengthTicks, 0.0,
                                                         1.0)
                                            : 1.0 - start;
                    painter.setPen(QColor(90, 220, 255, 150));
                    painter.setBrush(Qt::NoBrush);
                    painter.drawRect(QRectF(area.left() + area.width() * start, area.top(),
                                            area.width() * span, area.height()));
                }

                const std::uint32_t seed = fnv1a(asset_.path);
                const int bars = 96;
                const double step = area.width() / static_cast<double>(bars);
                const QColor accent = palette().color(QPalette::Highlight);
                for (int index = 0; index < bars; ++index)
                {
                    const double noise = hash01(seed + static_cast<std::uint32_t>(index) * 977u);
                    const double beat = 0.55 + 0.45 * std::sin(static_cast<double>(index) * 0.31);
                    double envelope = 0.16 + noise * 0.72 * beat;
                    if (static_cast<double>(index) / bars < fadeIn)
                    {
                        envelope *= std::max(0.05, static_cast<double>(index) /
                                                   std::max(1.0, fadeIn * bars));
                    }
                    const double barHeight = std::clamp(envelope * area.height(), 2.0, area.height());
                    const QRectF bar(area.left() + index * step, area.center().y() - barHeight * 0.5,
                                     std::max(1.5, step * 0.55), barHeight);
                    QColor color = accent;
                    color.setAlpha(200);
                    painter.fillRect(bar, color);
                }
            }

        private:
            AudioAsset asset_{};
            bool hasAsset_{false};
        };
    } // namespace

    AudioInspector::AudioInspector(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(context)
    {
        setObjectName(QStringLiteral("audioInspector"));
        buildUi();
        retranslate();
    }

    QString AudioInspector::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context_.i18n == nullptr) { return english; }
        return context_.i18n->translate(QString::fromUtf8(key), english);
    }

    void AudioInspector::buildUi()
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
        tree_ = new QTreeWidget(splitter);
        tree_->setColumnCount(1);
        tree_->setHeaderHidden(true);
        tree_->setUniformRowHeights(true);
        tree_->setAlternatingRowColors(true);
        tree_->setSelectionMode(QAbstractItemView::SingleSelection);
        splitter->addWidget(tree_);

        grid_ = new PropertyGrid(splitter);
        splitter->addWidget(grid_);
        splitter->setStretchFactor(0, 2);
        splitter->setStretchFactor(1, 3);
        root->addWidget(splitter, 1);

        auto *playback = new QHBoxLayout();
        playback->setSpacing(6);
        playButton_ = new QPushButton(this);
        pauseButton_ = new QPushButton(this);
        stopButton_ = new QPushButton(this);
        pauseButton_->setCheckable(true);
        playback->addWidget(playButton_);
        playback->addWidget(pauseButton_);
        playback->addWidget(stopButton_);
        statusLabel_ = new QLabel(this);
        statusLabel_->setWordWrap(true);
        statusLabel_->setTextFormat(Qt::PlainText);
        playback->addWidget(statusLabel_, 1);
        root->addLayout(playback);

        connect(newButton_, &QPushButton::clicked, this, &AudioInspector::createRequested);
        connect(importButton_, &QPushButton::clicked, this, &AudioInspector::importRequested);
        connect(deleteButton_, &QPushButton::clicked, this, &AudioInspector::deleteRequested);
        connect(playButton_, &QPushButton::clicked, this, &AudioInspector::playRequested);
        connect(pauseButton_, &QPushButton::clicked, this, &AudioInspector::pauseRequested);
        connect(stopButton_, &QPushButton::clicked, this, &AudioInspector::stopRequested);
        connect(search_, &QLineEdit::textChanged, this,
                [this](const QString &text) { filterTree(text); });
        connect(tree_, &QTreeWidget::currentItemChanged, this,
                [this](QTreeWidgetItem *current, QTreeWidgetItem *) { handleTreeSelection(current); });
    }

    void AudioInspector::retranslate()
    {
        newButton_->setText(translateKey("audio.panel.new", "New Asset"));
        importButton_->setText(translateKey("audio.panel.import", "Import Audio…"));
        deleteButton_->setText(translateKey("audio.panel.delete", "Delete"));
        search_->setPlaceholderText(translateKey("audio.panel.search", "Search audio by title, id or file…"));
        playButton_->setText(translateKey("audio.panel.play", "Play"));
        pauseButton_->setText(translateKey("audio.panel.pause", "Pause"));
        stopButton_->setText(translateKey("audio.panel.stop", "Stop"));
        refreshLibrary();
        rebuildInspector();
    }

    void AudioInspector::setPlaybackStatus(const QString &text) { statusLabel_->setText(text); }

    void AudioInspector::setPlaying(bool playing, bool paused)
    {
        playButton_->setEnabled(true);
        pauseButton_->setEnabled(playing);
        stopButton_->setEnabled(playing);
        const QSignalBlocker blocker(pauseButton_);
        pauseButton_->setChecked(playing && paused);
    }

    vstg::data::ContentDatabase *AudioInspector::content()
    {
        if (context_.project == nullptr || !context_.project->isOpen()) { return nullptr; }
        return &context_.project->content();
    }

    vstg::data::AudioAsset *AudioInspector::currentAsset()
    {
        auto *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findAudio(currentId_.toStdString());
    }

    void AudioInspector::refreshLibrary()
    {
        const QString previousId = currentId_;
        updating_ = true;
        tree_->clear();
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
        const QStringList labels =
                context_.i18n != nullptr
                    ? audioCategoryLabels(*context_.i18n)
                    : QStringList{
                        QStringLiteral("Music"), QStringLiteral("SFX"),
                        QStringLiteral("Ambience"), QStringLiteral("Voice")
                    };
        QVector<QTreeWidgetItem *> parents;
        for (int index = 0; index < 4; ++index)
        {
            auto *parent = new QTreeWidgetItem(tree_);
            parent->setText(0, labels.value(index));
            parent->setFlags(Qt::ItemIsEnabled);
            QFont font = parent->font(0);
            font.setBold(true);
            parent->setFont(0, font);
            parent->setData(0, Qt::UserRole, -1);
            parent->setExpanded(true);
            parents.append(parent);
        }

        for (const std::string &id: db->audioIds())
        {
            const AudioAsset *asset = db->findAudio(id);
            if (asset == nullptr) { continue; }
            const int category = std::clamp(static_cast<int>(asset->category), 0, 3);
            auto *item = new QTreeWidgetItem(parents.at(category));
            item->setText(0, audioDisplayTitle(*asset, locale));
            item->setData(0, Qt::UserRole, QString::fromStdString(id));
            item->setToolTip(0, QStringLiteral("%1\n%2")
                             .arg(QString::fromStdString(id),
                                  QString::fromStdString(asset->path)));
            parents.at(category)->addChild(item);
        }

        for (QTreeWidgetItem *parent: parents)
        {
            parent->setText(0, QStringLiteral("%1 (%2)")
                            .arg(parent->text(0))
                            .arg(parent->childCount()));
        }
        if (db->audioIds().empty())
        {
            auto *info = new QTreeWidgetItem(tree_);
            info->setText(0, translateKey("audio.panel.empty", "No audio assets yet — use New Asset or Import Audio."));
            info->setFlags(Qt::ItemIsEnabled);
            info->setData(0, Qt::UserRole, QString::fromUtf8(kInfoItemKey));
        }
        updating_ = false;

        if (!currentId_.isEmpty())
        {
            if (QTreeWidgetItem *item = findItem(currentId_))
            {
                updating_ = true;
                tree_->setCurrentItem(item);
                tree_->scrollToItem(item);
                updating_ = false;
            } else if (db->findAudio(currentId_.toStdString()) == nullptr)
            {
                currentId_.clear();
                rebuildInspector();
            }
        }
        filterTree(search_->text());
        if (currentId_ != previousId) { emit documentSelected(currentId_); }
    }

    QTreeWidgetItem *AudioInspector::findItem(const QString &id) const
    {
        for (int top = 0; top < tree_->topLevelItemCount(); ++top)
        {
            QTreeWidgetItem *parent = tree_->topLevelItem(top);
            for (int index = 0; index < parent->childCount(); ++index)
            {
                QTreeWidgetItem *item = parent->child(index);
                if (item->data(0, Qt::UserRole).toString() == id) { return item; }
            }
        }
        return nullptr;
    }

    void AudioInspector::updateTreeLabels()
    {
        vstg::data::ContentDatabase *db = content();
        if (db == nullptr) { return; }
        const QString locale = context_.i18n != nullptr
                                   ? context_.i18n->locale()
                                   : QStringLiteral("en");
        for (int top = 0; top < tree_->topLevelItemCount(); ++top)
        {
            QTreeWidgetItem *parent = tree_->topLevelItem(top);
            for (int index = 0; index < parent->childCount(); ++index)
            {
                QTreeWidgetItem *item = parent->child(index);
                const QString id = item->data(0, Qt::UserRole).toString();
                const AudioAsset *asset = db->findAudio(id.toStdString());
                if (asset == nullptr) { continue; }
                item->setText(0, audioDisplayTitle(*asset, locale));
                item->setToolTip(0, QStringLiteral("%1\n%2")
                                 .arg(id, QString::fromStdString(asset->path)));
            }
        }
    }

    void AudioInspector::filterTree(const QString &text)
    {
        const QString needle = text.trimmed();
        for (int top = 0; top < tree_->topLevelItemCount(); ++top)
        {
            QTreeWidgetItem *parent = tree_->topLevelItem(top);
            if (parent->data(0, Qt::UserRole).toString() == QString::fromUtf8(kInfoItemKey))
            {
                parent->setHidden(false);
                continue;
            }
            int visible = 0;
            for (int index = 0; index < parent->childCount(); ++index)
            {
                QTreeWidgetItem *item = parent->child(index);
                const QString id = item->data(0, Qt::UserRole).toString();
                bool matches = needle.isEmpty() || item->text(0).contains(needle, Qt::CaseInsensitive) ||
                               id.contains(needle, Qt::CaseInsensitive) ||
                               item->toolTip(0).contains(needle, Qt::CaseInsensitive);
                item->setHidden(!matches);
                if (matches) { ++visible; }
            }
            parent->setHidden(!needle.isEmpty() && visible == 0);
            if (!needle.isEmpty() && visible > 0) { parent->setExpanded(true); }
        }
    }

    void AudioInspector::handleTreeSelection(QTreeWidgetItem *item)
    {
        if (updating_ || item == nullptr) { return; }
        const QString id = item->data(0, Qt::UserRole).toString();
        if (id.isEmpty() || id == QString::fromUtf8(kInfoItemKey) || id == currentId_) { return; }
        currentId_ = id;
        rebuildInspector();
        emit documentSelected(id);
    }

    void AudioInspector::selectDocument(const QString &id)
    {
        currentId_ = id;
        if (!id.isEmpty())
        {
            QTreeWidgetItem *item = findItem(id);
            if (item == nullptr)
            {
                refreshLibrary();
                item = findItem(id);
            }
            if (item != nullptr)
            {
                updating_ = true;
                tree_->setCurrentItem(item);
                tree_->scrollToItem(item);
                updating_ = false;
            }
        }
        rebuildInspector();
    }

    void AudioInspector::applyEdit(const std::function < void(AudioAsset &) > &mutator, bool refreshTree)
    {
        AudioAsset *doc = currentAsset();
        if (doc == nullptr || !mutator) { return; }
        mutator(*doc);
        const QString id = QString::fromStdString(doc->id);
        if (context_.documents != nullptr) { context_.documents->markDirty(DocumentType::Audio, id, true); }
        if (refreshTree) { refreshLibrary(); } else { updateTreeLabels(); }
        emit documentEdited(id);
    }

    void AudioInspector::rebuildInspector()
    {
        grid_->clear();
        vstg::data::ContentDatabase *db = content();
        if (db == nullptr)
        {
            grid_->addLabelRow(QString(),
                               translateKey("audio.panel.noProject", "Open a project to manage its audio library."));
            grid_->setEnabledIf([]() { return false; });
            return;
        }
        AudioAsset *asset = currentAsset();
        if (asset == nullptr)
        {
            grid_->addLabelRow(QString(),
                               translateKey("audio.panel.noSelection", "Select an audio asset in the library."));
            grid_->setEnabledIf([]() { return false; });
            return;
        }
        grid_->setEnabledIf({});
        const QString id = QString::fromStdString(asset->id);
        const int tickRate = audioTickRate(db);

        grid_->addSection(translateKey("audio.inspector.section.asset", "Audio asset"));
        grid_->addLabelRow(translateKey("audio.inspector.id", "ID"), id);

        auto *titleEdit = new AudioLocalizedTextEdit(grid_);
        titleEdit->setText(asset->title);
        titleEdit->onValueChanged = [this](const std::string &localeCode, const std::string &value)
        {
            applyEdit([localeCode, value](AudioAsset &doc) { doc.title.set(localeCode, value); }, false);
        };
        grid_->addWidgetRow(translateKey("audio.inspector.title", "Title"), titleEdit);

        // Content-relative audio file, chosen from the files imported into Content/.
        QStringList files = context_.assets != nullptr ? context_.assets->audioFiles() : QStringList();
        QStringList fileItems;
        fileItems.append(translateKey("audio.inspector.noFile", "(no file assigned)"));
        fileItems.append(files);
        const QString currentPath = QString::fromStdString(asset->path);
        int fileIndex = 0;
        if (!currentPath.isEmpty())
        {
            fileIndex = static_cast<int>(fileItems.indexOf(currentPath));
            if (fileIndex <= 0)
            {
                fileItems.append(currentPath);
                fileIndex = fileItems.size() - 1;
            }
        }
        grid_->addComboBox(translateKey("audio.inspector.file", "Audio file"), fileItems, fileIndex,
                           [this, fileItems](int selected)
                           {
                               const QString value = selected <= 0 || selected >= fileItems.size()
                                                         ? QString()
                                                         : fileItems.at(selected);
                               applyEdit([&value](AudioAsset &doc) { doc.path = value.toStdString(); },
                                         false);
                           });
        const QString absolute = audioAbsolutePath(context_.project, currentPath);
        const bool fileExists = !absolute.isEmpty() && QFileInfo::exists(absolute);
        grid_->addLabelRow(translateKey("audio.inspector.fileStatus", "File status"),
                           fileExists
                               ? translateKey("audio.inspector.fileFound", "Imported into Content/")
                               : translateKey("audio.inspector.fileMissing",
                                              "Not found under Content/ — import the file or fix the path."));

        const QStringList categories =
                context_.i18n != nullptr
                    ? audioCategoryLabels(*context_.i18n)
                    : QStringList{
                        QStringLiteral("Music"), QStringLiteral("SFX"),
                        QStringLiteral("Ambience"), QStringLiteral("Voice")
                    };
        grid_->addComboBox(translateKey("audio.inspector.category", "Category"), categories,
                           std::clamp(static_cast<int>(asset->category), 0, 3),
                           [this](int selected)
                           {
                               applyEdit(
                                   [selected](AudioAsset &doc)
                                   {
                                       doc.category = static_cast<AudioCategory>(std::clamp(selected, 0, 3));
                                   },
                                   true);
                           });

        grid_->addSection(translateKey("audio.inspector.section.playback", "Playback"));
        grid_->addDoubleSpinBox(translateKey("audio.inspector.volume", "Volume"), asset->volume, 0.0, 1.0, 2,
                                [this](double value)
                                {
                                    applyEdit([value](AudioAsset &doc)
                                    {
                                        doc.volume = static_cast<float>(std::clamp(value, 0.0, 1.0));
                                    }, false);
                                });
        grid_->addCheckBox(translateKey("audio.inspector.loop", "Loop"),
                           asset->loop, [this](bool checked)
                           {
                               applyEdit([checked](AudioAsset &doc) { doc.loop = checked; }, false);
                           });
        grid_->addDoubleSpinBox(translateKey("audio.inspector.fadeIn", "Fade in"),
                                asset->fadeInTicks, 0.0, 6000.0, 0,
                                [this](double value)
                                {
                                    applyEdit([value](AudioAsset &doc) { doc.fadeInTicks = static_cast<float>(value); },
                                              false);
                                },
                                translateKey("audio.inspector.ticks", " ticks"));
        grid_->addDoubleSpinBox(translateKey("audio.inspector.fadeOut", "Fade out"),
                                asset->fadeOutTicks, 0.0, 6000.0, 0,
                                [this](double value)
                                {
                                    applyEdit([value](AudioAsset &doc)
                                    {
                                        doc.fadeOutTicks = static_cast<float>(value);
                                    }, false);
                                },
                                translateKey("audio.inspector.ticks", " ticks"));
        grid_->addSpinBox(translateKey("audio.inspector.loopStart", "Loop start"),
                          asset->loopStartTick, 0, 3600000, [this](int value)
                          {
                              applyEdit([value](AudioAsset &doc) { doc.loopStartTick = value; },
                                        false);
                          },
                          translateKey("audio.inspector.ticks", " ticks"));
        const auto durationLabel = std::make_shared<QPointer<QLabel> >();
        grid_->addSpinBox(translateKey("audio.inspector.duration", "Duration"),
                          asset->durationTicks, 0, 3600000,
                          [this, durationLabel, tickRate](int value)
                          {
                              applyEdit([value](AudioAsset &doc) { doc.durationTicks = value; },
                                        false);
                              if (*durationLabel != nullptr)
                              {
                                  const QString text = audioDurationText(value, tickRate);
                                  (*durationLabel)
                                          ->setText(text.isEmpty()
                                                        ? translateKey("audio.inspector.durationUnknown",
                                                                       "unknown (decoded on demand)")
                                                        : text);
                              }
                          },
                          translateKey("audio.inspector.ticks", " ticks"));
        *durationLabel = grid_->addLabelRow(
            translateKey("audio.inspector.durationSeconds", "Duration (time)"),
            audioDurationText(asset->durationTicks, tickRate).isEmpty()
                ? translateKey("audio.inspector.durationUnknown", "unknown (decoded on demand)")
                : audioDurationText(asset->durationTicks, tickRate));

        auto *waveform = new AudioWaveformView(grid_);
        waveform->setAsset(*asset);
        grid_->addWidgetRow(QString(), waveform);

        grid_->addSection(translateKey("audio.inspector.section.style", "BGM style tags"));
        auto *tagEditor = new AudioTagEditor(grid_);
        tagEditor->setSuggestionHint(translateKey("audio.inspector.tagSuggestions", "Suggestions:"));
        tagEditor->setTags(toTagList(*asset));
        tagEditor->onTagsChanged = [this](const QStringList &tags)
        {
            applyEdit(
                [&tags](AudioAsset &doc)
                {
                    doc.styleTags.clear();
                    for (const QString &tag: tags) { doc.styleTags.push_back(tag.toStdString()); }
                },
                false);
        };
        grid_->addWidgetRow(translateKey("audio.inspector.styleTags", "Style tags"), tagEditor);
        grid_->addLabelRow(QString(),
                           translateKey("audio.inspector.tagHint",
                                        "The runtime picks the highest-priority BGM style rule that matches one "
                                        "of these tags (see Game Config → BGM style rules)."));

        grid_->addSection(translateKey("audio.inspector.section.usage", "Referenced by"));
        const QStringList usages = context_.assets != nullptr
                                       ? context_.assets->usagesOf(DocumentType::Audio, id)
                                       : QStringList();
        if (usages.isEmpty())
        {
            grid_->addLabelRow(QString(),
                               translateKey("audio.inspector.unreferenced", "Not referenced by any document."));
        } else { for (const QString &usage: usages) { grid_->addLabelRow(QString(), usage); } }
        grid_->addStretch();
    }
} // namespace vstg::designer

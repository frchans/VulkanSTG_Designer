#include "modules/danmaku/DanmakuInspector.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cstddef>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "modules/danmaku/DanmakuModule.hpp"
#include "modules/danmaku/DanmakuSupport.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    using danmakueditor::LocaleFields;

    namespace
    {
        using vstg::data::DanmakuPattern;
        using vstg::data::DocumentType;
        using vstg::data::EmitterSpec;

        [[nodiscard]] QColor warningColor(const DanmakuModule &module)
        {
            const ThemeManager *theme = module.theme();
            if (theme != nullptr) { return theme->color(ThemeColorRole::Warning); }
            return QColor(QStringLiteral("#e0a030"));
        }
    } // namespace

    DanmakuInspector::DanmakuInspector(DanmakuModule *module, QWidget *parent)
        : PropertyGrid(parent), module_(module)
    {
        setObjectName(QStringLiteral("danmakuInspector"));
        rebuild();
    }

    QString DanmakuInspector::trText(const char *key, const char *fallback) const
    {
        if (module_ != nullptr && module_->i18n() != nullptr)
        {
            return danmakueditor::tr(*module_->i18n(), key, fallback);
        }
        return QString::fromUtf8(fallback);
    }

    void DanmakuInspector::rebuild()
    {
        clear();
        if (module_ == nullptr || module_->i18n() == nullptr) { return; }
        const DanmakuPattern *doc = module_->pattern();
        if (doc == nullptr)
        {
            addSection(trText("danmaku.inspector.pattern", "Pattern"));
            addLabelRow(QString(), trText("danmaku.inspector.noPattern",
                                          "No danmaku pattern is open. Select one in the "
                                          "Project panel."));
            addStretch();
            return;
        }
        buildPatternSection(*doc);
        buildPreviewIssue();

        const int emitterIndex = module_->selectedEmitter();
        if (emitterIndex < 0 || emitterIndex >= static_cast<int>(doc->emitters.size()))
        {
            addSection(trText("danmaku.inspector.section.emitter", "Emitter"));
            addLabelRow(QString(), trText("danmaku.inspector.noEmitter",
                                          "Select an emitter in the list or timeline."));
        } else
        {
            const EmitterSpec &emitter = doc->emitters[static_cast<std::size_t>(emitterIndex)];
            buildEmitterHeader(emitterIndex, emitter);
            buildEmitterIssues(emitterIndex);
            buildEmitterTiming(emitterIndex, emitter);
            buildEmitterMotion(emitterIndex, emitter);
            buildEmitterAim(emitterIndex, emitter);
            buildEmitterOrigin(emitterIndex, emitter);
            buildBulletSection(emitterIndex, emitter);
            buildReferenceSection(emitterIndex, emitter);
        }
        addStretch();
    }

    // =============================================================================
    // Pattern header + emitter list
    // =============================================================================

    void DanmakuInspector::buildPatternSection(const DanmakuPattern &pattern)
    {
        addSection(trText("danmaku.inspector.section.pattern", "Pattern"));

        auto *nameFields = new LocaleFields(pattern.name, this);
        nameFields->setOnChanged([this, nameFields]()
        {
            module_->editPattern(
                [nameFields](DanmakuPattern &doc) { doc.name = nameFields->value(); });
        });
        addWidgetRow(trText("danmaku.inspector.name", "Name"), nameFields);
        addLabelRow(trText("danmaku.inspector.id", "Id"), danmakueditor::qs(pattern.id));
        addCheckBox(trText("danmaku.inspector.loop", "Loop pattern"), pattern.loop,
                    [this](bool loop) { module_->togglePatternLoop(loop); });
        const int rate = std::max(1, module_->tickRate());
        addLabelRow(trText("danmaku.inspector.length", "Pattern length"),
                    trText("danmaku.inspector.lengthValue", "%1 ticks (%2 s)")
                    .arg(module_->patternLengthTicks())
                    .arg(QString::number(
                        static_cast<double>(module_->patternLengthTicks()) / rate, 'f', 2)));

        // ---- emitter list ----------------------------------------------------
        addSection(trText("danmaku.inspector.section.emitters", "Emitters"));
        auto *panel = new QWidget(this);
        auto *layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);
        auto *list = new QListWidget(panel);
        list->setMaximumHeight(170);
        const int selected = module_->selectedEmitter();
        for (int index = 0; index < static_cast<int>(pattern.emitters.size()); ++index)
        {
            const EmitterSpec &emitter = pattern.emitters[static_cast<std::size_t>(index)];
            list->addItem(trText("danmaku.inspector.emitterItem", "%1 · %2 · %3 bullets")
                .arg(danmakueditor::qs(emitter.id),
                     danmakueditor::emitterTypeName(*module_->i18n(), emitter.type))
                .arg(emitter.count));
        }
        if (selected >= 0 && selected < list->count()) { list->setCurrentRow(selected); }
        layout->addWidget(list);

        auto *buttons = new QHBoxLayout();
        buttons->setContentsMargins(0, 0, 0, 0);
        buttons->setSpacing(4);
        auto *add = new QPushButton(trText("danmaku.timeline.add", "Add emitter"), panel);
        auto *clone = new QPushButton(trText("danmaku.timeline.clone", "Clone"), panel);
        auto *remove = new QPushButton(trText("danmaku.timeline.remove", "Remove"), panel);
        auto *up = new QPushButton(trText("danmaku.timeline.moveUp", "Up"), panel);
        auto *down = new QPushButton(trText("danmaku.timeline.moveDown", "Down"), panel);
        buttons->addWidget(add);
        buttons->addWidget(clone);
        buttons->addWidget(remove);
        buttons->addWidget(up);
        buttons->addWidget(down);
        buttons->addStretch(1);
        layout->addLayout(buttons);
        addWidgetRow(QString(), panel);

        QObject::connect(list, &QListWidget::currentRowChanged, this, [this](int row)
        {
            if (row < 0 || row == module_->selectedEmitter()) { return; }
            module_->selectEmitter(row);
        });
        QObject::connect(add, &QPushButton::clicked, this, [this]() { module_->addEmitter(); });
        QObject::connect(clone, &QPushButton::clicked, this,
                         [this]() { module_->cloneSelectedEmitter(); });
        QObject::connect(remove, &QPushButton::clicked, this,
                         [this]() { module_->deleteSelectedEmitter(); });
        QObject::connect(up, &QPushButton::clicked, this,
                         [this]() { module_->moveSelectedEmitterUp(); });
        QObject::connect(down, &QPushButton::clicked, this,
                         [this]() { module_->moveSelectedEmitterDown(); });
    }

    void DanmakuInspector::buildPreviewIssue()
    {
        const QString error = module_->previewError();
        if (error.isEmpty()) { return; }
        QLabel *label = addLabelRow(trText("danmaku.inspector.previewWarning", "Preview"),
                                    error);
        label->setWordWrap(true);
        label->setStyleSheet(
            QStringLiteral("color: %1;").arg(warningColor(*module_).name()));
    }

    // =============================================================================
    // Emitter header
    // =============================================================================

    void DanmakuInspector::buildEmitterHeader(int emitterIndex, const EmitterSpec &emitter)
    {
        addSection(trText("danmaku.inspector.section.emitter", "Emitter"));
        const auto mutate = [this, emitterIndex](
            const std::function<void(EmitterSpec &)> &change)
        {
            module_->editPattern([emitterIndex, change](DanmakuPattern &doc)
            {
                if (emitterIndex >= 0 && emitterIndex < static_cast<int>(doc.emitters.size()))
                {
                    change(doc.emitters[static_cast<std::size_t>(emitterIndex)]);
                }
            });
        };
        addWidgetRow(trText("danmaku.inspector.emitter.id", "Emitter id"),
                     danmakueditor::makeLineEdit(
                         this, danmakueditor::qs(emitter.id), [mutate](const QString &value)
                         {
                             mutate([value](EmitterSpec &spec)
                             {
                                 if (!value.trimmed().isEmpty()) { spec.id = value.trimmed().toStdString(); }
                             });
                         }));
        QStringList typeItems;
        for (int index = 0; index < 7; ++index)
        {
            typeItems.append(danmakueditor::emitterTypeName(
                *module_->i18n(), static_cast<vstg::data::EmitterType>(index)));
        }
        addComboBox(trText("danmaku.inspector.emitter.type", "Emitter type"), typeItems,
                    static_cast<int>(emitter.type), [mutate](int index)
                    {
                        mutate([index](EmitterSpec &spec) { spec.type = static_cast<vstg::data::EmitterType>(index); });
                    });
        (void) emitterIndex;
    }
} // namespace vstg::designer

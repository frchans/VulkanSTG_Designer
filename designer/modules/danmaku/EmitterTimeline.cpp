#include "modules/danmaku/EmitterTimeline.hpp"

#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "framework/widgets/TimelineWidget.hpp"
#include "modules/danmaku/DanmakuModule.hpp"
#include "modules/danmaku/DanmakuSupport.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::DanmakuPattern;
        using vstg::data::EmitterSpec;
    } // namespace

    EmitterTimelinePanel::EmitterTimelinePanel(DanmakuModule *module, ThemeManager *theme,
                                               QWidget *parent)
        : QWidget(parent), module_(module), theme_(theme) { createUi(); }

    void EmitterTimelinePanel::createUi()
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(2, 2, 2, 2);
        layout->setSpacing(4);

        auto *commandBar = new QHBoxLayout();
        commandBar->setContentsMargins(0, 0, 0, 0);
        commandBar->setSpacing(4);
        addButton_ = new QPushButton(this);
        cloneButton_ = new QPushButton(this);
        removeButton_ = new QPushButton(this);
        upButton_ = new QPushButton(this);
        downButton_ = new QPushButton(this);
        commandBar->addWidget(addButton_);
        commandBar->addWidget(cloneButton_);
        commandBar->addWidget(removeButton_);
        commandBar->addSpacing(8);
        commandBar->addWidget(upButton_);
        commandBar->addWidget(downButton_);
        commandBar->addStretch(1);
        layout->addLayout(commandBar);

        view_ = new TimelineWidget(&model_, theme_, this);
        view_->setSnapTicks(1);
        view_->setFollowPlayhead(true);
        layout->addWidget(view_, 1);

        QObject::connect(addButton_, &QPushButton::clicked, this,
                         [this]() { if (module_ != nullptr) { module_->addEmitter(); } });
        QObject::connect(cloneButton_, &QPushButton::clicked, this, [this]()
        {
            if (module_ != nullptr) { module_->cloneSelectedEmitter(); }
        });
        QObject::connect(removeButton_, &QPushButton::clicked, this, [this]()
        {
            if (module_ != nullptr) { module_->deleteSelectedEmitter(); }
        });
        QObject::connect(upButton_, &QPushButton::clicked, this, [this]()
        {
            if (module_ != nullptr) { module_->moveSelectedEmitterUp(); }
        });
        QObject::connect(downButton_, &QPushButton::clicked, this, [this]()
        {
            if (module_ != nullptr) { module_->moveSelectedEmitterDown(); }
        });

        QObject::connect(view_, &TimelineWidget::playheadMoved, this, [this](int tick)
        {
            if (module_ != nullptr) { module_->seekCanvas(tick); }
        });
        QObject::connect(view_, &TimelineWidget::playheadReleased, this, [this](int tick)
        {
            if (module_ != nullptr) { module_->seekCanvas(tick); }
        });
        QObject::connect(view_, &TimelineWidget::eventSelected, this, [this](int eventId)
        {
            if (module_ != nullptr) { module_->selectEmitter(eventId - 1); }
        });
        QObject::connect(view_, &TimelineWidget::selectionChanged, this,
                         [this](const QList<int> &eventIds)
                         {
                             if (module_ != nullptr && eventIds.isEmpty() &&
                                 module_->selectedEmitter() >= 0) { module_->selectEmitter(-1); }
                         });
        QObject::connect(view_, &TimelineWidget::eventMoved, this,
                         [this](int eventId, int /*newTrack*/, int newStartTick)
                         {
                             if (module_ != nullptr) { module_->setEmitterStartTick(eventId - 1, newStartTick); }
                         });
        QObject::connect(view_, &TimelineWidget::deleteRequested, this,
                         [this](const QList<int> &eventIds)
                         {
                             if (module_ == nullptr || eventIds.isEmpty()) { return; }
                             module_->selectEmitter(eventIds.first() - 1);
                             module_->deleteSelectedEmitter();
                         });
        QObject::connect(view_, &TimelineWidget::contextMenuRequested, this,
                         &EmitterTimelinePanel::showContextMenu);

        retranslate();
    }

    void EmitterTimelinePanel::retranslate()
    {
        LanguageManager *i18n = module_ != nullptr ? module_->i18n() : nullptr;
        if (i18n != nullptr)
        {
            const auto tr = [i18n](const char *key, const char *fallback)
            {
                return danmakueditor::tr(*i18n, key, fallback);
            };
            addButton_->setText(tr("danmaku.timeline.add", "Add emitter"));
            cloneButton_->setText(tr("danmaku.timeline.clone", "Clone"));
            removeButton_->setText(tr("danmaku.timeline.remove", "Remove"));
            upButton_->setText(tr("danmaku.timeline.moveUp", "Up"));
            downButton_->setText(tr("danmaku.timeline.moveDown", "Down"));
            view_->setToolTip(tr("danmaku.timeline.tooltip",
                                 "Drag an emitter block to change its start tick; scrub the ruler "
                                 "to seek the preview."));
        }
        rebuild();
    }

    void EmitterTimelinePanel::rebuild()
    {
        if (view_ == nullptr) { return; }
        const DanmakuPattern *doc = module_ != nullptr ? module_->pattern() : nullptr;
        LanguageManager *i18n = module_ != nullptr ? module_->i18n() : nullptr;
        model_.clear();
        model_.setTickRate(module_ != nullptr ? module_->tickRate() : 60);
        model_.setLengthTicks(module_ != nullptr ? module_->patternLengthTicks() : 3600);
        const int selected = module_ != nullptr ? module_->selectedEmitter() : -1;
        const QColor warning = theme_ != nullptr
                                   ? theme_->color(ThemeColorRole::Warning)
                                   : QColor(QStringLiteral("#e0a030"));
        if (doc != nullptr && module_ != nullptr && i18n != nullptr)
        {
            for (int index = 0; index < static_cast<int>(doc->emitters.size()); ++index)
            {
                const EmitterSpec &emitter = doc->emitters[static_cast<std::size_t>(index)];
                const QString trackName =
                        danmakueditor::tr(*i18n, "danmaku.timeline.track", "%1 · %2")
                        .arg(danmakueditor::qs(emitter.id),
                             danmakueditor::emitterTypeName(*i18n, emitter.type));
                model_.addTrack(trackName, QColor());
                TimelineEvent timelineEvent;
                timelineEvent.id = index + 1;
                timelineEvent.startTick = std::max(0, emitter.startTick);
                timelineEvent.lengthTicks = std::max(6, emitter.duration);
                timelineEvent.label = danmakueditor::tr(*i18n, "danmaku.timeline.block",
                                                        "%1 bullets · %2 ticks")
                        .arg(emitter.count)
                        .arg(emitter.duration);
                timelineEvent.selected = index == selected;
                if (module_->emitterHasIssue(index)) { timelineEvent.color = warning; }
                model_.addEvent(index, timelineEvent);
            }
        }
        view_->refresh();
        view_->setSelection(selected >= 0 ? QList<int>{selected + 1} : QList<int>());
        view_->setPlayhead(module_ != nullptr ? module_->canvasTick() : 0);
        updateCommandEnabled();
    }

    void EmitterTimelinePanel::setPlayhead(int tick, double fraction)
    {
        if (view_ != nullptr) { view_->setPlayhead(tick, fraction); }
    }

    void EmitterTimelinePanel::updateCommandEnabled()
    {
        const bool hasSelection = module_ != nullptr && module_->selectedEmitter() >= 0;
        cloneButton_->setEnabled(hasSelection);
        removeButton_->setEnabled(hasSelection);
        upButton_->setEnabled(hasSelection && module_->selectedEmitter() > 0);
        const bool canMoveDown =
                module_ != nullptr && module_->selectedEmitter() >= 0 &&
                module_->selectedEmitter() + 1 < module_->emitterCount();
        downButton_->setEnabled(canMoveDown);
    }

    void EmitterTimelinePanel::showContextMenu(int eventId, const QPoint &globalPos)
    {
        if (module_ == nullptr) { return; }
        LanguageManager *i18n = module_->i18n();
        const auto tr = [i18n](const char *key, const char *fallback)
        {
            return danmakueditor::tr(*i18n, key, fallback);
        };
        QMenu menu(this);
        if (eventId > 0)
        {
            module_->selectEmitter(eventId - 1);
            QAction *clone = menu.addAction(tr("danmaku.timeline.clone", "Clone"));
            QAction *remove = menu.addAction(tr("danmaku.timeline.remove", "Remove"));
            menu.addSeparator();
            QAction *up = menu.addAction(tr("danmaku.timeline.moveUp", "Up"));
            QAction *down = menu.addAction(tr("danmaku.timeline.moveDown", "Down"));
            const QAction *chosen = menu.exec(globalPos);
            if (chosen == clone) { module_->cloneSelectedEmitter(); } else if (
                chosen == remove) { module_->deleteSelectedEmitter(); } else if (chosen == up)
            {
                module_->moveSelectedEmitterUp();
            } else if (chosen == down) { module_->moveSelectedEmitterDown(); }
            return;
        }
        QAction *add = menu.addAction(tr("danmaku.timeline.add", "Add emitter"));
        if (menu.exec(globalPos) == add) { module_->addEmitter(); }
    }
} // namespace vstg::designer

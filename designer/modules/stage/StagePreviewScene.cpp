#include "modules/stage/StagePreviewScene.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "framework/i18n/LanguageManager.hpp"
#include "modules/stage/StageModule.hpp"
#include "modules/stage/StageSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        [[nodiscard]] QString tr(const StageModule &module, const char *key, const char *fallback)
        {
            const LanguageManager *i18n = module.i18n();
            if (i18n != nullptr) { return stageditor::tr(*i18n, key, fallback); }
            return QString::fromUtf8(fallback);
        }
    } // namespace

    StagePreviewScene::StagePreviewScene(StageModule *module) : module_(module)
    {
        options_.locale = "en";
        options_.drawHelpers = true;
        options_.drawHud = true;
        options_.drawSafeArea = false;
        options_.fontScale = 1.0f;
        layoutMetrics_ = vstg::data::layoutMetrics(vstg::data::GameScreenLayout{});
    }

    QString StagePreviewScene::previewName() const
    {
        return module_ != nullptr
                   ? tr(*module_, "stage.preview.name", "Stage preview")
                   : QStringLiteral("Stage preview");
    }

    QSize StagePreviewScene::logicalSize() const
    {
        return module_ != nullptr ? module_->layoutCanvasSize() : QSize(960, 720);
    }

    int StagePreviewScene::timelineLength() const
    {
        const vstg::data::Stage *doc = module_ != nullptr ? module_->stage() : nullptr;
        if (doc != nullptr) { return lengthTicks_; }
        return 3600;
    }

    void StagePreviewScene::onAttached(PreviewServices &services)
    {
        services_ = services;
        attached_ = true;
        if (module_ != nullptr && module_->i18n() != nullptr)
        {
            options_.locale = module_->i18n()->locale().toStdString();
        }
        rebuild();
    }

    void StagePreviewScene::onDetached()
    {
        attached_ = false;
        valid_ = false;
        dragging_ = false;
        dragMoved_ = false;
        dragEventIndex_ = -1;
        preview_.clear();
    }

    void StagePreviewScene::onProjectReloaded() { rebuild(); }

    void StagePreviewScene::refresh() { rebuild(); }

    void StagePreviewScene::invalidate()
    {
        valid_ = false;
        lastError_.clear();
        dragging_ = false;
        dragMoved_ = false;
        dragEventIndex_ = -1;
        preview_.clear();
    }

    void StagePreviewScene::setSelectedEvent(int index) { if (valid_) { preview_.setSelectedEvent(index); } }

    int StagePreviewScene::hitTestEvent(vstg::Vec2f logical) const
    {
        return valid_ ? preview_.pickEventAt(logical) : -1;
    }

    QString StagePreviewScene::trText(const char *key, const char *fallback) const
    {
        if (module_ != nullptr) { return tr(*module_, key, fallback); }
        return QString::fromUtf8(fallback);
    }

    int StagePreviewScene::tickDeltaForPixels(float pixels) const
    {
        // The engine draws the event marker strip across the playfield width; mirror
        // that mapping (ticks per logical pixel) for the drag gesture.
        const float playfieldWidth =
                layoutMetrics_.playfield.w > 1.0f ? layoutMetrics_.playfield.w : 960.0f;
        const int length = std::max(1, lengthTicks_);
        return static_cast<int>(
            std::lround(static_cast<double>(pixels) * static_cast<double>(length) /
                        static_cast<double>(playfieldWidth)));
    }

    // =============================================================================
    // Direct canvas manipulation
    // =============================================================================

    void StagePreviewScene::onPointerPress(const PreviewPointerEvent &event)
    {
        if (module_ == nullptr || !valid_ || event.button != Qt::LeftButton) { return; }
        // A fresh press always resets the gesture (defensive: a lost release must
        // not leave a stale drag alive).
        dragging_ = false;
        dragMoved_ = false;
        dragEventIndex_ = -1;

        const int index = preview_.pickEventAt(event.logical);
        if (index < 0)
        {
            module_->selectEvent(-1);
            preview_.setSelectedEvent(-1);
            return;
        }
        const vstg::data::Stage *doc = module_->stage();
        if (doc == nullptr || index >= static_cast<int>(doc->events.size())) { return; }
        module_->selectEvent(index);
        preview_.setSelectedEvent(index);
        dragging_ = true;
        dragEventIndex_ = index;
        dragStartTick_ = doc->events[static_cast<std::size_t>(index)].tick;
        dragStartX_ = static_cast<int>(std::lround(event.logical.x));
        dragCurrentTick_ = dragStartTick_;
        module_->beginCanvasEventDrag(index);
    }

    void StagePreviewScene::onPointerMove(const PreviewPointerEvent &event)
    {
        if (!dragging_ || module_ == nullptr || !valid_) { return; }
        const int deltaTicks =
                tickDeltaForPixels(event.logical.x - static_cast<float>(dragStartX_));
        const int newIndex = module_->updateCanvasEventDrag(dragStartTick_ + deltaTicks);
        if (newIndex < 0) { return; }
        dragMoved_ = true;
        dragEventIndex_ = newIndex;
        const int tick = module_->canvasDragTick();
        if (tick >= 0) { dragCurrentTick_ = tick; }
        preview_.setSelectedEvent(newIndex);
    }

    void StagePreviewScene::onPointerRelease(const PreviewPointerEvent &event)
    {
        (void) event;
        if (!dragging_) { return; }
        const bool commit = dragMoved_;
        dragging_ = false;
        dragMoved_ = false;
        dragEventIndex_ = -1;
        if (module_ != nullptr)
        {
            // One undo snapshot (or a full restore when the gesture was cancelled);
            // the module refreshes the timeline/inspector/preview itself.
            module_->endCanvasEventDrag(commit);
        }
    }

    void StagePreviewScene::onPointerDoubleClick(const PreviewPointerEvent &event)
    {
        if (module_ == nullptr || !valid_) { return; }
        const int index = preview_.pickEventAt(event.logical);
        if (index < 0) { return; }
        module_->selectEvent(index);
        preview_.setSelectedEvent(index);
        module_->focusInspector();
    }

    QString StagePreviewScene::pointerHint() const
    {
        if (module_ == nullptr || !valid_) { return QString(); }
        if (dragging_ && dragMoved_)
        {
            QString label = module_->eventLabel(dragEventIndex_);
            if (label.isEmpty()) { label = trText("stage.event.unknown", "Event"); }
            const int tick = dragCurrentTick_ >= 0 ? dragCurrentTick_ : 0;
            return trText("stage.canvas.hintDragging",
                          "Moving %1 → tick %2 (release to commit)")
                    .arg(label)
                    .arg(tick);
        }
        const int selected = module_->selectedEvent();
        const vstg::data::Stage *doc = module_->stage();
        if (selected >= 0 && doc != nullptr &&
            selected < static_cast<int>(doc->events.size()))
        {
            const int tick = doc->events[static_cast<std::size_t>(selected)].tick;
            QString label = module_->eventLabel(selected);
            if (label.isEmpty()) { label = trText("stage.event.unknown", "Event"); }
            return trText("stage.canvas.hintSelected", "Selected: %1 · tick %2 — drag to move")
                    .arg(label)
                    .arg(tick);
        }
        return trText("stage.canvas.hintEmpty",
                      "Click an event marker to select it; drag to retime it");
    }

    // =============================================================================
    // Engine preview lifecycle
    // =============================================================================

    void StagePreviewScene::rebuild()
    {
        const vstg::data::Stage *doc = module_ != nullptr ? module_->stage() : nullptr;
        const vstg::data::ContentDatabase *content =
                module_ != nullptr ? module_->content() : nullptr;
        if (doc == nullptr || content == nullptr)
        {
            invalidate();
            return;
        }
        lengthTicks_ = doc->length > 0 ? doc->length : 3600;
        if (module_->i18n() != nullptr) { options_.locale = module_->i18n()->locale().toStdString(); }
        // Layout-aware rendering: the canvas is the bounding box of the playfield and
        // the (optional) sidebar, exactly like the generated game.
        const vstg::data::GameScreenLayout layout = module_->currentLayout();
        layoutMetrics_ = vstg::data::layoutMetrics(layout);
        preview_.setLayout(layout);

        const int previousTick = preview_.tick();
        std::string error;
        const int difficulty = stageditor::vgstgClamp(module_->previewDifficulty(), 0, 3);
        const bool ok = preview_.setStage(*content, doc->id, module_->playerCharacterId().toStdString(),
                                          static_cast<vstg::data::Difficulty>(difficulty), &error);
        valid_ = ok && preview_.valid();
        lastError_ = valid_ ? QString() : QString::fromStdString(error);
        if (!valid_ && lastError_.isEmpty())
        {
            lastError_ = tr(*module_, "stage.preview.unavailable", "Stage preview unavailable.");
        }
        preview_.setShowEventMarkers(true);
        preview_.setSelectedEvent(module_->selectedEvent());
        if (valid_) { preview_.seek(previousTick); }
        (void) attached_;
    }

    void StagePreviewScene::seek(int tick) { if (valid_) { preview_.seek(tick); } }

    void StagePreviewScene::advance(int tick)
    {
        (void) tick;
        if (valid_) { preview_.advance(1); }
    }

    QString StagePreviewScene::statusLine(int tick) const
    {
        QString line;
        if (valid_)
        {
            line = QString::fromStdString(preview_.statusLine());
            if (line.isEmpty())
            {
                line = QStringLiteral("%1 · tick %2")
                        .arg(QString::fromStdString(preview_.stage() != nullptr
                                                        ? preview_.stage()->id
                                                        : std::string()),
                             QString::number(tick));
            }
        } else if (module_ != nullptr && !lastError_.isEmpty()) { line = lastError_; } else
        {
            line = module_ != nullptr
                       ? tr(*module_, "stage.preview.noStage", "No stage open.")
                       : QStringLiteral("No stage open.");
        }
        const QString hint = pointerHint();
        if (!hint.isEmpty()) { line += QStringLiteral(" · ") + hint; }
        return line;
    }

    void StagePreviewScene::draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                                 double interpolation)
    {
        if (!valid_ || services.assets == nullptr || services.fonts == nullptr)
        {
            const QSize size = logicalSize();
            const float width = static_cast<float>(size.width());
            const float height = static_cast<float>(size.height());
            renderer.drawGradient(vstg::Rect{0.0f, 0.0f, width, height},
                                  vstg::Color{0.06f, 0.05f, 0.10f, 1.0f},
                                  vstg::Color{0.16f, 0.09f, 0.22f, 1.0f});
            const std::string heading = "No stage preview";
            const std::string detail = lastError_.toStdString();
            const vstg::Vec2f headingSize = renderer.measureText(heading, 3.0f);
            renderer.drawText(heading, vstg::Vec2f{(width - headingSize.x) * 0.5f, height * 0.42f},
                              3.0f, vstg::Color::White);
            if (!detail.empty())
            {
                const vstg::Vec2f detailSize = renderer.measureText(detail, 1.6f);
                renderer.drawText(detail,
                                  vstg::Vec2f{(width - detailSize.x) * 0.5f, height * 0.42f + 34.0f},
                                  1.6f, vstg::Color{0.9f, 0.75f, 0.45f, 1.0f});
            }
            return;
        }
        preview_.draw(renderer, *services.assets, *services.fonts, options_);
        (void) interpolation;
    }
} // namespace vstg::designer

#include "modules/screens/ScreenPreviewScene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "modules/screens/NarrativeWidgets.hpp"

namespace vstg::designer
{
    namespace
    {
        QString screenKindName(vstg::data::ScreenKind kind)
        {
            return QString::fromStdString(std::string(vstg::data::toString(kind)));
        }
    } // namespace

    ScreenPreviewScene::ScreenPreviewScene() = default;

    ScreenPreviewScene::~ScreenPreviewScene() = default;

    void ScreenPreviewScene::setSource(Project *project, const QString &screenId)
    {
        project_ = project;
        const bool changed = screenId_ != screenId;
        screenId_ = screenId;
        if (changed)
        {
            selectedElement_ = -1;
            dragging_ = false;
            dragIndex_ = -1;
        }
        rebuildPreview();
    }

    void ScreenPreviewScene::setSelectedElement(int index)
    {
        selectedElement_ = index;
        if (preview_.valid()) { preview_.setSelectedElement(index); }
    }

    void ScreenPreviewScene::setLogicalSize(const QSize &size)
    {
        if (size.isValid() && size.width() > 0 && size.height() > 0) { logical_ = size; }
    }

    void ScreenPreviewScene::setContentLocale(const QString &locale)
    {
        if (!locale.isEmpty())
        {
            options_.locale = locale.toStdString();
            rebuildPreview();
        }
    }

    void ScreenPreviewScene::setLanguageManager(LanguageManager *i18n) { i18n_ = i18n; }

    void ScreenPreviewScene::setLayout(const vstg::data::GameScreenLayout &layout)
    {
        layout_ = layout;
        preview_.setLayout(layout_);
    }

    void ScreenPreviewScene::refresh() { rebuildPreview(); }

    bool ScreenPreviewScene::valid() const { return preview_.valid(); }

    void ScreenPreviewScene::setElementPickedCallback(std::function<void(int)> callback)
    {
        elementPicked_ = std::move(callback);
    }

    void ScreenPreviewScene::setElementDoubleClickCallback(std::function<void(int)> callback)
    {
        elementDoubleClicked_ = std::move(callback);
    }

    void ScreenPreviewScene::setElementDragCommittedCallback(
        std::function < void(int, const vstg::Rect &) > callback) { elementDragCommitted_ = std::move(callback); }

    QString ScreenPreviewScene::previewName() const
    {
        return QStringLiteral("Screen: ") + (screenId_.isEmpty() ? QStringLiteral("(none)") : screenId_);
    }

    void ScreenPreviewScene::onAttached(PreviewServices &services)
    {
        if (!services.locale.isEmpty()) { options_.locale = services.locale.toStdString(); }
        content_ = services.content;
        rebuildPreview();
    }

    void ScreenPreviewScene::onDetached()
    {
        dragging_ = false;
        dragIndex_ = -1;
    }

    void ScreenPreviewScene::onProjectReloaded()
    {
        needsRebuild_ = true;
        rebuildPreview();
    }

    QSize ScreenPreviewScene::logicalSize() const { return logical_; }

    int ScreenPreviewScene::timelineLength() const
    {
        if (preview_.valid())
        {
            const int duration = preview_.durationTicks();
            if (duration > 0) { return duration; }
        }
        return 600;
    }

    void ScreenPreviewScene::seek(int tick)
    {
        tick_ = std::max(0, tick);
        if (preview_.valid()) { preview_.seek(tick_); }
    }

    void ScreenPreviewScene::advance(int tick)
    {
        if (preview_.valid())
        {
            preview_.advance(1);
            tick_ += 1;
        } else { tick_ = tick; }
    }

    void ScreenPreviewScene::draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                                  double interpolation)
    {
        (void) interpolation;
        if (services.content != nullptr && services.content != content_)
        {
            content_ = services.content;
            needsRebuild_ = true;
        }
        if (needsRebuild_)
        {
            needsRebuild_ = false;
            rebuildPreview();
        }
        if (!preview_.valid() || services.assets == nullptr || services.fonts == nullptr)
        {
            const QString message = error_.isEmpty() ? QStringLiteral("No screen selected") : error_;
            const std::string text = message.toStdString();
            const vstg::Vec2f measured = renderer.measureText(text, 1.6f);
            renderer.drawText(
                text,
                vstg::Vec2f{
                    static_cast<float>(logical_.width()) * 0.5f - measured.x * 0.5f,
                    static_cast<float>(logical_.height()) * 0.5f
                },
                1.6f, vstg::Color{0.65f, 0.7f, 0.85f, 0.9f});
            return;
        }
        preview_.draw(renderer, *services.assets, *services.fonts, options_);
        drawDragChrome(renderer);
    }

    QString ScreenPreviewScene::statusLine(int tick) const
    {
        if (!error_.isEmpty()) { return error_; }
        if (!preview_.valid()) { return QStringLiteral("Screen: none selected"); }
        const vstg::data::ScreenSpec *screen = preview_.screen();
        if (screen == nullptr) { return QStringLiteral("Screen: none selected"); }
        const QString kind = screenKindName(screen->kind);
        const qsizetype elements = static_cast<qsizetype>(screen->elements.size());
        QString line = QStringLiteral("Screen %1 [%2] · %3 elements · tick %4 / %5")
                .arg(screenId_, kind)
                .arg(elements)
                .arg(tick)
                .arg(timelineLength());
        if (selectedElement_ >= 0 && selectedElement_ < static_cast<int>(screen->elements.size()))
        {
            const vstg::data::UiElement &element =
                    screen->elements[static_cast<std::size_t>(selectedElement_)];
            const QString name = element.name.empty()
                                     ? QString::fromStdString(element.id)
                                     : QString::fromStdString(element.name);
            line += QStringLiteral(" · selected '%1'").arg(name);
        }
        if (layout_.sidebarVisible)
        {
            const QString layoutText =
                    i18n_ != nullptr
                        ? i18n_->translate("screens.status.layout", "layout %1 (%2x%3)")
                        : QStringLiteral("layout %1 (%2x%3)");
            line += QStringLiteral(" · ") +
                    layoutText.arg(QString::fromStdString(layout_.preset))
                    .arg(logical_.width())
                    .arg(logical_.height());
        }
        line += QStringLiteral(" — ") + pointerHint();
        return line;
    }

    QString ScreenPreviewScene::pointerHint() const
    {
        auto translate = [this](const char *key, const char *fallback)
        {
            return i18n_ != nullptr
                       ? i18n_->translate(QString::fromLatin1(key),
                                          QString::fromUtf8(fallback))
                       : QString::fromUtf8(fallback);
        };
        if (dragging_ &&dragIndex_ >= 0)
        {
            const vstg::data::UiElement *element = elementAt(dragIndex_);
            const QString name =
                    element == nullptr
                        ? QString()
                        : (element->name.empty()
                               ? QString::fromStdString(element->id)
                               : QString::fromStdString(element->name));
            return translate("screens.canvas.dragging", "moving \"%1\" to %2, %3")
                    .arg(name)
                    .arg(element != nullptr ? static_cast<int>(std::lround(element->rect.x)) : 0)
                    .arg(element != nullptr ? static_cast<int>(std::lround(element->rect.y)) : 0);
        }
        if (selectedElement_ >= 0)
        {
            return translate("screens.canvas.hintSelected",
                             "drag to move (Shift = 10 px snap)");
        }
        return translate("screens.canvas.hint", "click an element to select it");
    }

    void ScreenPreviewScene::onPointerPress(const PreviewPointerEvent &event)
    {
        if (!preview_.valid()) { return; }
        if (event.button != Qt::LeftButton) { return; }
        const int picked = preview_.pickElementAt(event.logical);
        selectedElement_ = picked;
        preview_.setSelectedElement(picked);
        if (elementPicked_) { elementPicked_(picked); }
        dragIndex_ = picked;
        dragMoved_ = false;
        dragging_ = picked >= 0;
        pressLogical_ = event.logical;
        if (const vstg::data::UiElement *element = elementAt(picked)) { dragOriginRect_ = element->rect; } else
        {
            dragOriginRect_ = vstg::Rect{};
        }
    }

    void ScreenPreviewScene::onPointerMove(const PreviewPointerEvent &event)
    {
        if (!dragging_ || dragIndex_ < 0) { return; }
        applyLiveDrag(event);
    }

    void ScreenPreviewScene::onPointerRelease(const PreviewPointerEvent &event)
    {
        (void) event;
        if (!dragging_ || dragIndex_ < 0)
        {
            dragging_ = false;
            dragIndex_ = -1;
            return;
        }
        const int index = dragIndex_;
        const vstg::Rect before = dragOriginRect_;
        const bool moved = dragMoved_;
        dragging_ = false;
        dragIndex_ = -1;
        dragMoved_ = false;
        if (moved && elementDragCommitted_) { elementDragCommitted_(index, before); }
    }

    void ScreenPreviewScene::onPointerDoubleClick(const PreviewPointerEvent &event)
    {
        if (!preview_.valid()) { return; }
        const int picked = preview_.pickElementAt(event.logical);
        if (picked < 0) { return; }
        selectedElement_ = picked;
        preview_.setSelectedElement(picked);
        if (elementPicked_) { elementPicked_(picked); }
        if (elementDoubleClicked_) { elementDoubleClicked_(picked); }
    }

    void ScreenPreviewScene::applyLiveDrag(const PreviewPointerEvent &event)
    {
        vstg::data::ScreenSpec *screen = currentScreen();
        if (screen == nullptr || dragIndex_ < 0 ||
            dragIndex_ >= static_cast<int>(screen->elements.size())) { return; }
        vstg::data::UiElement *element = &screen->elements[static_cast<std::size_t>(dragIndex_)];
        const bool coarse = event.modifiers.testFlag(Qt::ShiftModifier);
        const float deltaX = event.logical.x - pressLogical_.x;
        const float deltaY = event.logical.y - pressLogical_.y;
        const float targetX = snapCoordinate(dragOriginRect_.x + deltaX, coarse);
        const float targetY = snapCoordinate(dragOriginRect_.y + deltaY, coarse);
        if (std::fabs(targetX - element->rect.x) < 0.01f &&
            std::fabs(targetY - element->rect.y) < 0.01f) { return; }
        // Live document mutation gives an accurate preview (text/reflow included);
        // the module snapshots it as one undo step when the gesture is released.
        element->rect.x = targetX;
        element->rect.y = targetY;
        dragMoved_ = true;
    }

    void ScreenPreviewScene::drawDragChrome(vstg::gfx::Renderer2D &renderer) const
    {
        if (!dragging_ || dragIndex_ < 0) { return; }
        const vstg::data::UiElement *element = elementAt(dragIndex_);
        if (element == nullptr) { return; }
        const vstg::Rect rect = element->rect;
        renderer.drawRectOutline(rect.expanded(1.0f), 2.0f, vstg::Color{0.4f, 0.9f, 1.0f, 0.95f});
        char info[96];
        std::snprintf(info, sizeof(info), "x %d  y %d", static_cast<int>(std::lround(rect.x)),
                      static_cast<int>(std::lround(rect.y)));
        renderer.drawText(info, vstg::Vec2f{rect.x, std::max(2.0f, rect.y - 18.0f)}, 1.1f,
                          vstg::Color{0.75f, 0.95f, 1.0f, 0.95f});
    }

    void ScreenPreviewScene::rebuildPreview()
    {
        content_ = project_ != nullptr ? &project_->content() : content_;
        preview_.setLayout(layout_);
        if (content_ == nullptr || screenId_.isEmpty())
        {
            preview_.clear();
            error_.clear();
            return;
        }
        std::string error;
        if (!preview_.setScreen(*content_, screenId_.toStdString(), &error))
        {
            error_ = QString::fromStdString(error);
            if (error_.isEmpty()) { error_ = QStringLiteral("Screen '%1' is not available.").arg(screenId_); }
            return;
        }
        error_.clear();
        preview_.setSelectedElement(selectedElement_);
    }

    vstg::data::ScreenSpec *ScreenPreviewScene::currentScreen() const
    {
        if (content_ == nullptr || screenId_.isEmpty()) { return nullptr; }
        return content_->findScreen(screenId_.toStdString());
    }

    const vstg::data::UiElement *ScreenPreviewScene::elementAt(int index) const
    {
        const vstg::data::ScreenSpec *screen = currentScreen();
        if (screen == nullptr || index < 0 || index >= static_cast<int>(screen->elements.size())) { return nullptr; }
        return &screen->elements[static_cast<std::size_t>(index)];
    }
} // namespace vstg::designer

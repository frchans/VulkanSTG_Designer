#include "modules/story/StoryPreviewScene.hpp"

#include <algorithm>
#include <cmath>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"

namespace vstg::designer
{
    StoryPreviewScene::StoryPreviewScene() = default;

    StoryPreviewScene::~StoryPreviewScene() = default;

    void StoryPreviewScene::setSource(Project *project, const QString &storyId,
                                      const QString &sceneId)
    {
        project_ = project;
        storyId_ = storyId;
        sceneId_ = sceneId;
        endingId_.clear();
        endingMode_ = false;
        nodeIndex_ = -1;
        rebuildPreview();
    }

    void StoryPreviewScene::setEnding(Project *project, const QString &storyId,
                                      const QString &endingId)
    {
        project_ = project;
        storyId_ = storyId;
        endingId_ = endingId;
        endingMode_ = true;
        rebuildPreview();
    }

    void StoryPreviewScene::setNodeIndex(int index)
    {
        nodeIndex_ = index;
        if (preview_.valid() && !endingMode_) { preview_.setLineIndex(index); }
    }

    void StoryPreviewScene::setLogicalSize(const QSize &size)
    {
        if (size.isValid() && size.width() > 0 && size.height() > 0) { logical_ = size; }
    }

    void StoryPreviewScene::setContentLocale(const QString &locale)
    {
        if (!locale.isEmpty()) { options_.locale = locale.toStdString(); }
    }

    void StoryPreviewScene::setLanguageManager(LanguageManager *i18n) { i18n_ = i18n; }

    void StoryPreviewScene::setNodePickedCallback(std::function<void(int, int)> callback)
    {
        nodePicked_ = std::move(callback);
    }

    void StoryPreviewScene::setNodeDoubleClickCallback(std::function<void(int)> callback)
    {
        nodeDoubleClicked_ = std::move(callback);
    }

    void StoryPreviewScene::refresh() { rebuildPreview(); }

    bool StoryPreviewScene::valid() const { return preview_.valid(); }

    int StoryPreviewScene::currentNodeIndex() const { return preview_.lineIndex(); }

    QString StoryPreviewScene::previewName() const
    {
        if (endingMode_) { return QStringLiteral("Ending: ") + endingId_; }
        return QStringLiteral("Story: ") + storyId_ + QStringLiteral(" / ") + sceneId_;
    }

    void StoryPreviewScene::onAttached(PreviewServices &services)
    {
        if (!services.locale.isEmpty()) { options_.locale = services.locale.toStdString(); }
        content_ = services.content;
        rebuildPreview();
    }

    void StoryPreviewScene::onDetached() {}

    void StoryPreviewScene::onProjectReloaded() { rebuildPreview(); }

    QSize StoryPreviewScene::logicalSize() const { return logical_; }

    void StoryPreviewScene::seek(int tick)
    {
        tick_ = std::max(0, tick);
        if (preview_.valid()) { preview_.seek(tick_); }
    }

    void StoryPreviewScene::advance(int tick)
    {
        (void) tick;
        if (preview_.valid())
        {
            preview_.advance(1);
            tick_ += 1;
        }
    }

    void StoryPreviewScene::draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                                 double interpolation)
    {
        (void) interpolation;
        if (services.content != nullptr && services.content != content_)
        {
            content_ = services.content;
            rebuildPreview();
        }
        if (!preview_.valid() || services.assets == nullptr || services.fonts == nullptr)
        {
            const QString message = error_.isEmpty() ? QStringLiteral("No story scene selected") : error_;
            const std::string text = message.toStdString();
            const vstg::Vec2f measured = renderer.measureText(text, 1.6f);
            renderer.drawText(text,
                              vstg::Vec2f{
                                  static_cast<float>(logical_.width()) * 0.5f - measured.x * 0.5f,
                                  static_cast<float>(logical_.height()) * 0.5f
                              },
                              1.6f, vstg::Color{0.65f, 0.7f, 0.85f, 0.9f});
            return;
        }
        preview_.draw(renderer, *services.assets, *services.fonts, options_);
    }

    QString StoryPreviewScene::statusLine(int tick) const
    {
        if (!error_.isEmpty()) { return error_; }
        if (!preview_.valid()) { return QStringLiteral("Story: none selected"); }
        QString line = endingMode_
                           ? QStringLiteral("Ending %1").arg(endingId_)
                           : QStringLiteral("Scene %1 · line %2 / %3")
                           .arg(sceneId_)
                           .arg(preview_.lineIndex() + 1)
                           .arg(preview_.lineCount());
        line += QStringLiteral(" · tick %1").arg(tick);
        const int choices = preview_.choiceCount();
        if (choices > 0) { line += QStringLiteral(" · %1 choices").arg(choices); }
        line += QStringLiteral(" — ") + pointerHint();
        return line;
    }

    void StoryPreviewScene::onPointerPress(const PreviewPointerEvent &event)
    {
        if (!preview_.valid() || event.button != Qt::LeftButton) { return; }
        const int node = preview_.pickNodeAt(event.logical);
        if (node < 0) { return; }
        preview_.setLineIndex(node);
        if (nodePicked_) { nodePicked_(node, choiceAt(event.logical)); }
    }

    void StoryPreviewScene::onPointerMove(const PreviewPointerEvent &event) { (void) event; }

    void StoryPreviewScene::onPointerRelease(const PreviewPointerEvent &event) { (void) event; }

    void StoryPreviewScene::onPointerDoubleClick(const PreviewPointerEvent &event)
    {
        if (!preview_.valid() || event.button != Qt::LeftButton) { return; }
        const int node = preview_.pickNodeAt(event.logical);
        if (node < 0) { return; }
        preview_.setLineIndex(node);
        if (nodeDoubleClicked_) { nodeDoubleClicked_(node); }
    }

    QString StoryPreviewScene::pointerHint() const
    {
        auto translate = [this](const char *key, const char *fallback)
        {
            return i18n_ != nullptr
                       ? i18n_->translate(QString::fromLatin1(key),
                                          QString::fromUtf8(fallback))
                       : QString::fromUtf8(fallback);
        };
        if (!preview_.valid()) { return translate("story.canvas.hint", "click a dialogue line to select its node"); }
        const int index = preview_.lineIndex();
        const int count = preview_.lineCount();
        if (index >= 0)
        {
            return translate("story.canvas.hintNode", "node %1 / %2 — double-click to edit text")
                    .arg(index + 1)
                    .arg(count);
        }
        return translate("story.canvas.hint", "click a dialogue line to select its node");
    }

    int StoryPreviewScene::choiceAt(const vstg::Vec2f &logical) const
    {
        const vstg::data::StoryScene *scene = preview_.scene();
        if (scene == nullptr) { return -1; }
        const int nodeIndex = preview_.pickNodeAt(logical);
        if (nodeIndex < 0 || nodeIndex >= static_cast<int>(scene->nodes.size())) { return -1; }
        const vstg::data::StoryNode &node = scene->nodes[static_cast<std::size_t>(nodeIndex)];
        if (node.kind != vstg::data::StoryNodeKind::Choice || node.choices.empty()) { return -1; }
        // Mirrors StoryPreview's dialogue box + choice row geometry (44 px rows,
        // 8 px gaps, 72% of the box up to 620 px wide, stacked above the box).
        const float width = static_cast<float>(logical_.width());
        const float height = static_cast<float>(logical_.height());
        const vstg::Rect box{width * 0.04f, height * 0.6944f, width * 0.92f, height * 0.25f};
        const float rowHeight = 44.0f;
        const float gap = 8.0f;
        const float rowWidth = std::min(box.w * 0.72f, 620.0f);
        const float x = (box.w - rowWidth) * 0.5f + box.x;
        const float totalHeight =
                static_cast<float>(node.choices.size()) * (rowHeight + gap) - gap;
        float y = box.y - totalHeight - 16.0f;
        if (y < 80.0f) { y = 80.0f; }
        for (int index = 0; index < static_cast<int>(node.choices.size()); ++index)
        {
            const vstg::Rect row{x, y, rowWidth, rowHeight};
            if (logical.x >= row.x && logical.x <= row.right() && logical.y >= row.y &&
                logical.y <= row.bottom()) { return index; }
            y += rowHeight + gap;
        }
        return -1;
    }

    void StoryPreviewScene::rebuildPreview()
    {
        content_ = project_ != nullptr ? &project_->content() : content_;
        if (content_ == nullptr || storyId_.isEmpty() ||
            (endingMode_ ? endingId_.isEmpty() : sceneId_.isEmpty()))
        {
            preview_.clear();
            error_.clear();
            return;
        }
        std::string error;
        bool ok = false;
        if (endingMode_)
        {
            ok = preview_.setEnding(*content_, storyId_.toStdString(), endingId_.toStdString(), &error);
        } else { ok = preview_.setStory(*content_, storyId_.toStdString(), sceneId_.toStdString(), &error); }
        if (!ok)
        {
            error_ = QString::fromStdString(error);
            if (error_.isEmpty())
            {
                error_ = endingMode_
                             ? QStringLiteral("Ending '%1' is not available.").arg(endingId_)
                             : QStringLiteral("Scene '%1' is not available.").arg(sceneId_);
            }
            return;
        }
        error_.clear();
        if (!endingMode_ && nodeIndex_ >= 0) { preview_.setLineIndex(nodeIndex_); }
    }
} // namespace vstg::designer

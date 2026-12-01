#include "modules/danmaku/DanmakuPreviewScene.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "framework/i18n/LanguageManager.hpp"
#include "modules/danmaku/DanmakuModule.hpp"
#include "modules/danmaku/DanmakuSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        [[nodiscard]] QString tr(const DanmakuModule &module, const char *key, const char *fallback)
        {
            const LanguageManager *i18n = module.i18n();
            if (i18n != nullptr) { return danmakueditor::tr(*i18n, key, fallback); }
            return QString::fromUtf8(fallback);
        }
    } // namespace

    DanmakuPreviewScene::DanmakuPreviewScene(DanmakuModule *module) : module_(module)
    {
        options_.locale = "en";
        options_.drawHelpers = true;
        options_.drawHud = false;
        options_.drawSafeArea = false;
        options_.fontScale = 1.0f;
    }

    QString DanmakuPreviewScene::previewName() const
    {
        return module_ != nullptr
                   ? tr(*module_, "danmaku.preview.name", "Danmaku preview")
                   : QStringLiteral("Danmaku preview");
    }

    QSize DanmakuPreviewScene::logicalSize() const
    {
        return module_ != nullptr ? module_->previewLogicalSize() : QSize(960, 720);
    }

    int DanmakuPreviewScene::timelineLength() const { return module_ != nullptr ? lengthTicks_ : 3600; }

    void DanmakuPreviewScene::onAttached(PreviewServices &services)
    {
        services_ = services;
        if (module_ != nullptr && module_->i18n() != nullptr)
        {
            options_.locale = module_->i18n()->locale().toStdString();
        }
        rebuild();
    }

    void DanmakuPreviewScene::onDetached()
    {
        valid_ = false;
        dragging_ = false;
        preview_.clear();
    }

    void DanmakuPreviewScene::onProjectReloaded() { rebuild(); }

    void DanmakuPreviewScene::refresh() { rebuild(); }

    void DanmakuPreviewScene::invalidate()
    {
        valid_ = false;
        dragging_ = false;
        lastError_.clear();
        preview_.clear();
    }

    void DanmakuPreviewScene::rebuild()
    {
        const vstg::data::DanmakuPattern *doc = module_ != nullptr ? module_->pattern() : nullptr;
        const vstg::data::ContentDatabase *content =
                module_ != nullptr ? module_->content() : nullptr;
        if (doc == nullptr || content == nullptr)
        {
            invalidate();
            return;
        }
        lengthTicks_ = module_->patternLengthTicks();
        if (module_->i18n() != nullptr) { options_.locale = module_->i18n()->locale().toStdString(); }
        const int previousTick = preview_.tick();
        std::string error;
        bool ok = true;
        // The id-based setter attaches the ContentDatabase (needed to resolve v2
        // shape/motion/laser references while drawing). The document-based setter
        // then applies the current in-memory pattern, which is what makes the
        // preview follow unsaved edits without a save round-trip.
        if (preview_.content() != content) { ok = preview_.setPattern(*content, doc->id, &error); }
        if (ok) { preview_.setPatternDocument(*doc); }
        valid_ = ok && preview_.valid();
        lastError_ = valid_ ? QString() : QString::fromStdString(error);
        if (!valid_ && lastError_.isEmpty())
        {
            lastError_ =
                    tr(*module_, "danmaku.preview.unavailable", "Danmaku preview unavailable.");
        }
        if (valid_)
        {
            const QSize size = logicalSize();
            preview_.setSourcePosition(
                vstg::Vec2f{size.width() * 0.5f, size.height() * 0.2f});
            if (!targetInitialized_)
            {
                target_ = vstg::Vec2f{size.width() * 0.5f, size.height() * 0.82f};
                targetInitialized_ = true;
            }
            applyTarget();
            preview_.setShowGrid(true);
            preview_.setShowTrails(true);
            preview_.seek(previousTick);
        }
        (void) services_;
    }

    void DanmakuPreviewScene::seek(int tick) { if (valid_) { preview_.seek(tick); } }

    void DanmakuPreviewScene::advance(int tick)
    {
        (void) tick;
        if (valid_) { preview_.advance(1); }
    }

    QString DanmakuPreviewScene::statusLine(int tick) const
    {
        QString line;
        if (valid_)
        {
            line = QString::fromStdString(preview_.statusLine());
            if (line.isEmpty())
            {
                line = QStringLiteral("tick %1 · %2 bullets")
                        .arg(tick)
                        .arg(static_cast<qulonglong>(preview_.bulletCount()));
            }
        } else if (module_ != nullptr && !lastError_.isEmpty()) { line = lastError_; } else
        {
            line = module_ != nullptr
                       ? tr(*module_, "danmaku.preview.noPattern", "No danmaku pattern open.")
                       : QStringLiteral("No danmaku pattern open.");
        }
        const QString hint = pointerHint();
        if (!hint.isEmpty()) { line += QStringLiteral(" · ") + hint; }
        return line;
    }

    QString DanmakuPreviewScene::trText(const char *key, const char *fallback) const
    {
        if (module_ != nullptr) { return tr(*module_, key, fallback); }
        return QString::fromUtf8(fallback);
    }

    void DanmakuPreviewScene::applyTarget()
    {
        preview_.setTargetPosition(target_);
        preview_.setTargetEnabled(targetEnabled_);
    }

    void DanmakuPreviewScene::onPointerPress(const PreviewPointerEvent &event)
    {
        if (!valid_ || event.button != Qt::LeftButton) { return; }
        const QSize size = logicalSize();
        const float width = static_cast<float>(std::max(1, size.width()));
        const float height = static_cast<float>(std::max(1, size.height()));
        target_ = vstg::Vec2f{
            danmakueditor::vgstgClamp(event.logical.x, 0.0f, width),
            danmakueditor::vgstgClamp(event.logical.y, 0.0f, height)
        };
        targetEnabled_ = true;
        targetInitialized_ = true;
        dragging_ = true;
        applyTarget();
    }

    void DanmakuPreviewScene::onPointerMove(const PreviewPointerEvent &event)
    {
        if (!dragging_ || !valid_) { return; }
        const QSize size = logicalSize();
        const float width = static_cast<float>(std::max(1, size.width()));
        const float height = static_cast<float>(std::max(1, size.height()));
        target_ = vstg::Vec2f{
            danmakueditor::vgstgClamp(event.logical.x, 0.0f, width),
            danmakueditor::vgstgClamp(event.logical.y, 0.0f, height)
        };
        applyTarget();
    }

    void DanmakuPreviewScene::onPointerRelease(const PreviewPointerEvent &event)
    {
        (void) event;
        // Sandbox only: releasing keeps the aim target where the mouse left it and
        // never writes to the DanmakuPattern document.
        dragging_ = false;
    }

    void DanmakuPreviewScene::onPointerDoubleClick(const PreviewPointerEvent &event)
    {
        (void) event;
        if (!valid_) { return; }
        targetEnabled_ = !targetEnabled_;
        applyTarget();
    }

    QString DanmakuPreviewScene::pointerHint() const
    {
        if (module_ == nullptr || !valid_ || !targetInitialized_) { return QString(); }
        if (!targetEnabled_)
        {
            return trText("danmaku.canvas.targetOff",
                          "Aim target disabled — double-click to enable");
        }
        return trText("danmaku.canvas.target", "Aim target: %1, %2 — double-click to disable")
                .arg(static_cast<int>(std::lround(target_.x)))
                .arg(static_cast<int>(std::lround(target_.y)));
    }

    void DanmakuPreviewScene::draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                                   double interpolation)
    {
        if (!valid_ || services.assets == nullptr || services.fonts == nullptr)
        {
            const float width = static_cast<float>(logicalSize().width());
            const float height = static_cast<float>(logicalSize().height());
            renderer.drawGradient(vstg::Rect{0.0f, 0.0f, width, height},
                                  vstg::Color{0.04f, 0.05f, 0.09f, 1.0f},
                                  vstg::Color{0.10f, 0.07f, 0.18f, 1.0f});
            const std::string heading = "No danmaku preview";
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

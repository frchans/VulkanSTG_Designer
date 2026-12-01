#include "modules/bullet/BulletPreviewScene.hpp"

#include <QStringList>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "framework/i18n/LanguageManager.hpp"
#include "vstg/preview/Previews.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        using vstg::Color;
        using vstg::Rect;
        using vstg::Vec2f;
        using vstg::data::BulletShape;
        using vstg::data::ShapeKind;
        using vstg::gfx::AssetManager;
        using vstg::gfx::Renderer2D;
        using vstg::preview::PreviewOptions;

        constexpr float kPlayfieldWidth = 960.0f;
        constexpr float kPlayfieldHeight = 720.0f;

        Color withAlpha(Color color, float alpha)
        {
            color.a *= std::clamp(alpha, 0.0f, 1.0f);
            return color;
        }

        // Draws one authored bullet shape. Falls back to a plain circle whenever a
        // texture is missing so the preview never silently draws nothing.
        void drawBulletShape(Renderer2D &renderer, AssetManager *assets, const BulletShape *shape,
                             Vec2f center, float rotationRadians)
        {
            if (shape == nullptr)
            {
                renderer.drawCircle(center, 6.0f, Color{1.0f, 0.62f, 0.3f, 0.95f});
                return;
            }
            const float radius = std::max(0.5f, shape->radius);
            const Color color = shape->color;
            switch (shape->kind)
            {
                case ShapeKind::Texture:
                {
                    if (assets != nullptr)
                    {
                        vstg::gfx::TextureHandle handle = vstg::gfx::kInvalidTexture;
                        if (!shape->texture.empty()) { handle = assets->load(shape->texture); } else
                        {
                            handle = assets->builtinCircle();
                        }
                        if (handle != vstg::gfx::kInvalidTexture)
                        {
                            renderer.drawSprite(handle, center, Vec2f{radius * 2.0f, radius * 2.0f}, color,
                                                rotationRadians);
                            return;
                        }
                    }
                    renderer.drawCircle(center, radius, color);
                    break;
                }
                case ShapeKind::Circle:
                    renderer.drawCircle(center, radius, color);
                    break;
                case ShapeKind::Ellipse:
                    if (assets != nullptr)
                    {
                        renderer.drawSprite(assets->builtinCircle(), center,
                                            Vec2f{radius * 2.0f, radius * 1.3f}, color, rotationRadians);
                    } else { renderer.drawCircle(center, radius, color); }
                    break;
                case ShapeKind::Ring:
                    renderer.drawRing(center, radius, std::max(1.0f, radius * 0.35f), color);
                    break;
                case ShapeKind::Capsule:
                    renderer.drawRect(
                        Rect{center.x - radius, center.y - radius * 0.55f, radius * 2.0f, radius * 1.1f},
                        color);
                    renderer.drawCircle(Vec2f{center.x - radius * 0.55f, center.y}, radius * 0.55f, color);
                    renderer.drawCircle(Vec2f{center.x + radius * 0.55f, center.y}, radius * 0.55f, color);
                    break;
                case ShapeKind::Polygon:
                case ShapeKind::Star:
                {
                    std::vector<Vec2f> hull;
                    if (!shape->points.empty()) { hull = shape->points; } else
                    {
                        const int sides = std::clamp(shape->sides, 3, 64);
                        const bool star = shape->kind == ShapeKind::Star;
                        const float inner = shape->innerRadius > 0.0f ? shape->innerRadius : 0.45f;
                        const int count = star ? sides * 2 : sides;
                        for (int index = 0; index < count; ++index)
                        {
                            const float angle =
                                    -vstg::kPi * 0.5f +
                                    vstg::kTau * static_cast<float>(index) / static_cast<float>(count);
                            const float scale =
                                    (!star || index % 2 == 0) ? 1.0f : std::clamp(inner, 0.05f, 1.0f);
                            hull.push_back(Vec2f{std::cos(angle) * scale, std::sin(angle) * scale});
                        }
                    }
                    const float cosine = std::cos(rotationRadians);
                    const float sine = std::sin(rotationRadians);
                    const float thickness = std::max(1.0f, shape->outline);
                    const auto toWorld = [&](const Vec2f &point)
                    {
                        const float localX = point.x * radius;
                        const float localY = point.y * radius;
                        return Vec2f{
                            center.x + localX * cosine - localY * sine,
                            center.y + localX * sine + localY * cosine
                        };
                    };
                    for (size_t index = 0; index < hull.size(); ++index)
                    {
                        renderer.drawLine(toWorld(hull[index]), toWorld(hull[(index + 1) % hull.size()]),
                                          thickness, color);
                    }
                    renderer.drawCircle(center, std::max(1.0f, radius * 0.22f), withAlpha(color, 0.7f));
                    break;
                }
            }
        }

        QString wrapText(const QString &text, int maximumCharacters)
        {
            QStringList lines;
            QString current;
            for (const QString &word: text.split(QLatin1Char(' '), Qt::SkipEmptyParts))
            {
                if (current.isEmpty()) { current = word; } else if (
                    current.size() + 1 + word.size() <= maximumCharacters) { current += QLatin1Char(' ') + word; } else
                {
                    lines << current;
                    current = word;
                }
            }
            if (!current.isEmpty()) lines << current;
            return lines.join(QLatin1Char('\n'));
        }
    } // namespace

    BulletPreviewScene::BulletPreviewScene()
        : preview_(std::make_unique<vstg::preview::BulletPreview>()) {}

    BulletPreviewScene::~BulletPreviewScene() = default;

    QString BulletPreviewScene::tr(const QString &key, const QString &fallback) const
    {
        return i18n_ != nullptr ? i18n_->translate(key, fallback) : fallback;
    }

    void BulletPreviewScene::clearDocument()
    {
        mode_ = Mode::Empty;
        documentId_.clear();
        loadError_.clear();
        if (preview_) preview_->clear();
        advanced_.clear();
        tick_ = 0;
    }

    void BulletPreviewScene::showShape(const QString &id)
    {
        mode_ = Mode::Shape;
        documentId_ = id;
        loadDocumentIntoPreview();
    }

    void BulletPreviewScene::showMotion(const QString &id)
    {
        mode_ = Mode::Motion;
        documentId_ = id;
        loadDocumentIntoPreview();
    }

    void BulletPreviewScene::showLaser(const QString &id)
    {
        mode_ = Mode::Laser;
        documentId_ = id;
        loadDocumentIntoPreview();
    }

    void BulletPreviewScene::showSpellCard(const QString &id)
    {
        mode_ = Mode::SpellCard;
        documentId_ = id;
        loadDocumentIntoPreview();
    }

    void BulletPreviewScene::showAdvanced(const QString &id)
    {
        mode_ = Mode::Advanced;
        documentId_ = id;
        loadDocumentIntoPreview();
    }

    void BulletPreviewScene::reload() { loadDocumentIntoPreview(); }

    void BulletPreviewScene::loadDocumentIntoPreview()
    {
        loadError_.clear();
        if (preview_ == nullptr) return;
        if (services_.content == nullptr)
        {
            preview_->clear();
            advanced_.clear();
            return;
        }
        const std::string id = documentId_.toStdString();
        const vstg::data::ContentDatabase &content = *services_.content;
        std::string error;
        bool loaded = false;
        switch (mode_)
        {
            case Mode::Empty:
                preview_->clear();
                advanced_.clear();
                return;
            case Mode::Shape:
                advanced_.clear();
                loaded = preview_->setShape(content, id, &error);
                break;
            case Mode::Motion:
                advanced_.clear();
                loaded = preview_->setMotion(content, id, &error);
                break;
            case Mode::Laser:
                advanced_.clear();
                loaded = preview_->setLaser(content, id, &error);
                break;
            case Mode::SpellCard:
                advanced_.clear();
                loaded = preview_->setSpellCard(content, id, &error);
                break;
            case Mode::Advanced:
            {
                preview_->clear();
                const vstg::data::AdvancedBulletSpec *spec = content.findAdvanced(id);
                if (spec == nullptr)
                {
                    loadError_ = tr("bullet.preview.missingAdvanced",
                                    "Advanced bullet document is missing.");
                    advanced_.clear();
                    return;
                }
                AdvancedBulletSim::ShapeRefs shapes;
                if (!spec->shapeId.empty()) shapes.primary = content.findShape(spec->shapeId);
                if (!spec->splitShapeId.empty()) shapes.split = content.findShape(spec->splitShapeId);
                advanced_.setSpec(spec, shapes);
                loaded = true;
                break;
            }
        }
        if (!loaded)
        {
            loadError_ = QString::fromStdString(error);
            if (loadError_.isEmpty())
            {
                loadError_ = tr("bullet.preview.unavailable", "This document cannot be previewed.");
            }
            if (mode_ != Mode::Advanced) preview_->clear();
            return;
        }
        applyOptions();
        // Preserve the scrub position across edits.
        if (mode_ == Mode::Advanced) { advanced_.seek(tick_); } else { preview_->seek(tick_); }
    }

    void BulletPreviewScene::applyOptions()
    {
        if (preview_ != nullptr)
        {
            preview_->setSourcePosition(source_);
            preview_->setTargetPosition(target_);
            preview_->setTargetEnabled(targetEnabled_);
            preview_->setShowGrid(showGrid_);
            preview_->setShowTrails(showTrails_);
        }
        advanced_.setSourcePosition(source_);
        advanced_.setTargetPosition(target_);
        advanced_.setTargetEnabled(targetEnabled_);
        advanced_.setMovingTarget(movingTarget_);
    }

    void BulletPreviewScene::setSourcePosition(vstg::Vec2f position)
    {
        source_ = position;
        applyOptions();
    }

    void BulletPreviewScene::setTargetPosition(vstg::Vec2f position)
    {
        target_ = position;
        applyOptions();
    }

    void BulletPreviewScene::setTargetEnabled(bool enabled)
    {
        targetEnabled_ = enabled;
        applyOptions();
    }

    void BulletPreviewScene::setShowGrid(bool show)
    {
        showGrid_ = show;
        applyOptions();
    }

    void BulletPreviewScene::setShowTrails(bool show)
    {
        showTrails_ = show;
        applyOptions();
    }

    void BulletPreviewScene::setMovingTarget(bool moving)
    {
        movingTarget_ = moving;
        applyOptions();
    }

    QString BulletPreviewScene::previewName() const { return tr("bullet.preview.name", "Bullet preview"); }

    void BulletPreviewScene::onAttached(PreviewServices &services)
    {
        services_ = services;
        loadDocumentIntoPreview();
    }

    void BulletPreviewScene::onDetached() {}

    void BulletPreviewScene::onProjectReloaded() { loadDocumentIntoPreview(); }

    QSize BulletPreviewScene::logicalSize() const { return QSize(960, 720); }

    bool BulletPreviewScene::usesTimeline() const { return true; }

    int BulletPreviewScene::timelineLength() const
    {
        switch (mode_)
        {
            case Mode::Laser:
            {
                if (services_.content != nullptr)
                {
                    if (const auto *laser = services_.content->findLaser(documentId_.toStdString()))
                    {
                        return std::max(60, laser->warmupTicks + laser->activeTicks + laser->cooldownTicks);
                    }
                }
                return 600;
            }
            case Mode::SpellCard:
            {
                if (services_.content != nullptr)
                {
                    if (const auto *spell = services_.content->findSpellCard(documentId_.toStdString()))
                    {
                        return std::max(60, spell->durationTicks);
                    }
                }
                return 1800;
            }
            case Mode::Advanced:
            {
                if (services_.content != nullptr)
                {
                    if (const auto *advanced = services_.content->findAdvanced(documentId_.toStdString()))
                    {
                        return std::max({60, advanced->lifetime, advanced->splitAtTick + 120});
                    }
                }
                return 600;
            }
            case Mode::Motion: return 600;
            case Mode::Shape: return 240;
            case Mode::Empty: break;
        }
        return 600;
    }

    void BulletPreviewScene::seek(int tick)
    {
        tick_ = std::max(0, tick);
        if (mode_ == Mode::Advanced) { advanced_.seek(tick_); } else if (preview_ != nullptr) { preview_->seek(tick_); }
    }

    void BulletPreviewScene::advance(int tick)
    {
        tick_ = std::max(tick_ + 1, tick);
        if (mode_ == Mode::Advanced) { advanced_.advance(1); } else if (preview_ != nullptr) { preview_->advance(1); }
    }

    void BulletPreviewScene::draw(Renderer2D &renderer, const PreviewServices &services,
                                  double interpolation)
    {
        Q_UNUSED(interpolation);
        services_ = services;

        if (mode_ == Mode::Advanced)
        {
            drawAdvanced(renderer, services);
            return;
        }
        if (mode_ == Mode::Empty)
        {
            drawMessage(renderer, tr("bullet.preview.selectDocument",
                                     "Select a bullet document to preview it here."));
            return;
        }
        if (!loadError_.isEmpty() || preview_ == nullptr || !preview_->valid() ||
            services.assets == nullptr || services.fonts == nullptr)
        {
            drawMessage(renderer,
                        loadError_.isEmpty()
                            ? tr("bullet.preview.unavailable", "This document cannot be previewed.")
                            : loadError_);
            return;
        }
        PreviewOptions options;
        options.locale = services.locale.isEmpty() ? std::string("en") : services.locale.toStdString();
        options.drawHelpers = true;
        options.drawHud = false;
        options.drawSafeArea = false;
        options.fontScale = 1.0f;
        preview_->draw(renderer, *services.assets, *services.fonts, options);
    }

    void BulletPreviewScene::drawMessage(Renderer2D &renderer, const QString &message) const
    {
        renderer.drawRect(Rect{0.0f, 0.0f, kPlayfieldWidth, kPlayfieldHeight},
                          Color{0.03f, 0.03f, 0.06f, 1.0f});
        const QString wrapped = wrapText(message, 52);
        float y = kPlayfieldHeight * 0.45f;
        for (const QString &line: wrapped.split(QLatin1Char('\n')))
        {
            renderer.drawText(line.toStdString(), Vec2f{48.0f, y}, 2.0f,
                              Color{0.85f, 0.6f, 0.6f, 1.0f});
            y += Renderer2D::textLineHeight(2.0f) + 4.0f;
        }
    }

    void BulletPreviewScene::drawAdvanced(Renderer2D &renderer, const PreviewServices &services)
    {
        renderer.drawGradient(Rect{0.0f, 0.0f, kPlayfieldWidth, kPlayfieldHeight},
                              Color{0.02f, 0.02f, 0.05f, 1.0f}, Color{0.06f, 0.03f, 0.11f, 1.0f});

        if (showGrid_)
        {
            const Color gridColor{1.0f, 1.0f, 1.0f, 0.07f};
            for (float x = 0.0f; x <= kPlayfieldWidth; x += 60.0f)
            {
                renderer.drawLine(Vec2f{x, 0.0f}, Vec2f{x, kPlayfieldHeight}, 1.0f, gridColor);
            }
            for (float y = 0.0f; y <= kPlayfieldHeight; y += 60.0f)
            {
                renderer.drawLine(Vec2f{0.0f, y}, Vec2f{kPlayfieldWidth, y}, 1.0f, gridColor);
            }
        }
        renderer.drawRectOutline(Rect{0.0f, 0.0f, kPlayfieldWidth, kPlayfieldHeight}, 2.0f,
                                 Color{1.0f, 1.0f, 1.0f, 0.14f});

        // Source marker.
        renderer.drawRing(source_, 16.0f, 2.0f, Color{0.35f, 0.9f, 1.0f, 0.9f});
        renderer.drawCircle(source_, 4.0f, Color{0.35f, 0.9f, 1.0f, 1.0f});
        renderer.drawText("SOURCE", Vec2f{source_.x + 20.0f, source_.y - 6.0f}, 1.5f,
                          Color{0.45f, 0.85f, 1.0f, 0.85f});

        // Target marker (moves when the sandbox "moving target" option is on).
        const vstg::Vec2f target = advanced_.targetAt(tick_);
        if (targetEnabled_)
        {
            renderer.drawRing(target, 14.0f, 2.0f, Color{1.0f, 0.4f, 0.5f, 0.95f});
            renderer.drawCircle(target, 5.0f, Color{1.0f, 0.45f, 0.55f, 1.0f});
            renderer.drawLine(Vec2f{target.x - 22.0f, target.y}, Vec2f{target.x + 22.0f, target.y},
                              1.0f, Color{1.0f, 0.4f, 0.5f, 0.55f});
            renderer.drawLine(Vec2f{target.x, target.y - 22.0f}, Vec2f{target.x, target.y + 22.0f},
                              1.0f, Color{1.0f, 0.4f, 0.5f, 0.55f});
            renderer.drawText("TARGET", Vec2f{target.x + 20.0f, target.y - 6.0f}, 1.5f,
                              Color{1.0f, 0.6f, 0.65f, 0.85f});
        }

        AssetManager *assets = services.assets;
        const std::vector<AdvancedSimBullet> &bullets = advanced_.bullets();
        if (showTrails_)
        {
            for (const AdvancedSimBullet &bullet: bullets)
            {
                const BulletShape *shape = advanced_.shapeFor(bullet);
                const Color trailColor = shape != nullptr
                                             ? withAlpha(shape->color, 0.35f)
                                             : Color{1.0f, 0.6f, 0.3f, 0.3f};
                renderer.drawLine(bullet.previous, bullet.position, 1.5f, trailColor);
            }
        }
        for (const AdvancedSimBullet &bullet: bullets)
        {
            const BulletShape *shape = advanced_.shapeFor(bullet);
            drawBulletShape(renderer, assets, shape, bullet.position,
                            bullet.angleDegrees * vstg::kPi / 180.0f);
        }

        // Legend: primary vs split shape.
        const vstg::data::ContentDatabase *content = services.content;
        const vstg::data::AdvancedBulletSpec *spec =
                content != nullptr ? content->findAdvanced(documentId_.toStdString()) : nullptr;
        if (spec != nullptr && content != nullptr)
        {
            const BulletShape *primary =
                    spec->shapeId.empty() ? nullptr : content->findShape(spec->shapeId);
            const BulletShape *split =
                    spec->splitShapeId.empty() ? nullptr : content->findShape(spec->splitShapeId);
            if (primary != nullptr)
            {
                drawBulletShape(renderer, assets, primary, Vec2f{56.0f, kPlayfieldHeight - 44.0f},
                                0.0f);
            }
            if (split != nullptr)
            {
                drawBulletShape(renderer, assets, split, Vec2f{128.0f, kPlayfieldHeight - 44.0f},
                                0.0f);
            }
            const QString aimName =
                    QString::fromStdString(std::string(vstg::data::toString(spec->aim)));
            const QString summary =
                    tr("bullet.preview.advancedSummary",
                       "advanced '%1' · aim %2 · count %3 · bullets %4 · split at %5 (%6)")
                    .arg(documentId_, aimName)
                    .arg(spec->count)
                    .arg(static_cast<int>(bullets.size()))
                    .arg(spec->splitAtTick)
                    .arg(spec->splitCount);
            renderer.drawText(summary.toStdString(), Vec2f{20.0f, 16.0f}, 1.6f,
                              Color{0.85f, 0.88f, 0.95f, 0.9f});
        }
        if (!loadError_.isEmpty())
        {
            renderer.drawText(loadError_.toStdString(), Vec2f{20.0f, kPlayfieldHeight - 96.0f}, 1.8f,
                              Color{0.95f, 0.5f, 0.5f, 1.0f});
        }
    }

    QString BulletPreviewScene::modeLabel() const
    {
        switch (mode_)
        {
            case Mode::Shape: return tr("bullet.preview.modeShape", "Shape");
            case Mode::Motion: return tr("bullet.preview.modeMotion", "Motion");
            case Mode::Laser: return tr("bullet.preview.modeLaser", "Laser");
            case Mode::SpellCard: return tr("bullet.preview.modeSpell", "Spell card");
            case Mode::Advanced: return tr("bullet.preview.modeAdvanced", "Advanced bullet");
            case Mode::Empty: break;
        }
        return tr("bullet.preview.modeEmpty", "No document");
    }

    int BulletPreviewScene::bulletCount() const
    {
        if (mode_ == Mode::Advanced) { return static_cast<int>(advanced_.bullets().size()); }
        if (preview_ != nullptr) return static_cast<int>(preview_->bulletCount());
        return 0;
    }

    QString BulletPreviewScene::statusLine(int tick) const
    {
        Q_UNUSED(tick);
        const QString mode = modeLabel();
        if (mode_ == Mode::Empty) return mode;
        if (mode_ == Mode::Advanced)
        {
            return tr("bullet.preview.statusAdvanced", "%1 · tick %2 · bullets %3")
                    .arg(mode)
                    .arg(tick_)
                    .arg(static_cast<int>(advanced_.bullets().size()));
        }
        if (preview_ != nullptr && preview_->valid())
        {
            const QString detail = QString::fromStdString(preview_->statusLine());
            return detail.isEmpty() ? mode : QStringLiteral("%1 · %2").arg(mode, detail);
        }
        return tr("bullet.preview.statusUnavailable", "%1 · unavailable").arg(mode);
    }
} // namespace vstg::designer::bullet

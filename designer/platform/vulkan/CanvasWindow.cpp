#include "platform/vulkan/CanvasWindow.hpp"

#include <QCursor>
#include <QExposeEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QVulkanInstance>
#include <QWheelEvent>
#include <QWidget>
#include <QShowEvent>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "framework/canvas/CanvasManager.hpp"
#include "vstg/core/Log.hpp"
#include "vstg/gfx/Font.hpp"

namespace vstg::designer
{
    namespace
    {
        constexpr double kTickSeconds = 1.0 / 60.0;
        constexpr int kMaxCatchUpTicks = 8;

        QString decodeError(const std::string &error) { return QString::fromStdString(error); }
    } // namespace

    // (pointer forwarding implemented below, after construction)

    CanvasWindow::CanvasWindow(QVulkanInstance *instance, QWidget *parent)
        : QWindow(parent ? parent->windowHandle() : nullptr), instance_(instance)
    {
        setSurfaceType(QSurface::VulkanSurface);
        if (instance_ != nullptr) { setVulkanInstance(instance_); }
        setTitle(QStringLiteral("VulkanSTG Canvas"));
        clock_.start();
        frameTimer_.setParent(this);
        frameTimer_.setInterval(16);
        frameTimer_.setTimerType(Qt::PreciseTimer);
        QObject::connect(&frameTimer_, &QTimer::timeout, this, [this]() { renderFrame(); });
    }

    CanvasWindow::~CanvasWindow()
    {
        shuttingDown_ = true;
        frameTimer_.stop();
        scene_ = nullptr;
        if (renderer_.externalInitialized()) { renderer_.shutdownExternal(); }
        fonts_.reset();
        assets_.reset();
    }

    void CanvasWindow::shutdownRendering()
    {
        if (shuttingDown_) { return; }
        shuttingDown_ = true;
        frameTimer_.stop();
        // The scene itself belongs to the editor modules; CanvasManager detaches it
        // before the modules are destroyed. Dropping the raw pointer here keeps this
        // window safe if it is repainted/closed while the shell is torn down.
        scene_ = nullptr;
    }

    QSize CanvasWindow::surfacePixelSize() const
    {
        const qreal dpr = devicePixelRatio();
        return QSize(std::max(1, static_cast<int>(std::lround(width() * dpr))),
                     std::max(1, static_cast<int>(std::lround(height() * dpr))));
    }

    bool CanvasWindow::ensureRenderer()
    {
        if (shuttingDown_) { return false; }
        if (rendererReady_) { return true; }
        if (instance_ == nullptr || instance_->vkInstance() == VK_NULL_HANDLE)
        {
            lastError_ = tr("The Vulkan instance is not available.");
            return false;
        }
        if (!isExposed() || width() <= 0 || height() <= 0)
        {
            return false; // wait for a drawable surface
        }
        const QSize pixels = surfacePixelSize();
        if (pixels.width() <= 0 || pixels.height() <= 0) { return false; }
        const VkSurfaceKHR surface = QVulkanInstance::surfaceForWindow(this);
        if (surface == VK_NULL_HANDLE)
        {
            lastError_ = tr("Could not create a Vulkan surface for the canvas window.");
            initAttempted_ = true;
            emit initialized(false, lastError_);
            return false;
        }

        vstg::gfx::ExternalVulkanContext context;
        context.instance = reinterpret_cast<void *>(instance_->vkInstance());
        context.surface = reinterpret_cast<void *>(surface);
        context.getInstanceProcAddr = reinterpret_cast<void *>(&vkGetInstanceProcAddr);
        context.getDeviceProcAddr = reinterpret_cast<void *>(&vkGetDeviceProcAddr);

        vstg::gfx::SurfaceState state;
        state.pixelWidth = pixels.width();
        state.pixelHeight = pixels.height();
        state.dpiScale = static_cast<float>(devicePixelRatio());
        state.visible = true;

        const int logicalWidth = manager_ != nullptr ? manager_->displaySettings().logicalWidth : 960;
        const int logicalHeight = manager_ != nullptr ? manager_->displaySettings().logicalHeight : 720;
        const bool vsync = manager_ != nullptr ? manager_->displaySettings().vsync : true;

        std::string error;
        if (!renderer_.initializeExternal(context, state, logicalWidth, logicalHeight, vsync, &error))
        {
            lastError_ = tr("Vulkan renderer initialization failed: %1").arg(decodeError(error));
            initAttempted_ = true;
            emit initialized(false, lastError_);
            emit statusChanged(lastError_);
            return false;
        }
        renderer_.setLogicalSize(logicalWidth, logicalHeight);
        if (manager_ != nullptr) { renderer_.setContentScaling(manager_->displaySettings().scaling); }
        renderer_.setContentScaling(renderer_.contentScaling());

        assets_ = std::make_unique<vstg::gfx::AssetManager>();
        std::string assetError;
        if (!assets_->initialize(renderer_, contentRoot_.toStdString(), &assetError) &&
            !assetError.empty()) { VSTG_LOG_WARN("canvas: asset manager init: %s", assetError.c_str()); }
        fonts_ = std::make_unique<vstg::gfx::FontLibrary>(renderer_);

        rendererReady_ = true;
        emit initialized(true, QString());
        if (manager_ != nullptr) { manager_->notifyRendererReady(); }
        emit statusChanged(tr("Vulkan canvas ready (%1x%2 px, %3)")
            .arg(pixels.width())
            .arg(pixels.height())
            .arg(devicePixelRatio(), 0, 'f', 2));
        return true;
    }

    void CanvasWindow::updateSurfaceState()
    {
        if (!rendererReady_) { return; }
        const QSize pixels = surfacePixelSize();
        vstg::gfx::SurfaceState state;
        state.pixelWidth = pixels.width();
        state.pixelHeight = pixels.height();
        state.dpiScale = static_cast<float>(devicePixelRatio());
        state.visible = isExposed();
        if (!state.visible)
        {
            renderer_.notifySurfaceHidden();
            return;
        }
        renderer_.notifySurfaceResize(state);
    }

    void CanvasWindow::renderFrame()
    {
        // Never render while (or after) the shell shuts down: the preview scene and
        // the project content are destroyed before this window, and a frame drawn
        // from a QWindow event handler during teardown used to crash on exit.
        if (shuttingDown_) { return; }
        if (!rendererReady_) { if (!ensureRenderer()) { return; } }
        updateSurfaceState();

        const qint64 elapsedNs = clock_.nsecsElapsed();
        clock_.restart();
        double delta = static_cast<double>(elapsedNs) / 1e9;
        delta = std::clamp(delta, 0.0, 0.1);

        if (!paused_ && previewTick() >= 0)
        {
            accumulator_ += delta * speed_;
            int steps = 0;
            while (accumulator_ >= kTickSeconds && steps < kMaxCatchUpTicks)
            {
                accumulator_ -= kTickSeconds;
                ++tick_;
                if (scene_ != nullptr) { scene_->advance(tick_); }
                ++steps;
            }
            if (steps == kMaxCatchUpTicks)
            {
                accumulator_ = 0.0; // drop the backlog after a stall
            }
        }

        const vstg::Color clear{0.043f, 0.047f, 0.070f, 1.0f};
        renderer_.beginFrame(clear);
        if (scene_ != nullptr)
        {
            // Present the scene's authored coordinates inside the simulated frame:
            // identity while the frame follows the scene size, a fit otherwise (e.g.
            // a 1280x720 layout shown at the user's 1920x1080 resolution).
            applyContentTransform();
            scene_->draw(renderer_, previewServices_, accumulator_ * 60.0);
            renderer_.resetContentTransform();
        }
        // Overlays are editor chrome: always drawn in frame coordinates.
        drawOverlays(renderer_);
        // Leave the scene transform installed between frames so pointer mapping
        // (mapWindowToLogical) keeps reporting scene coordinates.
        applyContentTransform();
        renderer_.endFrame();

        // Per-frame playhead clock: the fractional part keeps the timeline marker
        // moving continuously between tick boundaries.
        emit playbackTick(tick_, paused_ ? 0.0 : std::clamp(accumulator_ / kTickSeconds, 0.0, 1.0));

        fpsAccumulator_ += delta;
        ++fpsFrames_;
        if (fpsAccumulator_ >= 0.5)
        {
            fps_ = static_cast<double>(fpsFrames_) / fpsAccumulator_;
            fpsAccumulator_ = 0.0;
            fpsFrames_ = 0;
            emit frameStats(fps_, tick_, renderer_.drawCalls());
            if (scene_ != nullptr)
            {
                const QString line = scene_->statusLine(tick_);
                if (!line.isEmpty()) { emit statusChanged(line); }
            }
        }
    }

    void CanvasWindow::drawOverlays(vstg::gfx::Renderer2D &renderer)
    {
        if (manager_ == nullptr) { return; }
        const CanvasDisplaySettings &settings = manager_->displaySettings();
        const float w = static_cast<float>(renderer.logicalWidth());
        const float h = static_cast<float>(renderer.logicalHeight());

        if (settings.showGrid)
        {
            const vstg::Color grid{0.55f, 0.75f, 1.0f, 0.13f};
            for (float x = 60.0f; x < w; x += 60.0f)
            {
                renderer.drawLine(vstg::Vec2f{x, 0.0f}, vstg::Vec2f{x, h}, 1.0f, grid);
            }
            for (float y = 60.0f; y < h; y += 60.0f)
            {
                renderer.drawLine(vstg::Vec2f{0.0f, y}, vstg::Vec2f{w, y}, 1.0f, grid);
            }
            renderer.drawLine(vstg::Vec2f{w * 0.5f, 0.0f}, vstg::Vec2f{w * 0.5f, h}, 1.0f,
                              vstg::Color{1.0f, 0.6f, 0.8f, 0.25f});
            renderer.drawLine(vstg::Vec2f{0.0f, h * 0.5f}, vstg::Vec2f{w, h * 0.5f}, 1.0f,
                              vstg::Color{1.0f, 0.6f, 0.8f, 0.25f});
        }
        if (settings.showSafeArea)
        {
            const float mx = w * 0.05f;
            const float my = h * 0.05f;
            renderer.drawRectOutline(vstg::Rect{mx, my, w - 2.0f * mx, h - 2.0f * my}, 1.0f,
                                     vstg::Color{1.0f, 0.85f, 0.4f, 0.55f});
        }
        if (settings.showBorder)
        {
            renderer.drawRectOutline(vstg::Rect{0.5f, 0.5f, w - 1.0f, h - 1.0f}, 1.0f,
                                     vstg::Color{0.5f, 0.7f, 1.0f, 0.35f});
        }
        if (settings.showFps)
        {
            char info[192];
            const char *scaling = "letterbox";
            switch (renderer.contentScaling())
            {
                case vstg::gfx::ContentScaling::Stretch: scaling = "stretch";
                    break;
                case vstg::gfx::ContentScaling::IntegerScale: scaling = "integer";
                    break;
                case vstg::gfx::ContentScaling::Letterbox: default: scaling = "letterbox";
                    break;
            }
            std::snprintf(info, sizeof(info), "%s  %dx%d  %s  tick %d  %.0f fps",
                          paused_ ? "PAUSED" : "PLAYING", static_cast<int>(w), static_cast<int>(h),
                          scaling, tick_, fps_);
            // Bottom-right so it does not collide with the scene's own status line
            // (previews draw their status at the bottom-left).
            const float textWidth = renderer.measureText(info, 1.2f).x;
            renderer.drawRect(vstg::Rect{w - textWidth - 16.0f, h - 20.0f, textWidth + 10.0f, 16.0f},
                              vstg::Color{0.0f, 0.0f, 0.0f, 0.45f});
            renderer.drawText(info, vstg::Vec2f{w - textWidth - 11.0f, h - 18.0f}, 1.2f,
                              vstg::Color{0.75f, 0.85f, 1.0f, 0.9f});
        }
        if (paused_)
        {
            renderer.drawText("PAUSED", vstg::Vec2f{w * 0.5f - 30.0f, 14.0f}, 2.0f,
                              vstg::Color{1.0f, 0.8f, 0.35f, 0.9f});
        }
    }

    void CanvasWindow::exposeEvent(QExposeEvent *event)
    {
        QWindow::exposeEvent(event);
        if (shuttingDown_) { return; }
        if (isExposed())
        {
            exposeSeen_ = true;
            ensureRenderer();
            if (rendererReady_) { frameTimer_.start(); }
        } else
        {
            frameTimer_.stop();
            if (rendererReady_) { renderer_.notifySurfaceHidden(); }
        }
    }

    void CanvasWindow::resizeEvent(QResizeEvent *event)
    {
        QWindow::resizeEvent(event);
        if (shuttingDown_) { return; }
        if (rendererReady_)
        {
            updateSurfaceState();
            renderFrame();
        } else { ensureRenderer(); }
    }

    void CanvasWindow::showEvent(QShowEvent *event)
    {
        QWindow::showEvent(event);
        if (shuttingDown_) { return; }
        ensureRenderer();
    }

    void CanvasWindow::setPaused(bool paused)
    {
        if (paused_ == paused) { return; }
        paused_ = paused;
        clock_.restart();
        accumulator_ = 0.0;
        requestFrame();
    }

    void CanvasWindow::stepOnce()
    {
        ++tick_;
        if (scene_ != nullptr) { scene_->advance(tick_); }
        requestFrame();
    }

    void CanvasWindow::restartPreview()
    {
        tick_ = 0;
        accumulator_ = 0.0;
        if (scene_ != nullptr) { scene_->seek(0); }
        requestFrame();
    }

    void CanvasWindow::setSpeed(double multiplier) { speed_ = std::clamp(multiplier, 0.1, 8.0); }

    void CanvasWindow::seekToTick(int tick)
    {
        tick_ = std::max(0, tick);
        accumulator_ = 0.0;
        if (scene_ != nullptr) { scene_->seek(tick_); }
        // The frame timer renders within 16 ms, so the seek never has to present a
        // frame synchronously from inside a mouse/keyboard handler (which would wait
        // on the swapchain and make scrubbing stutter).
        if (frameTimer_.isActive()) { return; }
        requestFrame();
    }

    bool CanvasWindow::captureScreenshot(const QString &path)
    {
        if (!rendererReady_ || shuttingDown_ || path.isEmpty()) { return false; }
        renderer_.requestScreenshot(path.toStdString());
        requestFrame();
        return true;
    }

    void CanvasWindow::setContentRoot(const QString &contentRoot)
    {
        contentRoot_ = contentRoot;
        if (assets_ != nullptr)
        {
            std::string error;
            assets_->setContentRoot(contentRoot_.toStdString(), &error);
            assets_->clearCache();
        }
    }

    void CanvasWindow::applyDisplaySettings()
    {
        if (!rendererReady_ || shuttingDown_ || manager_ == nullptr) { return; }
        const CanvasDisplaySettings &settings = manager_->displaySettings();
        renderer_.setLogicalSize(settings.logicalWidth, settings.logicalHeight);
        renderer_.setContentScaling(settings.scaling);
        requestFrame();
    }

    void CanvasWindow::requestFrame() { renderFrame(); }

    void CanvasWindow::sendPointer(QMouseEvent *event, bool press, bool release, bool doubleClick)
    {
        if (event == nullptr || scene_ == nullptr || !scene_->wantsPointerInput() || !rendererReady_) { return; }
        PreviewPointerEvent pointer;
        pointer.button = event->button() == Qt::NoButton ? pointerButton_ : event->button();
        pointer.modifiers = event->modifiers();
        pointer.doubleClick = doubleClick;
        pointer.pixel = event->position();
        if (!renderer_.mapWindowToLogical(static_cast<float>(event->position().x()),
                                          static_cast<float>(event->position().y()),
                                          static_cast<float>(devicePixelRatio()), &pointer.logical))
        {
            // Out-of-bounds positions are still forwarded while dragging so scenes
            // can finish a gesture, but a fresh press outside the playfield is ignored.
            if (press) { return; }
            pointer.logical = vstg::Vec2f{
                static_cast<float>(event->position().x()),
                static_cast<float>(event->position().y())
            };
        }
        if (press)
        {
            pointerDown_ = true;
            pointerButton_ = event->button();
            scene_->onPointerPress(pointer);
        } else if (release)
        {
            scene_->onPointerRelease(pointer);
            pointerDown_ = false;
        } else { scene_->onPointerMove(pointer); }
        if (!press && !release)
        {
            const QString hint = scene_->pointerHint();
            if (!hint.isEmpty()) { emit statusChanged(hint); }
        }
        requestFrame();
    }

    void CanvasWindow::updateCanvasCursor()
    {
        if (scene_ != nullptr && scene_->wantsPointerInput()) { setCursor(Qt::CrossCursor); } else { unsetCursor(); }
    }

    void CanvasWindow::mousePressEvent(QMouseEvent *event)
    {
        QWindow::mousePressEvent(event);
        sendPointer(event, true, false, false);
    }

    void CanvasWindow::mouseMoveEvent(QMouseEvent *event)
    {
        QWindow::mouseMoveEvent(event);
        if (pointerDown_) { sendPointer(event, false, false, false); }
    }

    void CanvasWindow::mouseReleaseEvent(QMouseEvent *event)
    {
        QWindow::mouseReleaseEvent(event);
        sendPointer(event, false, true, false);
    }

    void CanvasWindow::mouseDoubleClickEvent(QMouseEvent *event)
    {
        QWindow::mouseDoubleClickEvent(event);
        if (scene_ != nullptr && rendererReady_)
        {
            PreviewPointerEvent pointer;
            pointer.button = event->button();
            pointer.modifiers = event->modifiers();
            pointer.doubleClick = true;
            pointer.pixel = event->position();
            if (renderer_.mapWindowToLogical(static_cast<float>(event->position().x()),
                                             static_cast<float>(event->position().y()),
                                             static_cast<float>(devicePixelRatio()),
                                             &pointer.logical))
            {
                scene_->onPointerDoubleClick(pointer);
                requestFrame();
            }
        }
    }

    void CanvasWindow::wheelEvent(QWheelEvent *event)
    {
        QWindow::wheelEvent(event);
        if (scene_ == nullptr || !rendererReady_ || !scene_->wantsPointerInput()) { return; }
        PreviewPointerEvent pointer;
        pointer.modifiers = event->modifiers();
        pointer.wheelDelta = event->angleDelta().y();
        pointer.pixel = event->position();
        if (renderer_.mapWindowToLogical(static_cast<float>(event->position().x()),
                                         static_cast<float>(event->position().y()),
                                         static_cast<float>(devicePixelRatio()), &pointer.logical))
        {
            scene_->onPointerWheel(pointer);
            requestFrame();
        }
    }

    void CanvasWindow::setScene(PreviewScene *scene, const PreviewServices &services)
    {
        if (scene_ == scene && scene != nullptr)
        {
            previewServices_ = services;
            return;
        }
        if (scene_ != nullptr) { scene_->onDetached(); }
        scene_ = scene;
        previewServices_ = services;
        updateCanvasCursor();
        if (scene_ != nullptr)
        {
            scene_->onAttached(previewServices_);
            // The resolution model (content size vs simulated frame) belongs to
            // CanvasManager::attachScene(); touching it here used to undo the user's
            // explicit resolution on every editor switch.
            scene_->seek(tick_);
        }
        requestFrame();
    }

    void CanvasWindow::applyContentTransform()
    {
        if (manager_ == nullptr)
        {
            renderer_.resetContentTransform();
            return;
        }
        const CanvasContentTransform transform = manager_->contentTransform();
        if (transform.identity()) { renderer_.resetContentTransform(); } else
        {
            renderer_.setContentTransform(transform.scale, transform.offset);
        }
    }

    void CanvasWindow::setPreviewServices(const PreviewServices &services) { previewServices_ = services; }

    void CanvasWindow::onProjectReloaded()
    {
        if (assets_ != nullptr) { assets_->clearCache(); }
        if (scene_ != nullptr) { scene_->onProjectReloaded(); }
        requestFrame();
    }
} // namespace vstg::designer

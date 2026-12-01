#include "framework/canvas/CanvasManager.hpp"

#include <QAction>
#include <QComboBox>
#include <QIcon>
#include <QLabel>
#include <QSignalBlocker>
#include <QStyle>
#include <QToolBar>
#include <QVBoxLayout>
#include <QVulkanInstance>
#include <QWidget>

#include "framework/shortcuts/ShortcutManager.hpp"
#include "platform/vulkan/CanvasWindow.hpp"
#include "vstg/core/Log.hpp"

#include <algorithm>
#include <cmath>

namespace vstg::designer
{
    namespace
    {
        struct ResolutionPreset
        {
            int width;
            int height;
            const char *label;
        };

        constexpr ResolutionPreset kResolutionPresets[] = {
            {960, 720, "960 x 720 (4:3)"}, {1280, 720, "1280 x 720 (16:9)"},
            {1280, 960, "1280 x 960 (4:3)"}, {1920, 1080, "1920 x 1080 (16:9)"},
            {800, 600, "800 x 600 (4:3)"}, {1024, 768, "1024 x 768 (4:3)"},
            {1280, 1024, "1280 x 1024 (5:4)"},
        };
    } // namespace

    CanvasManager::CanvasManager(QObject *parent) : QObject(parent) {}

    CanvasManager::~CanvasManager() { finalizeShutdown(); }

    void CanvasManager::prepareShutdown()
    {
        // Detach the module-owned preview scene first, then freeze the render clock.
        if (window_ != nullptr && scene_ != nullptr)
        {
            window_->setScene(nullptr, PreviewServices{});
        }
        scene_ = nullptr;
        if (window_ != nullptr) { window_->shutdownRendering(); }
        content_ = nullptr;
        contentRoot_.clear();
    }

    void CanvasManager::finalizeShutdown()
    {
        // Called (or re-entered by the destructor) after the main window destroyed
        // the canvas container: the QWindow is gone by then, so only drop the raw
        // pointers and release the Vulkan instance that Qt still owns.
        window_ = nullptr;
        widget_ = nullptr;
        resolutionCombo_ = nullptr;
        scene_ = nullptr;
        if (instance_ != nullptr)
        {
            delete instance_;
            instance_ = nullptr;
        }
    }

    bool CanvasManager::initialize(QWidget *parent)
    {
        instance_ = new QVulkanInstance();
        instance_->setApiVersion(QVersionNumber(1, 1));
        instance_->setFlags(instance_->flags() | QVulkanInstance::NoDebugOutputRedirect);

        if (!instance_->create())
        {
            vulkanAvailable_ = false;
            errorString_ = tr(
                "Vulkan instance creation failed. Install a Vulkan loader and MoltenVK "
                "(macOS: brew install vulkan-loader molten-vk), then restart the Designer.");
            widget_ = new QWidget(parent);
            auto *layout = new QVBoxLayout(widget_);
            auto *label = new QLabel(errorString_, widget_);
            label->setWordWrap(true);
            label->setAlignment(Qt::AlignCenter);
            layout->addWidget(label);
            return false;
        }

        window_ = new CanvasWindow(instance_);
        window_->setCanvasManager(this);
        widget_ = QWidget::createWindowContainer(window_, parent);
        widget_->setMinimumSize(480, 360);
        widget_->setFocusPolicy(Qt::StrongFocus);
        widget_->setMouseTracking(true);
        vulkanAvailable_ = true;

        QObject::connect(window_, &CanvasWindow::initialized, this,
                         [this](bool ok, const QString &error)
                         {
                             if (!ok)
                             {
                                 errorString_ = error;
                                 emit statusMessage(error);
                                 return;
                             }
                             attachScene();
                         });
        QObject::connect(window_, &CanvasWindow::statusChanged, this,
                         [this](const QString &status) { emit statusMessage(status); });
        QObject::connect(window_, &CanvasWindow::frameStats, this,
                         &CanvasManager::onFrameStats);
        QObject::connect(window_, &CanvasWindow::playbackTick, this,
                         &CanvasManager::onPlaybackTick);
        return true;
    }

    PreviewServices CanvasManager::previewServices()
    {
        PreviewServices services;
        if (window_ != nullptr)
        {
            services.renderer = window_->renderer();
            services.assets = window_->assetManager();
            services.fonts = window_->fontLibrary();
        }
        services.content = content_;
        services.contentRoot = contentRoot_;
        services.locale = locale_;
        return services;
    }

    void CanvasManager::setProjectServices(vstg::data::ContentDatabase *content,
                                           const QString &contentRoot, const QString &locale)
    {
        content_ = content;
        contentRoot_ = contentRoot;
        locale_ = locale;
        if (window_ != nullptr)
        {
            window_->setContentRoot(contentRoot);
            window_->setPreviewServices(previewServices());
            window_->onProjectReloaded();
        }
        if (scene_ != nullptr) { attachScene(); }
    }

    void CanvasManager::refreshProject()
    {
        if (window_ != nullptr) { window_->onProjectReloaded(); }
        if (scene_ != nullptr) { attachScene(); }
    }

    void CanvasManager::notifyRendererReady()
    {
        if (window_ != nullptr) { window_->setContentRoot(contentRoot_); }
        attachScene();
    }

    void CanvasManager::attachScene()
    {
        if (window_ == nullptr || !window_->isRenderable()) { return; }
        window_->setPreviewServices(previewServices());
        if (scene_ != nullptr)
        {
            window_->setScene(scene_, previewServices());
            // The scene defines the authored (content) size. An explicit simulated
            // resolution survives the switch; otherwise the frame follows the scene.
            const QSize logical = scene_->logicalSize();
            if (logical.isValid() && logical != contentSize_) { contentSize_ = logical; }
            if (resolutionLocked_) { applyFrameResolution(); } else { followContentResolution(); }
        }
        window_->requestFrame();
    }

    void CanvasManager::setPreviewScene(PreviewScene *scene)
    {
        if (scene_ == scene) { return; }
        scene_ = scene;
        if (window_ != nullptr && window_->isRenderable()) { attachScene(); }
        emit previewChanged();
    }

    void CanvasManager::setDisplaySettings(const CanvasDisplaySettings &settings)
    {
        display_ = settings;
        if (window_ != nullptr) { window_->applyDisplaySettings(); }
        syncResolutionCombo();
        emit settingsChanged();
    }

    void CanvasManager::setContentResolution(int width, int height)
    {
        if (width <= 0 || height <= 0) { return; }
        const QSize size(width, height);
        if (size == contentSize_ && (resolutionLocked_ || size == simulatedResolution())) { return; }
        contentSize_ = size;
        if (resolutionLocked_) { applyFrameResolution(); } else { followContentResolution(); }
    }

    void CanvasManager::setSimulatedResolution(int width, int height)
    {
        if (width <= 0 || height <= 0) { return; }
        resolutionLocked_ = true;
        display_.logicalWidth = width;
        display_.logicalHeight = height;
        applyFrameResolution();
    }

    void CanvasManager::clearSimulatedResolution()
    {
        if (!resolutionLocked_ && simulatedResolution() == contentSize_) { return; }
        resolutionLocked_ = false;
        followContentResolution();
    }

    void CanvasManager::applyFrameResolution()
    {
        if (window_ != nullptr) { window_->applyDisplaySettings(); }
        syncResolutionCombo();
        emit settingsChanged();
    }

    void CanvasManager::followContentResolution()
    {
        if (contentSize_.isValid())
        {
            display_.logicalWidth = contentSize_.width();
            display_.logicalHeight = contentSize_.height();
        }
        applyFrameResolution();
    }

    CanvasContentTransform CanvasManager::contentTransform() const
    {
        return computeContentTransform(contentSize_, simulatedResolution(), display_.scaling);
    }

    void CanvasManager::setPaused(bool paused)
    {
        if (window_ != nullptr) { window_->setPaused(paused); }
        emit settingsChanged();
    }

    bool CanvasManager::paused() const { return window_ != nullptr ? window_->paused() : true; }

    void CanvasManager::stepOnce()
    {
        if (window_ != nullptr)
        {
            window_->setPaused(true);
            window_->stepOnce();
        }
        emit settingsChanged();
    }

    void CanvasManager::restart() { if (window_ != nullptr) { window_->restartPreview(); } }

    void CanvasManager::setSpeed(double speed) { if (window_ != nullptr) { window_->setSpeed(speed); } }

    double CanvasManager::speed() const { return window_ != nullptr ? window_->speed() : 1.0; }

    void CanvasManager::seekToTick(int tick) { if (window_ != nullptr) { window_->seekToTick(tick); } }

    int CanvasManager::tick() const { return window_ != nullptr ? window_->previewTick() : 0; }

    void CanvasManager::setLogicalResolution(int width, int height)
    {
        setSimulatedResolution(width, height);
    }

    void CanvasManager::setScaling(vstg::gfx::ContentScaling scaling)
    {
        display_.scaling = scaling;
        if (window_ != nullptr) { window_->applyDisplaySettings(); }
        emit settingsChanged();
    }

    void CanvasManager::setShowGrid(bool show)
    {
        display_.showGrid = show;
        emit settingsChanged();
    }

    void CanvasManager::setShowSafeArea(bool show)
    {
        display_.showSafeArea = show;
        emit settingsChanged();
    }

    void CanvasManager::setShowFps(bool show)
    {
        display_.showFps = show;
        emit settingsChanged();
    }

    bool CanvasManager::captureScreenshot(const QString &path)
    {
        return window_ != nullptr && window_->captureScreenshot(path);
    }

    void CanvasManager::syncResolutionCombo()
    {
        if (resolutionCombo_ == nullptr) { return; }
        const QSignalBlocker blocker(resolutionCombo_);
        const QString current = QStringLiteral("%1x%2").arg(display_.logicalWidth).arg(display_.logicalHeight);
        int index = resolutionCombo_->findData(current);
        if (index < 0)
        {
            resolutionCombo_->addItem(current, current);
            index = resolutionCombo_->count() - 1;
        }
        resolutionCombo_->setCurrentIndex(index);
    }

    QToolBar *CanvasManager::createToolbar(QWidget *parent, ShortcutManager &shortcuts)
    {
        auto *bar = new QToolBar(tr("Canvas"), parent);
        bar->setObjectName(QStringLiteral("canvasToolbar"));
        bar->setIconSize(QSize(18, 18));
        bar->setMovable(false);

        QAction *playPause = shortcuts.action(QStringLiteral("playback.playPause"));
        if (playPause != nullptr)
        {
            playPause->setCheckable(true);
            playPause->setChecked(false);
            bar->addAction(playPause);
        }
        QAction *stop = shortcuts.action(QStringLiteral("playback.restart"));
        if (stop != nullptr) bar->addAction(stop);
        QAction *step = shortcuts.action(QStringLiteral("playback.step"));
        if (step != nullptr) bar->addAction(step);

        bar->addSeparator();

        resolutionCombo_ = new QComboBox(bar);
        resolutionCombo_->setObjectName(QStringLiteral("resolutionCombo"));
        resolutionCombo_->setToolTip(tr("Simulated game resolution"));
        resolutionCombo_->setMinimumWidth(170);
        for (const ResolutionPreset &preset: kResolutionPresets)
        {
            resolutionCombo_->addItem(tr(preset.label),
                                      QStringLiteral("%1x%2").arg(preset.width).arg(preset.height));
        }
        bar->addWidget(resolutionCombo_);
        QObject::connect(resolutionCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                         [this](int index)
                         {
                             if (index < 0) return;
                             const QString data = resolutionCombo_->itemData(index).toString();
                             const QStringList parts = data.split(QLatin1Char('x'));
                             if (parts.size() == 2) { setLogicalResolution(parts[0].toInt(), parts[1].toInt()); }
                         });

        bar->addSeparator();

        QAction *grid = shortcuts.action(QStringLiteral("view.canvasGrid"));
        if (grid != nullptr)
        {
            grid->setCheckable(true);
            grid->setChecked(display_.showGrid);
            bar->addAction(grid);
            QObject::connect(grid, &QAction::toggled, this, [this](bool on)
            {
                display_.showGrid = on;
                emit settingsChanged();
            });
        }
        QAction *safe = shortcuts.action(QStringLiteral("view.canvasSafeArea"));
        if (safe != nullptr)
        {
            safe->setCheckable(true);
            safe->setChecked(display_.showSafeArea);
            bar->addAction(safe);
            QObject::connect(safe, &QAction::toggled, this, [this](bool on)
            {
                display_.showSafeArea = on;
                emit settingsChanged();
            });
        }
        QAction *screenshot = shortcuts.action(QStringLiteral("view.canvasScreenshot"));
        if (screenshot != nullptr) bar->addAction(screenshot);
        return bar;
    }

    void CanvasManager::onFrameStats(double fps, int tick, quint32 drawCalls)
    {
        Q_UNUSED(drawCalls);
        emit statsUpdated(fps, tick);
    }

    void CanvasManager::onPlaybackTick(int tick, double fraction)
    {
        emit playbackTick(tick, fraction);
    }
} // namespace vstg::designer

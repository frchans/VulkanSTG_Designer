// =============================================================================
// CanvasManager — owner of the single Vulkan canvas.
//
// Responsibilities
//   * creates the QVulkanInstance and the Vulkan-rendering CanvasWindow,
//   * exposes a QWidget for the QMainWindow central area,
//   * swaps the active PreviewScene when a module is activated,
//   * owns playback (play/pause/step/seek/speed) and canvas display settings,
//   * builds the canvas toolbar used by the main window.
//
// ARCHITECTURAL RULE: no other component may create a Vulkan surface or render
// the game. Modules call setPreviewScene() and implement PreviewScene; every
// game pixel is drawn inside the central Canvas.
// =============================================================================

#pragma once

#include <QObject>
#include <QSize>
#include <QString>

#include "framework/canvas/CanvasGeometry.hpp"
#include "framework/canvas/PreviewScene.hpp"

class QAction;
class QComboBox;
class QToolBar;
class QVulkanInstance;
class QWidget;

namespace vstg::designer
{
    class CanvasWindow;
    class ShortcutManager;

    struct CanvasDisplaySettings
    {
        // Simulated frame resolution: the window resolution the preview is meant to
        // show. It is NOT necessarily the scene's authored size — see
        // CanvasManager::contentSize() / contentTransform().
        int logicalWidth{960};
        int logicalHeight{720};
        vstg::gfx::ContentScaling scaling{vstg::gfx::ContentScaling::Letterbox};
        bool showGrid{false};
        bool showSafeArea{false};
        bool showBorder{true};
        bool showFps{true};
        bool vsync{true};
    };

    // Owns the single Vulkan canvas: the preview scene, the resolution model above
    // and the playback clock shared by every editor.
    class CanvasManager : public QObject
    {
        Q_OBJECT

    public:
        explicit CanvasManager(QObject *parent = nullptr);

        ~CanvasManager() override;

        // Creates the QVulkanInstance + canvas widget. Must run on the GUI thread
        // after QApplication construction. Returns false when Vulkan is unavailable
        // (the widget then shows a diagnostic placeholder instead of crashing).
        bool initialize(QWidget *parent);

        // Ordered teardown of the canvas (application shutdown only):
        //   * prepareShutdown() detaches the active preview scene and stops the
        //     render clock. Call it BEFORE the editor modules are destroyed: the
        //     scene objects belong to them, and rendering a frame afterwards used
        //     to crash while the window was being torn down.
        //   * finalizeShutdown() runs after the main window that owns the canvas
        //     container has been deleted: it drops the window/widget pointers and
        //     releases the QVulkanInstance.
        void prepareShutdown();

        void finalizeShutdown();

        [[nodiscard]] QWidget *widget() const { return widget_; }
        [[nodiscard]] bool vulkanAvailable() const noexcept { return vulkanAvailable_; }
        [[nodiscard]] QString errorString() const { return errorString_; }

        // Project services. contentRoot is the project's Content/ directory.
        void setProjectServices(vstg::data::ContentDatabase *content, const QString &contentRoot,
                                const QString &locale);

        void refreshProject();

        [[nodiscard]] PreviewServices previewServices();

        void setPreviewScene(PreviewScene *scene);

        [[nodiscard]] PreviewScene *previewScene() const noexcept { return scene_; }

        void setDisplaySettings(const CanvasDisplaySettings &settings);

        [[nodiscard]] const CanvasDisplaySettings &displaySettings() const noexcept { return display_; }

        // ---- Resolution model --------------------------------------------------
        // Two sizes are tracked separately:
        //   * the content size — the active scene's authored logical size,
        //   * the simulated frame — display_.logicalWidth/Height, i.e. the window
        //     resolution the user asked to preview.
        // Until the user picks an explicit resolution the frame follows the content,
        // so every editor is pixel-accurate by default. Once a resolution is chosen
        // it stays locked across editor switches and layout changes; the scene is
        // then scaled into that frame (contentTransform()) instead of the frame
        // snapping back to the scene size.
        void setContentResolution(int width, int height);

        void setSimulatedResolution(int width, int height);

        // Drops the explicit choice so the frame follows the active scene again.
        void clearSimulatedResolution();

        [[nodiscard]] bool hasSimulatedResolution() const noexcept { return resolutionLocked_; }

        [[nodiscard]] QSize contentSize() const noexcept { return contentSize_; }

        [[nodiscard]] QSize simulatedResolution() const noexcept
        {
            return QSize(display_.logicalWidth, display_.logicalHeight);
        }

        // Fits the content size into the simulated frame with the active scaling
        // mode. Identity whenever the two match, which is the default.
        [[nodiscard]] CanvasContentTransform contentTransform() const;

        // Playback
        void setPaused(bool paused);

        [[nodiscard]] bool paused() const;

        void stepOnce();

        void restart();

        void setSpeed(double speed);

        [[nodiscard]] double speed() const;

        void seekToTick(int tick);

        [[nodiscard]] int tick() const;

        // Legacy alias for setSimulatedResolution() used by the (hidden) canvas
        // toolbar's resolution combo.
        void setLogicalResolution(int width, int height);

        void setScaling(vstg::gfx::ContentScaling scaling);

        void setShowGrid(bool show);

        void setShowSafeArea(bool show);

        void setShowFps(bool show);

        bool captureScreenshot(const QString &path);

        // Builds the canvas toolbar (playback, resolution simulation, guides).
        QToolBar *createToolbar(QWidget *parent, ShortcutManager &shortcuts);

        // Called by CanvasWindow once the Vulkan renderer is ready.
        void notifyRendererReady();

        signals:


        void statusMessage(const QString &message);

        void previewChanged();

        void settingsChanged();

        void statsUpdated(double fps, int tick);

        // Emitted once per rendered frame so playheads can follow the preview clock
        // smoothly. `fraction` is the sub-tick progress toward the next tick (0..1);
        // statsUpdated() stays at its coarse 0.5 s cadence for the FPS readout.
        void playbackTick(int tick, double fraction);

    private:
        void attachScene();

        void onFrameStats(double fps, int tick, quint32 drawCalls);

        void onPlaybackTick(int tick, double fraction);

        void syncResolutionCombo();

        // Pushes display_ into the canvas (renderer projection + content transform).
        void applyFrameResolution();

        // Copies the content size into the frame (used while no explicit resolution
        // is locked).
        void followContentResolution();

        QVulkanInstance *instance_{nullptr};
        CanvasWindow *window_{nullptr};
        QWidget *widget_{nullptr};
        QComboBox *resolutionCombo_{nullptr};
        PreviewScene *scene_{nullptr};
        vstg::data::ContentDatabase *content_{nullptr};
        QString contentRoot_{};
        QString locale_{"en"};
        CanvasDisplaySettings display_{};
        QSize contentSize_{960, 720};
        bool resolutionLocked_{false};
        bool vulkanAvailable_{false};
        QString errorString_{};
    };
} // namespace vstg::designer

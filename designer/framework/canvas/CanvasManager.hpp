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
#include <QString>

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
        int logicalWidth{960};
        int logicalHeight{720};
        vstg::gfx::ContentScaling scaling{vstg::gfx::ContentScaling::Letterbox};
        bool showGrid{false};
        bool showSafeArea{false};
        bool showBorder{true};
        bool showFps{true};
        bool vsync{true};
    };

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

        // Playback
        void setPaused(bool paused);

        [[nodiscard]] bool paused() const;

        void stepOnce();

        void restart();

        void setSpeed(double speed);

        [[nodiscard]] double speed() const;

        void seekToTick(int tick);

        [[nodiscard]] int tick() const;

        // Resolution simulation / testing helpers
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

    private:
        void attachScene();

        void onFrameStats(double fps, int tick, quint32 drawCalls);

        void syncResolutionCombo();

        QVulkanInstance *instance_{nullptr};
        CanvasWindow *window_{nullptr};
        QWidget *widget_{nullptr};
        QComboBox *resolutionCombo_{nullptr};
        PreviewScene *scene_{nullptr};
        vstg::data::ContentDatabase *content_{nullptr};
        QString contentRoot_{};
        QString locale_{"en"};
        CanvasDisplaySettings display_{};
        bool vulkanAvailable_{false};
        QString errorString_{};
    };
} // namespace vstg::designer

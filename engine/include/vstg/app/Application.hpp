#pragma once

// Hosts a playable STG application: GLFW window, Vulkan renderer, content
// database, fixed 60 Hz simulation loop and replay-ready input sampling.
//
// For editor-style tools use vstg::tools::ToolApplication instead.

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

#include "vstg/core/Input.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/gfx/Renderer.hpp"

namespace vstg
{
    struct AppConfig
    {
        std::string title{"Vulkan STG"};
        std::filesystem::path contentRoot{}; // the folder containing game.json
        // Window/taskbar icon (PNG). Relative paths resolve against contentRoot, so
        // the game icon travels with the content folder ("game_icon.png").
        std::filesystem::path iconPath{};
        int windowWidth{1280};
        int windowHeight{960};
        int logicalWidth{960};
        int logicalHeight{720};
        bool resizable{true};
        bool vsync{true};
        bool validation{true}; // Vulkan validation layers when available
        int tickRate{60};
    };

    class Application;

    class Game
    {
    public:
        virtual ~Game() = default;

        // Return false (and fill error) to abort startup.
        virtual bool onStart(Application &app, std::string &error)
        {
            (void) app;
            (void) error;
            return true;
        }

        // Called exactly tickRate times per second with replay-compatible input.
        virtual void onFixedUpdate(Application &app, const InputFrame &input, int tick) = 0;

        // Called once per presented frame. `alpha` is the fixed-step interpolation
        // factor in [0,1) and may be ignored.
        virtual void onRender(Application &app, Renderer2D &renderer, double alpha) = 0;

        virtual void onShutdown(Application &app) { (void) app; }
    };

    class Application
    {
    public:
        Application(AppConfig config, std::unique_ptr<Game> game);

        ~Application();

        Application(const Application &) = delete;

        Application &operator=(const Application &) = delete;

        // Creates the window/Vulkan objects, loads content, starts the game loop and
        // returns a process exit code (0 = clean close).
        int run();

        void quit();

        [[nodiscard]] const AppConfig &config() const noexcept;

        [[nodiscard]] Renderer2D &renderer();

        [[nodiscard]] AssetManager &assets();

        [[nodiscard]] data::ContentDatabase &content();

        [[nodiscard]] bool reloadContent(std::string *error = nullptr);

        [[nodiscard]] const std::string &lastError() const noexcept;

        [[nodiscard]] int currentTick() const noexcept;

        [[nodiscard]] bool isRecording() const noexcept;

        // Opaque native window handle (GLFWwindow*). Useful for platform tweaks such
        // as forcing resize/minimise in test harnesses; game code normally never
        // needs it.
        [[nodiscard]] void *windowHandle() const noexcept;

        // Optional built-in replay convenience. The game is responsible for calling
        // recordInput() after it has sampled input for the tick.
        bool startReplayRecording(const std::filesystem::path &path, std::uint64_t seed,
                                  std::string *error = nullptr);

        // Same as above, with explicit content ids/difficulty for tools and demos
        // that do not use the manifest's first stage/character.
        bool startReplayRecording(const std::filesystem::path &path, std::uint64_t seed,
                                  const std::string &gameId, const std::string &stageId,
                                  const std::string &characterId, int difficulty,
                                  std::string *error = nullptr);

        bool stopReplayRecording(std::string *error = nullptr);

        // Appends the final input frame for a tick while a recording is active.
        void recordInput(const InputFrame &input);

        [[nodiscard]] const std::filesystem::path &replayRecordingPath() const noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
} // namespace vstg

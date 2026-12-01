#include "vstg/app/Application.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

#include "app/Window.hpp"
#include "vstg/core/Log.hpp"
#include "vstg/replay/Replay.hpp"
#include "stb/stb_image.h"

namespace vstg
{
    namespace
    {
        constexpr int kMaxCatchUpTicks = 6;
        constexpr double kMaxFrameDelta = 0.25;

        // Applies AppConfig::iconPath to the GLFW window. The PNG is decoded with the
        // vendored stb_image (already compiled into AssetManager.cpp); a missing or
        // undecodable file simply keeps the platform default icon.
        void applyWindowIcon(detail::Window &window, const std::filesystem::path &path)
        {
            if (path.empty() || !std::filesystem::exists(path)) { return; }
            int width = 0;
            int height = 0;
            int channels = 0;
            unsigned char *pixels = stbi_load(path.string().c_str(), &width, &height, &channels, 4);
            if (pixels == nullptr || width <= 0 || height <= 0)
            {
                stbi_image_free(pixels);
                return;
            }
            GLFWimage image{};
            image.width = width;
            image.height = height;
            image.pixels = pixels;
            glfwSetWindowIcon(window.handle(), 1, &image);
            stbi_image_free(pixels);
        }

        std::filesystem::path executableDirectory()
        {
#if defined(_WIN32)
            wchar_t buffer[MAX_PATH]{};
            const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
            if (length > 0 && length < MAX_PATH) { return std::filesystem::path(buffer).parent_path(); }
#elif defined(__APPLE__)
            char small[1024]{};
            std::uint32_t size = sizeof(small);
            if (_NSGetExecutablePath(small, &size) == 0)
            {
                std::error_code error;
                const std::filesystem::path resolved = std::filesystem::weakly_canonical(small, error);
                return (error ? std::filesystem::path(small) : resolved).parent_path();
            }
#endif
            std::error_code error;
            const std::filesystem::path resolved = std::filesystem::read_symlink("/proc/self/exe", error);
            if (!error) { return resolved.parent_path(); }
            return {};
        }

        bool looksLikeContentRoot(const std::filesystem::path &path)
        {
            if (path.empty()) { return false; }
            std::error_code error;
            return std::filesystem::is_regular_file(path / "game.json", error);
        }

        std::filesystem::path resolveContentRoot(const std::filesystem::path &configured)
        {
            if (!configured.empty()) { return configured; }
            if (const char *fromEnvironment = std::getenv("VSTG_CONTENT_DIR");
                fromEnvironment != nullptr && *fromEnvironment != '\0')
            {
                if (looksLikeContentRoot(fromEnvironment)) { return std::filesystem::path(fromEnvironment); }
            }
            const std::filesystem::path executable = executableDirectory();
            std::vector<std::filesystem::path> candidates;
            if (!executable.empty())
            {
                candidates.push_back(executable / "content");
                candidates.push_back(executable / "assets" / "content");
                std::filesystem::path directory = executable;
                for (int depth = 0; depth < 6; ++depth)
                {
                    directory = directory.parent_path();
                    if (directory.empty()) break;
                    candidates.push_back(directory / "content");
                    candidates.push_back(directory / "assets" / "content");
                }
            }
            std::error_code error;
            const std::filesystem::path current = std::filesystem::current_path(error);
            if (!error)
            {
                candidates.push_back(current / "content");
                candidates.push_back(current / "assets" / "content");
            }
            for (const auto &candidate: candidates) { if (looksLikeContentRoot(candidate)) { return candidate; } }
            return {};
        }

        // Unique, human-readable screenshot name in the current working directory.
        std::filesystem::path nextScreenshotPath()
        {
            static unsigned counter = 0;
            const std::time_t now = std::time(nullptr);
            std::tm local{};
#if defined(_WIN32)
            localtime_s(&local, &now);
#else
            localtime_r(&now, &local);
#endif
            char stamp[32]{};
            std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", &local);
            const std::filesystem::path path =
                    std::filesystem::current_path() / ("vstg_screenshot_" + std::string(stamp) + "_" +
                                                       std::to_string(++counter) + ".png");
            return path;
        }

        std::uint64_t unixSecondsNow()
        {
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::system_clock::now().time_since_epoch())
                .count());
        }
    } // namespace

    struct Application::Impl
    {
        AppConfig config{};
        std::unique_ptr<Game> game{};
        detail::Window window{};
        Renderer2D renderer{};
        AssetManager assets{};
        data::ContentDatabase database{};
        replay::Recorder recorder{};
        std::filesystem::path replayPath{};
        bool recording{false};
        bool quitRequested{false};
        bool gameStarted{false};
        int tick{0};
        bool screenshotKeyWasDown{false};
        std::string lastError{};

        Impl(AppConfig appConfig, std::unique_ptr<Game> gameInstance)
            : config(std::move(appConfig)), game(std::move(gameInstance)) {}

        void shutdown()
        {
            if (gameStarted && game != nullptr) { game->onShutdown(*owner); }
            gameStarted = false;
            assets.shutdown();
            renderer.shutdownInternal();
            window.destroy();
        }

        Application *owner{nullptr}; // set by Application constructor
    };

    Application::Application(AppConfig config, std::unique_ptr<Game> game)
        : impl_(std::make_unique<Impl>(std::move(config), std::move(game))) { impl_->owner = this; }

    Application::~Application() = default;

    int Application::run()
    {
        if (impl_->game == nullptr)
        {
            impl_->lastError = "Application requires a Game instance";
            return 1;
        }
        const std::filesystem::path contentRoot = resolveContentRoot(impl_->config.contentRoot);
        if (!looksLikeContentRoot(contentRoot))
        {
            impl_->lastError =
                    "content root not found (expected a folder containing game.json; set AppConfig::contentRoot "
                    "or the VSTG_CONTENT_DIR environment variable)";
            VSTG_LOG_ERROR("%s", impl_->lastError.c_str());
            return 1;
        }
        impl_->config.contentRoot = contentRoot;
        impl_->config.tickRate = std::max(1, impl_->config.tickRate);

        if (!impl_->window.create(impl_->config.title, impl_->config.windowWidth,
                                  impl_->config.windowHeight, impl_->config.resizable,
                                  &impl_->lastError))
        {
            VSTG_LOG_ERROR("%s", impl_->lastError.c_str());
            impl_->window.destroy();
            return 1;
        }
        // Game icon: relative paths live in the content folder, so "game_icon.png"
        // (written by the Designer's "Set game icon..." command) is packaged with the
        // game and applied to the window/taskbar here.
        {
            std::filesystem::path iconPath = impl_->config.iconPath;
            if (!iconPath.empty() && iconPath.is_relative()) { iconPath = contentRoot / iconPath; }
            applyWindowIcon(impl_->window, iconPath);
        }
        if (!impl_->renderer.initializeInternal(impl_->window.handle(), impl_->config.logicalWidth,
                                                impl_->config.logicalHeight, impl_->config.vsync,
                                                impl_->config.validation, &impl_->lastError))
        {
            VSTG_LOG_ERROR("%s", impl_->lastError.c_str());
            impl_->window.destroy();
            return 1;
        }
        if (!impl_->assets.initializeInternal(impl_->renderer.textureSink(), contentRoot,
                                              &impl_->lastError))
        {
            VSTG_LOG_ERROR("assets: %s", impl_->lastError.c_str());
            impl_->lastError.clear();
        }
        if (!impl_->database.load(contentRoot, &impl_->lastError))
        {
            VSTG_LOG_ERROR("content: failed to load '%s':\n%s", contentRoot.string().c_str(),
                           impl_->lastError.c_str());
            impl_->shutdown();
            return 1;
        }
        if (impl_->config.logicalWidth <= 0) impl_->config.logicalWidth = 960;
        if (impl_->config.logicalHeight <= 0) impl_->config.logicalHeight = 720;

        impl_->lastError.clear();
        if (!impl_->game->onStart(*this, impl_->lastError))
        {
            VSTG_LOG_ERROR("game: onStart failed: %s", impl_->lastError.c_str());
            impl_->shutdown();
            return 1;
        }
        impl_->gameStarted = true;

        const double tickSeconds = 1.0 / static_cast<double>(impl_->config.tickRate);
        double previousTime = glfwGetTime();
        double accumulator = 0.0;
        double titleTimer = 0.0;
        int framesSinceTitle = 0;

        while (!impl_->window.shouldClose() && !impl_->quitRequested)
        {
            impl_->window.pollEvents();
            const double now = glfwGetTime();
            double frameDelta = now - previousTime;
            previousTime = now;
            if (!(frameDelta >= 0.0)) { frameDelta = 0.0; }
            frameDelta = std::min(frameDelta, kMaxFrameDelta);
            accumulator += frameDelta;

            int steps = 0;
            while (accumulator >= tickSeconds && steps < kMaxCatchUpTicks)
            {
                const InputFrame input = impl_->window.sampleInput();
                // Global F12 screenshot: works in every game built on Application and
                // needs no OS screen-recording permission.
                const bool screenshotDown = impl_->window.keyHeld(GLFW_KEY_F12);
                if (screenshotDown && !impl_->screenshotKeyWasDown)
                {
                    const std::filesystem::path path = nextScreenshotPath();
                    impl_->renderer.requestScreenshot(path);
                    VSTG_LOG_INFO("screenshot: requested %s", path.string().c_str());
                }
                impl_->screenshotKeyWasDown = screenshotDown;
                impl_->game->onFixedUpdate(*this, input, impl_->tick);
                ++impl_->tick;
                accumulator -= tickSeconds;
                ++steps;
            }
            if (steps == kMaxCatchUpTicks && accumulator > tickSeconds)
            {
                // Avoid a spiral of death after a long stall: keep at most one tick.
                accumulator = tickSeconds * 0.99;
            }
            const double alpha = tickSeconds > 0.0 ? std::clamp(accumulator / tickSeconds, 0.0, 0.999) : 0.0;

            const Vec2i framebuffer = impl_->window.framebufferSize();
            impl_->renderer.beginFrame(Color{0.015f, 0.008f, 0.03f, 1.0f});
            impl_->game->onRender(*this, impl_->renderer, alpha);
            impl_->renderer.endFrame();

            titleTimer += frameDelta;
            ++framesSinceTitle;
            if (titleTimer >= 1.0)
            {
                if (framesSinceTitle > 0)
                {
                    char title[256]{};
                    std::snprintf(title, sizeof(title), "%s  |  %.0f FPS", impl_->config.title.c_str(),
                                  static_cast<double>(framesSinceTitle) / titleTimer);
                    impl_->window.setTitle(title);
                }
                titleTimer = 0.0;
                framesSinceTitle = 0;
            }
            if (framebuffer.x <= 0 || framebuffer.y <= 0)
            {
                // Minimised: wait for events instead of spinning.
                glfwWaitEventsTimeout(0.05);
            }
        }

        impl_->shutdown();
        return 0;
    }

    void Application::quit() { impl_->quitRequested = true; }

    const AppConfig &Application::config() const noexcept { return impl_->config; }
    Renderer2D &Application::renderer() { return impl_->renderer; }
    AssetManager &Application::assets() { return impl_->assets; }
    data::ContentDatabase &Application::content() { return impl_->database; }

    bool Application::reloadContent(std::string *error)
    {
        std::string reloadError;
        if (!impl_->database.reload(&reloadError))
        {
            if (error != nullptr) { *error = reloadError; }
            impl_->lastError = reloadError;
            return false;
        }
        if (!impl_->assets.setContentRoot(impl_->database.root(), &reloadError))
        {
            VSTG_LOG_WARN("assets: %s", reloadError.c_str());
        }
        if (error != nullptr) { error->clear(); }
        return true;
    }

    const std::string &Application::lastError() const noexcept { return impl_->lastError; }
    int Application::currentTick() const noexcept { return impl_->tick; }
    bool Application::isRecording() const noexcept { return impl_->recording; }
    void *Application::windowHandle() const noexcept { return impl_->window.handle(); }

    bool Application::startReplayRecording(const std::filesystem::path &path, std::uint64_t seed,
                                           std::string *error)
    {
        const data::GameManifest &manifest = impl_->database.manifest();
        const std::string stageId = manifest.stages.empty() ? std::string{} : manifest.stages.front();
        const std::string characterId =
                manifest.characters.empty() ? std::string{} : manifest.characters.front();
        return startReplayRecording(path, seed, manifest.id, stageId, characterId, 1, error);
    }

    bool Application::startReplayRecording(const std::filesystem::path &path, std::uint64_t seed,
                                           const std::string &gameId, const std::string &stageId,
                                           const std::string &characterId, int difficulty,
                                           std::string *error)
    {
        if (impl_->recording)
        {
            if (error != nullptr) { *error = "a replay recording is already active"; }
            return false;
        }
        replay::Header header;
        header.version = replay::kVersion;
        header.headerSize = replay::kHeaderSize;
        header.createdUnixSeconds = unixSecondsNow();
        header.seed = seed;
        header.tickRate = static_cast<std::uint32_t>(std::max(1, impl_->config.tickRate));
        header.difficulty = difficulty;
        header.stageIndex = 0;
        header.gameId = gameId;
        header.stageId = stageId;
        header.characterId = characterId;
        if (header.gameId.size() > 31 || header.stageId.size() > 31 ||
            header.characterId.size() > 31)
        {
            if (error != nullptr) { *error = "replay content ids must be at most 31 UTF-8 bytes"; }
            return false;
        }
        std::error_code directoryError;
        const std::filesystem::path parent = path.parent_path();
        if (!parent.empty()) { std::filesystem::create_directories(parent, directoryError); }
        impl_->recorder.begin(header);
        impl_->recording = true;
        impl_->replayPath = path;
        if (error != nullptr) { error->clear(); }
        VSTG_LOG_INFO("replay: recording to %s", path.string().c_str());
        return true;
    }

    void Application::recordInput(const InputFrame &input) { if (impl_->recording) { impl_->recorder.record(input); } }

    bool Application::stopReplayRecording(std::string *error)
    {
        if (!impl_->recording)
        {
            if (error != nullptr) { *error = "no replay recording is active"; }
            return false;
        }
        std::string recordError;
        const std::size_t recordedFrames = impl_->recorder.frameCount();
        const bool saved = impl_->recorder.finish(impl_->replayPath, &recordError);
        impl_->recording = false;
        if (!saved)
        {
            impl_->lastError = recordError;
            if (error != nullptr) { *error = recordError; }
            return false;
        }
        VSTG_LOG_INFO("replay: saved %s (%zu frames)", impl_->replayPath.string().c_str(),
                      recordedFrames);
        if (error != nullptr) { error->clear(); }
        return true;
    }

    const std::filesystem::path &Application::replayRecordingPath() const noexcept { return impl_->replayPath; }
} // namespace vstg

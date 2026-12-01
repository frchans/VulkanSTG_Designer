// vstg_engine_demo -- the reference game built on VulkanSTG_Engine.
//
// Demonstrates: title menu, playable stage (human), an auto-demo AI, HUD and
// dialogue rendering, deterministic replay recording/playback, screenshots.
//
// Controls: arrows/WASD move, Z shot / advance dialogue, X bomb, Shift focus,
// Esc pause, Enter confirm, Backspace back.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <GLFW/glfw3.h>

#include "vstg/app/Application.hpp"
#include "vstg/core/Log.hpp"
#include "vstg/preview/DanmakuPreview.hpp"
#include "vstg/render/GameRenderer.hpp"
#include "vstg/replay/Replay.hpp"
#include "vstg/stg/Simulation.hpp"

namespace
{
    using namespace vstg;

    std::filesystem::path replayDirectory()
    {
        std::error_code error;
        const std::filesystem::path current = std::filesystem::current_path(error);
        const std::filesystem::path directory = (error ? std::filesystem::path(".") : current) / "replays";
        std::filesystem::create_directories(directory, error);
        return directory;
    }

    std::string formatScore(std::uint64_t value) { return std::to_string(value); }

    class DemoGame final : public Game
    {
    public:
        explicit DemoGame(std::string screenshotPath = {}, int smokeTicks = 0,
                          bool resizeTest = false, bool keepTitle = false,
                          std::string replayPath = {})
            : screenshotPath_(std::move(screenshotPath)), smokeTicks_(smokeTicks),
              resizeTest_(resizeTest), keepTitle_(keepTitle),
              initialReplayPath_(std::move(replayPath)) {}

        bool onStart(Application &app, std::string &error) override;

        void onFixedUpdate(Application &app, const InputFrame &input, int tick) override;

        void onRender(Application &app, Renderer2D &renderer, double alpha) override;

        void onShutdown(Application &app) override;

    private:
        enum class Mode { Title, Playing, AutoDemo, Replay, Paused, Result };

        struct MenuItem
        {
            std::string label;
            bool enabled{true};
        };

        void buildMenu(Application &app);

        void handleTitleInput(Application &app, const InputFrame &input);

        void handlePlayingInput(Application &app, const InputFrame &input);

        void handleReplayInput(Application &app, const InputFrame &input);

        void handleResultInput(Application &app, const InputFrame &input);

        void handlePausedInput(Application &app, const InputFrame &input);

        void pauseGame(Application &app, Mode resumeMode);

        void startNewRun(Application &app, bool autoDemo);

        void startReplay(Application &app);

        void stopRecording(Application &app, bool save);

        InputFrame autoDemoInput() const;

        void renderTitle(Application &app, Renderer2D &renderer, double alpha);

        void renderGame(Application &app, Renderer2D &renderer);

        void renderOverlays(Application &app, Renderer2D &renderer);

        void renderPauseMenu(Application &app, Renderer2D &renderer);

        void renderResult(Application &app, Renderer2D &renderer);

        Mode mode_{Mode::Title};
        Mode resumeMode_{Mode::Playing};
        std::unique_ptr<stg::GameSession> session_{};
        replay::Player replayPlayer_{};
        std::filesystem::path lastReplayPath_{};
        std::vector<MenuItem> menu_{};
        int menuIndex_{0};
        InputFrame previousInput_{};
        int demoHiScore_{0};
        int resultTicks_{0};
        bool screenshotTaken_{false};
        float titleScroll_{0.0f};
        std::string screenshotPath_{};
        int smokeTicks_{0};
        bool resizeTest_{false};
        bool keepTitle_{false};
        std::string initialReplayPath_{};
        bool screenshotRequested_{false};
    };

    bool DemoGame::onStart(Application &app, std::string &error)
    {
        (void) error;
        const data::ContentDatabase &content = app.content();
        if (content.findCharacter("reimu") == nullptr)
        {
            error = "sample content is missing the 'reimu' character";
            return false;
        }
        if (content.findStage("stage1") == nullptr)
        {
            error = "sample content is missing the 'stage1' stage";
            return false;
        }
        lastReplayPath_ = replayDirectory() / "last.vstgreplay";
        if (!initialReplayPath_.empty()) { lastReplayPath_ = initialReplayPath_; }
        buildMenu(app);
        VSTG_LOG_INFO("demo: content root '%s'", app.content().root().string().c_str());
        if (!initialReplayPath_.empty()) { startReplay(app); } else if (smokeTicks_ > 0 && !keepTitle_)
        {
            // Automated smoke/screenshot mode: run the auto demo for a bounded
            // number of simulation ticks, capture a frame, then exit cleanly.
            startNewRun(app, true);
        }
        return true;
    }

    void DemoGame::buildMenu(Application &app)
    {
        menu_.clear();
        menu_.push_back({"Start Game"});
        menu_.push_back({"Watch Auto Demo"});
        menu_.push_back({"Watch Replay", std::filesystem::exists(lastReplayPath_)});
        menu_.push_back({"Quit"});
        menuIndex_ = std::clamp(menuIndex_, 0, static_cast<int>(menu_.size()) - 1);
        (void) app;
    }

    void DemoGame::startNewRun(Application &app, bool autoDemo)
    {
        const data::ContentDatabase &content = app.content();
        stg::SessionConfig config;
        config.characterId = content.manifest().characters.empty()
                                 ? std::string("reimu")
                                 : content.manifest().characters.front();
        config.stageId =
                content.manifest().stages.empty() ? std::string("stage1") : content.manifest().stages.front();
        config.difficulty = data::Difficulty::Normal;
        config.previewMode = false;
        const auto now = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        config.seed = now ^ 0x9E3779B97F4A7C15ull;
        session_ = std::make_unique<stg::GameSession>(content, config);
        session_->setHiScore(demoHiScore_);
        mode_ = autoDemo ? Mode::AutoDemo : Mode::Playing;
        resumeMode_ = mode_;
        previousInput_.clear();
        resultTicks_ = 0;
        screenshotTaken_ = false;

        std::string error;
        std::error_code ignored;
        std::filesystem::remove(lastReplayPath_, ignored);
        if (!app.startReplayRecording(lastReplayPath_, config.seed, content.manifest().id,
                                      config.stageId, config.characterId, 1, &error))
        {
            VSTG_LOG_WARN("demo: replay recording unavailable: %s", error.c_str());
        }
    }

    void DemoGame::startReplay(Application &app)
    {
        std::string error;
        if (!replayPlayer_.open(lastReplayPath_, &error))
        {
            VSTG_LOG_ERROR("demo: cannot open replay: %s", error.c_str());
            buildMenu(app);
            mode_ = Mode::Title;
            return;
        }
        const replay::Header &header = replayPlayer_.header();
        const data::ContentDatabase &content = app.content();
        stg::SessionConfig config;
        config.characterId = content.findCharacter(header.characterId) != nullptr
                                 ? header.characterId
                                 : "reimu";
        config.stageId = content.findStage(header.stageId) != nullptr ? header.stageId : "stage1";
        config.difficulty = static_cast<data::Difficulty>(std::clamp(header.difficulty, 0, 3));
        config.seed = header.seed;
        config.previewMode = true; // a replay should never stop on a game over
        session_ = std::make_unique<stg::GameSession>(content, config);
        session_->setHiScore(demoHiScore_);
        mode_ = Mode::Replay;
        resumeMode_ = Mode::Replay;
        previousInput_.clear();
        resultTicks_ = 0;
        screenshotTaken_ = false;
    }

    void DemoGame::stopRecording(Application &app, bool save)
    {
        if (!app.isRecording()) { return; }
        if (save)
        {
            std::string error;
            if (!app.stopReplayRecording(&error)) { VSTG_LOG_WARN("demo: could not save replay: %s", error.c_str()); }
        } else
        {
            std::string error;
            (void) app.stopReplayRecording(&error);
        }
    }

    void DemoGame::handleTitleInput(Application &app, const InputFrame &input)
    {
        const bool up = input.held(Button::Up) && !previousInput_.held(Button::Up);
        const bool down = input.held(Button::Down) && !previousInput_.held(Button::Down);
        const bool confirm = (input.held(Button::Ok) || input.held(Button::Shot)) &&
                             !(previousInput_.held(Button::Ok) || previousInput_.held(Button::Shot));
        const bool pause = input.held(Button::Pause) && !previousInput_.held(Button::Pause);
        if (pause)
        {
            app.quit();
            return;
        }
        if (up || down)
        {
            const int direction = down ? 1 : -1;
            const int count = static_cast<int>(menu_.size());
            for (int step = 0; step < count; ++step)
            {
                menuIndex_ = (menuIndex_ + direction + count) % count;
                if (menu_[static_cast<std::size_t>(menuIndex_)].enabled) { break; }
            }
        }
        if (confirm && !menu_.empty() && menu_[static_cast<std::size_t>(menuIndex_)].enabled)
        {
            const std::string &label = menu_[static_cast<std::size_t>(menuIndex_)].label;
            if (label == "Start Game") { startNewRun(app, false); } else if (
                label == "Watch Auto Demo") { startNewRun(app, true); } else if (label == "Watch Replay")
            {
                startReplay(app);
            } else if (label == "Quit") { app.quit(); }
        }
    }

    InputFrame DemoGame::autoDemoInput() const
    {
        InputFrame input;
        if (!session_) { return input; }
        input.press(Button::Shot);
        const stg::PlayerEntity &player = session_->player();
        const auto &bullets = session_->bullets().bullets();
        int nearby = 0;
        Vec2f away{};
        Vec2f strafe{};
        Vec2f nearest{};
        float nearestDistance = 1.0e9f;
        for (const stg::Bullet &bullet: bullets)
        {
            if (bullet.fromPlayer || !bullet.alive) { continue; }
            const Vec2f delta = player.position - bullet.position;
            const float distance = std::max(1.0f, delta.length());
            if (distance < nearestDistance)
            {
                nearestDistance = distance;
                nearest = bullet.position;
            }
            if (distance < 160.0f)
            {
                ++nearby;
                away += delta / (distance * distance) * 60.0f;
                if (std::abs(delta.x) > std::abs(delta.y)) { strafe.y += delta.y < 0.0f ? -1.0f : 1.0f; } else
                {
                    strafe.x += delta.x < 0.0f ? -1.0f : 1.0f;
                }
            }
        }
        Vec2f movement = away * 1.5f + strafe;
        if (session_->dialogueActive())
        {
            input.release(Button::Shot);
            static_cast<void>(nearest);
            return input;
        }
        if (movement.lengthSquared() < 1.0e-4f)
        {
            // Gentle deterministic sweep so the demo never stands completely still.
            movement.x = std::sin(static_cast<float>(session_->tickCount()) * 0.05f);
            movement.y = 0.0f;
        }
        if (movement.x > 0.15f) input.press(Button::Right);
        if (movement.x < -0.15f) input.press(Button::Left);
        if (movement.y > 0.15f) input.press(Button::Down);
        if (movement.y < -0.15f) input.press(Button::Up);
        if (nearby > 45) input.press(Button::Slow);
        if (nearby > 110 && session_->bombs() > 0 && (session_->tickCount() % 90) < 2) { input.press(Button::Bomb); }
        return input;
    }

    void DemoGame::pauseGame(Application &app, Mode resumeMode)
    {
        (void) app;
        resumeMode_ = resumeMode;
        mode_ = Mode::Paused;
    }

    void DemoGame::handlePlayingInput(Application &app, const InputFrame &input)
    {
        const bool pause = input.held(Button::Pause) && !previousInput_.held(Button::Pause);
        if (pause)
        {
            pauseGame(app, mode_);
            return;
        }
        if (app.isRecording()) { app.recordInput(input); }
        session_->tick(input);
        if (session_->state() != stg::SessionState::Playing)
        {
            demoHiScore_ = std::max(demoHiScore_, session_->score());
            stopRecording(app, true);
            mode_ = Mode::Result;
            resultTicks_ = 0;
        }
    }

    void DemoGame::handleReplayInput(Application &app, const InputFrame &input)
    {
        const bool pause = input.held(Button::Pause) && !previousInput_.held(Button::Pause);
        const bool back = input.held(Button::Cancel) && !previousInput_.held(Button::Cancel);
        if (pause)
        {
            startReplay(app); // restart
            return;
        }
        if (back)
        {
            buildMenu(app);
            mode_ = Mode::Title;
            session_.reset();
            replayPlayer_.reset();
            return;
        }
        InputFrame frame;
        if (!replayPlayer_.finished()) { frame = replayPlayer_.next(); }
        session_->tick(frame);
        if (replayPlayer_.finished() && session_->state() != stg::SessionState::Playing)
        {
            mode_ = Mode::Result;
            resultTicks_ = 0;
        }
        if (replayPlayer_.finished() && session_->dialogueActive())
        {
            // Replays that end while a "wait for input" line is shown can never
            // advance; stay in replay mode with the last visible frame.
        }
    }

    void DemoGame::handlePausedInput(Application &app, const InputFrame &input)
    {
        const bool resume = input.held(Button::Shot) && !previousInput_.held(Button::Shot);
        const bool restart = input.held(Button::Bomb) && !previousInput_.held(Button::Bomb);
        const bool back = input.held(Button::Cancel) && !previousInput_.held(Button::Cancel);
        if (resume) { mode_ = resumeMode_; } else if (restart)
        {
            stopRecording(app, false);
            startNewRun(app, false);
        } else if (back)
        {
            stopRecording(app, false);
            buildMenu(app);
            mode_ = Mode::Title;
            session_.reset();
        }
    }

    void DemoGame::handleResultInput(Application &app, const InputFrame &input)
    {
        const bool confirm = (input.held(Button::Ok) || input.held(Button::Shot)) &&
                             !(previousInput_.held(Button::Ok) || previousInput_.held(Button::Shot));
        if (confirm)
        {
            buildMenu(app);
            mode_ = Mode::Title;
            session_.reset();
        }
    }

    void DemoGame::onFixedUpdate(Application &app, const InputFrame &input, int tick)
    {
        if (!screenshotRequested_ && !screenshotPath_.empty() && tick >= 45)
        {
            screenshotRequested_ = true;
            app.renderer().requestScreenshot(screenshotPath_);
        }
        if (resizeTest_ && smokeTicks_ > 0)
        {
            // Exercises swapchain recreation and the minimised-window path.
            auto *window = static_cast<GLFWwindow *>(app.windowHandle());
            if (window != nullptr)
            {
                if (tick == 90) glfwSetWindowSize(window, 1600, 1000);
                if (tick == 150) glfwIconifyWindow(window);
                if (tick == 210) glfwRestoreWindow(window);
                if (tick == 260) glfwSetWindowSize(window, 1280, 960);
            }
        }
        if (smokeTicks_ > 0 && tick >= smokeTicks_)
        {
            stopRecording(app, true);
            app.quit();
            return;
        }
        switch (mode_)
        {
            case Mode::Title:
                buildMenu(app);
                handleTitleInput(app, input);
                break;
            case Mode::Playing:
                handlePlayingInput(app, input);
                break;
            case Mode::AutoDemo:
            {
                const bool pausePressed =
                        input.held(Button::Pause) && !previousInput_.held(Button::Pause);
                if (pausePressed)
                {
                    pauseGame(app, Mode::AutoDemo);
                    break;
                }
                if (session_ && session_->state() != stg::SessionState::Playing)
                {
                    demoHiScore_ = std::max(demoHiScore_, session_->score());
                    stopRecording(app, true);
                    mode_ = Mode::Result;
                    resultTicks_ = 0;
                    break;
                }
                const InputFrame ai = autoDemoInput();
                if (app.isRecording()) { app.recordInput(ai); }
                session_->tick(ai);
                if (session_->state() != stg::SessionState::Playing)
                {
                    demoHiScore_ = std::max(demoHiScore_, session_->score());
                    stopRecording(app, true);
                    mode_ = Mode::Result;
                    resultTicks_ = 0;
                }
                break;
            }
            case Mode::Replay:
                handleReplayInput(app, input);
                break;
            case Mode::Paused:
                handlePausedInput(app, input);
                break;
            case Mode::Result:
                ++resultTicks_;
                handleResultInput(app, input);
                break;
        }
        previousInput_ = input;
    }

    void DemoGame::renderTitle(Application &app, Renderer2D &renderer, double alpha)
    {
        (void) alpha;
        titleScroll_ += 1.0f;
        const data::ContentDatabase &content = app.content();
        const data::Background *background = content.findBackground("bg_forest");
        render::drawStageBackground(background, app.assets(), renderer, titleScroll_, stg::kPlayfield);

        // Decorative bullet ring so the title screen shows real danmaku rendering.
        const Vec2f center{480.0f, 250.0f};
        for (int i = 0; i < 36; ++i)
        {
            const float angle = kTau * static_cast<float>(i) / 36.0f + titleScroll_ * 0.003f;
            const float radius = 130.0f + std::sin(titleScroll_ * 0.02f + static_cast<float>(i)) * 12.0f;
            renderer.drawCircle(Vec2f{
                                    center.x + std::cos(angle) * radius,
                                    center.y + std::sin(angle) * radius * 0.55f
                                },
                                5.0f, Color{1.0f, 0.3f + 0.4f * (i % 3) / 3.0f, 0.5f, 0.85f}, 12);
        }

        renderer.drawRect(Rect{0.0f, 0.0f, 960.0f, 720.0f}, Color{0.01f, 0.0f, 0.03f, 0.35f});
        const std::string title = "VULKAN STG";
        const std::string subtitle = "SCARLET FOREST";
        const Vec2f titleSize = renderer.measureText(title, 6.0f);
        renderer.drawText(title, Vec2f{(960.0f - titleSize.x) * 0.5f, 90.0f}, 6.0f,
                          Color{1.0f, 0.9f, 1.0f, 1.0f});
        const Vec2f subtitleSize = renderer.measureText(subtitle, 2.0f);
        renderer.drawText(subtitle, Vec2f{(960.0f - subtitleSize.x) * 0.5f, 150.0f}, 2.0f,
                          Color{0.9f, 0.55f, 0.8f, 1.0f});

        const float menuTop = 430.0f;
        for (std::size_t i = 0; i < menu_.size(); ++i)
        {
            const bool selected = static_cast<int>(i) == menuIndex_;
            const Color color = menu_[i].enabled
                                    ? (selected
                                           ? Color{1.0f, 0.85f, 0.4f, 1.0f}
                                           : Color{0.85f, 0.85f, 1.0f, 0.9f})
                                    : Color{0.4f, 0.4f, 0.5f, 0.7f};
            const Vec2f size = renderer.measureText(menu_[i].label, 2.5f);
            const float x = (960.0f - size.x) * 0.5f;
            const float y = menuTop + static_cast<float>(i) * 46.0f;
            renderer.drawText(menu_[i].label, Vec2f{x, y}, 2.5f, color);
            if (selected) { renderer.drawText(">", Vec2f{x - 34.0f, y}, 2.5f, Color{1.0f, 0.85f, 0.4f, 1.0f}); }
        }

        renderer.drawText("Arrows/WASD move   Z shot/dialogue   X bomb   Shift focus", Vec2f{180.0f, 650.0f},
                          1.0f, Color{0.8f, 0.8f, 0.95f, 0.85f});
        renderer.drawText("Esc pause   Enter confirm   Backspace back", Vec2f{180.0f, 672.0f}, 1.0f,
                          Color{0.7f, 0.7f, 0.85f, 0.7f});
        const std::string version = "vstg_engine demo  |  v1.0.0";
        renderer.drawText(version, Vec2f{18.0f, 698.0f}, 1.0f, Color{0.6f, 0.6f, 0.8f, 0.7f});
        if (demoHiScore_ > 0)
        {
            renderer.drawText("HI " + formatScore(static_cast<std::uint64_t>(demoHiScore_)),
                              Vec2f{800.0f, 698.0f}, 1.0f, Color{0.9f, 0.8f, 1.0f, 0.8f});
        }
    }

    void DemoGame::renderGame(Application &app, Renderer2D &renderer)
    {
        if (session_) { render::drawSession(*session_, app.content(), app.assets(), renderer, true, true); }
    }

    void DemoGame::renderOverlays(Application &app, Renderer2D &renderer)
    {
        (void) app;
        if (mode_ == Mode::AutoDemo)
        {
            renderer.drawText("AUTO DEMO", Vec2f{18.0f, 78.0f}, 1.0f, Color{1.0f, 0.8f, 0.4f, 0.9f});
        }
        if (mode_ == Mode::Replay)
        {
            const bool blink = (replayPlayer_.cursor() / 15) % 2 == 0;
            renderer.drawText("REPLAY", Vec2f{18.0f, 78.0f}, 2.0f,
                              blink ? Color{1.0f, 0.4f, 0.6f, 1.0f} : Color{1.0f, 0.4f, 0.6f, 0.55f});
            const std::string frame = "frame " + std::to_string(replayPlayer_.cursor()) + " / " +
                                      std::to_string(replayPlayer_.frameCount());
            renderer.drawText(frame, Vec2f{18.0f, 100.0f}, 1.0f, Color{0.9f, 0.8f, 1.0f, 0.8f});
            renderer.drawText("Esc: restart replay   Backspace: title", Vec2f{18.0f, 118.0f}, 1.0f,
                              Color{0.7f, 0.7f, 0.9f, 0.7f});
        }
        if (mode_ == Mode::Playing && app.isRecording())
        {
            renderer.drawText("REC", Vec2f{900.0f, 78.0f}, 1.0f, Color{1.0f, 0.35f, 0.35f, 0.9f});
        }
        if ((mode_ == Mode::Playing || mode_ == Mode::AutoDemo) && session_ &&
            session_->state() == stg::SessionState::StageClear && !screenshotTaken_)
        {
            screenshotTaken_ = true;
            app.renderer().requestScreenshot("screenshots/stage1_clear.png");
        }
    }

    void DemoGame::renderPauseMenu(Application &app, Renderer2D &renderer)
    {
        (void) app;
        renderer.drawRect(Rect{0.0f, 0.0f, 960.0f, 720.0f}, Color{0.0f, 0.0f, 0.0f, 0.55f});
        const std::string title = "PAUSED";
        const Vec2f titleSize = renderer.measureText(title, 4.0f);
        renderer.drawText(title, Vec2f{(960.0f - titleSize.x) * 0.5f, 260.0f}, 4.0f,
                          Color{1.0f, 0.9f, 1.0f, 1.0f});
        const char *options[] = {"Z  resume", "X  restart stage", "Backspace  quit to title"};
        for (int i = 0; i < 3; ++i)
        {
            const Vec2f size = renderer.measureText(options[i], 2.0f);
            renderer.drawText(options[i], Vec2f{(960.0f - size.x) * 0.5f, 360.0f + i * 44.0f}, 2.0f,
                              Color{0.85f, 0.85f, 1.0f, 0.9f});
        }
    }

    void DemoGame::renderResult(Application &app, Renderer2D &renderer)
    {
        renderer.drawRect(Rect{0.0f, 0.0f, 960.0f, 720.0f}, Color{0.0f, 0.0f, 0.0f, 0.45f});
        const bool cleared = session_ && session_->state() == stg::SessionState::StageClear;
        const std::string title = cleared ? "STAGE CLEAR" : "GAME OVER";
        const Vec2f titleSize = renderer.measureText(title, 4.0f);
        renderer.drawText(title, Vec2f{(960.0f - titleSize.x) * 0.5f, 240.0f}, 4.0f,
                          cleared ? Color{0.6f, 1.0f, 0.8f, 1.0f} : Color{1.0f, 0.45f, 0.55f, 1.0f});
        if (session_)
        {
            const std::string score = "SCORE " + formatScore(static_cast<std::uint64_t>(session_->score()));
            const Vec2f size = renderer.measureText(score, 2.0f);
            renderer.drawText(score, Vec2f{(960.0f - size.x) * 0.5f, 320.0f}, 2.0f, Color::White);
            const std::string extra = "GRAZE " + std::to_string(session_->graze()) + "   POWER " +
                                      std::to_string(session_->power());
            const Vec2f extraSize = renderer.measureText(extra, 1.0f);
            renderer.drawText(extra, Vec2f{(960.0f - extraSize.x) * 0.5f, 356.0f}, 1.0f,
                              Color{0.85f, 0.85f, 1.0f, 0.9f});
        }
        const std::string hint = resultTicks_ > 45
                                     ? "Press Z / Enter for the title screen"
                                     : "Recording saved...";
        const Vec2f hintSize = renderer.measureText(hint, 1.0f);
        renderer.drawText(hint, Vec2f{(960.0f - hintSize.x) * 0.5f, 470.0f}, 1.0f,
                          Color{0.8f, 0.8f, 0.95f, 0.85f});
        if (!screenshotTaken_)
        {
            screenshotTaken_ = true;
            app.renderer().requestScreenshot(cleared
                                                 ? "screenshots/stage1_clear.png"
                                                 : "screenshots/game_over.png");
        }
    }

    void DemoGame::onRender(Application &app, Renderer2D &renderer, double alpha)
    {
        switch (mode_)
        {
            case Mode::Title:
                renderTitle(app, renderer, alpha);
                break;
            case Mode::Playing:
            case Mode::AutoDemo:
            case Mode::Replay:
            case Mode::Paused:
            case Mode::Result:
                renderGame(app, renderer);
                if (mode_ == Mode::Paused) { renderPauseMenu(app, renderer); } else if (mode_ == Mode::Result)
                {
                    renderResult(app, renderer);
                } else { renderOverlays(app, renderer); }
                break;
        }
    }

    void DemoGame::onShutdown(Application &app) { stopRecording(app, true); }
} // namespace

int main(int argc, char **argv)
{
    AppConfig config;
    config.title = "Vulkan STG Demo";
    config.windowWidth = 1280;
    config.windowHeight = 960;
    config.logicalWidth = 960;
    config.logicalHeight = 720;
    config.vsync = true;
    config.validation = true;

    std::string screenshotPath;
    int smokeTicks = 0;
    bool resizeTest = false;
    bool keepTitle = false;
    std::string replayPath;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--content") == 0 && i + 1 < argc) { config.contentRoot = argv[++i]; } else if (
            std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) { screenshotPath = argv[++i]; } else if (
            std::strcmp(argv[i], "--smoke") == 0)
        {
            smokeTicks = 240;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <=
                '9') { smokeTicks = std::max(1, std::atoi(argv[++i])); }
        } else if (std::strcmp(argv[i], "--resize-test") == 0) { resizeTest = true; } else if (
            std::strcmp(argv[i], "--show-title") == 0) { keepTitle = true; } else if (
            std::strcmp(argv[i], "--replay") == 0 && i + 1 < argc) { replayPath = argv[++i]; } else if (
            std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0)
        {
            std::printf("usage: %s [--content <dir>] [--smoke [ticks]] [--screenshot <png>]\n",
                        argv[0]);
            std::printf("  --smoke [ticks]    run the auto demo for N ticks (default 240), then exit\n");
            std::printf("  --screenshot <png> capture a PNG of the first rendered frame\n");
            std::printf("  --resize-test      with --smoke, exercise resize/minimise paths\n");
            std::printf("  --show-title       with --smoke, capture the title screen instead\n");
            std::printf("  --replay <path>    play back a .vstgreplay instead of the menu\n");
            std::printf("  F12                capture vstg_screenshot_<timestamp>.png at any time\n");
            std::printf("  F12                capture vstg_screenshot_<timestamp>.png at any time\n");
            return 0;
        }
    }
#ifdef VSTG_DEMO_DEFAULT_CONTENT_DIR
    if (config.contentRoot.empty())
    {
        std::error_code error;
        const std::filesystem::path fallback = VSTG_DEMO_DEFAULT_CONTENT_DIR;
        if (std::filesystem::is_regular_file(fallback / "game.json", error)) { config.contentRoot = fallback; }
    }
#endif

    try
    {
        Application application(std::move(config),
                                std::make_unique<DemoGame>(screenshotPath, smokeTicks,
                                                           resizeTest, keepTitle, replayPath));
        return application.run();
    } catch (const std::exception &exception)
    {
        std::fprintf(stderr, "fatal: %s\n", exception.what());
        return 1;
    }
}

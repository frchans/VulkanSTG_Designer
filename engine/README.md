> **This component is embedded in [VulkanSTG_Designer](../) 2.0.**
> The Designer builds it as part of one superproject and links it directly;
> see [docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md) and
> [docs/OPERATION_MANUAL.md](../docs/OPERATION_MANUAL.md) for the current design.

# VulkanSTG Engine

A compact, installable **C++17** shooting-game (STG) engine for Vulkan 1.1+ with
a deterministic 60 Hz simulation, data-driven content, and a replay-first input
model. It is the runtime library behind the Vulkan STG toolchain (Danmaku Editor,
Stage Editor and the demo game) and contains **no** SFML/SDL/Godot/Cocos/bgfx:
rendering is a purpose-built 2D Vulkan renderer, and GLFW is used only for the
window, keyboard and Vulkan surface.

| Title screen                         | Gameplay                                   | Editor host (ImGui)                                       |
|--------------------------------------|--------------------------------------------|-----------------------------------------------------------|
| ![Title](docs/screenshots/title.png) | ![Gameplay](docs/screenshots/gameplay.png) | ![ToolApplication](docs/screenshots/tool_application.png) |

## Targets

| CMake target           | Alias                | Contents                                                                                                                                      | Dependencies                          |
|------------------------|----------------------|-----------------------------------------------------------------------------------------------------------------------------------------------|---------------------------------------|
| `vstg_core`            | `vstg::core`         | math, RNG, CRC32, JSON content database, replay codec, deterministic STG simulation                                                           | none (no Vulkan/GLFW)                 |
| `vstg_engine`          | `vstg::engine`       | Vulkan 2D renderer, GLFW window/input, sprite batching, bitmap font, asset manager, `Application` game host, `GameRenderer`, `DanmakuPreview` | Vulkan, GLFW                          |
| `vstg_engine_tools`    | `vstg::engine_tools` | optional Vulkan + GLFW + Dear ImGui editor host (`ToolApplication`, `tools::ui`)                                                              | `vstg_engine`, vendored ImGui 1.91.9b |
| `vstg_engine_demo`     | —                    | reference demo executable (menu, playable stage, auto-demo, HUD, replay record/playback, screenshots)                                         | `vstg_engine`                         |
| `vstg_core_tests`      | —                    | ctest suite for CRC/replay/content/simulation determinism (no display needed)                                                                 | `vstg_core`                           |
| `vstg_engine_tests`    | —                    | ctest suite for `DanmakuPreview` stepping/integration/restart (no display needed)                                                             | `vstg_engine`                         |
| `vstg_tools_link_test` | —                    | ctest link/compile test for `vstg_engine_tools` + ImGui headers                                                                               | `vstg_engine_tools`                   |

The public headers under `include/vstg/` are the contract used by the two editor
applications. Raw Vulkan types never appear in them; `Renderer2D` and
`AssetManager` are pimpl facades created by `Application` / `ToolApplication`.

## Requirements

|            | Minimum                                                                                                                    |
|------------|----------------------------------------------------------------------------------------------------------------------------|
| Compiler   | C++17 (AppleClang 14+, GCC 11+, MSVC 19.3+ / VS 2022)                                                                      |
| CMake      | 3.20                                                                                                                       |
| Build tool | Ninja recommended, Make/Visual Studio work                                                                                 |
| GPU API    | Vulkan 1.1 loader + headers; **macOS needs MoltenVK**                                                                      |
| Window     | GLFW 3.3+ (system package preferred; 3.4 fetched automatically if missing)                                                 |
| Optional   | `glslc`/`glslangValidator` only when regenerating embedded SPIR-V; Python 3 + Pillow only when regenerating the sample art |

Everything needed at runtime is vendored in `third_party/` (stb_image,
nlohmann/json, Dear ImGui, a BSD 5x7 bitmap font); no network access is needed
for a normal build. See [third_party/README.md](third_party/README.md) for
provenance and licences.

## Building

All commands are out-of-tree; a build tree inside the repository is ignored by
`.gitignore`. `-DCMAKE_PREFIX_PATH` is only needed when the packages are not in a
default CMake search path (Homebrew and vcpkg users will need it).

### macOS (Homebrew, MoltenVK)

```sh
brew install cmake ninja glfw vulkan-headers vulkan-loader molten-vk
# optional, only for regenerating shaders/assets:
brew install shaderc python3
# optionally: brew install vulkan-validationlayers

cmake -S VulkanSTG_Engine -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH="$(brew --prefix)"
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/vstg_engine_demo
```

MoltenVK's ICD is installed by Homebrew and found by the loader automatically in
normal shells. If Vulkan reports no devices, point `VK_ICD_FILENAMES` at
`$(brew --prefix)/etc/vulkan/icd.d/MoltenVK_icd.json`.

### Linux

```sh
sudo apt install cmake ninja-build build-essential libglfw3-dev libvulkan-dev \
                 vulkan-tools glslc
# Fedora: sudo dnf install cmake ninja-build glfw-devel vulkan-loader-devel vulkan-headers glslc
# Arch:   sudo pacman -S cmake ninja glfw vulkan-icd-loader vulkan-headers shaderc

cmake -S VulkanSTG_Engine -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/vstg_engine_demo
```

### Windows (Visual Studio 2022 + Vulkan SDK)

1. Install the [LunarG Vulkan SDK](https://vulkan.lunarg.com/sdk/home)
   (sets `VULKAN_SDK`; the engine's CMake uses it as a search hint).
2. Install GLFW with vcpkg (`vcpkg install glfw3:x64-windows`) or let CMake fetch
   GLFW 3.4 (`-DVSTG_FETCH_DEPS=ON`, the default).
3. Configure/build:

```bat
cmake -S VulkanSTG_Engine -B build -G "Visual Studio 17 2022" -A x64 ^
      -DCMAKE_PREFIX_PATH=C:\vcpkg\installed\x64-windows
cmake --build build --config Release -j
ctest --test-dir build -C Release --output-on-failure
build\Release\vstg_engine_demo.exe
```

### CMake options

| Option                 | Default (top-level) | Meaning                                                   |
|------------------------|---------------------|-----------------------------------------------------------|
| `VSTG_BUILD_TOOLS`     | `ON`                | Build the ImGui editor host library (`vstg_engine_tools`) |
| `VSTG_BUILD_EXAMPLES`  | `ON`                | Build `vstg_engine_demo` (+ the tool-host smoke example)  |
| `VSTG_BUILD_TESTS`     | `ON`                | Build the CTest suite                                     |
| `VSTG_INSTALL`         | `ON`                | Generate install rules for the engine package             |
| `VSTG_BUILD_SHARED`    | `OFF`               | Build shared libraries instead of static                  |
| `VSTG_USE_SYSTEM_DEPS` | `ON`                | Prefer system GLFW over FetchContent                      |
| `VSTG_FETCH_DEPS`      | `ON`                | Allow the GLFW FetchContent fallback                      |

When consumed with `add_subdirectory()`, tools/examples/tests/install default to
`OFF`; the editors explicitly enable tools:

```cmake
set(VSTG_BUILD_TOOLS ON CACHE BOOL "" FORCE)
set(VSTG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(VSTG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${VSTG_ENGINE_DIR}" "${CMAKE_BINARY_DIR}/vstg_engine")
target_link_libraries(my_editor PRIVATE vstg::engine_tools)
```

Setting normal variables before `add_subdirectory()` also works (the Engine does
not create cache entries in the parent scope). External dependencies are found
with normal `find_package(Vulkan)` / `find_package(glfw3 CONFIG)` (Homebrew,
vcpkg, distro packages); GLFW 3.4 is fetched only if not found and fetching is
allowed.

### Install / find_package

```sh
cmake --install build --prefix /opt/vstg-engine   # or any prefix
```

```cmake
find_package(VulkanSTGEngine 1.0 CONFIG REQUIRED)
target_link_libraries(my_game PRIVATE vstg::core vstg::engine)
# editor:
target_link_libraries(my_editor PRIVATE vstg::engine vstg::engine_tools)
```

Installed targets are namespaced (`vstg::core`, `vstg::engine`,
`vstg::engine_tools`); when built with `VSTG_BUILD_TOOLS=ON`, ImGui headers are
installed under `<prefix>/include/imgui` and exposed transitively, so editors can
`#include <imgui.h>` and `#include <vstg/tools/ToolApplication.hpp>` with no
extra include directories. The package expects the same system GLFW it was
configured against (install GLFW or use the `add_subdirectory()` route for a
fully self-contained build).

## Using the engine in a game

Implement `vstg::Game` and hand it to `vstg::Application`. The host owns the
window, Vulkan device, content database, asset cache, fixed-timestep loop and
replay helpers; the game only simulates and draws.

```cpp
#include <memory>
#include "vstg/app/Application.hpp"
#include "vstg/render/GameRenderer.hpp"
#include "vstg/stg/Simulation.hpp"

class MyGame final : public vstg::Game {
public:
    bool onStart(vstg::Application& app, std::string& error) override {
        // Content is already loaded from AppConfig::contentRoot/game.json.
        session_ = std::make_unique<vstg::stg::GameSession>(
            app.content(), vstg::stg::SessionConfig{"reimu", "stage1"});
        std::string replayError;
        app.startReplayRecording("replays/run.vstgreplay", session_->config().seed, &replayError);
        return true;
    }
    void onFixedUpdate(vstg::Application& app, const vstg::InputFrame& input, int) override {
        if (app.isRecording()) app.recordInput(input);   // persist exactly this tick's input
        if (!session_) return;
        session_->tick(input);
    }
    void onRender(vstg::Application& app, vstg::Renderer2D& renderer, double) override {
        if (!session_) return;
        vstg::render::drawSession(*session_, app.content(), app.assets(), renderer,
                                  /*drawHud=*/true, /*drawDialogue=*/true);
    }
    void onShutdown(vstg::Application& app) override {
        if (app.isRecording()) app.stopReplayRecording(nullptr);
    }
private:
    std::unique_ptr<vstg::stg::GameSession> session_;
};

int main() {
    vstg::AppConfig config;
    config.title = "My STG";
    config.contentRoot = "content";  // folder containing game.json
    config.logicalWidth = 960;
    config.logicalHeight = 720;
    vstg::Application app(config, std::make_unique<MyGame>());
    return app.run();
}
```

`AppConfig::contentRoot` may be left empty: the host probes
`$VSTG_CONTENT_DIR`, `content/` next to the executable, then repository-relative
`assets/content` locations (the demo target also gets a compile-time source-tree
fallback). CMake copies `assets/content` next to `vstg_engine_demo` after build.

Key services: `Application::content()` (`data::ContentDatabase`), `assets()`
(`AssetManager`), `renderer()` (`Renderer2D`), `currentTick()`, `reloadContent()`,
`startReplayRecording()` / `recordInput()` / `stopReplayRecording()`,
`windowHandle()` (opaque GLFW handle for platform tweaks).

## Editor host (`vstg_engine_tools`)

```cpp
#include <imgui.h>
#include "vstg/tools/ToolApplication.hpp"

class MyEditor final : public vstg::tools::ToolApplication {
public:
    MyEditor() : ToolApplication(vstg::tools::ToolConfig{}) {}
protected:
    void onStart() override { openContent("assets/content"); }
    void onUi(double dt) override {
        ImGui::Begin("My Editor"); ImGui::Text("Hello, %.1f fps", 1.0 / dt); ImGui::End();
        // Tell the host which logical scene rectangle remains visible behind panels.
        setPreviewRect(rectOfSceneLeftUncoveredByPanels);
    }
    void onRender(vstg::Renderer2D& renderer, double) override {
        preview_.render(renderer, assets(), screenMapping().currentLogicalPreview());
    }
private:
    vstg::preview::DanmakuPreview preview_;
};
int main(int argc, char** argv) {
    MyEditor editor;
    return editor.run(argc, argv);   // handles --content, --screenshot, --frames
}
```

* The host creates the GLFW window, Vulkan device/swapchain, `Renderer2D`,
  `AssetManager`, `ContentDatabase` and ImGui context; scenes are drawn first and
  ImGui panels are composited over the same render pass.
* CLI inherited by every tool: `--content <dir>`, `--screenshot <png>`,
  `--frames <n>` (frames before capture, default 8; without `--screenshot` it
  quits after N frames), plus `F12` for an ad-hoc
  `vstg_screenshot_<timestamp>.png`. Screenshots are captured through
  `Renderer2D::requestScreenshot()` (Vulkan readback), no OS permission needed.
* `screenMapping()` converts between the letterboxed 960×720 logical scene and
  the native window/ImGui pixel space; `setPreviewRect()` records the logical
  region left uncovered by editor panels.
* `openContent()` / `reloadContent()` load and reload loose content at runtime and
  fire `onContentReloaded()`.

## Demo

```sh
./build/vstg_engine_demo                 # title menu (Start / Auto Demo / Replay / Quit)
./build/vstg_engine_demo --smoke 300     # auto-demo for 300 ticks, then exit 0
./build/vstg_engine_demo --smoke 90 --show-title --screenshot title.png
./build/vstg_engine_demo --replay replays/last.vstgreplay --smoke 120
./build/vstg_engine_demo --content /path/to/content
```

Controls: arrows/WASD move, `Z` shot/advance dialogue, `X` bomb, `Shift` focus,
`Esc` pause, `Enter` confirm, `Backspace` back, `F12` screenshot.
Recording continues during play/auto-demo and is written to `replays/last.vstgreplay`;
the menu can play it back through the deterministic replay player.

## Content authoring

Content is UTF-8 JSON with a top-level `"formatVersion": 1` and stable ids. The
canonical schema lives in [`../docs/ASSET_FORMATS.md`](../docs/ASSET_FORMATS.md);
the engine mirrors it exactly in `vstg::data::Types`.

```
assets/content/
  game.json
  characters/<id>.json      # reimu
  backgrounds/<id>.json     # bg_forest
  dialogue/<id>.json        # stage1_intro, boss_intro
  danmaku/<id>.json         # aimed_basic, spiral_orbs, arrow_storm, finale
  stages/<id>.json          # stage1
  textures/*.png            # named by file stem, e.g. player_reimu.png
```

`data::ContentDatabase` loads, validates and saves all documents; unknown fields
are ignored, arbitrary non-content JSON in the root is skipped, and malformed
documents are reported with `file:line,column` context while loading continues.
Editors mutate the structs and call `savePattern/saveStage/...` (atomic
temp-file + rename, directories created on demand) plus `saveAll()`.
`makeDefaultPattern/Stage/Dialogue` provide valid starting documents.

The sample art is 100% original and generated by
`python3 tools/generate_assets.py` (Pillow); total payload is ~113 KiB for 13
PNGs. No Touhou Project assets are included. Shaders live in `shaders/`; their
SPIR-V is committed as embedded C++ arrays (`src/gfx/EmbeddedShaders.cpp`) and
regenerated with `python3 tools/embed_shaders.py` when `glslc` is available.

## Determinism model

* Fixed 60 Hz ticks; wall-clock time only drives presentation (`Application` uses a fixed-step accumulator with capped
  catch-up).
* All randomness comes from a seeded PCG32 owned by `GameSession`
  (`SessionConfig::seed`); replay playback re-seeds identically.
* Per tick order (documented in `src/stg/GameSession.cpp`): dialogue update →
  stage events → player input/shooting/bomb → pending wave spawns → enemy
  movement + pattern emission → boss movement/phases → bullet integration →
  collisions → item pickup.
* Content-space angles are degrees, positive = counter-clockwise from +X; the
  runtime direction is `(cos θ, -sin θ)` because +Y points down.
* Emitters spawn waves at `startTick, startTick+interval, …` up to
  `startTick+duration` (inclusive). `ring` divides the full circle without a
  duplicated wrap bullet; `fan`/`aimed` centre the arc on the base angle;
  `random` samples uniformly in the arc; jitter consumes the session RNG in a
  fixed order (angle jitter, then speed jitter). `loop` restarts all emitters
  when the pattern finishes.
* Dialogue lines auto-advance after `duration` ticks (`0` waits for Z/Enter);
  boss events with a `dialogue` id block the boss entrance until the dialogue
  ends. `GameSession::stateHash()` is a CRC32 over the whole deterministic state
  and is stable across identical seed/content/input sequences.
* `GameSession::tickRate` is fixed by the content manifest (60 in the sample);
  `seekToTick(n)` replays a fresh session with neutral input for stage-editor
  scrubbing.

## Replay format

The codec implements [`../docs/REPLAY_FORMAT.md`](../docs/REPLAY_FORMAT.md):
160-byte header (`VSTGRPLY` magic, version/headerSize, flags, seed, tickRate,
frameCount, difficulty, stageIndex, 32-byte ids, initialScore, payload CRC32,
reserved) followed by 8-byte input records, always little-endian regardless of
host endianness. Invalid magic/version/header size/tick rate/payload size/CRC/
reserved bytes/ids are rejected with clear messages. Helpers:
`replay::encodeReplay`, `loadReplay`, `loadReplayFromMemory`, `saveReplay`,
`Recorder` and `Player`. `Application` provides recording convenience methods (`startReplayRecording`, `recordInput`,
`stopReplayRecording`); the demo records
automatically and can replay its own file. Replays never contain simulation or
GPU state, only seed + inputs, so they are tiny and portable.

## Screenshots

`Renderer2D::requestScreenshot(path)` copies the next successfully presented
frame back through a transfer buffer and writes a PNG with stb_image_write; the
frame readback is synchronous (debug/documentation quality, not a shipping
hot-path). Both hosts bind this to `F12` and to the `--screenshot` CLI flag. The
demo accepts `--screenshot <png>` as well. Captured images mirror the window
content (logical 960×720 letterboxed into the framebuffer).

## Tests

```sh
ctest --test-dir build --output-on-failure
# or run the suites directly:
./build/vstg_core_tests
./build/vstg_core_tests --list
./build/vstg_core_tests --filter GameSession
./build/vstg_engine_tests
./build/vstg_tools_link_test
```

`vstg_core_tests` is display-independent and covers: CRC-32 known vectors and
incrementality; PCG32 determinism; math helpers; enum/string round-trips; replay
layout/round-trip/CRC/endianness and malformed-input rejection; content load,
cross-references, defaults, save/reload round-trip, malformed documents and
legacy root-level files; pattern emission counts/geometry/aim/loop/RNG
determinism; bullet integration/capacity; 1200-tick `GameSession` determinism,
replay-reproduced state hashes, dialogue/stage/boss flow, player mechanics,
bombs/graze and game-over/preview behaviour.

`vstg_engine_tests` runs `DanmakuPreview` headlessly: bullets must actually move
after spawning (pattern emission + `BulletSystem` integration), pattern swaps
clear stale bullets, aimed/target toggling, play/pause/speed, restart-after-finish
semantics (restart only once the last bullet has left the field), and
lifetime/culling behaviour.

With validation layers installed, `Application`/`ToolApplication` enable
`VK_LAYER_KHRONOS_validation` when present and build with the MoltenVK
portability instance flags; a missing validation layer is a warning, never a
hard failure. The demo and tool-host smoke tests run validation-clean on macOS (MoltenVK), including swapchain resize
and minimise/restore.

## Architecture at a glance

```
include/vstg/          installed public headers (frozen editor contract)
src/core/             CRC32, logging, input merge
src/data/             JSON content database + enum helpers (nlohmann/json private)
src/replay/           replay codec, recorder, player
src/stg/              BulletSystem, PatternRuntime, GameSession (deterministic)
src/gfx/              Vulkan context, Renderer2D batching, textures, font, assets
src/app/              GLFW window/input + Application game loop/replay helpers
src/render/           GameRenderer (background/HUD/dialogue/bullet rendering)
src/preview/          DanmakuPreview (editor preview widget)
src/tools/            ToolApplication (Vulkan+GLFW+ImGui host) + UI helpers
shaders/              GLSL + generator; embedded SPIR-V committed
assets/content/       sample game, characters, patterns, stage, dialogue, PNGs
examples/             demo game and tool-host smoke example
tests/                self-contained test harness + suites
third_party/          vendored stb, nlohmann/json, Dear ImGui, 5x7 font
```

## Known limitations / follow-ups

* Audio is out of scope (no music/SFX playback yet).
* The renderer is 2D-only, with one window/device per process. No MSAA; the
  smooth look comes from anti-aliased built-in textures and a linear sampler.
* Textures have no mipmaps and PNG decode is synchronous at load time; lazy
  loads during gameplay stall the graphics queue by design (safe, simple).
* `AssetManager::clearCache()` only clears name lookups; GPU textures live until
  the renderer shuts down (documented memory trade-off for handle stability).
* `GameSession::seekToTick()` re-simulates from tick 0 with neutral input, so
  scrubbing a 5400-tick stage costs O (ticks); fine for editor scrubbing, not for
  per-frame seeking at huge stage lengths.
* `DanmakuPreview::setPattern()` always restarts the simulation (`preserveRunningState` preserves the play flag);
  editors may throttle
  pattern updates while dragging, or future versions can add state-preserving
  hot reload.
* The replay format has no JSON sidecar writer yet (format allows one; tools may
  add it).
* Gamepad devices are not mapped to `InputFrame` (the axis fields and
  `mergeInput()` are ready for a platform mapping layer).
* Screenshot readback commands a full device wait (fine for docs/CI, not for
  real-time capture).
* The installed CMake package expects system Vulkan/GLFW to be findable by the
  consumer (use `add_subdirectory()` for a fully vendored build).

## Licence

The engine is MIT licensed; see [LICENSE](LICENSE). Vendored dependencies retain
their own licences — see [third_party/README.md](third_party/README.md). The
sample textures are procedurally generated original art, not Touhou Project
assets.

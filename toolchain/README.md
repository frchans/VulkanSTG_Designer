> **This component is embedded in [VulkanSTG_Designer](../) 2.0.**
> The Designer builds it as part of one superproject and links it directly;
> see [docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md) and
> [docs/OPERATION_MANUAL.md](../docs/OPERATION_MANUAL.md) for the current design.

# VulkanSTG_Designer toolchain — `vstg`

A production-quality, reusable **C++17 build-toolchain library and CLI** for the
VulkanSTG ecosystem. It packs content into `.vstgpack` archives, validates the
versioned content JSON (schema **v2**, with transparent v1 migration), inspects
and verifies `.vstgreplay` files, compiles GLSL to SPIR-V, computes CRC-32 and **generates complete, self-building,
directly-openable game projects**.

The project is completely **standalone**: it depends only on the C++17 standard
library (nlohmann/json is vendored for offline builds). It does not include,
link, or require the Engine, the Designer (Qt) or any template repository at
build time, and it needs no GUI, network or external process library.

* **CMake project:** `vstg_toolchains`
* **Library target:** `vstg_toolchains` (exported as `vstg::toolchains`)
* **CLI:** `vstg`
* **Version:** 2.0.0 (`VSTG_TOOLCHAINS_VERSION`)
* **Formats:** content schema **v2** (reads v1), `.vstgpack` v1,
  `.vstgreplay` v1, project manifest v1 (`project.vstg.json`)
* **License:** MIT (see [LICENSE](LICENSE))

The content schema is defined by the engine's
`engine/include/vstg/data/Types.hpp`; the content directory layout is documented
in `engine/include/vstg/data/ContentDatabase.hpp`. This tool validates and
generates exactly that model.

---

## Contents

1. [Features](#features)
2. [Requirements](#requirements)
3. [Build and test](#build-and-test)
4. [Install and consume (CMake)](#install-and-consume-cmake)
5. [Library usage](#library-usage)
6. [Project generator](#project-generator)
7. [CLI reference](#cli-reference)
8. [Exit codes](#exit-codes)
9. [Content schema v2](#content-schema-v2)
10. [Format implementation notes](#format-implementation-notes)
11. [Validation rules and diagnostic codes](#validation-rules-and-diagnostic-codes)
12. [Tests](#tests)
13. [Repository layout](#repository-layout)
14. [Cross-platform notes](#cross-platform-notes)
15. [Maintenance and release guide](#maintenance-and-release-guide)

---

## Features

| Area                | Library component                                     | CLI command                                                | What it does                                                                                                                                                                                                                                                                                                        |
|---------------------|-------------------------------------------------------|------------------------------------------------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Project generation  | `ProjectGenerator` / `generateProject()`              | `init`                                                     | Creates a complete standalone game project: `project.vstg.json`, schema-v2 `Content/` (every document type + starter PNG art and WAV music), runnable `Source/` C++17 game, `CMakeLists.txt` with engine discovery, CMake presets, `scripts/build.sh                                                                |.bat` + `scripts/run.sh|.bat`, README, `.gitignore`, optional vendored engine copy. |
| Content packaging   | `PackFile`                                            | `pack`, `unpack`, `list`, `verify`                         | Builds deterministic `.vstgpack` v1 archives with per-entry CRC-32, 4-byte aligned payloads, sorted paths; extracts them traversal-safely; verifies magic/bounds/CRC/paths.                                                                                                                                         |
| Content validation  | `ContentValidator`                                    | `validate`                                                 | Schema, type, range, enum, duplicate-id, orphan-file and cross-file reference checks for schema-v2 (and legacy v1) content: game, project manifest, characters, backgrounds, dialogue, danmaku, stages, screens, stories, fonts, audio, bullet shapes/motions/lasers/advanced bullets, spell cards and game config. |
| Replays             | `ReplayFile`                                          | `replay inspect`, `replay verify`, `replay create-fixture` | Reads/writes the exact 160-byte header + 8-byte input records, validates all invariants and CRC, prints flags/duration/button statistics.                                                                                                                                                                           |
| Shaders             | `ShaderCompiler`                                      | `shader`                                                   | Finds `glslc`/`glslangValidator` (PATH, `$VULKAN_SDK/bin`, `$VSTG_SHADER_COMPILER`), compiles GLSL to SPIR-V via a portable subprocess call, optionally emits a `constexpr unsigned char[]` C++ header.                                                                                                             |
| Content scaffolding | `ProjectScaffold`                                     | — (superseded by `init`)                                   | The original minimal v1 content-tree scaffold. Kept for API compatibility; new projects should use `ProjectGenerator`.                                                                                                                                                                                              |
| Utilities           | `Crc32`, `DiagnosticReport`, path/string/file helpers | `crc32`                                                    | CRC-32/IEEE, diagnostics, traversal-safe path handling, UTF-8 checks, glob matching.                                                                                                                                                                                                                                |

Everything is usable from C++ directly; the CLI is a thin layer over the same
public API.

## Requirements

* A C++17 compiler: MSVC 2019+, GCC 9+, or Clang 10+.
* CMake **3.20** or newer (3.21+ recommended).
* Optional, only for `vstg shader`: `glslc` (shaderc / Vulkan SDK) or
  `glslangValidator`. Every other command and the whole test suite works
  without them (the shader test skips gracefully).
* No other system packages. `nlohmann/json` 3.11.3 is vendored in
  [`third_party/`](third_party/README.md) under its MIT license.

Generated projects additionally need the VulkanSTG_Engine source tree, a C++17
compiler, CMake and (recommended) Ninja — all provided by the Designer.

## Build and test

Ninja is recommended but any CMake generator works. From the repository this
toolchain lives in (`VulkanSTG_Designer/toolchain`):

```sh
cmake -S toolchain -B /tmp/vstg_tc_build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build /tmp/vstg_tc_build
ctest --test-dir /tmp/vstg_tc_build --output-on-failure
```

Binaries:

* `build/vstg` — the CLI
* `build/tests/vstg_test_*` — the test executables

The test suite never uses the network or a GUI. The project-generator test
knows where the sibling `engine/` lives (or a path passed with
`-DVSTG_TEST_ENGINE_DIR=...`) and exercises engine vendoring; configuring a
generated project against the engine is opt-in via
`VSTG_TOOLCHAINS_RUN_INTEGRATION=1`.

### Build options

| Option                               | Default          | Meaning                                                                                 |
|--------------------------------------|------------------|-----------------------------------------------------------------------------------------|
| `VSTG_TOOLCHAINS_BUILD_CLI`          | `ON` (top-level) | Build the `vstg` executable.                                                            |
| `VSTG_TOOLCHAINS_BUILD_TESTS`        | `ON` (top-level) | Build and register the CTest suite.                                                     |
| `VSTG_TOOLCHAINS_INSTALL`            | `ON`             | Generate install rules and CMake package files.                                         |
| `VSTG_TOOLCHAINS_WARNINGS_AS_ERRORS` | `OFF`            | Add `-Werror` / `/WX` for this project's targets.                                       |
| `VSTG_TEST_ENGINE_DIR`               | auto             | Engine source tree used by project-generator tests (auto-detected from `../../engine`). |
| `BUILD_SHARED_LIBS`                  | `OFF`            | Build `vstg_toolchains` as a shared library.                                            |

When the project is added with `add_subdirectory()`, tests default to `OFF` and
the CLI to `OFF`; the library is always built.

### Platform notes

**Windows (MSVC, multi-config generator):**

```bat
cmake -S toolchain -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
build\Release\vstg.exe version
```

**Linux (GCC/Clang):**

```sh
cmake -S toolchain -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

**macOS (Homebrew toolchain):**

```sh
cmake -S toolchain -B build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_MAKE_PROGRAM="$(command -v ninja)" \
      -DCMAKE_CXX_COMPILER="$(command -v clang++)"
cmake --build build
ctest --test-dir build --output-on-failure
```

## Install and consume (CMake)

```sh
cmake --install build --prefix /path/to/prefix
```

Installed layout:

```
<prefix>/bin/vstg
<prefix>/include/vstg/toolchains/*.hpp
<prefix>/lib/libvstg_toolchains.a          (or .so/.dylib with BUILD_SHARED_LIBS=ON)
<prefix>/lib/cmake/vstg_toolchains/vstg_toolchainsConfig.cmake
<prefix>/lib/cmake/vstg_toolchains/vstg_toolchainsConfigVersion.cmake
<prefix>/lib/cmake/vstg_toolchains/vstg_toolchainsTargets.cmake
<prefix>/share/doc/vstg_toolchains/{LICENSE,README.md}
```

Consume it from any CMake project:

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_tool LANGUAGES CXX)

find_package(vstg_toolchains 2.0 CONFIG REQUIRED)
add_executable(my_tool main.cpp)
target_link_libraries(my_tool PRIVATE vstg::toolchains)
```

The build tree is also consumable (`-DCMAKE_PREFIX_PATH=<build-dir>`; the
generated config and targets file are written there). The package uses
`SameMajorVersion` compatibility.

## Library usage

All public headers live in `include/vstg/toolchains/`. Failure paths throw
`vstg::toolchains::Error`, which carries an `ErrorKind` category that embedders
can map to process exit codes; content/report-style checks return
`DiagnosticReport` / `ValidationReport` values instead so one run can report
every issue. The Designer-facing project generator additionally offers a
non-throwing entry point.

### Generating a project (Designer API, never throws)

```cpp
#include <vstg/toolchains/project_generator.hpp>

using namespace vstg::toolchains;

ProjectGenerationOptions options;
options.directory = "/work/projects/my_game";
options.name = "My Game";
options.engineSourceDir = "/path/to/VulkanSTG_Engine";
options.vendorEngine = true;   // copy the engine into vendor/VulkanSTG_Engine
options.overwrite = false;

const ProjectGenerationResult result = generateProject(options);
if (!result.ok) {
    // result.error explains why; result.createdFiles is empty
}
```

### Generating a project (rich, throwing API)

```cpp
ProjectSpec spec;
spec.name = "My Game";
spec.directory = "/work/projects/my_game";
spec.locales = {"en", "zh-CN", "zh-TW", "ja", "ko"};
spec.engineSourceDir = "/path/to/VulkanSTG_Engine";
spec.vendorEngine = false;

const ProjectOutput output = ProjectGenerator::generate(spec);
// output.projectId (UUID v4), output.gameId, output.executableName,
// output.files (every generated file), output.contentRoot, ...
```

The generated project is directly openable by the Designer (`project.vstg.json`
at its root) and builds on its own:

```sh
cd my_game
./scripts/build.sh            # POSIX; builds into Builds/debug
scripts\build.bat             # Windows
./scripts/run.sh              # build + run
```

or manually:

```sh
cmake -S . -B Builds/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DVSTG_ENGINE_DIR=/path/to/VulkanSTG_Engine
cmake --build Builds/debug
```

Engine discovery order in the generated `CMakeLists.txt`:

1. `-DVSTG_ENGINE_DIR=<path>`
2. `$ENV{VSTG_ENGINE_DIR}`
3. the recorded path in `cmake/ProjectDefaults.cmake`
4. `<project>/vendor/VulkanSTG_Engine` (vendored engine copy)

See the generated project's `README.md` (and the [Project generator](#project-generator)
section) for the full layout and game flow.

### Validating content

```cpp
#include <vstg/toolchains/content_validator.hpp>

ContentValidationOptions options;
options.strictWarnings = true;  // warnings fail validation
options.checkTextureReferences = true;

const ContentValidator validator(options);
const ValidationReport report = validator.validate("projects/my_game");  // project folder
// or validator.validate("projects/my_game/Content") for a bare content root
if (!report.valid()) {
    std::cerr << report.toText();              // human readable
    std::cerr << report.toJson();              // machine readable
    return 1;
}
```

`validate()` accepts a project folder (containing `project.vstg.json`), a
content root (containing `game.json`) or a single JSON document.

### Packing and verifying content

```cpp
#include <vstg/toolchains/pack_file.hpp>
#include <vstg/toolchains/error.hpp>

using namespace vstg::toolchains;

PackFile::BuildOptions options;
options.excludePatterns = {"*.md", "raw/**"};

const PackFile pack = PackFile::buildFromDirectory("content", options);
pack.save("build/content.vstgpack");

const PackFile loaded = PackFile::load("build/content.vstgpack");
if (!loaded.verify().ok()) { /* CRC failure */ }
loaded.unpackTo("build/unpacked");

for (const PackFile::Entry& entry : loaded.entries()) {
    // entry.path, entry.size, entry.offset, entry.crc32
}
```

`buildFromDirectory()` skips symlinks, sorts entries by path, and produces
byte-identical output for identical input. `parse()` / `verifyFile()` are useful
for in-memory and reporting workflows; `verifyFile()` never throws for malformed
input but returns a report instead.

### Inspecting and creating replays

```cpp
#include <vstg/toolchains/replay_file.hpp>

const ReplayFile replay = ReplayFile::load("run.vstgreplay");
const DiagnosticReport report = replay.verify();
std::cout << replay.toJson();          // header + stats + validation
```

`serialize()` always writes version 1, a 160-byte header, `frameCount =
inputs.size()`, zero reserved bytes and a recomputed payload CRC-32. Ids longer
than 32 bytes, embedded NULs, invalid UTF-8 and non-zero input reserved bits are
rejected.

### Compiling shaders

```cpp
#include <vstg/toolchains/shader_compiler.hpp>

const ShaderCompiler compiler = ShaderCompiler::detect();  // throws nothing
if (!compiler.available()) {
    // install glslc or glslangValidator; or set VSTG_SHADER_COMPILER
}

ShaderCompileOptions options;
options.outputPath = "build/triangle.vert.spv";
options.embedHeaderPath = "build/triangle_vert.hpp";
options.embedName = "triangle_vert";
const ShaderCompileResult result = compiler.compile("shaders/triangle.vert", options);
```

### CRC-32 and helpers

```cpp
#include <vstg/toolchains/crc32.hpp>
const std::uint32_t crc = crc32(bytes.data(), bytes.size());  // IEEE, empty == 0
```

Path helpers (`isSafeRelativePath`, `safeJoin`, `globMatch`,
`normalizeExcludePatterns`, `collectRegularFiles`), string helpers (`isValidUtf8`, `slugify`, `sanitizeIdentifier`, hex
formatting) and atomic
file I/O (`readFileBytes`, `writeFileBytes`) are public as well.

## Project generator

`ProjectGenerator` writes a complete project folder. Nothing in the generated
project references this repository at build time.

```
<project>/
├── project.vstg.json            project manifest (formatVersion 1) - Designer entry point
├── Content/
│   ├── game.json                GameManifest (schema v2) + entry points
│   ├── config/default.json      GameConfig: key bindings, BGM style rules, resolution,
│   │                            game screen layout (preset/playfield/sidebar)
│   ├── stages/stage_01.json     waves + boss + spell-card phases
│   ├── characters/{player,boss}.json
│   ├── backgrounds/bg_night.json
│   ├── danmaku/{pattern_intro,pattern_boss}.json
│   ├── dialogue/{intro,boss_intro}.json
│   ├── bullets/{shapes,motions,lasers,advanced}/*.json
│   ├── spellcards/boss_spell.json
│   ├── screens/{splash,title,main_menu,hud,game_over,ending}.json
│   ├── stories/main_story.json  prologue / departure / epilogue + ending
│   ├── fonts/main_font.json
│   ├── audio/*.json             audio library documents
│   ├── audio/bgm|sfx/*.wav      starter synthesized music and SFX
│   └── textures/*.png           starter procedurally painted art
├── Source/
│   ├── main.cpp                 content-root resolution + vstg::Application
│   ├── GameApp.hpp|.cpp         splash -> title -> menu -> story -> stage -> clear -> ending
│   ├── HudStrings.hpp           localized default sidebar HUD labels
│   └── GameInfo.hpp             generated metadata constants
├── CMakeLists.txt               engine discovery + game executable
├── CMakePresets.json            debug/release presets (Builds/<preset>)
├── cmake/ProjectDefaults.cmake  recorded engine path
├── scripts/build.sh|.bat        self-build entry points, fail loudly
├── scripts/run.sh|.bat          build + run
├── README.md  .gitignore
└── vendor/VulkanSTG_Engine/     optional engine copy (vendorEngine = true)
```

Two content templates are available (`--template <name>`):

* `starter` (default) — the playable vertical slice shown above: gameplay
  documents plus starter PNG/WAV assets.
* `empty` — a blank content tree: `project.vstg.json`, `Content/game.json`,
  `Content/config/default.json`, one gradient background
  (`backgrounds/bg_default.json`), the splash/title boot screens and
  `fonts/main_font.json`. No stage, character, story, dialogue, danmaku, screen
  (beyond the boot pair), audio or binary asset is generated; creators add their
  own content in the Designer and then fill in the config entry points.

The generated game is a real, runnable C++17 program using only public engine
headers: `vstg::Application`, `vstg::Game`, `vstg::stg::GameSession`,
`vstg::data::ContentDatabase`, `vstg::render::drawSession` and
`vstg::audio::AudioEngine` (audio is compiled in when the engine is built with
`VSTG_BUILD_AUDIO=ON`). Its flow is

```
splash -> title -> main menu -> story prologue -> stage (waves + boss + spell cards)
       -> stage clear -> story ending -> ending screen -> title
```

(`empty` projects start at the splash/title screens and stay there until the
entry points exist.)

and everything it shows or plays is resolved from the content:

* **key bindings** come from `Content/config/default.json` (`keyBindings`); the
  host maps physical keys to logical buttons and the binding actions select the
  buttons used by menus and gameplay;
* **BGM style switching** follows the `bgmStyles` rules (`calm`, `battle`,
  `boss`, `spell`) with priorities, fade ticks and `requireFlag` support, plus a
  `styleTags` fallback on audio assets;
* **localized text** resolves through the project locale (`--locale` or the
  manifest's `defaultLocale`) with English fallback;
* **game screen layouts** come from the config's `layout` block (see below);
* `--smoke [ticks]` runs the game loop for a bounded number of ticks and exits
  cleanly, which makes CI/screenshot automation possible without input.

### Game screen layout

The generated `Content/config/default.json` carries a `layout` object (UPGRADE_SPEC §2). Presets (default
`touhou_classic`):

| preset           | canvas   | playfield     | sidebar                    |
|------------------|----------|---------------|----------------------------|
| `full_canvas`    | 960×720  | (0,0,960,720) | hidden                     |
| `touhou_classic` | 1280×720 | (0,0,960,720) | (960,0,320,720)            |
| `touhou_wide`    | 1440×720 | (0,0,960,720) | (960,0,480,720)            |
| `pc98_classic`   | 960×860  | (0,0,960,720) | bottom bar (0,720,960,140) |
| `custom`         | authored | authored      | authored                   |

```json
"layout": {
  "preset": "touhou_classic",
  "playfield": { "x": 0, "y": 0, "width": 960, "height": 720 },
  "sidebarVisible": true,
  "sidebar": { "x": 960, "y": 0, "width": 320, "height": 720 },
  "sidebarColor": [0.06, 0.05, 0.08, 1.0],
  "sidebarTexture": "",
  "sidebarTitle": { "en": "Nightfall", "ja": "夜の訪れ" },
  "hudOverlayScreen": "",
  "drawSidebarHud": true,
  "showFrameBorder": false
}
```

The generated game sizes its canvas/window from `layoutMetrics(layout)` and
renders the game scene inside the playfield (using `Renderer2D::setDrawOffset`),
then paints the sidebar or bottom bar over it so bullets cannot leak into the
sidebar, followed by a default localized sidebar HUD (HI-SCORE, SCORE, LIVES,
BOMBS, POWER, GRAZE, difficulty), the optional `hudOverlayScreen` UiElements and
an optional frame border. `full_canvas`, `touhou_classic`, `touhou_wide` and
`pc98_classic` render exactly; `custom` layouts with an uncovered playfield edge
log a one-time warning because the engine has no scissor/clip API. Content
without a `layout` block still validates and runs with the full_canvas defaults.

Generate a project with a specific preset: `vstg init ... --layout pc98_classic`.

The generated project is verified end to end in this repository:

```sh
# Generate (records the engine; copies it into vendor/ by default with --engine)
vstg init /tmp/my_game --name "My Game" \
     --engine ".engine"

# Validate the project folder (manifest + every content document), strictly
vstg validate /tmp/my_game --strict

# Build against the Designer engine (or omit -DVSTG_ENGINE_DIR to use vendor/)
cmake -S /tmp/my_game -B /tmp/my_game/Builds/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DVSTG_ENGINE_DIR=".engine" \
      -DVSTG_BUILD_AUDIO=OFF
cmake --build /tmp/my_game/Builds/debug

# Run the generated game unattended (touhou_classic layout by default)
/tmp/my_game/Builds/debug/bin/my_game --smoke 900

# Regenerate the same project with a different layout preset and re-run
vstg init /tmp/my_game --name "My Game" --engine "$ENGINE" --no-vendor \
     --layout full_canvas --force
cmake --build /tmp/my_game/Builds/debug
/tmp/my_game/Builds/debug/bin/my_game --smoke 900
```

## CLI reference

```sh
vstg <command> [options]
vstg help <command>
vstg <command> --help
```

Run `vstg --help` for the command list. Every command validates its arguments,
prints a clear error to stderr and exits non-zero on failure. `--json` is
available where noted; JSON goes to stdout and diagnostics/errors to stderr.

### `vstg init`

Create a complete standalone game project (see [Project generator](#project-generator)).

```sh
vstg init <directory> --name <Name> [options]
```

| Option                    | Meaning                                                                                                             |
|---------------------------|---------------------------------------------------------------------------------------------------------------------|
| `--name <Name>`           | Project display name (required).                                                                                    |
| `--id <uuid>`             | Project id; a random UUID v4 when omitted.                                                                          |
| `--engine <dir>`          | VulkanSTG_Engine source tree to record. When given, the engine is copied into `vendor/VulkanSTG_Engine` by default. |
| `--no-vendor`             | Record the engine path but do not copy it.                                                                          |
| `--vendor`                | Force copying the engine (requires `--engine`).                                                                     |
| `--width`, `--height`     | Logical resolution (default 960x720).                                                                               |
| `--tick-rate <n>`         | Simulation rate in Hz (default 60).                                                                                 |
| `--locales <list>`        | Comma separated locales (default `en,zh-CN,zh-TW,ja,ko`).                                                           |
| `--default-locale <code>` | Default locale (default `en`).                                                                                      |
| `--template <name>`       | Content template: `starter` (playable example, default) or `empty` (blank content tree).                            |
| `--layout <preset>`       | Game screen layout preset: `touhou_classic` (default), `touhou_wide`, `pc98_classic`, `full_canvas` or `custom`.    |
| `--force`                 | Write into a non-empty directory.                                                                                   |
| `--json`                  | Print a machine-readable JSON summary.                                                                              |

With no `--engine` and no `$VSTG_ENGINE_DIR`, the project is still generated but
must be built with `-DVSTG_ENGINE_DIR=...` (or by adding a vendored engine).

### `vstg validate`

```sh
vstg validate <projectDir|contentDir|file.json> [--json] [--strict]
```

* A **project folder** (contains `project.vstg.json`) validates the project
  manifest plus the content root it points at (`contentRoot`).
* A **content root** (contains `game.json`) gets full schema + cross-file
  checks for every schema-v2 document type: game -> screens/story/stage/config/
  characters; stage -> background, audio, dialogue, danmaku patterns, spell
  cards, boss phases; screen -> next screen and action targets; story ->
  scenes/endings/screens; bullet authoring references; duplicate ids, orphan
  files, event order, texture references and localized text.
* A **single `.json`** validates only that document (cross-file checks are
  reported as `info`).
* v1 documents keep being accepted with their historical rules (v2 reading is
  a superset), so old projects stay valid.
* `--strict` promotes warnings to failures (exit code 1).
* `--json` produces:

```json
{
  "valid": true,
  "strict": false,
  "filesChecked": 28,
  "errorCount": 0,
  "warningCount": 0,
  "infoCount": 0,
  "issues": []
}
```

Examples:

```sh
vstg validate my_game --strict
vstg validate my_game/Content
vstg validate my_game/Content/stages/stage_01.json
```

### `vstg pack` / `unpack` / `list` / `verify`

```sh
vstg pack <contentDir> -o <out.vstgpack> [--exclude <glob>]...
vstg unpack <pack> -o <directory>
vstg list <pack> [--json]
vstg verify <pack> [--json]
```

* `pack` collects every regular file below `contentDir` with content-relative
  `/`-separated paths. `--exclude` is repeatable (`*` within one segment, `**`
  across `/`, `?` one character, a pattern without `/` also matches the base
  name, a trailing `/` excludes a subtree). Output is deterministic: sorted
  paths, zeroed 4-byte alignment padding, per-entry CRC-32, no timestamps.
* `unpack` re-validates every path as traversal-safe before writing.
* `list` prints a size/CRC table or a JSON listing.
* `verify` checks magic, version, `headerSize`, reserved fields, index offsets
  and sizes, payload alignment, per-entry bounds, duplicate/traversal-unsafe
  paths and every payload CRC. Exit code 0 valid, 1 invalid.

```sh
vstg pack my_game/Content -o build/content.vstgpack --exclude "*.md"
vstg verify build/content.vstgpack --json
```

### `vstg replay inspect` / `verify` / `create-fixture`

```sh
vstg replay inspect <file.vstgreplay> [--json]
vstg replay verify  <file.vstgreplay> [--json]
vstg replay create-fixture -o <file.vstgreplay> [options]
```

`inspect` prints the header, flags, seed, ids, difficulty, frame count,
duration, payload CRC status, per-button usage and the validation result.
`create-fixture` writes a deterministic synthetic replay for tests/tooling:

| Option                                      | Default                        | Meaning                                         |
|---------------------------------------------|--------------------------------|-------------------------------------------------|
| `--frames <n>`                              | `600`                          | Number of 8-byte input records (max 1,000,000). |
| `--seed <n>`                                | `0x0123456789abcdef`           | PCG32 seed; decimal or `0x` hex.                |
| `--created <unix>`                          | `0`                            | Informational `createdUnixSeconds`.             |
| `--tick-rate <n>`                           | `60`                           | Simulation rate.                                |
| `--difficulty <n>`                          | `1`                            | 0 Easy, 1 Normal, 2 Hard, 3 Lunatic.            |
| `--stage-index <n>`                         | `0`                            | Zero-based stage index.                         |
| `--initial-score <n>`                       | `0`                            | Informational.                                  |
| `--game-id`, `--stage-id`, `--character-id` | `vstg_demo`, `stage1`, `reimu` | Content ids (≤ 32 UTF-8 bytes).                 |
| `--scenario <name>`                         | `mixed`                        | `idle`, `mixed`, or `cleared`.                  |

### `vstg shader`

```sh
vstg shader <file.vert|file.frag|file.comp> [-o <out.spv>] \
            [--embed-header <out.hpp> [--name <identifier>]]
```

At least one of `-o`/`--embed-header` is required. The compiler is located in
this order: `VSTG_SHADER_COMPILER`, `glslc`, `glslangValidator` on `PATH`, then
`$VULKAN_SDK/bin`. Compilation uses an explicit argv subprocess (no shell) and
the output SPIR-V is sanity-checked (magic `0x07230203`, size multiple of 4).
Exit code 4 when no compiler exists, 5 when compilation fails.

### `vstg crc32`

```sh
vstg crc32 <file>
```

Prints a single lowercase `0x`-prefixed CRC-32 (IEEE) value.

### `vstg version`

```sh
vstg version
vstg --version
```

Prints the CLI/library version, supported archive/replay formats and the
content schema version.

## Exit codes

| Code | Meaning                                                                 |
|-----:|-------------------------------------------------------------------------|
|  `0` | Success.                                                                |
|  `1` | Artifact or content failed validation/verification (or internal error). |
|  `2` | Usage error: bad arguments, unknown command/option, invalid value.      |
|  `3` | I/O error: missing/unreadable file or directory, write failure.         |
|  `4` | External tool missing (no GLSL compiler found).                         |
|  `5` | External tool failed (shader compilation error).                        |

Errors are printed to stderr as `vstg: error: <message>`. Machine-readable
results (`--json`) are written to stdout.

## Content schema v2

Every content document is a JSON object with `"formatVersion": 2`, a stable
`"id"`, and keys that are exactly the struct member names from the engine's
`vstg/data/Types.hpp` (camelCase). Conventions:

* `LocalizedText` is a locale-keyed object, e.g.
  `"title": {"en": "Nightfall", "ja": "夜の訪れ"}`; a plain string is accepted as
  English on read (v1 migration).
* `Color` is `[r, g, b, a]`, `Vec2` is `[x, y]`, `Rect` is `[x, y, w, h]`; all
  color components are in `[0, 1]`.
* Enums use the lowercase names from `Types.hpp` (`"fan"`, `"player_lead"`,
  `"main_menu"`, `"show_story"`, ...); `defaultDifficulty` uses
  `Easy`/`Normal`/`Hard`/`Lunatic`.
* Ids longer than 128 bytes or containing characters outside
  `[A-Za-z0-9_.-]` are reported as warnings so they stay usable as file names.
* Document directories (relative to the content root):
  `characters/`, `backgrounds/`, `dialogue/`, `danmaku/`, `stages/`, `screens/`,
  `stories/`, `fonts/`, `audio/`, `spellcards/`, `config/`,
  `bullets/shapes/`, `bullets/motions/`, `bullets/lasers/`,
  `bullets/advanced/`; binary assets live under `textures/`, `audio/bgm/`,
  `audio/sfx/` and `fonts/`.
* Project manifests (`project.vstg.json`) use `"formatVersion": 1` and carry
  `projectId` (UUID), localized `name`, `contentRoot`, `sourceRoot`,
  `enginePath`, `vendoredEngine`, `locales` and `defaultLocale`.
* `GameConfig.layout` is a `GameScreenLayout` object with `preset`,
  `playfield`/`sidebar` rects written as `{x, y, width, height}` objects,
  `sidebarVisible`, `sidebarColor`, `sidebarTexture`, localized `sidebarTitle`,
  `hudOverlayScreen` (a screen id), `drawSidebarHud` and `showFrameBorder`.
  Known presets: `full_canvas`, `touhou_classic`, `touhou_wide`,
  `pc98_classic`, `custom`. A missing `layout` block is accepted for legacy
  content and falls back to `full_canvas` at runtime; unknown presets are a
  warning (forward compatibility) while rect ranges and colors are errors.

The generator emits one document of every type, so a generated project doubles
as a complete schema reference/smoke corpus.

## Format implementation notes

### `.vstgpack` v1

* Fixed file prefix is **28 bytes**: 8-byte magic `VSTGPACK`, `u16 version = 1`,
  `u16 entryCount`, `u32 headerSize = 28`, `u32 indexOffset`, `u32 indexSize`,
  `u32 reserved = 0`.
* Entry payloads start at offset 28 and each starts on a **4-byte boundary**;
  alignment padding is zero-filled.
* Index records are exactly `u16 pathLength`, UTF-8 path bytes (no NUL), `u32
  offset`, `u32 size`, `u32 crc32` (absolute payload offset).
* All integers are little-endian. Verification rejects a non-zero reserved
  field, unaligned offsets, out-of-bounds payloads, truncated indexes,
  non-UTF-8/traversal-unsafe paths and duplicates.

### `.vstgreplay` v1

* Exact 160-byte header, followed by exactly `frameCount` 8-byte input records;
  no trailing bytes.
* Records: `u32 buttons`, `i8 axisX`, `i8 axisY`, `u16 reserved` (must be zero).
* `payloadCrc32` is CRC-32/IEEE over the concatenated input records only.
  Reserved header bytes (offset 152, 8 bytes) must be zero.
* Ids are UTF-8, at most 32 bytes, NUL padded; unknown versions/sizes and
  reserved flag bits are rejected.

## Validation rules and diagnostic codes

Diagnostics carry a stable `code` (match on this in scripts), a file path, a
JSON pointer (for JSON documents) and a severity (`error`, `warning`, `info`).
Warnings fail only with `--strict`; info never affects the result.

### Schema checks

* Required `formatVersion` (1 or 2; v2-only document kinds require 2) and a
  non-empty `id`/`projectId`.
* Field presence and exact JSON types; localized text objects/strings; color,
  vector and rect array shapes.
* Numeric ranges: ticks/counts/interval/durations non-negative or positive as
  appropriate, sizes/radii/speeds non-negative, colors in `[0, 1]`,
  `tickRate` in `[1, 1000]`, logical resolution in `[1, 16384]`.
* Enums for emitter types/aim modes, enemy paths, stage event types, audio
  categories, screen kinds, UI element kinds/actions, story node kinds, shape/
  motion/laser/spell-effect kinds, resolution modes, character roles,
  difficulties and item types.
* Duplicate emitter ids within one pattern; duplicate document ids within a
  category; `type: aimed` requires a player-aim mode.
* Game screen layouts: playfield/sidebar rects are `{x,y,width,height}` objects
  with coordinates in `[-8192, 8192]` and widths/heights in `[0, 8192]`,
  colors in `[0, 1]`, known preset ids, and `hudOverlayScreen` must reference a
  screen document; unknown presets are warnings and a missing layout is valid.
* Content-relative paths (audio `path`, font `file`) must be traversal-safe.

### Cross-file checks (content root or project folder)

* `game.json` -> `splashScreen`, `titleScreen`, `story`, `startupStage`,
  `gameConfig`, `characters[]`, `stages[]`.
* `config/*.json` -> splash/title/ending screens, story, startup stage, default
  font and BGM style `trackId`s.
* Stage -> background, music/bossMusic, event dialogue/music/spell-card refs,
  boss character/dialogue/music, boss phase patterns/spell cards.
* Screen -> background, music/ambience, `nextScreen`, UI element `fontId`,
  texture names, and `actionTarget` (screen or story).
* Story -> per-scene background/music, node speaker/font/voice/background/
  music, scene targets, ending scene/screen/background/music.
* Character/dialogue/spell-card/font/bullet-authoring references and texture
  names; `fallbackId`, `shapeId`, `motionId`, `laserId`, `advancedId`,
  `splitShapeId`, `characterId`, `patternId`, `startSfx`, `declareVoice`.
* Filename stem vs `id` mismatch (warning); unreferenced documents (warning;
  UI screen documents are exempt because the runtime opens them by flow);
  referenced textures missing under `textures/` (warning, only once at least
  one image exists); event order / missing final `clear` / event beyond stage
  length (warnings).

### Diagnostic code reference

| Code                             | Severity | Meaning                                                     |
|----------------------------------|----------|-------------------------------------------------------------|
| `json.parseError`                | error    | File is not valid JSON.                                     |
| `json.rootNotObject`             | error    | Top-level JSON value is not an object.                      |
| `content.invalidUtf8`            | error    | Document is not valid UTF-8.                                |
| `content.missingGameJson`        | error    | Content root has no `game.json`.                            |
| `content.invalidContentRoot`     | error    | Project manifest `contentRoot` is not a safe relative path. |
| `content.duplicateId`            | error    | Two documents in a category share an `id`.                  |
| `content.missingReference`       | error    | A cross-file id reference does not exist.                   |
| `content.duplicateReference`     | warning  | A reference list contains the same id twice.                |
| `content.filenameMismatch`       | warning  | File name stem differs from `id`.                           |
| `content.unreferencedFile`       | warning  | Nothing references this document.                           |
| `content.missingTexture`         | warning  | Referenced texture not found (when art exists).             |
| `content.unknownFileKind`        | error    | Cannot infer document kind.                                 |
| `content.unknownRootFile`        | info     | Stray JSON file in the content root ignored.                |
| `content.crossFileChecksSkipped` | info     | Single-file validation skipped cross-checks.                |
| `content.eventOrder`             | warning  | Stage event ticks are not non-decreasing.                   |
| `content.missingClearEvent`      | warning  | Stage never clears.                                         |
| `content.eventBeyondLength`      | warning  | Event tick is beyond stage `length`.                        |
| `schema.formatVersion`           | error    | Unsupported/missing format version.                         |
| `schema.missingField`            | error    | Required field missing.                                     |
| `schema.invalidType`             | error    | Wrong JSON type or array/object shape.                      |
| `schema.invalidRange`            | error    | Number/integer outside allowed range.                       |
| `schema.invalidEnum`             | error    | Value not in the documented enum.                           |
| `schema.invalidColor`            | error    | Color is not 4 numbers in `[0,1]`.                          |
| `schema.invalidValue`            | error    | Value is semantically invalid (e.g. empty id, unsafe path). |
| `schema.invalidArraySize`        | error    | Array has the wrong number of elements.                     |
| `schema.duplicateId`             | error    | Duplicate emitter id within a pattern.                      |
| `schema.inconsistentAim`         | error    | `type: aimed` with a non-player aim mode.                   |
| `schema.idCharacters`            | warning  | `id` uses non-portable characters.                          |
| `schema.idLength`                | warning  | `id` is longer than 128 bytes.                              |
| `schema.emptyArray`              | warning  | Array is empty where content is expected.                   |
| `io.readFailed`                  | error    | File could not be read while validating.                    |

Pack/replay verification use parallel code sets: `pack.format`, `pack.io`,
`pack.crcMismatch`, `pack.caseInsensitiveDuplicate`, `pack.internal`,
`replay.format`, `replay.io`, `replay.crcMismatch`, `replay.reservedHeader`,
`replay.reservedInput`, `replay.flagsReserved`, `replay.tickRate`,
`replay.difficulty`, `replay.version`, `replay.idEncoding`, `replay.idLength`,
`replay.idPadding`, `replay.emptyId`, `replay.empty`, `replay.frameCount`,
`replay.internal`.

## Tests

`ctest` runs eight independent test executables plus two CLI smoke tests (no
network or GUI):

`vstg_test_crc32`, `vstg_test_util`, `vstg_test_pack`, `vstg_test_replay`,
`vstg_test_validator`, `vstg_test_scaffold`, `vstg_test_shader`,
`vstg_test_project_generator`, `vstg_cli_version`, `vstg_cli_help_init`.

| Test                | Coverage                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
|---------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `crc32`             | Published CRC-32 vectors, streaming vs one-shot, empty input.                                                                                                                                                                                                                                                                                                                                                                                                                     |
| `util`              | UTF-8 validation, traversal-safe path rules, glob matching/excludes, slugs, identifiers, hex/timestamp formatting, `safeJoin`.                                                                                                                                                                                                                                                                                                                                                    |
| `pack`              | Sorted deterministic builds, exclude filtering, header/index layout, alignment, round-trip, unpack, CRC corruption detection, malformed archives.                                                                                                                                                                                                                                                                                                                                 |
| `replay`            | Header layout and CRC, round-trip, statistics, empty replay, structural and semantic rejection, writer validation.                                                                                                                                                                                                                                                                                                                                                                |
| `validator`         | Valid/invalid v1 fixtures, cross references, duplicates, orphans, strict mode, textures, parse/UTF-8 errors (v2 documents are covered by the project-generator test).                                                                                                                                                                                                                                                                                                             |
| `scaffold`          | Legacy `ProjectScaffold` tree, force/non-empty behavior, custom ids, pack round-trip.                                                                                                                                                                                                                                                                                                                                                                                             |
| `shader`            | Compiler discovery, real SPIR-V compilation and header embedding, failure paths; skips when no compiler is installed.                                                                                                                                                                                                                                                                                                                                                             |
| `project_generator` | Complete generated tree, every generated JSON validates strictly, project-folder + content-root + per-file validation, deterministic output, customization, invalid specs, Designer non-throwing API, engine vendoring, identity helpers, game-screen-layout presets/geometry and validator layout rules; opt-in generated-project CMake configure + build + `--smoke 900` run for `touhou_classic` and `full_canvas` (`VSTG_TOOLCHAINS_RUN_INTEGRATION=1`, needs a GUI session). |

Fixtures live under `tests/fixtures/`. Binary artifacts are generated into
per-test temporary directories at runtime.

## Repository layout

```
toolchain/
├── CMakeLists.txt                 # project, install/export rules
├── cmake/
│   ├── version.hpp.in             # generated version header template
│   └── vstg_toolchainsConfig.cmake.in
├── include/vstg/toolchains/       # public, installable headers
│   ├── content_validator.hpp      # ContentValidator, ValidationReport
│   ├── crc32.hpp                  # Crc32
│   ├── diagnostics.hpp            # Severity, Diagnostic, DiagnosticReport
│   ├── error.hpp                  # Error/ErrorKind (CLI exit-code mapping)
│   ├── export.hpp                 # VSTG_TOOLCHAINS_API
│   ├── file_util.hpp              # atomic read/write helpers
│   ├── pack_file.hpp              # PackFile (.vstgpack codec)
│   ├── path_util.hpp              # safe paths, globs, recursive collection
│   ├── project_generator.hpp      # ProjectGenerator, generateProject, ProjectSpec
│   ├── project_scaffold.hpp       # legacy ProjectScaffold
│   ├── replay_file.hpp            # ReplayFile (.vstgreplay codec)
│   ├── shader_compiler.hpp        # ShaderCompiler
│   ├── string_util.hpp            # UTF-8, slugs, hex, timestamps
│   └── version.hpp                # generated at configure time
├── src/
│   ├── main.cpp                   # the vstg CLI
│   ├── content_validator.cpp      # v1 + v2 validation
│   ├── project_generator.cpp      # spec validation, identity, vendoring, IO
│   ├── crc32.cpp                  # ...
│   ├── detail/
│   │   ├── project_generator_detail.hpp    # internal generator contracts
│   │   ├── project_generator_content.cpp   # schema-v2 JSON documents
│   │   ├── project_generator_source.cpp    # generated game C++ templates
│   │   ├── project_generator_build.cpp     # CMake/scripts/README templates
│   │   ├── project_generator_assets.cpp    # procedural PNG/WAV starter art
│   │   ├── process.cpp                     # subprocess runner
│   │   └── bytes.hpp                       # byte helpers
│   └── ...                        # the other codecs/utilities
├── tests/                         # CTest suite + fixtures
├── third_party/nlohmann/          # vendored json.hpp + MIT license
└── third_party/README.md          # provenance/update instructions
```

## Cross-platform notes

* **C++17 only**, no compiler extensions (`CMAKE_CXX_EXTENSIONS OFF`).
* **No external process library:** on POSIX the shader compiler runs via
  `fork`/`execvp` with an explicit argv (no shell, so no quoting bugs); on
  Windows it runs via `CreateProcessA` with MSVCRT-correct argument quoting.
* **Portable paths:** archives only accept `/`-separated, traversal-safe,
  UTF-8 paths that are also legal on Windows. Extraction re-validates every
  path, so archives are safe to mount/unpack on any platform.
* **Deterministic artifacts:** sorted pack entries, zeroed alignment padding,
  no timestamps or locale-dependent formatting; generated projects are
  byte-identical for identical specs (projects, PNG art and WAV audio included).
  Generated JSON/README files use `\n`; generated shell scripts are marked
  executable on POSIX from the library API.
* **Generated projects** use `GNUInstallDirs`-free, portable CMake: engine
  discovery, preset-based builds with Ninja when available and a plain
  generator fallback in `scripts/build.sh|.bat`.
* CMake install uses `GNUInstallDirs` and works with multi-config generators and
  shared or static builds.

## Maintenance and release guide

1. **Version bump:** update `project(vstg_toolchains VERSION ...)` in
   `CMakeLists.txt`; the generated `version.hpp`, CLI output and CMake package
   version derive from it. Follow semantic versioning.
2. **Content schema changes:** the schema is owned by the engine's
   `engine/include/vstg/data/Types.hpp` and `ContentDatabase.hpp`. Any change
   requires keeping the content generator, validator and the generated game in
   sync, plus a new generated-project round-trip test. Support reading the
   previous schema version for at least one release.
3. **Format changes:** `.vstgpack`/`.vstgreplay` v1 layouts are consumed by the
   engine and Designer. A change requires a version bump, reader tolerance and
   new tests before the writer changes. Never silently change v1 layouts.
4. **New validation rules:** add the check + a positive fixture (still valid)
   and a negative fixture (specific diagnostic code) under `tests/fixtures/`,
   then assert the exact code in `test_validator.cpp`. Prefer warnings for
   forward-compatible extensions and errors for actual breakage.
5. **Generator changes:** keep the public `project_generator.hpp` API stable (the Qt Designer calls it in-process
   through `generateProject`); update
   `test_project_generator.cpp` and re-run the end-to-end flow from the
   [Project generator](#project-generator) section on at least one platform.
6. **New CLI commands:** keep `--help` text next to the command implementation,
   use `usageError()` for argument problems, return `0`/`1` for
   success/check-failure and let `Error`/`exitCodeFor()` handle usage/I/O/tool
   failures. Add an end-to-end shell step to CI.
7. **Vendored dependency updates:** follow
   [`third_party/README.md`](third_party/README.md), then run the full test
   suite.
8. **Release checklist:** clean build on all three platforms, `ctest
   --output-on-failure`, `-DVSTG_TOOLCHAINS_WARNINGS_AS_ERRORS=ON` build,
   install + consumer `find_package` smoke test, CLI end-to-end (init →
   validate → build generated project → run with `--smoke` → pack → verify →
   unpack → replay fixture → shader compile), then tag `vX.Y.Z`.
9. **Licensing:** new third-party code must be permissively licensed and
   documented under `third_party/`; keep [LICENSE](LICENSE) intact.

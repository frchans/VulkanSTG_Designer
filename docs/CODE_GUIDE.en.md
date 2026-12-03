# VulkanSTG Designer Code Guide

> A source-code guide for complete beginners: from "what this tool is" to "where every layer lives and why it is written that way".

VulkanSTG Designer is a desktop creation suite written in **C++17, Qt 6, and Vulkan**. In one program you edit stages, danmaku patterns, screens, stories, characters, backgrounds, audio, fonts, game configuration, and bullet designs — then build a playable bullet-hell game (shoot-'em-up, STG for short) with one command. This guide assumes you can write simple programs but have never seriously used C++, CMake, Qt, Vulkan, or Git submodules, so each concept is explained in a sentence or two when it first appears. Chapters 1–5 build the big picture, Chapter 6 walks through the Designer code file by file, and Chapters 7–10 connect the flows and provide a study plan, FAQ, and glossary.

## Table of contents

- [1. What this project is: one suite, three projects](#1-what-this-project-is-one-suite-three-projects)
  - [1.1 One sentence: one suite, three repositories](#11-one-sentence-one-suite-three-repositories)
  - [1.2 What each project is responsible for](#12-what-each-project-is-responsible-for)
  - [1.3 The problem it solves: from two editors to one suite](#13-the-problem-it-solves-from-two-editors-to-one-suite)
  - [1.4 What you can create: ten editor modules](#14-what-you-can-create-ten-editor-modules)
  - [1.5 Six key design decisions](#15-six-key-design-decisions)
  - [1.6 Versions, license, and documentation](#16-versions-license-and-documentation)
- [2. Quick start: build, run, test](#2-quick-start-build-run-test)
  - [2.1 Requirements](#21-requirements)
  - [2.2 Getting the code: don't forget the submodules](#22-getting-the-code-dont-forget-the-submodules)
  - [2.3 Building: three equivalent routes](#23-building-three-equivalent-routes)
  - [2.4 Build outputs: what is in `bin/`](#24-build-outputs-what-is-in-bin)
  - [2.5 Running](#25-running)
  - [2.6 Tests](#26-tests)
  - [2.7 Generating an example project and building it standalone](#27-generating-an-example-project-and-building-it-standalone)
  - [2.8 Common build/startup problems](#28-common-buildstartup-problems)
- [3. Prerequisites for complete beginners (read as needed)](#3-prerequisites-for-complete-beginners-read-as-needed)
  - [3.1 C++17: the parts this codebase uses](#31-c17-the-parts-this-codebase-uses)
  - [3.2 Compiling, linking, and CMake](#32-compiling-linking-and-cmake)
  - [3.3 The Qt 6 object model](#33-the-qt-6-object-model)
  - [3.4 The minimal Vulkan vocabulary](#34-the-minimal-vulkan-vocabulary)
  - [3.5 The JSON content model (schema v2)](#35-the-json-content-model-schema-v2)
  - [3.6 Git submodules](#36-git-submodules)
- [4. Repository map](#4-repository-map)
  - [4.1 Top-level directories](#41-top-level-directories)
  - [4.2 `designer/`: layers of the Qt application](#42-designer-layers-of-the-qt-application)
  - [4.3 The twelve framework subsystems](#43-the-twelve-framework-subsystems)
  - [4.4 `modules/`: the ten feature editors](#44-modules-the-ten-feature-editors)
  - [4.5 `engine/` and `toolchain/`: remember only the entry points](#45-engine-and-toolchain-remember-only-the-entry-points)
  - [4.6 Support directories and code size](#46-support-directories-and-code-size)
  - [4.7 Naming and path conventions](#47-naming-and-path-conventions)
- [5. Architecture and data flow](#5-architecture-and-data-flow)
  - [5.1 Layers and dependency direction](#51-layers-and-dependency-direction)
  - [5.2 The application shell: launcher + main window](#52-the-application-shell-launcher--main-window)
  - [5.3 Shared services and `EditorContext`](#53-shared-services-and-editorcontext)
  - [5.4 Content, documents, and undo: how data flows](#54-content-documents-and-undo-how-data-flows)
  - [5.5 The single canvas: rendering, clocks, resolution](#55-the-single-canvas-rendering-clocks-resolution)
  - [5.6 The module system: one contract, ten implementations](#56-the-module-system-one-contract-ten-implementations)
  - [5.7 Two layers of localization](#57-two-layers-of-localization)
  - [5.8 Threading model](#58-threading-model)
  - [5.9 Key invariants: a checklist while reading code](#59-key-invariants-a-checklist-while-reading-code)
- [6. Code walkthrough](#6-code-walkthrough)
  - [6.1 Build system and repository skeleton](#61-build-system-and-repository-skeleton)
  - [6.2 `framework/assets` — the asset index of a project](#62-frameworkassets--the-asset-index-of-a-project)
  - [6.3 `framework/canvas` — three contracts behind the single Vulkan canvas](#63-frameworkcanvas--three-contracts-behind-the-single-vulkan-canvas)
  - [6.4 `framework/documents` — the global open-document ledger](#64-frameworkdocuments--the-global-open-document-ledger)
  - [6.5 `framework/i18n` — switching five UI languages at runtime](#65-frameworki18n--switching-five-ui-languages-at-runtime)
  - [6.6 `framework/mathexpr` — a safe expression language for creators](#66-frameworkmathexpr--a-safe-expression-language-for-creators)
  - [6.7 `framework/module` — plugin boundary and module registry](#67-frameworkmodule--plugin-boundary-and-module-registry)
  - [6.8 `framework/project` — open, save, rename and actually build](#68-frameworkproject--open-save-rename-and-actually-build)
  - [6.9 `framework/settings` — preferences that survive a restart](#69-frameworksettings--preferences-that-survive-a-restart)
  - [6.10 `framework/shortcuts` — one command table, everywhere consistent](#610-frameworkshortcuts--one-command-table-everywhere-consistent)
  - [6.11 `framework/theme` — two palettes plus colours for custom-painted widgets](#611-frameworktheme--two-palettes-plus-colours-for-custom-painted-widgets)
  - [6.12 `framework/validation` — plugging the toolchain validator into the UI](#612-frameworkvalidation--plugging-the-toolchain-validator-into-the-ui)
  - [6.13 `framework/widgets` — inspectors, timeline and small shared widgets](#613-frameworkwidgets--inspectors-timeline-and-small-shared-widgets)
  - [6.14 `platform/vulkan` — the only Qt ↔ Vulkan bridge](#614-platformvulkan--the-only-qt--vulkan-bridge)
  - [6.15 The `app` application shell](#615-the-app-application-shell)
  - [6.16 The `app/dialogs` dialogs](#616-the-appdialogs-dialogs)
  - [6.17 The `app/panels` dock panels](#617-the-apppanels-dock-panels)
  - [6.18 Functional module overview: how ten editors plug into one shell](#618-functional-module-overview-how-ten-editors-plug-into-one-shell)
  - [6.19 `modules/stage`: the stage editor](#619-modulesstage-the-stage-editor)
  - [6.20 `modules/danmaku`: the danmaku editor](#620-modulesdanmaku-the-danmaku-editor)
  - [6.21 `modules/bullet`: the bullet designer](#621-modulesbullet-the-bullet-designer)
  - [6.22 `modules/screens`: the screen (UI) editor](#622-modulesscreens-the-screen-ui-editor)
  - [6.23 `modules/story`: the visual-novel story and endings editor](#623-modulesstory-the-visual-novel-story-and-endings-editor)
  - [6.24 `modules/character`: characters, portraits and expression animation](#624-modulescharacter-characters-portraits-and-expression-animation)
  - [6.25 `modules/background`: parallax scrolling backgrounds](#625-modulesbackground-parallax-scrolling-backgrounds)
  - [6.26 `modules/audio`: music, sound effects, ambience and voice library](#626-modulesaudio-music-sound-effects-ambience-and-voice-library)
  - [6.27 `modules/fonts`: in-game fonts (TTF/OTF)](#627-modulesfonts-in-game-fonts-ttfotf)
  - [6.28 `modules/config`: game configuration, keys, resolution and screen layout](#628-modulesconfig-game-configuration-keys-resolution-and-screen-layout)
  - [6.29 Module registration and the module authoring guide](#629-module-registration-and-the-module-authoring-guide)
  - [6.30 `designer/tests`: unit tests that insure the framework](#630-designertests-unit-tests-that-insure-the-framework)
  - [6.31 `resources`: translation catalogs, themes and the application icon](#631-resources-translation-catalogs-themes-and-the-application-icon)
  - [6.32 `scripts`: build, run, test and two Python generators](#632-scripts-build-run-test-and-two-python-generators)
  - [6.33 `examples/StarterProject`: a generated project that builds itself](#633-examplesstarterproject-a-generated-project-that-builds-itself)
  - [6.34 `templates` and repository auxiliary files](#634-templates-and-repository-auxiliary-files)
  - [6.35 Chapter 6 recap](#635-chapter-6-recap)
- [7. End-to-end walkthroughs](#7-end-to-end-walkthroughs)
  - [7.1 Flow one: startup — from double-click to first screen](#71-flow-one-startup--from-double-click-to-first-screen)
  - [7.2 Flow two: creating a project — from dialog to playable folder](#72-flow-two-creating-a-project--from-dialog-to-playable-folder)
  - [7.3 Flow three: opening an existing project](#73-flow-three-opening-an-existing-project)
  - [7.4 Flow four: switching editors and editing documents](#74-flow-four-switching-editors-and-editing-documents)
  - [7.5 Flow five: canvas preview and direct manipulation](#75-flow-five-canvas-preview-and-direct-manipulation)
  - [7.6 Flow six: save, validate, build, run](#76-flow-six-save-validate-build-run)
  - [7.7 Flow seven: closing the project and shutting down — order is correctness](#77-flow-seven-closing-the-project-and-shutting-down--order-is-correctness)
  - [7.8 One causal chain](#78-one-causal-chain)
- [8. Study path and hands-on exercises](#8-study-path-and-hands-on-exercises)
  - [8.1 A staged study path](#81-a-staged-study-path)
  - [8.2 Ten hands-on exercises](#82-ten-hands-on-exercises)
  - [8.3 Reading and debugging tips](#83-reading-and-debugging-tips)
- [9. FAQ](#9-faq)
- [10. Glossary](#10-glossary)

## 1. What this project is: one suite, three projects

When you open the `VulkanSTG_Designer/` directory, you are not looking at "one program" but at **one tool plus three projects**. This section explains how they fit together; everything that follows builds on this picture.

### 1.1 One sentence: one suite, three repositories

The **one tool** is the VulkanSTG Designer desktop application. Creators use it for all editing work and to build and run the game. The **three projects** are three independent code repositories:

```text
VulkanSTG_Designer/                ← repository root, "the Designer project" in this guide
├── designer/                      ← Qt 6 editor: windows, panels, canvas, ten feature modules
├── engine/                        ← game engine (git submodule): simulation, rendering, content I/O, audio, replay
└── toolchain/                     ← build toolchain (git submodule): validation, packing, replay, shaders, project generation
```

All three are separate Git repositories that can be built and tested on their own. The top-level `CMakeLists.txt` pulls `engine/` and `toolchain/` in as libraries, then builds `designer/`, producing the complete set of programs. So when this guide says "this project", it means the whole Designer repository containing the three subprojects. The internals of `engine/` and `toolchain/` are covered file by file in their own guides; this guide only explains their responsibilities and how the Designer collaborates with them.

### 1.2 What each project is responsible for

| Project | Code location | What it is | How this guide covers it |
|---|---|---|---|
| **Designer** | repository root (application code in `designer/`) | Qt 6 desktop program: launcher, main window, single canvas, ten editor modules, settings, shortcuts, themes, validation and build entry points | the main body of Chapters 4–7 |
| **Engine** | `engine/` (submodule) | Qt-free C++17 game runtime: deterministic 60 Hz simulation, `Renderer2D`, content database, previews, fonts, audio, replay, GLFW host | interfaces and integration only (§1.5, §5) |
| **Toolchain** | `toolchain/` (submodule) | tool library and `vstg` command-line program depending only on the C++17 standard library and `nlohmann/json`: content validation, `.vstgpack` archives, `.vstgreplay` replays, shader compilation, project generation | call sites and outputs only (§2.7, §7.6) |

The dependency direction is strictly one-way:

```text
designer/  ──►  engine/  ──►  C++17 standard library
    │             ▲
    └────────►  toolchain/
```

- `engine/` must not contain Qt, window, or UI code; it only decides "how the game runs and how content is stored";
- `toolchain/` is an independent pure C++ library; the Designer links it for validation and project creation;
- `designer/` owns every Qt type, and the other two projects never depend on it.

Remember this chain. When you later ask "why is this code here and not there?", the answer is usually this diagram.

### 1.3 The problem it solves: from two editors to one suite

Before the 2.0 refactor there were two independent Dear ImGui editors (a danmaku editor and a stage editor), each with its own window, workflow, and preview. The problem: what the editor showed might not match the final game, and the content format could drift apart.

The 2.0 answer was to merge them into one Qt application. Each old editor became a **feature module** of the new application, and all modules share one engine, one content format, and one rendering canvas. The result is "what you see in the editor is what the game runs". The old implementation is kept outside this repository in `../VulkanSTG_Old/` for reference only. The engine keeps its `vstg::` namespaces (`core`, `data`, `stg`, `gfx`, `render`, `preview`, `replay`, `audio`, `app`), so old game code ports with small changes.

### 1.4 What you can create: ten editor modules

The editor switcher in the main window lists ten feature editors. Each is an `EditorModule` subclass (the module contract is in §5.6):

| Module | What it edits | Main output (under `Content/`) |
|---|---|---|
| Stage | multi-track timeline, waves, boss phases, spell cards, background/music/SFX events | `stages/<id>.json` |
| Danmaku | emitters and bullet parameters, emitter timeline, live bullet preview | `danmaku/<id>.json` |
| Bullet designer | custom math motion (plain expressions + LaTeX), curve plot, shapes, lasers, advanced bullets | `bullets/*/<id>.json` |
| Screens | title, main menu, HUD, pause, game over, ending screens, splash screens | `screens/<id>.json` |
| Story | scenes, dialogue, choices, branches, flags, endings (including True End) | `stories/<id>.json` |
| Character | character stats, portrait expressions, frame animation, localized names | `characters/<id>.json` |
| Background | sky gradient, star field, scrolling layers, usage statistics | `backgrounds/<id>.json` |
| Audio | music/SFX/voice library, loop and fade, style tags, auditioning | `audio/<id>.json` |
| Fonts | import TTF/OTF, size/line height/locale coverage/fallback chain, glyph preview | `fonts/<id>.json` |
| Config | resolutions and layout, volumes, key bindings, gameplay values, startup flow | `config/<id>.json` |

Besides content documents, modules import binary assets (textures, audio, font files) into `Content/textures/`, `Content/audio/`, and `Content/fonts/`, and manage them through the content database in memory.

### 1.5 Six key design decisions

Before reading any source code, remember these six points — they explain why the code looks the way it does:

1. **One canvas**: every game pixel is rendered only on the central Canvas of the main window. Other panels, timelines, and thumbnails are plain Qt painting. The structure enforces this rule; see §5.5 and `designer/platform/vulkan/CanvasWindow.cpp`.
2. **One runtime**: editor previews and generated games use the same `engine/`. Modules implement `PreviewScene` and delegate actual drawing to engine preview classes such as `StagePreview` and `ScreenPreview`, so previews and the shipped game cannot draw "two different things".
3. **Self-building projects**: when you create a project, the toolchain writes `project.vstg.json`, `Content/`, `Source/`, `CMakeLists.txt`, `scripts/build.sh`, and more. The generated folder builds itself without the editor because the engine source is vendored or points into this repository.
4. **Content is JSON**: every document under `Content/` is schema-v2 JSON. References use stable ids rather than file paths, and writes are atomic and deterministic. The engine's `ContentDatabase` is the only read/write entry point; modules never hand-write JSON.
5. **Two layers of localization**: UI strings use JSON language catalogs keyed by the English source text; game content uses `LocalizedText` (each field can hold five languages). The two layers are independent; see §5.7.
6. **Explicit lifetimes**: the startup order, the shutdown order, and the destruction order of canvas and modules are all arranged explicitly — otherwise the program crashes. This is covered in full in the shutdown flow in §7.7.

### 1.6 Versions, license, and documentation

| Project | Version string (stored in its own CMake file) | Notes |
|---|---|---|
| Designer | `Release 26.12.102` | one `set(VSTG_DESIGNER_VERSION_STRING ...)` line in the top-level `CMakeLists.txt`; the launcher, window title, and About page all show it |
| Engine | `Release 26.12.100` | branded VulkanSTG Engine 2.0; version in `engine/CMakeLists.txt` |
| Toolchain | `Release 26.12.100` | version in `toolchain/CMakeLists.txt` |

Technology versions: C++17, Qt 6.5 or newer, CMake 3.24 or newer (the project generator itself asks for CMake 3.20). The repository is MIT-licensed. Third-party components keep their own licenses: `nlohmann/json` (MIT), `stb` (public domain/MIT), `miniaudio` (public domain/MIT-0). Qt 6 is not vendored; you install it yourself (LGPLv3/GPLv3/commercial).

Worth skimming first:

| Document | Content |
|---|---|
| `README.md` | product overview, requirements, build, run, first project, repository layout |
| `docs/ARCHITECTURE.md` | layering, canvas ownership, launcher/main-window session, content model, shutdown invariants (quoted throughout this guide) |
| `docs/OPERATION_MANUAL.md` | the complete creator manual: installation, every editor, shortcuts, project format, troubleshooting |
| `docs/PROJECT_FORMAT.md` | field reference for the project folder and every content JSON |
| `designer/MODULE_GUIDE.md` | how to write a new feature module (contract, preview scenes, i18n, shortcuts) |

**Recap**

- The Designer repository contains three independent projects: `designer/` (Qt application), `engine/` (game runtime), `toolchain/` (validation/generation tools).
- Dependencies point one way: Designer → Engine and Toolchain, never the reverse.
- Ten editor modules share one engine, one content format, and one canvas, so "the preview is the game".
- Content is portable JSON (schema v2) referenced by id; `ContentDatabase` is the only I/O entry point.

## 2. Quick start: build, run, test

The goal of this chapter is practical: get the editor running on your machine and know what each build output is and how to run the tests. On a first read you can follow it without understanding everything and come back to §2.8 if something fails.

### 2.1 Requirements

| Platform | Dependencies |
|---|---|
| macOS (arm64 / x86_64) | Xcode Command Line Tools, CMake ≥ 3.24, Ninja, Qt 6.5+, Vulkan Loader + MoltenVK, `glslc` (shaderc) |
| Linux | GCC ≥ 11 or Clang ≥ 14, CMake ≥ 3.24, Ninja, Qt 6.5+ (Core/Gui/Widgets/Concurrent/Svg), Vulkan SDK (headers, loader, `glslc`) |
| Windows | MSVC 2022 or MinGW-w64 (GCC ≥ 13), CMake ≥ 3.24, Ninja, Qt 6.5+ (MinGW build), Vulkan SDK |

One-command install on macOS (Homebrew):

```sh
brew install qt ninja cmake vulkan-loader vulkan-headers molten-vk shaderc
```

macOS has no native Vulkan, so Qt translates Vulkan calls to Metal through MoltenVK. The editor detects the Homebrew Vulkan loader automatically at startup and lets you override it with the `QT_VULKAN_LIB` environment variable. On Linux and Windows, point `-DCMAKE_PREFIX_PATH` at your Qt 6 installation and make sure the Vulkan SDK is in the `VULKAN_SDK` environment variable.

Windows has an extra convenience: after building, CMake copies the Qt DLLs, platform plugins, and the MinGW runtime next to the executables, so running from the IDE or double-clicking the `.exe` works without adding Qt to `PATH`.

### 2.2 Getting the code: don't forget the submodules

`engine/` and `toolchain/` are git submodules (a submodule is a repository nested inside another repository at a pinned commit). A normal clone must include `--recurse-submodules`, otherwise those two directories are empty:

```sh
git clone --recurse-submodules <VulkanSTG_Designer repository URL>
cd VulkanSTG_Designer
```

If you already cloned without them, run:

```sh
git submodule update --init --recursive
```

When the submodules are missing, CMake configuration stops with an actionable error (`engine/ is empty: the git submodule is not checked out.`) instead of a confusing compile error later. The top-level `CMakeLists.txt` adds this check on purpose.

### 2.3 Building: three equivalent routes

**Route one: explicit CMake commands** (the README approach; you choose the build directory name):

```sh
cmake -S . -B build/dev -G Ninja \
      -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/dev -j 8
```

`-S .` is the source directory, `-B build/dev` is the build directory, `-G Ninja` selects the generator (Ninja is a fast build tool), and `CMAKE_PREFIX_PATH` tells CMake where Qt is installed.

**Route two: CMake presets.** The root `CMakePresets.json` defines `debug`, `release`, plus macOS Homebrew presets `debug-homebrew-qt` and `release-homebrew-qt`:

```sh
cmake --preset release-homebrew-qt
cmake --build --preset release-homebrew-qt
```

A preset packages "generator, build directory, build type, Qt path" into one name so you do not repeat a long command line. Note that the `release` preset actually uses `RelWithDebInfo` (optimized with debug information), a common choice for desktop applications.

**Route three: the repository script.** `scripts/build.sh [debug|release]` finds Qt itself (`QT_PREFIX` overrides), configures on the first build, then compiles in parallel:

```sh
./scripts/build.sh debug
# or: ./scripts/build.sh release
```

All three routes drive the same CMake project. Output locations are set by the top-level `CMakeLists.txt` to `bin/` and `lib/` under the build directory.

The top-level CMake also exposes a set of switches; the common ones are:

| Option | Default | Effect |
|---|---|---|
| `VSTG_DESIGNER_BUILD_APP` | `ON` | build the Qt editor application itself |
| `VSTG_DESIGNER_BUILD_TESTS` | `ON` | build the tests and register them with CTest |
| `VSTG_ENGINE_SHARED` | `ON` | build the engine/core as shared libraries shared by several executables |
| `VSTG_ENGINE_BUILD_GLFW` | `ON` | build the GLFW window backend used by standalone games |
| `VSTG_ENGINE_BUILD_EXAMPLES` | `ON` | build the engine demo game `vstg_engine_demo` |
| `VSTG_BUILD_VSTG_CLI` | `ON` | build the command-line toolchain `vstg` |

A useful detail: `designer/` collects its sources with `file(GLOB_RECURSE ... CONFIGURE_DEPENDS)`, so **adding a new `.cpp` file does not require editing CMake** — it is picked up on the next build (very old Ninja versions may need one manual re-configure).

### 2.4 Build outputs: what is in `bin/`

| Output | What it is |
|---|---|
| `bin/vstg_designer` | the editor itself (Qt UI) |
| `bin/vstg` | the command-line toolchain: `validate`, `pack`, `replay`, `shader`, `init`, and more |
| `bin/vstg_engine_demo` | the engine demo game (a GLFW window showing how a generated game uses the engine) |
| `bin/vstg_tests` | the engine test suite |
| `bin/vstg_designer_tests` | the editor framework test suite (geometry, expressions, i18n, settings, shortcuts, themes) |
| `bin/libvstg_core.*`, `bin/libvstg_engine.*` | engine shared libraries linked by the executables above (import libraries live in `lib/` on Windows) |

If you build with `-DVSTG_ENGINE_SHARED=OFF`, the engine is linked statically into each executable and those two shared libraries are not produced.

### 2.5 Running

Build first, then run:

```sh
# macOS: point Qt at the Vulkan loader / MoltenVK before the first window is created
QT_VULKAN_LIB=/opt/homebrew/lib/libvulkan.1.dylib ./build/dev/bin/vstg_designer
```

The editor detects the Homebrew loader automatically; `QT_VULKAN_LIB` is only an override. Other platforms can run the executable directly. `scripts/run.sh` also sets the macOS loader path for you.

The first launch shows the **launcher**: a sidebar with Projects / Settings / About, a Projects page with "New Project" and "Open Project", a search field, and a list of recent projects. "New Project" opens a dialog: enter one project name, the project ID (folder name), the parent folder, and a logical resolution, then pick a template — *Example project* (a playable starter slice) or *Blank project* (an empty content tree). Keep "Bundle engine sources" enabled for a fully self-contained project. The toolchain then generates the project and opens it in the main window.

If a project was still open when you last quit, the next launch reopens it directly. This is controlled by *Tools → Settings → Startup* ("Restore the last project" versus "Always show the launcher"); the exact rule is in §7.1.

For automation and documentation screenshots, `vstg_designer` accepts a set of command-line switches:

| Switch | Purpose |
|---|---|
| `--project <folder>` | open a project folder on startup |
| `--new-project <dir>` | create and open a project in the given directory |
| `--new-project-template starter\|empty` | content template for `--new-project` |
| `--launcher` | skip session restore and show the launcher |
| `--launcher-page projects\|settings\|about` | initial launcher page |
| `--open-project <dir>` | open a project through the launcher (tests the launcher → main-window switch) |
| `--ui-screenshot <png>`, `--screenshot <png>` | capture after warm-up, then quit |
| `--exit-after <ms>` | quit automatically |

Maintainers use these switches for CI smoke tests: start headless (`QT_QPA_PLATFORM=offscreen`), create a project, activate every module, quit.

### 2.6 Tests

The single entry point is CTest:

```sh
ctest --test-dir build/dev --output-on-failure
```

`scripts/test.sh` does four things: build and run the engine tests, build and run the toolchain tests, run `python3 scripts/extract_i18n.py --check` to verify that the five UI language catalogs are complete, and finally print `all checks passed`.

The editor's own tests live in `designer/tests/` and depend on **no third-party test framework**: `TestHarness.hpp` provides `TEST`, `EXPECT`, `EXPECT_EQ`, `EXPECT_NEAR`, `CHECK`, `WARN`, and `NOTE` macros, while `TestMain.cpp` collects results and exits with a non-zero code on failure. Coverage includes:

- `TestCanvasGeometry`: content-to-simulated-frame scaling and offset math (letterbox, stretch, integer);
- `TestExpression`: parsing, evaluation, and LaTeX lowering of the safe expression language;
- `TestI18n`: catalog lookup order and fallbacks;
- `TestMarkdown`: operation-manual/About page rendering (anchors, heading levels);
- `TestProjectFolder`: the safety guards for deleting a project folder;
- `TestSettings`, `TestShortcuts`, `TestTheme`: settings persistence, shortcut conflict detection, theme palette.

These tests link only Qt and a few framework `.cpp` files. They never start Vulkan, so they run on machines without a GPU.

### 2.7 Generating an example project and building it standalone

`examples/StarterProject` is a complete example project generated by the toolchain and checked into the repository. You can open it directly in the editor (`File → Open Project…` and choose the folder, because it contains `project.vstg.json` at its root), or build it completely outside the editor:

```sh
cd examples/StarterProject
./scripts/build.sh          # Windows: scripts\build.bat
./scripts/run.sh            # launches Builds/debug/bin/starter_project
```

This example deliberately does not carry an engine copy: its `cmake/ProjectDefaults.cmake` points at the `engine/` directory three levels up. When you create a project in the editor with "Bundle engine sources" checked, the toolchain copies the engine into the project's `vendor/VulkanSTG_Engine/`, so the whole folder can be moved elsewhere and still build. Either way, a generated project's `CMakeLists.txt` accepts `-DVSTG_ENGINE_DIR=/path/to/engine` to override the engine location.

### 2.8 Common build/startup problems

| Symptom | Cause and fix |
|---|---|
| Configuration fails with `engine/ is empty: the git submodule is not checked out` | submodules were not fetched; run `git submodule update --init --recursive` |
| Configuration cannot find Qt6 | Qt is not installed or `CMAKE_PREFIX_PATH` is wrong; on macOS run `brew install qt` and pass `-DCMAKE_PREFIX_PATH=$(brew --prefix qt)` |
| Compile fails because Vulkan headers are missing | install the Vulkan SDK / `vulkan-headers`; on macOS `brew install vulkan-headers molten-vk` |
| The canvas shows a "Vulkan unavailable" placeholder | the Vulkan loader is missing or misconfigured; on macOS check that `QT_VULKAN_LIB` points at `libvulkan.1.dylib`. Everything else still works; the editor does not crash |
| Build succeeds but running reports missing Qt libraries | a runtime library search path problem; Windows build deploys Qt DLLs automatically, on other platforms make sure Qt is on the dynamic library path |
| `ctest` finds no tests | configured with `-DVSTG_DESIGNER_BUILD_TESTS=OFF`, or the test targets were never built |
| The Chinese UI mostly works but some strings stay English | those strings are not translated yet; `python3 scripts/extract_i18n.py --check` lists the gaps |

**Recap**

- Clone with submodules; configuration needs CMake ≥ 3.24 and Qt 6.5+.
- The three build routes (explicit commands, presets, `scripts/build.sh`) are equivalent; outputs go to `bin/` and `lib/` under the build directory.
- The program entry point is `vstg_designer`; first launch shows the launcher, and `--launcher`, `--project`, etc. drive automation.
- CTest runs everything (`vstg_tests` + `vstg_designer_tests` + the i18n check) with no test-framework dependency.

## 3. Prerequisites for complete beginners (read as needed)

This chapter is not a language tutorial. It is the smallest knowledge pack you need to read this repository. Every item comes with a real snippet from the codebase; come back to it when a syntax detail stops you, and do not read it cover to cover first.

### 3.1 C++17: the parts this codebase uses

If you can write C, Java, or Python, the concepts below cover about 90% of the code you will meet here.

**Namespaces** group names to avoid collisions. The repository heavily uses the C++17 nested form:

```cpp
namespace vstg::designer      // same as namespace vstg { namespace designer {
{
    class CanvasManager;     // a declaration, not a definition
} // namespace vstg::designer
```

So `vstg::designer::CanvasManager` means "CanvasManager inside namespace designer inside namespace vstg". When you see `vstg::data::Stage`, read it as "the Stage struct in the engine's data layer".

**Classes, inheritance, and `override`.** A C++ class can be declared in a header and implemented in a `.cpp` file; polymorphism uses virtual functions (`virtual`). The repository defines a module interface `EditorModule`, and all ten editors inherit from it:

```cpp
class EditorModule : public QObject
{
    Q_OBJECT
public:
    explicit EditorModule(QObject *parent = nullptr) : QObject(parent) {}
    ~EditorModule() override = default;

    // pure virtual: subclasses must implement these
    [[nodiscard]] virtual QString id() const = 0; // "stage", "danmaku", ...
    virtual void initialize(EditorContext &context) = 0;
    // …
    virtual PreviewScene *previewScene() { return nullptr; }
};
```

`override` means "this function overrides a base-class virtual function"; a typo in the signature becomes a compile error. `[[nodiscard]]` warns callers that the return value must not be dropped. `= 0` marks a pure virtual function (declared only, must be implemented by a subclass); `= default` asks the compiler for its default implementation.

**`enum class` (scoped enumeration)** keeps a set of constants inside a type and prevents accidental mixing with integers. Content document types are defined this way (`engine/include/vstg/data/ContentDatabase.hpp`):

```cpp
enum class DocumentType
{
    Manifest,
    Project,
    Character,
    Pattern,
    Stage,
    // … (17 in total)
    SpellCard,
    GameConfig,
};
```

So only `DocumentType::Stage` is valid; `Stage` alone cannot be confused with an integer.

**RAII and smart pointers.** C++ has no garbage collector; code decides when objects are released. RAII means "use an object's lifetime to manage a resource" — acquire in the constructor, release in the destructor. `std::unique_ptr` is a pointer with exactly one owner that deletes its object when it goes out of scope. `DesignerApplication` holds every service this way:

```cpp
std::unique_ptr<EditorSettings> settings_;
std::unique_ptr<LanguageManager> i18n_;
std::unique_ptr<Project> project_;
// …
```

**Lambdas and `std::function`.** A lambda is an anonymous function written in place. Qt signal-slot connections frequently use lambdas as slots (see §3.3), and `EditorContext` stores callbacks in `std::function`:

```cpp
std::function<void(const QString &)> status;   // show a status-bar message
std::function<void(const QString & title, const QString & message)> error; // show an error box
```

**`std::filesystem`** is the C++17 standard filesystem library. The repository uses it for path joins, reads, writes, and directory traversal:

```cpp
std::filesystem::path fsPath(const QString &path) { return std::filesystem::path(path.toStdString()); }
QString qPath(const std::filesystem::path &path) { return QString::fromStdString(path.string()); }
```

**Other forms you will see again and again:** `auto` (let the compiler deduce the type), `nullptr` (null pointer), `std::string` and `QString` living side by side (the former in engine/toolchain, the latter in the Qt UI), `#pragma once` (include the header only once), and `if constexpr` (compile-time branching, used by `TestHarness.hpp` to turn values of different types into strings).

### 3.2 Compiling, linking, and CMake

C++ source code does not run directly; it goes through three steps:

1. **Preprocessing** expands `#include` directives and macros;
2. **Compiling** translates each `.cpp` file into an object file (`.o`/`.obj`);
3. **Linking** combines object files with libraries (Qt, Vulkan, the engine) into an executable or shared library.

The "header `.hpp` declares the interface, `.cpp` implements it" split exists so several `.cpp` files can share one declaration. A **link error** (undefined reference) usually means "declared but never implemented, or the right library was not linked".

**CMake** manages these steps. You write `CMakeLists.txt` to describe "which targets exist, which sources each uses, which libraries it links"; CMake generates build files for Ninja/Make, and Ninja calls the compiler. The core declarations in the top-level `CMakeLists.txt` look like this:

```cmake
project(VulkanSTG_Designer VERSION ${VSTG_DESIGNER_VERSION_NUMERIC} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
```

Concepts you must know:

| Concept | Meaning | Examples in this repository |
|---|---|---|
| **target** | one executable or library | `vstg_designer`, `vstg::engine`, `vstg::toolchains`, `vstg` |
| `add_subdirectory()` | treat a subdirectory as its own CMake project | `add_subdirectory(engine EXCLUDE_FROM_ALL)` |
| `find_package()` | find an installed dependency | `find_package(Qt6 6.5 REQUIRED COMPONENTS ...)`, `find_package(Vulkan REQUIRED)` |
| `target_link_libraries()` | declare which libraries a target links | `vstg_designer` links `Qt6::Widgets`, `vstg::engine`, `Vulkan::Vulkan` |
| `target_compile_definitions()` | add compile macros to a target | `VSTG_DESIGNER_VERSION="Release 26.12.102"` is injected this way |
| **build type** | Debug/Release/RelWithDebInfo etc. | the `release` preset uses `RelWithDebInfo` |

The three CMake projects are combined with `add_subdirectory`, producing this target graph:

```text
vstg_designer (executable) ──► vstg::engine (library) ──► static libraries inside the engine
        │                    └► vstg::toolchains (library)
        └──► Qt6::Core/Gui/Widgets/Concurrent/Svg, Vulkan::Vulkan
vstg (CLI executable) ──► vstg::toolchains
vstg_engine_demo, vstg_tests ──► vstg::engine
```

Because `engine/` and `toolchain/` are added as subprojects, they can also be built on their own. That is why one build produces the editor, the command-line tool, and the demo game.

### 3.3 The Qt 6 object model

Qt is more than a widget library; it has its own object system. Five points let you read 80% of the UI code.

**(1) `QObject` and parent ownership.** A Qt object can have a parent; when the parent is destroyed, it destroys all its children. That is why UI code rarely deletes objects by hand. For example, `DesignerApplication::initialize()` creates the main window and its services:

```cpp
window_ = new MainWindow(*this);
window_->initialize();
modules_->initializeAll(context_);
window_->finalizeModules();
launcher_ = new LauncherWindow(*this);
```

Note that `MainWindow` gets `*this` (the application) as its parent. Another convention: dock panels created by modules are parented to the main window, and the main window re-parents them when modules switch — see §5.6.

**(2) Signals, slots, and `Q_OBJECT`.** A signal broadcasts "something happened"; a slot is "the function to run when it does". A class that declares `Q_OBJECT` lets Qt's moc (meta-object compiler) generate the extra code for signals and slots. A real connection:

```cpp
QObject::connect(i18n_.get(), &LanguageManager::localeChanged, this,
                 [this](const QString &locale)
                 {
                     settings_->setLanguage(locale);
                     settings_->save();
                     emit languageChanged(locale);
                     retranslate();
                 });
```

Read it as: when `LanguageManager` emits `localeChanged`, run the lambda. Qt 5's "function pointer syntax" checks parameter types at compile time, which is safer than the older string-based form.

**(3) `QWidget` versus `QWindow`.** A `QWidget` is an ordinary UI control (panel, button, dialog) drawn by Qt; a `QWindow` is a native window that can be handed to Vulkan for direct rendering. The central canvas is a `QWindow` (`CanvasWindow`) embedded with `QWidget::createWindowContainer()` — the only place where game pixels are drawn. Every other panel is a `QWidget`.

**(4) Useful utility classes.** `QAction` is a triggerable command shared by menu items and toolbar buttons; `QUndoStack` manages undo/redo; `QTimer` fires periodically (it drives the canvas render clock); `QJsonDocument`/`QJsonObject` read and write JSON; `QProcess` launches external programs (used to build the game); the `qrc` resource system compiles language catalogs, themes, and icons into the executable.

**(5) `tr()` and translation.** Qt's `tr("...")` is the translation entry point. The repository's `LanguageManager` installs a custom `QTranslator`, so every `tr("English source text")` in the source looks up the catalog and returns the current language; the framework also offers an explicit `i18n->tr("key", "English fallback")`. Both styles are keyed by the **English source text**, so translators maintain one entry per string.

### 3.4 The minimal Vulkan vocabulary

Vulkan is a low-level cross-platform graphics API. You do not need to write Vulkan to read this repository, because the complicated parts are wrapped by `Renderer2D` in `engine/`. But these words appear constantly:

| Concept | One-line explanation | Where it lives here |
|---|---|---|
| instance | entry point for a session with the Vulkan driver | Qt's `QVulkanInstance` (created and owned by Qt) |
| physical device / device | the chosen GPU and the logical device | created inside the engine's `Renderer2D` |
| queue | a channel for submitting commands to the GPU | render and present queues, managed by the engine |
| surface | an abstraction of a drawable window | produced by `QVulkanInstance::surfaceForWindow()` |
| swapchain | a set of images displayed to the screen in turn | managed by the engine, rebuilt on window resize |
| render pass | a description of one rendering pass (clear, draw, present) | a fixed internal engine setup |
| pipeline | rendering state plus shaders | the engine's built-in 2D sprite pipeline |
| command buffer | a recorded list of GPU commands | re-recorded each frame |
| fence / semaphore | CPU-GPU synchronization primitives | frame pacing |

The division of labour that matters most in this guide: **Qt owns `VkInstance` and `VkSurfaceKHR`; the engine owns everything else** (`vstg::gfx::ExternalVulkanContext` receives Qt's handles, and the engine creates only its own device, swapchain, pipelines, and command objects). As a result, editor modules never see Vulkan types; if Vulkan is unavailable, the canvas degrades to a diagnostic line of text and the rest of the editor keeps working.

### 3.5 The JSON content model (schema v2)

All game content is JSON: stages, danmaku, screens, stories, audio, and so on live under the project's `Content/` directory. Each document type has a fixed folder and structure, and its version field is `"formatVersion": 2`. Here is a real stage document (excerpt from `docs/PROJECT_FORMAT.md`):

```json
{
  "formatVersion": 2,
  "id": "stage1",
  "name": {"en": "Night Forest"},
  "background": "bg_forest",
  "music": "bgm_stage1",
  "length": 5400,
  "playerSpawn": [480, 640],
  "events": [
    {"tick": 120, "type": "wave",
     "wave": {"sprite": "enemy_fairy", "pattern": "spiral_orbs",
              "count": 6, "spawnInterval": 30, "hp": 30,
              "path": "left_to_right"}}
  ]
}
```

Four conventions explain this file:

- **The id is the filename**: `stages/stage1.json` has id `stage1`, using the character set `[a-z0-9_-]+`. Other documents are referenced by id (`"background": "bg_forest"`), never by path, so projects can be moved as a whole;
- **Localized text**: fields shown to players are written as `{"en": "...", "zh-CN": "..."}`; fallback order is current locale → `en` → first authored entry;
- **Units**: time uses ticks (60 ticks = 1 second by default), angles use degrees, coordinates use logical pixels on a 960×720 playfield;
- **Deterministic writes**: keys are sorted, indentation is two spaces, and writes go to a temporary file that is then renamed (atomic write), so version-control diffs are stable and regenerated projects rebuild deterministically.

The engine's `vstg::data::ContentDatabase` is the only content read/write entry point. The editor loads the whole `Content/` tree into memory, edits it in place, and lets the database persist it.

### 3.6 Git submodules

`engine/` and `toolchain/` are not ordinary directories: they are **git submodules**. The main repository only remembers "which commit of which external repository these two directories should check out"; the real files live in their own independent repositories (the engine is VulkanSTG_Engine, the toolchain is VulkanSTG_BuildToolchains). The root `.gitmodules` file records the paths and sources (the addresses are elided below):

```text
[submodule "engine"]
	path = engine
	url = …          # engine repository: VulkanSTG_Engine
[submodule "toolchain"]
	path = toolchain
	url = …          # toolchain repository: VulkanSTG_BuildToolchains
```

The benefits: the engine and toolchain are developed, versioned, and reused independently; the Designer only pins a verified revision. The cost: after cloning you must initialize the submodules, or those directories stay empty:

```sh
git clone --recurse-submodules <url>     # fetch them during the clone
git submodule update --init --recursive  # or later, in an existing checkout
```

In daily work, if you only change `designer/`, you never need to touch the submodules. Only when upgrading the engine or toolchain do you update the submodule, then commit the "new submodule revision" in the main repository. This is also why a generated project may **copy** the engine into its own `vendor/VulkanSTG_Engine/` — then the project builds without submodules.

**Recap**

- C++17 essentials: nested namespaces, virtual functions with `override`, `enum class`, `unique_ptr`, lambdas/`std::function`, `std::filesystem`.
- CMake essentials: targets, sources, linked libraries, `add_subdirectory`/`find_package`.
- Qt essentials: QObject parent ownership, signals/slots, QWidget versus QWindow, `tr()` translation.
- Vulkan details stay in the engine; remember "Qt owns the instance/surface, the engine owns the rest".
- Content is schema-v2 JSON: id references, LocalizedText, ticks, deterministic atomic writes.
- Submodules keep the engine and toolchain as independent repositories; remember `git submodule update --init --recursive`.

## 4. Repository map

This chapter is a map: first the repository as a whole, then each directory in turn — what it holds, who owns it, and where its entry files are. You do not need to memorize paths; you only need to know which layer to search when you hear "feature X is implemented there". Paths in this guide are relative to the Designer repository root (`VulkanSTG_Designer/`); only paths inside engine/toolchain use their own repository roots.

### 4.1 Top-level directories

```text
VulkanSTG_Designer/
├── CMakeLists.txt       top-level project: defines version and options, pulls in engine/toolchain, builds designer
├── CMakePresets.json    debug/release and macOS Homebrew Qt presets
├── README.md            product overview and quick start
├── LICENSE              MIT
├── .gitmodules          sources of the engine/ and toolchain/ submodules
├── designer/            Qt 6 editor application (Chapter 6 walks through it file by file)
├── engine/              game engine (submodule; it has its own guide)
├── toolchain/           build toolchain (submodule; it has its own guide)
├── docs/                architecture, operation manual, project format, About page, screenshots
├── scripts/             build/run/test scripts plus i18n and icon tools
├── examples/            generated example projects (StarterProject)
└── templates/           project template documentation (template contents come from the toolchain)
```

There is no business code at the top level: the real code is in `designer/`, `engine/`, and `toolchain/`. The top-level files only combine them.

### 4.2 `designer/`: layers of the Qt application

| Directory | What it holds | Key files |
|---|---|---|
| `designer/app/` | application shell: entry point, session, main window, launcher, shared actions | `main.cpp`, `DesignerApplication.*`, `MainWindow.*`, `LauncherWindow.*`, `CanvasGlyphs.hpp` |
| `designer/app/dialogs/` | all dialogs and help pages | `NewProjectDialog.*`, `SettingsDialog.*`, `SettingsPanel.*`, `HelpCenter.*`, `MarkdownDocument.*`, `ResolutionTestDialog.*`, `ShortcutEditorDialog.*`, `ShortcutCheatSheetDialog.*`, `AboutContent.*`, `AboutDialog.*`, `ManualDialog.*` |
| `designer/app/panels/` | the three permanent dock panels | `ProjectPanel.*` (project/asset tree), `LogPanel.*` (build log), `ValidationPanel.*` (validation results) |
| `designer/framework/` | editor infrastructure independent of any feature (see §4.3) | twelve subdirectories, all "framework" rather than "feature" |
| `designer/platform/vulkan/` | Qt ↔ Vulkan bridge: the only render window | `CanvasWindow.hpp/.cpp` |
| `designer/modules/` | the ten feature editors (see §4.4) | one subdirectory per module plus a `BuiltinModules.cpp` registry |
| `designer/resources/` | resources compiled into the binary | `i18n/*.json` (five languages), `themes/dark.qss`, `light.qss`, `icons/*.svg`, `app.rc.in` |
| `designer/tests/` | framework unit tests | `TestHarness.hpp`, `TestMain.cpp`, and eight test sources |
| `designer/MODULE_GUIDE.md` | the contract for writing a new module | required reading for module authors |

A key layering idea: `framework/` contains capabilities any editor might need (document management, canvas hosting, i18n, settings, shortcuts, themes, validation, shared widgets), while `modules/` contains the logic of one specific editor. If a feature serves one module, it stays in that module; if two or more modules need it, it moves down into `framework/`.

### 4.3 The twelve framework subsystems

| Subdirectory | Responsibility | Representative types/files |
|---|---|---|
| `assets/` | asset index: groups content documents and binary assets, provides localized display names and reference/usage queries | `AssetDatabase` |
| `canvas/` | single-canvas hosting: display settings, resolution simulation, playback control, preview-scene interface, geometry math | `CanvasManager`, `PreviewScene.hpp`, `CanvasGeometry.hpp` |
| `documents/` | global registry of open documents: active document, dirty flags, save/save-all | `DocumentManager`, `OpenDocument` |
| `i18n/` | runtime localization: JSON catalogs, fallback order, `QTranslator` bridge | `LanguageManager` |
| `mathexpr/` | safe math expression language: lexing/parsing, evaluation, LaTeX lowering, C++ emission | `Expression.*` |
| `module/` | module contract, registry, activation and document routing | `EditorModule.hpp`, `ModuleRegistry.*`, `BuiltinModules.hpp` |
| `project/` | project lifecycle: manifest, content loading, saving, imports, build/run, safe folder deletion | `Project`, `ProjectFolder`, `BuildRunner` |
| `settings/` | persisted user preferences (JSON in the application config directory) | `EditorSettings` |
| `shortcuts/` | single source of truth for commands and shortcuts: defaults, user overrides, conflict detection, reset | `ShortcutManager`, `ShortcutSpec` |
| `theme/` | dark/light themes and palettes for custom-painted widgets | `ThemeManager` |
| `validation/` | calls the toolchain validator and converts results into UI issues | `ValidationService`, `ValidationIssue` |
| `widgets/` | reusable controls: property grid, timeline, colour button, 2D vector input, path actions | `PropertyGrid`, `TimelineWidget`, `TimelineModel`, `ColorButton`, `Vector2Edit`, `PathActions` |

### 4.4 `modules/`: the ten feature editors

| Directory | Module | Typical file composition |
|---|---|---|
| `stage/` | stage editor | `StageModule.*` (module), `StageInspector.*` (right panel), `StageTimeline.*` (timeline), `StagePreviewScene.*` (canvas preview), `StageEventEditor.*`, `StageCommands.*` (undo commands), `StageValidation.*`, `StageContentQuery.*` |
| `danmaku/` | danmaku editor | `DanmakuModule.*`, `DanmakuInspector.*`, `DanmakuEmitterEditor.*`, `EmitterTimeline.*`, `DanmakuPreviewScene.*`, `DanmakuSupport.hpp` |
| `bullet/` | bullet designer | `BulletModule.*`, `MathMotionEditor.*`, `CurvePlot.*`, `ShapeEditor.*`, `LaserEditor.*`, `AdvancedBulletEditor.*`, `SpellCardEditor.*`, `BulletPreviewScene.*` |
| `screens/` | screens and splash screens | `ScreensModule.*`, `ScreensInspector.*`, `ScreenElementPanel.*`, `ScreenPreviewScene.*`, `NarrativeWidgets.*` |
| `story/` | story and endings | `StoryModule.*`, `StoryStructurePanel.*`, `StoryFlowWidget.*`, `StoryNodeInspector.*`, `StoryEndingsEditor.*`, `StoryPreviewScene.*` |
| `character/` | characters and portraits | `CharacterModule.*`, `CharacterInspector.*`, `PortraitEditor.*`, `CharacterPreviewScene.*` |
| `background/` | scrolling backgrounds | `BackgroundModule.*`, `BackgroundInspector.*`, `BackgroundPreviewScene.*`, `BackgroundSupport.*` |
| `audio/` | audio library | `AudioModule.*`, `AudioInspector.*`, `AudioAuditioner.*`, `AudioPreviewScene.*`, `AudioTagEditor.*` |
| `fonts/` | in-game fonts | `FontsModule.*`, `FontsInspector.*`, `FontPreviewScene.*`, `FontsSupport.*` |
| `config/` | game configuration | `ConfigModule.*`, `ConfigInspector.*`, `ScreenLayoutEditor.*`, `KeyBindingTable.*`, `ResolutionPresetTable.*`, `BgmStyleTable.*`, `ConfigPreviewScene.*` |

There is a stable naming pattern: `XxxModule` implements the contract, `XxxInspector` is the right-hand property panel, `XxxPreviewScene` is the canvas scene, and `XxxSupport`/`XxxValidation` holds shared helper logic. Once you know the pattern, you can find the entry point of any module directory quickly.

### 4.5 `engine/` and `toolchain/`: remember only the entry points

These two subprojects each have their own code guide, so this guide does not repeat them. But Designer code mentions them constantly, so remember the entry points:

| Engine file you will meet | Purpose |
|---|---|
| `engine/include/vstg/data/ContentDatabase.hpp` / `Types.hpp` | content model and JSON I/O interface (all schema-v2 structs) |
| `engine/include/vstg/preview/Previews.hpp` / `DanmakuPreview.hpp` | engine classes used by editor previews (`StagePreview`, `ScreenPreview`, `StoryPreview`, `BulletPreview`, `DanmakuPreview`) |
| `engine/include/vstg/gfx/Renderer.hpp` / `Font.hpp` | `Renderer2D` (sprite batch renderer), `AssetManager` (texture cache), `FontLibrary` (fonts) |
| `engine/include/vstg/app/Application.hpp` | the GLFW host and fixed-step main loop used by generated games |
| `engine/include/vstg/stg/Simulation.hpp`, `audio/AudioEngine.hpp`, `replay/Replay.hpp` | simulation, audio, replay |

| Toolchain file you will meet | Purpose |
|---|---|
| `toolchain/include/vstg/toolchains/project_generator.hpp` | new project creation: `generateProject()` and `ProjectGenerator` |
| `toolchain/include/vstg/toolchains/content_validator.hpp` | content validation: validator and diagnostics |
| `toolchain/include/vstg/toolchains/pack_file.hpp`, `replay_file.hpp`, `shader_compiler.hpp` | packing, replay, shader compilation |
| `toolchain/src/main.cpp` | the `vstg` command-line entry point (`init`/`validate`/`pack`/`replay`/`shader`/`crc32`/`version`) |

### 4.6 Support directories and code size

`docs/` holds four reference documents (architecture, operation manual, project format, upgrade notes) plus screenshots. `scripts/` holds the build/run/test scripts, `extract_i18n.py` (extracts English source strings from the code and regenerates the language catalogs), and `make_app_icon.py` (generates the application icon). `examples/StarterProject` is a generated example project. `templates/` holds only a README; the actual template contents come from the toolchain generator.

Code size (`.cpp` + `.hpp` lines, to give you a feel for the proportions):

| Part | Lines (approx.) | Notes |
|---|---|---|
| `designer/modules/` | 34,000 | ten feature editors, the largest part of the repository |
| `designer/app/` | 10,200 | shell, dialogs, panels |
| `designer/framework/` | 10,000 | editor infrastructure |
| `designer/platform/` | 700 | the canvas window, the only place touching Vulkan |
| `designer/tests/` | 3,500 | framework tests |
| **designer total** | **58,400** | the scope of Chapter 6 in this guide |
| `engine/include` + `engine/src` | 21,800 | the engine (plus about 7,600 lines of tests) |
| `toolchain/include` + `toolchain/src` | 13,500 | the toolchain (plus about 2,300 lines of tests) |

### 4.7 Naming and path conventions

- File names use UpperCamelCase (`MainWindow.cpp`); directory names use lowercase (`framework/canvas/`);
- Every module directory follows the §4.4 pattern, and module classes end with `XxxModule`;
- Headers use `#pragma once`; there are no old-style `.h` headers;
- Paths in this guide are **always relative to the Designer repository root**, for example `designer/framework/canvas/CanvasManager.hpp`; the engine and toolchain guides use their own roots;
- A "content path" such as `Content/stages/stage1.json` refers to a **project's** content directory, not to a path in this repository.

**Recap**

- The top level holds only build files and documentation; code lives in `designer/`, `engine/`, and `toolchain/`.
- `designer/framework/` is reusable infrastructure, `designer/modules/` holds the ten editors; the boundary is clear.
- Module directories follow a stable naming pattern: `Module` / `Inspector` / `Timeline` / `PreviewScene` / `Support`.
- For the engine and toolchain you only need the entry headers; details are in their own guides.
- Module code is more than half of the designer; reading framework before modules is the most efficient order.

## 5. Architecture and data flow

The first four chapters answered "what is it" and "where is it". This chapter answers "how does it work together": a click leaves a window event, passes through a set of objects, and ends up as a frame on the canvas, a JSON file on disk, or a running game. This is the most important chapter in the book; every file in Chapter 6 and every flow in Chapter 7 builds on the model established here.

### 5.1 Layers and dependency direction

```text
┌────────────────────────────────────────────────────────────────┐
│ designer/   the Qt 6 application                               │
│   app/        shell: session, launcher, main window, dialogs   │
│   framework/  infrastructure: documents, canvas, project, i18n,│
│               settings, module system                          │
│   modules/    ten feature editors (only use framework's public │
│               interfaces)                                      │
│   platform/vulkan/  the Qt ↔ Vulkan bridge (only render window)│
└───────────────┬───────────────────────────┬────────────────────┘
                │ links                     │ links
        ┌───────▼────────┐          ┌───────▼────────────┐
        │ engine/        │          │ toolchain/         │
        │ simulation/    │          │ validation/        │
        │ rendering/     │          │ generation/pack/   │
        │ content        │          │ replay             │
        └───────┬────────┘          └───────┬────────────┘
                │                           │
                └────────► C++17 standard library ◄───┘
```

Three rules run through all the code:

1. **The engine does not know Qt exists.** No public header in `engine/` mentions `QString`, `QWidget`, or `QObject`; it uses `std::string`, `std::filesystem`, and its own data types. This lets the engine be reused by standalone games, tests, and tools.
2. **The toolchain does not know the UI exists.** It depends only on the standard library and `nlohmann/json`, so it can be linked into the Designer as a library *or* compiled into the standalone `vstg` command-line program.
3. **The UI knows both exist but uses them only at the boundary.** The Designer has adapter code that converts `std::string` to `QString` and engine errors to dialog text; everywhere else the types stay separated. This boundary is clearest in files such as `framework/project/Project.cpp` and `framework/validation/ValidationService.cpp`.

### 5.2 The application shell: launcher + main window

The application has exactly one "manager": `designer/app/DesignerApplication`. It owns all services, the launcher, and the main window, decides where a run starts, how projects open, and in what order everything is torn down. `main.cpp` does only four things: create `QApplication`, set the application name/version/icon, create `DesignerApplication`, and enter the event loop (`app.exec()`).

The creation order inside `DesignerApplication::initialize()` is worth remembering (it also explains object ownership):

1. prepare the Vulkan environment (locate the MoltenVK loader on macOS);
2. create `MainWindow` (**hidden**); the main window creates the single Vulkan canvas and all dock panels;
3. let `ModuleRegistry` initialize the ten modules with the shared `EditorContext`;
4. create the `LauncherWindow`;
5. connect global signals for language, theme, and project-opened events.

Then `start()` decides what the first screen is. The rule is "launcher by default, session restore as the exception":

```text
 startup
   │  shouldRestoreLastProject()?
   │  = openLastProject && lastProjectWasOpen && project.vstg.json readable
   ├─ yes ──► open the last project ──► main window
   └─ no  ──► launcher (Projects / Settings / About)
                 │ New / Open Project
                 ▼
               main window ── "Close Project" ──► launcher
```

This rule reads two persisted values from `EditorSettings`: the startup preference `general.openLastProject` (default: restore the last project) and the session flag `files.lastProjectWasOpen`. A project is reopened directly only when both are true **and** its `project.vstg.json` still exists; otherwise the launcher appears. A moved or deleted project falls back to the launcher silently, with no startup error dialog. Every open/new-project path sets the session flag to true, "Close Project" sets it to false, and quitting persists it before the project is destroyed — so the next launch knows whether to restore or show the launcher.

This two-window structure is similar to a JetBrains IDE. Because the launcher and main window take turns being visible, `main.cpp` calls `app.setQuitOnLastWindowClosed(false)`; otherwise hiding the launcher for a moment would make Qt think "the last window was closed" and quit. Quitting is requested explicitly through `DesignerApplication::requestQuit()`.

The launcher itself (`LauncherWindow`) is a fixed 960×640, 3:2 window: a Projects / Settings / About icon sidebar on the left and a `QStackedWidget` on the right. The three pages reuse main-window capabilities: the embedded `SettingsPanel` on the Settings page is the same panel code as the main window's *Tools → Settings* dialog, and the About page's `HelpCenter` shares Markdown rendering and `AboutContent` with *Help → Operation Manual*. Rows on the Projects page support search and a three-dot menu (open, reveal in file manager, copy path, rename, remove from recents, delete project folder).

### 5.3 Shared services and `EditorContext`

`DesignerApplication` holds eleven services in `std::unique_ptr`, each with one job:

| Service | Responsibility |
|---|---|
| `EditorSettings` | JSON persistence of user preferences (language, theme, recent projects, canvas, build, shortcut overrides, session flag) |
| `LanguageManager` | five-language JSON catalogs, runtime switching, `QTranslator` bridge |
| `ThemeManager` | dark/light themes, palettes, SVG checkmark indicators |
| `ShortcutManager` | registration of all commands, default shortcuts, user overrides, conflict detection, reset |
| `CanvasManager` | owner of the single canvas: creates the window, swaps scenes, playback control, resolution simulation |
| `Project` | the open project: manifest, `ContentDatabase`, saving, imports, asset paths |
| `AssetDatabase` | categorized asset index, localized display names, reference/usage queries |
| `DocumentManager` | global list of open documents, active document, dirty flags, save-all |
| `ModuleRegistry` | registration, initialization, activation, document routing, shutdown of the ten modules |
| `BuildRunner` | drives CMake configure/build/run through `QProcess`, streams the log into the UI |
| `ValidationService` | calls the toolchain validator and converts diagnostics into UI issues |

Modules do not depend on `DesignerApplication` directly; they receive pointers to these services through a **context struct**:

```cpp
struct EditorContext
{
    QMainWindow *window{nullptr};
    Project *project{nullptr};
    AssetDatabase *assets{nullptr};
    CanvasManager *canvas{nullptr};
    DocumentManager *documents{nullptr};
    ShortcutManager *shortcuts{nullptr};
    LanguageManager *i18n{nullptr};
    // …
    std::function<void(const QString &)> status;   // status-bar message
    std::function<void(const QString & title, const QString & message)> error; // error box
    std::function<void(const QString & actionId)> executeAction; // run a command
};
```

This is classic dependency injection: a module only knows what capabilities it needs, not who creates them. The benefit is that modules can be tested in isolation and framework changes do not force module edits. Note that the last three members are **callbacks**, not pointers — modules ask for "show a status" or "run a global command" without touching the main window directly.

### 5.4 Content, documents, and undo: how data flows

The life of content data is one chain:

```text
project folder Content/*.json
        │  load (once, when a project is opened)
        ▼
engine::data::ContentDatabase (all documents in memory; the single source of truth)
        │  modules fetch by id and modify
        ▼
module editing state + QUndoStack (undo snapshots)
        │  on save, hand over to Project → ContentDatabase
        ▼
atomic write back to Content/*.json (temp file + rename; sorted keys, 2-space indent)
```

The key actors:

- **`ContentDatabase`** is the in-memory content database. It parses each document type under `Content/` into a strongly typed struct (`Stage`, `Character`, `ScreenSpec`, …) and indexes them by `DocumentType` + id. Modules call functions such as `content.findStage(id)` to get a mutable pointer.
- **`Project`** represents an open project folder. It owns the `ContentDatabase` and handles open/close, manifest I/O, creating/deleting/renaming content documents, asset imports, and persistence entry points such as `saveContentDocument()`.
- **`DocumentManager`** stores no data; it only records which documents are open in editors, which one is active, and which are dirty. The title asterisk, `File → Save`/`Save All`, and the unsaved-changes prompt all read it.
- **`QUndoStack`** is one undo stack per document. This repository uses **snapshot commands**: save a full copy of the document before editing, and restore it as a whole on undo. That is simple and reliable at this content size (a stage has a few hundred events). Continuous drags (dragging an event on the timeline) only update temporary state during the drag and **commit one command on mouse release**, so one drag equals one undo step.

One more discipline: **no module may write JSON itself**. Every save goes through `Project`/`ContentDatabase`, so atomic writes, field order, schema migration, and error handling have exactly one implementation. After structural changes (adding/removing events, changing references), modules also notify the canvas to refresh (`canvas->refreshProject()`), which reloads textures and previews.

### 5.5 The single canvas: rendering, clocks, resolution

This is the hardest architectural rule: **every game pixel appears only on the central Canvas of the main window**. It is implemented like this:

```text
QMainWindow
├── QMenuBar / QToolBar / QDockWidget panels   (plain Qt widgets, never draw game pixels)
└── central widget = CanvasManager::widget()
        └── QWidget::createWindowContainer(CanvasWindow : QWindow)
                ├── QVulkanInstance (owned by Qt: VkInstance + VkSurfaceKHR)
                └── vstg::gfx::Renderer2D (owned by the engine: device, swapchain, pipelines, commands)
                      └── PreviewScene::draw(...)   ← the only call that draws the game
```

The division of labour:

- **The Qt side** creates and owns the `QVulkanInstance` and the surface, and embeds the native window into the Qt layout;
- **The engine side** receives those handles through `vstg::gfx::ExternalVulkanContext` and creates only its own device, swapchain, pipelines, and command objects; it never destroys Qt-owned objects;
- **Modules** never touch Vulkan: they implement the `PreviewScene` interface and delegate drawing to engine preview classes. `CanvasWindow` calls the active scene's `draw()` between `beginFrame()`/`endFrame()` every frame.

A module's preview scene is very thin. A typical implementation (real code from `designer/MODULE_GUIDE.md`):

```cpp
class StagePreviewScene final : public PreviewScene {
    QString previewName() const override { return tr("stage"); }
    QSize logicalSize() const override { return QSize(config.logicalWidth, config.logicalHeight); }
    bool usesTimeline() const override { return true; }
    void seek(int tick) override { preview.seek(tick); }
    void advance(int tick) override { preview.advance(1); }
    void draw(vstg::gfx::Renderer2D& r, const PreviewServices& s, double interpolation) override {
        preview.draw(r, *s.assets, *s.fonts, options);
    }
};
```

`preview` is the engine's `vstg::preview::StagePreview`. This way what the editor shows and what the game runs use the same simulation, the same rendering, and the same fonts — the "what you see is what the game runs" promise.

**Two clocks.** `CanvasWindow` maintains two time sources; understanding the difference explains why the preview does not stutter:

| Clock | Driven by | Rate | Purpose |
|---|---|---|---|
| render clock | `QTimer` (~16 ms) plus vsync | display refresh rate | present each frame |
| simulation clock | fixed-step accumulator | exactly 60 Hz | deterministic STG logic ticks |

`PreviewScene::advance(tick)` is called once per simulation tick; `seek(tick)` must **deterministically rebuild** the scene at any tick (timeline scrubbing depends on it). Rendering may use an interpolation factor to smooth the image, but interpolation never changes game state — exactly as in the generated game.

**Resolution simulation.** The canvas tracks two sizes: the **content size** (the active scene's `logicalSize()`, the coordinate space the author draws pixels in — which may become 1280×720 because of the game screen layout) and the **simulated frame size** (the resolution the user picked in the canvas header, e.g. 1920×1080). By default the simulated frame follows the content size, so no scaling happens; once a resolution is explicitly chosen, `CanvasManager::setSimulatedResolution()` locks it and `computeContentTransform()` in `framework/canvas/CanvasGeometry.hpp` computes the scale and offset that fit the content into the frame using letterbox (uniform scale with black bars), stretch (independent x/y scale), or integer scale (whole-number pixel-perfect upscale). The renderer applies this transform to every vertex, and mouse picking applies its inverse, so click coordinates always map back to content coordinates.

**Direct manipulation on the canvas.** The canvas is not only a viewer; it is an editing surface. Mouse events are first mapped from window pixels to logical coordinates by `mapWindowToLogical()`, then passed to `PreviewScene::onPointerPress/Move/Release/DoubleClick`. Scenes hit-test against exactly the geometry they draw (stage event markers, screen element rectangles, story nodes, portrait expressions, …) and sync selection to the timeline and inspector. During a drag the state is temporary; the undo command is committed on release.

**When Vulkan is unavailable**, `CanvasManager::initialize()` returns false, the canvas area shows a diagnostic line of text, and the rest of the editor (menus, panels, project tree) keeps working — no crash and no hidden second render surface.

**Shutdown order** (detailed in §7.7): stop rendering and detach the scene first, then destroy the modules that own the scenes, then destroy the windows and release the `QVulkanInstance`. This order was fixed after an exit crash caused by touching a destroyed `PreviewScene`; it is the most important lifetime convention in the repository.

### 5.6 The module system: one contract, ten implementations

All ten editors are subclasses of `EditorModule`, defined in `designer/framework/module/EditorModule.hpp`. A module must answer these questions:

| Contract method | Question it answers |
|---|---|
| `id()`, `titleKey()`, `iconText()`, `order()` | identity, display name, and position in the editor switcher |
| `initialize(EditorContext&)` | build the module's widgets and actions at startup (called once) |
| `retranslate()` | rebuild every visible string when the language changes |
| `documentTypes()`, `openDocument()` | which content documents the module edits and how to open one by id |
| `inspectorWidget()`, `timelineWidget()`, `extraPanelWidget()` | right-hand inspector, bottom timeline, extra panel (owned by the module, mounted by the main window) |
| `previewScene()` | the module's canvas preview scene (may be null) |
| `onActivated()` / `onDeactivated()` / `onProjectOpened()` / `onProjectClosed()` | lifecycle callbacks |
| `hasUnsavedChanges()`, `saveCurrentDocument()`, `currentDocumentName()` | unsaved state and the save entry point |

`ModuleRegistry` **statically registers** all modules at startup (`designer/modules/BuiltinModules.cpp` is the only registry) and then calls `initialize()` on each in order. On activation the main window re-parents the module's panels from "hidden widgets created by the module" into the dock areas and swaps the canvas scene; deactivation reverses this. Because the panels are always owned by the module, the main window must not delete them.

There is a subtle panel-creation rule the repository documents explicitly: modules lazily create their inspector/timeline widgets with the main window as parent, and only the active module's widgets are re-parented into the dock stacks. If a project is opened while the main window is still hidden, Qt displays never-explicitly-hidden child widgets at the window origin — so every inactive module's panel would pile up over the menu bar. The fix is `MainWindow::hideInactiveModulePanels()`: after a project opens and whenever the window is shown, hide every module widget that is not currently docked. Any new module or dock panel must follow the same rule.

**Steps to write a new module** (if you want to extend the editor):

1. create `XxxModule.hpp/.cpp` under `designer/modules/<name>/`, inherit `EditorModule`, implement the pure virtual functions;
2. provide a factory function `std::unique_ptr<EditorModule> createXxxModule();`;
3. register it in `registerBuiltinModulesImpl()` in `BuiltinModules.cpp`;
4. if you need a new content type, first extend the engine's `DocumentType`/`Types.hpp`/`ContentDatabase` (a cross-project change);
5. route every UI string through i18n (rebuild in `retranslate()`) and register every command through `ShortcutManager::defineAction()`;
6. if the module has a canvas preview, implement `PreviewScene` and delegate to engine preview classes; if it allows direct canvas editing, implement the pointer callbacks and reuse the engine's hit-testing (`pickEventAt`, etc.).

### 5.7 Two layers of localization

Localization in this repository has two independent layers; confusing them is the most common misunderstanding:

```text
Layer 1: editor UI language (LanguageManager)
  en.json (keyed by English source text, generated by scripts/extract_i18n.py)
     │
     ├── LanguageManager::tr(key, fallback) ── explicit key style
     └── LanguageManager::JsonTranslator : QTranslator ── makes every QObject::tr("English") work too
     ▼
  menus / dock panels / dialogs / module widgets / canvas overlays

Layer 2: game content language (LocalizedText)
  localized fields inside every content document: {"en": "...", "zh-CN": "...", ...}
     ▼
  engine previews and the generated game resolve "current locale → en → first authored entry"
```

Layer 1 is keyed by the **English source text** (or a stable dotted key such as `module.stage.title`), so both call styles in the source can be translated and translators maintain one entry per string. A miss falls back in order: current catalog → English fallback in the current catalog → English catalog → the call-site fallback → the key itself. The five catalogs are `en`, `zh-CN`, `zh-TW`, `ja`, and `ko`; `python3 scripts/extract_i18n.py --check` verifies coverage and fails when entries are missing.

Layer 2 is handled by the engine's `vstg::data::LocalizedText`: names, dialogue, titles, and other player-visible strings are "locale → string" maps, edited per language in the editor, stored in the content JSON, and resolved by previews and the final game with the same fallback order. Content ids, file names, and JSON field names are never translated.

### 5.8 Threading model

The rules are simple but must be followed:

- **UI, rendering, and simulation all run on the GUI thread.** The fixed-step simulation is cheap (well under 1 ms even for thousands of bullets), so keeping it on the main thread removes synchronization and preserves determinism;
- **Audio has its own device thread** (the miniaudio callback); `AudioEngine` protects bookkeeping with a mutex, and fades are advanced by the GUI thread's `update(dt)`;
- **Future heavy work** (thumbnail decoding, packaging) must use `QtConcurrent` off the main thread and marshal results back; no Vulkan object may ever be touched off the GUI thread.

### 5.9 Key invariants: a checklist while reading code

The architecture document ends with a list of invariants. Use it as a checklist while reading Chapter 6:

1. game pixels never appear outside `designer/platform/vulkan/CanvasWindow.cpp`;
2. `engine/` contains no Qt header and no UI code;
3. references inside `Content/` always use ids, never absolute paths;
4. every save goes through `ContentDatabase`; modules never write JSON by hand;
5. every user-visible string has an English fallback and a catalog entry;
6. every user action has a `ShortcutManager` command id (customizable and displayed);
7. `PreviewScene::seek()` is deterministic, and rendering never mutates simulation state;
8. builds stay warning-clean (`-Wall -Wextra -Wpedantic`) and tests stay green;
9. canvas hit-testing uses the same geometry as engine preview drawing, and one drag produces exactly one undo step;
10. layout-dependent code reads `data::layoutMetrics()` instead of hard-coding 960×720;
11. startup follows the launcher/session rule, and shutdown follows the order in §5.5.

**Recap**

- `DesignerApplication` owns all services, the launcher, and the main window; `main.cpp` is only the entry point.
- The first screen is decided by the "restore last project" preference plus the session flag; the two windows take turns.
- Modules use shared services through pointers injected via `EditorContext`; they do not depend on the shell directly.
- Content has one source of truth (`ContentDatabase`), saving goes through `Project`, and undo uses one `QUndoStack` snapshot per document.
- The single canvas is owned by `CanvasWindow`, modules only implement `PreviewScene`; the render clock and the 60 Hz simulation clock are separate.
- Modules are statically registered `EditorModule` subclasses; panels belong to modules and are mounted by the main window.
- UI localization (language catalogs) and content localization (`LocalizedText`) are two independent mechanisms.

The big picture is now in place. Chapter 6 walks through the `designer/` code directory by directory; if you forget which layer a file belongs to while reading it, come back to §5.1 and §5.3. Chapter 7 turns these components into seven end-to-end flows.


## 6. Code walkthrough

This chapter walks through **every first-party source file** of the Designer in directory order. Sections 6.1–6.14 cover the whole "shell" layer: the build scripts at the repository root, all editor infrastructure under `designer/framework/`, and the single Vulkan canvas under `designer/platform/vulkan/`. Feature modules (`designer/modules/`), the application windows (`designer/app/`), tests and resources are covered by the chapters that follow.

Every important file uses the same five sub-headings: What problem it solves, Key pieces, How it works, How it connects and Beginner note. Small or repetitive files use a table instead. Jargon is glossed the first time it appears.

### 6.1 Build system and repository skeleton

In this chapter: read three CMake files and one presets file, and you will know how the repository turns source files into an executable — which project owns the engine, which owns the toolchain, and which owns the editor window.

| File | Lines | Role |
|---|---|---|
| `CMakeLists.txt` | 153 | Superproject entry: version, options, assembly order of the three subprojects |
| `CMakePresets.json` | 85 | CMake presets: pick Debug/Release and a Qt path without typing long commands |
| `designer/CMakeLists.txt` | 241 | Defines the `vstg_designer` executable, resources, test target and install rules |

#### `CMakeLists.txt` — the build entry of the whole repository (153 lines)

**What problem it solves**: CMake is a "describe, then generate" build tool. A `CMakeLists.txt` describes targets (a target is a buildable unit such as an executable or a library); the configure step reads it and generates files Ninja or Make can execute. This root file assembles the embedded engine (`engine/`), the embedded toolchain (`toolchain/`) and the Qt 6 editor (`designer/`). The first two are git submodules (pinned pointers to other git repositories), so a fresh clone must use `--recurse-submodules`.

**Key pieces**:
- `VSTG_DESIGNER_VERSION_STRING` — the single version line to edit, currently `"Release 26.12.102"`; it may contain a stage word and spaces and is shown in the launcher, the window title and the About page.
- `VSTG_DESIGNER_VERSION_OVERRIDE` — optional `-D` override used by packaging and CI.
- `string(REGEX MATCH ...)` plus `project(...)` — extract a numeric version from the display string, because `project(VERSION ...)` accepts only `x.y.z`.
- Eight `option(...)` switches plus a `foreach` submodule check — control whether to build the Qt app, tests, install rules, engine audio/GLFW/examples, the standalone `vstg` CLI and shared libraries, and report unchecked-out submodules during configure instead of letting `add_subdirectory()` fail on a missing `CMakeLists.txt`.
- `add_subdirectory(engine EXCLUDE_FROM_ALL)` — add the engine to the same build but keep its targets out of the default build; `add_custom_target(... ALL DEPENDS vstg_tests)` then pulls the binaries that are actually needed back in.
- `find_package(Qt6 6.5 QUIET ...)` — if Qt is missing, warn and skip the editor; the engine and toolchain still build.

**How it works**:
1. Read the version string, extract the numeric part and call `project()`; set C++17, position-independent code and `compile_commands.json` output, defaulting the build type to `RelWithDebInfo` when none was given.
2. Check the submodules, translate options into engine/toolchain cache variables, call `add_subdirectory`, then look for Qt: enter `designer/` when found, warn otherwise.
3. Print a build summary (version, engine, toolchain, Qt, build type).

```cmake
string(REGEX MATCH "[0-9]+\\.[0-9]+(\\.[0-9]+)?" VSTG_DESIGNER_VERSION_NUMERIC
        "${VSTG_DESIGNER_VERSION_STRING}")
if (NOT VSTG_DESIGNER_VERSION_NUMERIC)
    message(FATAL_ERROR "VSTG_DESIGNER_VERSION_STRING has no numeric version: '${VSTG_DESIGNER_VERSION_STRING}'")
endif ()
project(VulkanSTG_Designer VERSION ${VSTG_DESIGNER_VERSION_NUMERIC} LANGUAGES CXX)
```

**How it connects**: it calls down into `engine/CMakeLists.txt` and `toolchain/CMakeLists.txt` (through `add_subdirectory` and cache variables) and sideways into `designer/CMakeLists.txt`; the `VSTG_ENGINE_VERSION` and `VSTG_TOOLCHAIN_VERSION` values used there are exported by those two subprojects.

**Beginner note**: CMake comes down to three pairs: configure time vs build time, variable scope (`PARENT_SCOPE` is how a subdirectory hands a value to its parent), and targets vs files (you link `vstg::engine`, not a path on disk).

#### `CMakePresets.json` — remembering how to configure (85 lines)

**What problem it solves**: CMake command lines are long, and every machine ends up with a different build directory. A presets file stores "which generator, which build directory, which cache variables" as JSON, so one command such as `cmake --preset debug-homebrew-qt` reproduces the same configuration.

**Key pieces**:
- `version: 3` and `cmakeMinimumRequired` 3.24 — the preset file format version and minimum CMake version.
- `configurePresets` — `base` is a `hidden: true` template (not used directly) with the Ninja generator, a build directory of `${sourceDir}/build/${presetName}`, and `CMAKE_EXPORT_COMPILE_COMMANDS` enabled (generates `compile_commands.json` for editors and static analysis).
- `debug` / `release` — inherit `base` and set `CMAKE_BUILD_TYPE` to `Debug` and `RelWithDebInfo`.
- `debug-homebrew-qt` / `release-homebrew-qt` — inherit one more level and point `CMAKE_PREFIX_PATH` at Homebrew's Qt, `/opt/homebrew/opt/qt`.
- `buildPresets` and `testPresets` — companions for `cmake --build` and `ctest`; the test presets enable `outputOnFailure`.

```json
{
  "name": "base",
  "hidden": true,
  "generator": "Ninja",
  "binaryDir": "${sourceDir}/build/${presetName}",
  "cacheVariables": { "CMAKE_EXPORT_COMPILE_COMMANDS": "ON" }
}
```

**How it works**: `cmake --preset <name>` reads the preset → the generator and build directory are fixed → the configure step applies `cacheVariables` → `cmake --build --preset <name>` and `ctest --preset <name>` reuse the same configuration.
**How it connects**: the build directories it creates (`build/debug`, `build/release`, ...) are ignored by `.gitignore` and reused by helper scripts; `CMAKE_PREFIX_PATH` is what lets `find_package(Qt6)` find Qt.

**Beginner note**: the generator decides which underlying build tool runs (`-G Ninja` selects Ninja); `${sourceDir}` and `${presetName}` are preset-file substitutions, not shell variables.

#### `designer/CMakeLists.txt` — the editor executable (241 lines)

**What problem it solves**: this file packs every `.cpp`/`.hpp` under `designer/`, five translation catalogs, two themes, icons, the engine library, the toolchain library, Qt and Vulkan into one executable named `vstg_designer`. It also defines the unit-test target `vstg_designer_tests`.

**Key pieces**:
- `find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Concurrent Svg)` and `find_package(Vulkan REQUIRED)` — dependency declarations; `Svg` is needed for the SVG indicators used by the QSS.
- `qt_standard_project_setup()` — the recommended one-line Qt initialisation (enables AUTOMOC/AUTOUIC, so the `Q_OBJECT` macro is processed by moc).
- `vstg_deploy_qt_runtime(target)` — a Windows-only helper that runs `windeployqt`, copies the MinGW runtime DLLs, and additionally copies the `qoffscreen.dll`/`qminimal.dll` platform plugins so the GUI, `ctest` and double-clicking the `.exe` all work.
- `file(GLOB_RECURSE ...)` plus `qt_add_executable(vstg_designer ...)` — collect sources from `app/`, `framework/`, `platform/` and `modules/` (`CONFIGURE_DEPENDS` makes new files re-configure automatically) and create the Qt executable target.
- `qt_add_resources(...)` — compiles `resources/i18n/*.json` (en, zh-CN, zh-TW, ja, ko), `resources/themes/dark.qss`, `light.qss`, several SVG icons and `app.png` into the binary; at runtime they are read as `:/i18n/en.json`.
- `target_include_directories` / `target_link_libraries` — add include paths (`designer/`, `engine/include`, `toolchain/include`) and link the five Qt modules, `vstg::engine`, `vstg::toolchains` and `Vulkan::Vulkan`.
- Windows icon — `enable_language(RC)` plus `configure_file(resources/app.rc.in ...)`; under MinGW the resource is compiled separately into an `.obj` so `windres` never fails on paths that contain spaces.
- `target_compile_definitions` — turn version strings and source directories into macros: `VSTG_DESIGNER_VERSION`, `VSTG_ENGINE_VERSION_STRING`, `VSTG_TOOLCHAIN_VERSION`, `VSTG_ENGINE_SOURCE_DIR`, `VSTG_TOOLCHAIN_SOURCE_DIR`, `VSTG_DESIGNER_SOURCE_DIR`, `VSTG_QT_VULKAN_LIB`.
- `vstg_designer_tests` — a smaller target that only picks test sources and framework files that do not need a Vulkan device (`Expression.cpp`, `LanguageManager.cpp`, `ProjectFolder.cpp`, `EditorSettings.cpp`, `ShortcutManager.cpp`, `ThemeManager.cpp`, `TimelineWidget.cpp`, `MarkdownDocument.cpp`), with extra macros pointing at the source and i18n directories.

```cmake
qt_add_resources(vstg_designer "designer_resources"
        PREFIX "/"
        BASE "${CMAKE_CURRENT_SOURCE_DIR}/resources"
        FILES
        resources/i18n/en.json
        resources/i18n/zh-CN.json
        ...)
```

`PREFIX "/"` sets the runtime path prefix and `BASE` strips the directory prefix, which is why the runtime reads `:/i18n/zh-CN.json` instead of the on-disk path.

**How it works**: `find_package` finds Qt and Vulkan → sources are collected → the executable target is created → `qt_add_resources` packs resources → libraries are linked and version macros defined → (Windows) the runtime is deployed → optionally test targets and install rules are registered.
**How it connects**: the root `CMakeLists.txt` calls `add_subdirectory(designer)` after finding Qt; this file links the two libraries exported by `engine/` and `toolchain/`; the macros it defines are used by `app/DesignerApplication.cpp` (About page, launcher path hints) and by test files.

**Beginner note**: a CMake "compile definition" is nothing more than a `-DFOO=...` flag on the compiler command line; C++ code reads it with `#ifdef FOO` or as a string literal.

**Recap**: the root CMake file assembles three subprojects and handles git submodules; the presets file freezes build parameters; `designer/CMakeLists.txt` packs translations, themes and icons into one executable through the resource system; compile definitions are the channel for version information between CMake and C++.

### 6.2 `framework/assets` — the asset index of a project

In this chapter: the engine's `ContentDatabase` is the single source of truth for document data; `AssetDatabase` is a view on top of it that is convenient to display and query.

| File | Lines | Role |
|---|---|---|
| `framework/assets/AssetDatabase.hpp` | 92 | Declares `AssetEntry` and the public `AssetDatabase` interface |
| `framework/assets/AssetDatabase.cpp` | 398 | Categorised listing, localised names, binary asset scan, reference queries, new-id suggestions |

#### `framework/assets/AssetDatabase.cpp` — implementing the asset index (398 lines)

**What problem it solves**: the project tree, the asset browser and the delete-confirmation dialog all need the same answers: which stages/backgrounds/audio files exist, what references this background, and what a new document should be called. That is editor-view work rather than engine-runtime work, so it gets its own index class.

**Key pieces**:
- `collect<Map, GetName>(map, type, locale, getName)` — an internal template that walks one `ContentDatabase` map, resolves each document's `LocalizedText` display name for the locale, and returns an `AssetEntry` list sorted by id.
- `typeTitleKey()` / `typeEnglishName()` / `typeIcon()` — pure lookup tables mapping a `DocumentType` to an i18n key, an English fallback name, and a three-letter badge (`STG`, `DMK`, `UI`, ...).
- `isDocumentType()` — separates real content documents from the special `Manifest`/`Project` types.
- `rebuild()` / `scanBinaryAssets()` — clear the lists, recurse with `QDirIterator` through `Content/textures` (png/jpg/jpeg/bmp/tga), `Content/audio` (wav/mp3/ogg/flac) and `Content/fonts` (ttf/otf/ttc), store sorted relative paths, then emit `rebuilt()`.
- `entries(DocumentType)` — one switch that dispatches a type to `content.stages()`, `content.patterns()` and so on, then hands it to `collect`.
- `suggestNewId()` — picks a type prefix (`stage`, `pattern`, `bg`, ...) and counts from `_01` to `_999` for the first free id.
- `usagesOf()` / `isReferenced()` — reverse-reference lookup: walk stages, stories, screens, danmaku patterns, spell cards and game configs and check whether any field equals the target id, returning readable labels such as `Stage: stage_01`. The delete flow uses it to warn before removing an asset that is still referenced.

```cpp
for (const auto &[patternId, pattern]: content.patterns())
{
    const QString label = QStringLiteral("Danmaku: %1").arg(QString::fromStdString(patternId));
    for (const auto &emitter: pattern.emitters)
    {
        if (type == DocumentType::BulletShape &&
            (contains(emitter.shapeId) || contains(emitter.bullet.shapeId))) add(label);
        if (type == DocumentType::BulletMotion && contains(emitter.motionId)) add(label);
    }
}
```

**How it works**: `Project` calls `setProject()` after opening → `rebuild()` scans binary assets and emits a signal → panels call `entries()` for one document kind → delete and rename flows call `usagesOf()`, `isReferenced()` and `suggestNewId()`.
**How it connects**: `Project` supplies the open state (`isOpen()`, `content()`, `contentRootPath()`); project/asset panels and module inspectors call it, and so does the delete flow. It never writes to disk or changes data.

**Beginner note**: `AssetDatabase::locale_` is only set to `"en"` at construction, and `entries()` uses that default; when the UI needs a name in the current language it calls `displayName(type, id, locale)`. A good reading order is the three lookup tables in `typeEnglishName()` (to learn which document types exist), then the dispatch in `entries()`, then the reference graph in `usagesOf()`.

**Recap**: `AssetDatabase` is a **read-only view** over the engine content database. It flattens fifteen document kinds into `AssetEntry`, scans image/audio/font files on disk, and uses reverse-reference queries to make deletes safe.

### 6.3 `framework/canvas` — three contracts behind the single Vulkan canvas

In this chapter: the editor is only allowed one Vulkan render surface. This section explains how a module hands its picture to that surface (`PreviewScene`), how content size is scaled into a simulated resolution (`CanvasGeometry`), and who owns the canvas lifecycle and playback clock (`CanvasManager`).

| File | Lines | Role |
|---|---|---|
| `framework/canvas/PreviewScene.hpp` | 102 | The pure-virtual contract between modules and the canvas: drawing, timeline, pointer input |
| `framework/canvas/CanvasGeometry.hpp` | 94 | Pure geometry: scale and offset that fit content size into the simulated frame |
| `framework/canvas/CanvasManager.hpp` | 212 | Canvas manager interface and display-settings struct |
| `framework/canvas/CanvasManager.cpp` | 401 | Creates the canvas, switches preview scenes, resolution model, playback, toolbar |

#### `framework/canvas/PreviewScene.hpp` — what a module draws and how the canvas draws it (102 lines)

**What problem it solves**: if every module created its own Vulkan surface, the editor would have several GPU canvases and resource sets fighting over one window. This header sets one architectural rule: **only `CanvasWindow` touches `Renderer2D`**; modules implement `PreviewScene` and the canvas calls `draw()` once per frame. A preview also needs its own clock, a scrubbable timeline and click selection.

**Key pieces**:
- `PreviewServices` — renderer, asset manager, font library, content database, content root and locale, handed to the scene once the renderer is alive.
- `PreviewPointerEvent` — a mouse event already converted into logical playfield coordinates, with the pixel position, button, modifiers, double-click flag and wheel delta.
- The `PreviewScene` base class — identity `previewName()`; lifecycle `onAttached()`/`onDetached()`/`onProjectReloaded()`; `logicalSize()` (default 960×720); `usesTimeline()` and `timelineLength()` (default 3600 ticks); `seek(tick)` and `advance(tick)`; the pure-virtual `draw(renderer, services, interpolation)`; `statusLine(tick)`; pointer handlers `onPointerPress/Move/Release/DoubleClick/Wheel` plus `wantsPointerInput()` and `pointerHint()`.
- The contract comments — `seek()` must **rebuild deterministic state** for the requested tick (the editor scrubs back and forth); `advance()` moves exactly one tick; a scene must not cache GPU objects and must request textures through the engine's cached `AssetManager`.

**How it works**:
1. A module defines its own `PreviewScene` subclass (for example the stage preview).
2. When the module is activated, `CanvasManager::setPreviewScene()` hands the scene to `CanvasWindow`.
3. The canvas calls `onDetached()` on the old scene, `onAttached(services)` on the new one, and `seek(tick_)` so the scene matches the current time.
4. Per frame: `beginFrame()` → `scene->draw()` → editor overlays → `endFrame()`.
5. While playing, `advance()` runs once per 1/60 second; dragging the timeline calls `seek()`.

```cpp
virtual void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                  double interpolation) = 0;
```

`= 0` means pure virtual: every concrete scene must implement it or the code will not compile. `interpolation` is the progress (0–1) towards the next logical tick, so animation stays smooth between ticks.

**How it connects**: `CanvasManager` owns the scene and `CanvasWindow` calls it every frame; feature modules implement it; `AssetDatabase`, `ContentDatabase` and `Renderer2D` reach it through `PreviewServices`.

**Beginner note**: this is classic interface/implementation separation — the framework defines *what can be done* (pure virtual functions) and modules provide *how*. Note the virtual destructor `virtual ~PreviewScene() = default;`, which makes deleting a derived object through a base pointer correct.

#### `framework/canvas/CanvasGeometry.hpp` — fitting content into the simulated frame (94 lines)

**What problem it solves**: the simulated resolution (the window resolution the user picked, for example 1920×1080) may differ from the size an editor preview authors its pixels in (for example a 1280×720 sidebar layout), so a `(scale, offset)` pair must map content coordinates into frame coordinates. That is pure maths, so it lives in a header unit tests can cover without Vulkan.

**Key pieces**:
- `CanvasContentTransform` — a `scale` and an `offset` (`vstg::Vec2f` each); `identity()` tests for the neutral transform; `apply(content)` performs `x*scale+offset` in the same order as the renderer.
- `computeContentTransform(content, frame, scaling)` with three modes:
  - `Letterbox`: use the smaller of the two scale factors, scale uniformly and centre, leaving bars on the odd axis.
  - `Stretch`: scale x and y independently to fill the frame, possibly distorting.
  - `IntegerScale`: when the frame is larger, round the uniform scale down to a whole number (common for pixel art); when it is smaller, fall back to fitting.
- Equal sizes (within half a pixel) return identity, which is the default: the frame follows the scene and nothing is rescaled.

```cpp
case vstg::gfx::ContentScaling::Letterbox:
default:
{
    const float scale = std::min(frameWidth / contentWidth, frameHeight / contentHeight);
    result.scale = vstg::Vec2f{scale, scale};
    break;
}
result.offset = vstg::Vec2f{
    (frameWidth - contentWidth * result.scale.x) * 0.5f,
    (frameHeight - contentHeight * result.scale.y) * 0.5f
};
```

**How it works**: `CanvasManager` compares the content size with the simulated frame → computes `scale`/`offset` for the active scaling mode → `CanvasWindow` pushes it into the renderer; equal sizes return identity and skip scaling.
**How it connects**: `CanvasManager::contentTransform()` calls it; `CanvasWindow::applyContentTransform()` pushes the result into `Renderer2D`; `designer/tests` contains geometry tests for it.

**Beginner note**: this header shows how to make UI logic testable: no widget, no Vulkan handle, only `QSize` and two vectors, so tests run on machines without a GPU.

#### `framework/canvas/CanvasManager.cpp` — the owner of the canvas and playback (401 lines)

**What problem it solves**: VSync, resizing, pause, speed, screenshots and resolution presets must have exactly one owner or their state fights. `CanvasManager` is that owner: it creates the `QVulkanInstance` (Qt's Vulkan instance wrapper) and the `CanvasWindow`, wraps the window in an ordinary `QWidget` for the main window's central area, and tracks both the content size and the simulated resolution.

**Key pieces**:
- `kResolutionPresets[]` — seven presets (960×720, 1280×720, 1280×960, 1920×1080, 800×600, 1024×768, 1280×1024) with translatable labels.
- `initialize(parent)` — creates an API 1.1 `QVulkanInstance`. On failure it **does not crash**: it builds a placeholder `QWidget` with a centred error message and returns false. On success it creates the `CanvasWindow`, embeds it with `QWidget::createWindowContainer()`, and connects the `initialized`/`statusChanged`/`frameStats`/`playbackTick` signals.
- `previewServices()` — collects the renderer, asset manager and font library from the canvas, adds the content database and locale, and returns a `PreviewServices`.
- `attachScene()` — the single place that attaches a scene: set services, hand the scene to the canvas, update the content size from `scene->logicalSize()`, then apply the locked resolution or follow the scene.
- Resolution model — `setContentResolution()` (the scene's own size changed), `setSimulatedResolution()` (the user picked a resolution, so `resolutionLocked_ = true`), `clearSimulatedResolution()` (drop the lock and follow the scene again), `contentTransform()`.
- Playback and screenshots — `setPaused`, `stepOnce`, `restart`, `setSpeed`, `seekToTick`, `tick` forward to `CanvasWindow`; `captureScreenshot()` asks the renderer to save the next frame as a PNG.
- `createToolbar()` — asks `ShortcutManager` for play, grid, safe-area and screenshot `QAction`s, adds a resolution combo box, and assembles the canvas toolbar; menus, toolbar and shortcuts therefore always share the same actions.
- The header `CanvasManager.hpp` — declares `CanvasDisplaySettings` (simulated size, scaling mode, grid/safe-area/border/FPS/VSync switches) and five signals (`statusMessage`, `previewChanged`, `settingsChanged`, `statsUpdated`, `playbackTick`); `[[nodiscard]]`/`noexcept` express intent.
- Shutdown order — `prepareShutdown()` detaches the scene and stops the render clock **before** the modules are destroyed (rendering an already-destroyed scene would crash); `finalizeShutdown()` drops the pointers and deletes the `QVulkanInstance` **after** the main window is gone.

```cpp
const QSize logical = scene_->logicalSize();
if (logical.isValid() && logical != contentSize_) { contentSize_ = logical; }
if (resolutionLocked_) { applyFrameResolution(); } else { followContentResolution(); }
```

These two lines express "an explicit user choice wins": while no resolution is locked, the frame follows each editor's own design size, keeping every preview pixel-accurate.

**How it works**: `initialize()` creates the instance and window → once the renderer is ready, `attachScene()` binds the scene and decides the resolution → playback calls are forwarded to `CanvasWindow` → shutdown runs `prepareShutdown()` and then `finalizeShutdown()`.
**How it connects**: upward it serves `MainWindow` (which takes `widget()` for the central area and `createToolbar()` for a toolbar); downward it drives `CanvasWindow`; sideways it uses `ShortcutManager` for actions and `PreviewScene` for content; `DesignerApplication` creates it at startup and shuts it down in order on exit.

**Beginner note**: `QWindow` abstracts a native window handle, and `QWidget::createWindowContainer()` is Qt's bridge that puts a `QWindow` inside a widget layout. 

**Recap**: the canvas layer locks "who draws" into a single window; `PreviewScene` is the contract between modules and the canvas; `CanvasGeometry` is pure, testable maths for scaling; `CanvasManager` owns resolution, playback and shutdown order. **Every new editor reaches the screen only by implementing `PreviewScene`.**

### 6.4 `framework/documents` — the global open-document ledger

In this chapter: each module edits one content document at a time, but the File menu, the close prompt and the unsaved marker in the title bar need a global view — `DocumentManager` keeps that ledger.

| File | Lines | Role |
|---|---|---|
| `framework/documents/DocumentManager.hpp` | 82 | `OpenDocument` struct and the `DocumentManager` interface |
| `framework/documents/DocumentManager.cpp` | 180 | Add/remove/query, activation, dirty flags, owner cleanup, saving |

#### `framework/documents/DocumentManager.cpp` — document list and save callbacks (180 lines)

**What problem it solves**: the engine's `ContentDatabase` holds **data**; it does not know which file the user currently has open or which files changed. `DocumentManager` holds **editing-session state**: the open list, the active entry, dirty flags (modified but not saved), and the callback that knows how to save each one.

**Key pieces**:
- `OpenDocument` — `type`, `id`, `name`, `owner` (which module opened it), `dirty`, and `save` (a `std::function<bool(QString*)>` that returns success and can output an error message).
- `openDocument()` — if the entry exists, update name/owner/save and make it active; otherwise append and activate.
- `closeDocument()` / `closeDocumentsOwnedBy()` — remove an entry and fix `activeIndex_` (pick a neighbour when the active entry closes, shift the index when an earlier entry closes). Modules use the owner variant to clean up when they are destroyed.
- `setActive()` / `active()` / `find()` — locate an entry by `(type, id)`.
- `markDirty()` — emits `documentDirtyChanged()` only when the state really changes, avoiding repeated UI refreshes.
- `saveActiveDocument()` / `saveAll()` — call the save callback and clear `dirty` on success; `saveAll()` only saves dirty documents.

```cpp
bool DocumentManager::saveAll(QString *error)
{
    for (OpenDocument &document: documents_)
    {
        if (!document.dirty || !document.save) continue;
        QString localError;
        if (!document.save(&localError)) { if (error != nullptr) *error = localError; return false; }
        document.dirty = false;
    }
    emit documentsChanged();
    return true;
}
```

**How it works**: a module opens a document → `openDocument()` records and activates it → edits call `markDirty()` → saving or closing runs the `save` callback and clears the dirty flag → module destruction cleans up through `closeDocumentsOwnedBy()`.
**How it connects**: modules register a document when they open it (with their own save lambda) and call `markDirty` when editing; `MainWindow` uses it for close confirmation and "Save All"; it does not know that `Project` exists, so it can be unit-tested without the engine.

**Beginner note**: `std::function` is the tool that lets a function be passed as a value. The `save` callback frees `DocumentManager` from knowing any document type — a small example of dependency inversion.

**Recap**: `DocumentManager` records only *what is open, whether it changed, and how to save it*; the data itself always stays in `ContentDatabase`.

### 6.5 `framework/i18n` — switching five UI languages at runtime

In this chapter: the Designer UI supports en, zh-CN, zh-TW, ja and ko, and its catalogs are JSON files compiled into the binary. This section looks at loading, lookup, fallback, and how plain `tr()` calls are translated too.

| File | Lines | Role |
|---|---|---|
| `framework/i18n/LanguageManager.hpp` | 83 | `LanguageInfo` and the `LanguageManager` interface |
| `framework/i18n/LanguageManager.cpp` | 210 | Load JSON catalogs, translate, install Qt translators, report missing keys |

#### `framework/i18n/LanguageManager.cpp` — catalogs and the Qt bridge (210 lines)

**What problem it solves**: Qt's own `tr()` mechanism normally uses `.ts` sources compiled into binary `.qm` files, which are hard to read and check automatically. This project uses JSON catalogs (key/value pairs) instead, which scripts can validate, and supports two call styles at once: `i18n->translate("action.save")` (key-based) and `tr("English source")` (English source string as key).

**Key pieces**:
- `catalogPath(code)` — `:/i18n/<code>.json`; the colon prefix means the Qt resource system.
- `JsonTranslator` — a `QTranslator` subclass that overrides `translate()`: when the language is not `en`, it looks up the English source text in the current catalog and returns an empty string when missing, letting Qt fall back to the original text. Once installed, every ordinary `tr("...")` call is translated from the same JSON catalog.
- `availableLanguages()` — five `LanguageInfo` entries (code, native name, English name).
- `loadCatalog(code)` — opens the resource JSON; when `VSTG_DESIGNER_I18N_DIR` is defined and the resource cannot be opened, it falls back to reading the source directory (useful for unpackaged development builds). Only string values are kept.
- `setLocale(code)` — falls back to `en` for unsupported codes; sets `QLocale::setDefault`; reinstalls the Qt-supplied translator (`qtbase_zh_CN` and so on); installs `JsonTranslator` when not English; emits `localeChanged`.
- `translate(key, fallback)` — four-level fallback: current language `[key]` → current language `[fallback]` → English `[key]` → English `[fallback]` → the fallback (or the key when the fallback is empty).
- `missingKeys(locale)` / `keyCount(locale)` — compare against the English catalog to find missing keys and count entries, for the settings page and CI checks; `operator()(key)` makes calls such as `i18n("action.save")` readable.

**How it works**: the constructor loads all five catalogs → startup calls `setLocale()` with `EditorSettings::language()` → every UI part subscribes to `localeChanged` and re-runs `retranslate()` → changing language repeats the last step.

```cpp
QString LanguageManager::translate(const QString &key, const QString &fallback) const
{
    const QHash<QString, QString> &active = catalog(locale_);
    const auto found = active.find(key);
    if (found != active.end()) { return found.value(); }
    ...
    return fallback.isEmpty() ? key : fallback;
}
```

**How it connects**: `EditorSettings` stores the language code; `ThemeManager`, `ShortcutManager` and panels hold a reference; localisation of **game content** is a separate mechanism (`vstg::data::LocalizedText`) and is unrelated to this class.

**Beginner note**: `QHash<K,V>` is a hash table, so lookups are O(1). Notice that `tr()` and `translate()` are two entry points that end up in the same JSON catalogs — an engineering trade-off that keeps a single data source.

**Recap**: JSON catalogs are readable, checkable and fallback-friendly; `JsonTranslator` makes legacy `tr()` code work unchanged; missing-key reporting gives translation completeness an automated check.

### 6.6 `framework/mathexpr` — a safe expression language for creators

In this chapter: the bullet designer lets creators describe motion with `4 + sin(t * 0.05) * 2` or LaTeX such as `\frac{...}{2}`. This section looks at tokenising, recursive-descent parsing, evaluation and C++ generation.

| File | Lines | Role |
|---|---|---|
| `framework/mathexpr/Expression.hpp` | 102 | `EvalContext`, `Expression` and three free functions |
| `framework/mathexpr/Expression.cpp` | 1167 | Lexer, parser, AST, evaluation, C++ output, LaTeX lowering, self-test |

#### `framework/mathexpr/Expression.cpp` — the whole expression engine (1167 lines)

**What problem it solves**: making users write C++ and compile it is slow and unsafe, and C++ has no string evaluation. So the project implements a **restricted** expression language: only whitelisted variables and functions are allowed, and unknown names are compile-time errors instead of silent NaNs. The same syntax tree can also print itself as C++, so a generated game receives a compiled-in motion function.

**Key pieces**:
- `Token`/`TokenType` and `Lexer` — split the string into numbers, identifiers, operators, parentheses, commas, question marks and colons; multi-character operators are handled first (`<=`, `>=`, `==`, `!=`, `&&`, `||`). Illegal characters throw an exception carrying the position.
- `Node` — an AST node holding a number, a name (variable/function/operator), and children in `std::vector<std::unique_ptr<Node>>`.
- Whitelists — `isFunctionName()`/`expectedArgCount()`/`isKnownVariable()` allow only known functions (`sin`, `lerp`, `clamp`, `if`, ...) and variables (`t`, `tick`, `speed`, `angle`, `playerX`, ...), and also validate argument counts.
- `Parser` — recursive descent, from lowest to highest precedence: ternary `? :` → `||` → `&&` → comparisons → additive → multiplicative → unary `+ - !` → power `^` (right associative) → primary (number, variable, call, parenthesised expression).
- Evaluation — `evaluateNode()` recurses; `variableValue()` reads variables from `EvalContext` (with `pi`/`e`/`tau` as constants); `evaluate()` returns 0 for invalid expressions and for non-finite results (NaN/Inf, for example a division by zero); `at(t)` is a convenience that only sets `t`/`tick`.
- `Expression::compile()` — on success it keeps the root node and fills the sorted variable list via `collectVariables()`; on failure it records the error string.
- `toCpp()` — prints the AST as a C++ expression string (for example `lerp(...)` expands to an equivalent ternary) with `%.17g` precision.
- `LatexReader` — lowers `\frac{a}{b}` to `(a)/(b)`, `\sqrt{x}` to `sqrt(x)`, `\cdot` to `*`, and handles `\left`/`\right`, subscripts and implicit multiplication.
- `selfTest()` — fifteen evaluation cases, five expressions that must be rejected, and four LaTeX lowering cases, returning a list of failure strings; used by both tests and the in-app "self test" button.

```cpp
double Expression::evaluate(const EvalContext &context) const
{
    if (!valid()) return 0.0;
    const double result = evaluateNode(*impl_->root, context);
    return std::isfinite(result) ? result : 0.0;
}
```

**How it works**: source → `Lexer` tokens → `Parser` builds the tree (and validates the whitelists) → either an evaluable AST or an error string → the preview evaluates it every frame with an `EvalContext`; when exporting a game, `toCpp()` produces C++.

**How it connects**: the bullet designer and the motion/curve panels use it directly; the generator (`toolchain`) writes its `toCpp()` output into generated game source; tests verify it through `selfTest()` and the public API.

**Beginner note**: the trick of recursive descent is "one function per precedence level, where a lower level calls a higher level"; follow the chain of `parseXxx()` calls in `Parser` and you have seen the most basic form of syntax analysis. The `impl_` pointer (pimpl) hides the large implementation from the header.

**Recap**: this is a complete miniature language: whitelists keep it safe, the AST supports both evaluation and code generation, the LaTeX front end makes formulas typable, and `selfTest()` turns the behavioural contract into executable cases.

### 6.7 `framework/module` — plugin boundary and module registry

In this chapter: the Designer's feature editors (stage, danmaku, bullet, screens, story, characters, ...) are not loose windows but modules that implement one `EditorModule` contract. This section shows the contract and how the registry creates, initialises and routes them.

| File | Lines | Role |
|---|---|---|
| `framework/module/EditorModule.hpp` | 141 | `EditorContext` service bundle and the pure-virtual `EditorModule` interface |
| `framework/module/ModuleRegistry.hpp` | 73 | Registry interface (with a pimpl declaration) |
| `framework/module/ModuleRegistry.cpp` | 118 | Register, sort, initialise, route by document type, batch save |
| `framework/module/BuiltinModules.hpp` | 11 | Declares `registerBuiltinModulesImpl()`, implemented under `modules/` |

#### `framework/module/EditorModule.hpp` — what a module must implement (141 lines)

**What problem it solves**: if the main window knew ten modules by name, every new editor would require editing the main window; if modules manipulated the main window directly, they would entangle with each other. `EditorModule` separates the two: modules implement a fixed set of virtual functions, and the main window uses them only through `ModuleRegistry` and `EditorContext`.

**Key pieces**:
- `EditorContext` — the shared service pointers passed to every module: main window, project, asset database, canvas, document manager, shortcuts, i18n, settings, theme, registry itself, build runner and validation service, plus three callbacks: `status` (status bar), `error` (message box) and `executeAction` (run a command id). `DesignerApplication` owns its lifetime.
- `EditorModule` (a `QObject` subclass):
  - Identity and lifecycle: `id()`, `titleKey()`, `iconText()`, `order()` (lower comes first, default 100); the pure-virtual `initialize(EditorContext&)`, `shutdown()` and the pure-virtual `retranslate()`.
  - Document routing: `documentTypes()` declares which document types the module edits; `openDocument(type, id)` returns whether it handled the request.
  - Dock panels: `inspectorWidget()`, `timelineWidget()`, `extraPanelWidget()` and their title keys; the module creates and owns the widgets, the main window only places them.
  - Commands: `moduleActions()` returns `QAction`s appended to the Tools menu.
  - Canvas: `previewScene()` returns the module's preview scene (it may return null to keep the previous scene).
  - Lifecycle events: `onActivated()`/`onDeactivated()`/`onProjectOpened()`/`onProjectClosed()`/`onProjectSaved()`.
  - Document state: `hasUnsavedChanges()`, `saveCurrentDocument(QString*)`, `currentDocumentName()`.
  - `protected context()` reads the shared services; the private `context_` is assigned by `ModuleRegistry` (a `friend`).

```cpp
virtual void initialize(EditorContext &context) = 0;
virtual void retranslate() = 0;
virtual PreviewScene *previewScene() { return nullptr; }
```

Three lines summarise the three module duties: receive services, react to language changes, and provide content for the canvas.

**How it works**: `DesignerApplication` creates the registry → registers built-in modules → `initializeAll()` sorts, injects `EditorContext` and calls `initialize()` → the main window reads panels and actions → project open/close and language changes call the matching virtual functions.
**How it connects**: `ModuleRegistry` creates and initialises every module; `MainWindow` gets dock panels and actions from the registry; the `PreviewScene` a module implements is displayed by `CanvasManager`.

**Beginner note**: `friend class ModuleRegistry;` lets the registry write the private `context_` while everybody else can only read it. The `= 0` pure-virtual functions make "module" abstract: it cannot be instantiated, only concrete classes such as `StageModule` can.

#### `framework/module/ModuleRegistry.cpp` — creating and routing modules (118 lines)

**What problem it solves**: ten modules need one creation order, one initialisation moment and one document dispatch rule, and the app must be able to answer "is there unsaved work before closing the project?".

**Key pieces**:
- `Impl` (pimpl) — a `std::vector<std::unique_ptr<EditorModule>> modules` and an `EditorContext *context`, hiding implementation details in the `.cpp`.
- `registerBuiltinModules()` — calls `registerBuiltinModulesImpl(*this)` once, only when the list is empty. That function lives in `modules/BuiltinModules.cpp` and currently registers ten modules in order: Stage, Danmaku, Bullet, Screens, Story, Character, Background, Audio, Fonts, Config, so the framework never changes when an editor is added.
- `addModule()` — takes ownership through `unique_ptr`, records the raw pointer and emits `moduleAdded()` (the main window builds its module switcher from it).
- `initializeAll(context)` — sorts by `(order, id)`, then assigns each module's private `context_` and calls `initialize()`.
- `moduleById()` / `moduleForDocument(type)` — the first finds by id; the second finds the first module whose `documentTypes()` contains the type.
- `openDocument(type, id)` — forwards to the owning module, or returns false when there is no owner.
- `hasUnsavedChanges()` / `saveAll()` / `retranslateAll()` — batch over all modules; `saveAll` returns immediately with the error when a module fails.
- `setActiveModule()` / `activeModule()` — remembers the active module.

```cpp
for (const std::unique_ptr<EditorModule> &module: impl_->modules)
{
    module->context_ = &context;
    module->initialize(context);
}
```

Sorting keeps toolbar and menu order stable; `context_` is assigned before `initialize()`, so a module can use every service inside its initialisation.

**How it works**: `registerBuiltinModules()` creates every module once → `initializeAll()` sorts and injects the context → lookups by id or document type forward operations at runtime → `shutdownAll()` calls `shutdown()` on each module and clears the list.
**How it connects**: the built-in registration function declared in `BuiltinModules.hpp` and implemented in `modules/BuiltinModules.cpp` is the only content source; `MainWindow`, `DesignerApplication` and the project panel (which routes asset clicks) all work through it.

**Beginner note**: `std::unique_ptr` expresses unique ownership, so the modules are deleted automatically when the container is destroyed; a `std::sort` comparator must define a strict weak ordering or it may crash.

**Recap**: `EditorContext` is the service bus, `EditorModule` is the plugin contract and `ModuleRegistry` is creator plus router; a new editor implements the contract and registers itself in `BuiltinModules.cpp`.

### 6.8 `framework/project` — open, save, rename and actually build

In this chapter: a project is a folder containing `project.vstg.json`. This section looks at how it is opened and persisted (including cross-document reference rewriting), how it is deleted safely, and how the Designer calls CMake to turn it into a playable game.

| File | Lines | Role |
|---|---|---|
| `framework/project/Project.hpp` | 173 | `ProjectCreationOptions`, `ProjectSummary`, `Project` interface |
| `framework/project/Project.cpp` | 1164 | Create/open project, save documents, rename with references, import assets |
| `framework/project/BuildRunner.hpp` | 90 | Build state machine and interface |
| `framework/project/BuildRunner.cpp` | 279 | Drives cmake configure/build/run through `QProcess` |
| `framework/project/ProjectFolder.hpp` | 39 | Safety contract for deleting a project folder |
| `framework/project/ProjectFolder.cpp` | 196 | Guarded recursive delete implementation |

#### `framework/project/Project.cpp` — the persistence centre of a project folder (1164 lines)

**What problem it solves**: every edit eventually has to land in JSON files on disk: opening loads `Content/` into the engine's `ContentDatabase`, saving writes files back. Renaming is the hard case: when another document references the id, every reference must be rewritten or the project ends up with broken links.

**Key pieces**:
- `ProjectCreationOptions` — new-project parameters: directory, name, whether to copy engine source into the project (`vendorEngine`), template id (default `"starter"`, plus an empty template) and logical resolution.
- `ProjectSummary` — a summary readable without opening the project (root path, localised name, project id, engine version, default locale, modification time, validity, error text), used by the launcher list.
- `create(options)` — checks for the toolchain header with `__has_include`, then calls `vstg::toolchains::generateProject()` to generate the project skeleton and `open()`s it; otherwise reports "this build has no project generator".
- `open(directory)` — accepts a folder or a `project.vstg.json` path: read the manifest → `close()` the old state → record root/manifest/content/source paths → `content_.load()`; any failure rolls back and closes.
- `summarize()` / `renameProjectFolder()` — static functions for the launcher when **no project is open**; renaming writes the new name into every locale already present in the manifest and additionally into `en` and the default locale.
- `engineSourcePath()` — where to find engine source for a build: the manifest's `enginePath` → the project's `vendor/VulkanSTG_Engine/` → the `VSTG_ENGINE_SOURCE_DIR` compile macro.
- `localizedName()` — tries `findCharacter`, `findPattern`, `findStage` and so on per type and resolves the document's `LocalizedText`.
- `saveAll()` / `saveManifest()` / `saveContentDocument(type, id)` — save everything or one document; the latter is a switch dispatching to `content_.saveStage(*doc)` and friends, then emits `documentSaved`. `deleteContentDocument()` removes from memory, deletes the file and emits `documentDeleted`.
- `renameContentDocument(type, oldId, newId)` — three stages: (1) validate the new id against `^[a-z0-9][a-z0-9_-]{0,63}$` and check uniqueness; (2) scan the referencing fields of other documents and replace (renaming a character must update stage bosses, spell-card characters and story speakers); (3) copy the document with the new id, save it, delete the old file only after success, then `saveAll()` and refresh id lists.
- `createContentDocument(type, id)` — builds a default document through engine factories such as `makeDefaultStage()`, inserts it and writes it to disk immediately.
- `importTexture/Audio/Font()` — copy external files into `Content/textures`, `Content/audio/bgm|sfx` and `Content/fonts`; `copyIntoDirectory()` appends `_1`, `_2` on name clashes instead of silently overwriting.

```cpp
const auto touch = [&anyReferenceChanged](bool changed) { anyReferenceChanged |= changed; };
const auto in = [&from, &to](std::string &field) { return replaceReference(field, from, to); };

case DocumentType::Pattern:
    for (auto &[id, stage]: content_.stages())
    {
        for (auto &event: stage.events)
        {
            touch(in(event.wave.pattern));
            for (auto &phase: event.boss.phases) touch(in(phase.pattern));
        }
    }
    break;
```

`in` is a small in-place replacement helper and `touch` accumulates whether anything changed; `[id, stage]` is C++17 structured binding, unpacking a map entry directly.

**How it works**: `open()` reads the manifest and loads content → modules modify `ContentDatabase` in memory → saving writes the matching JSON files → renaming rewrites references before moving the file → building and running are delegated to `BuildRunner`.
**How it connects**: `DesignerApplication` calls it when opening or creating a project; `AssetDatabase` reads `content()`; `ValidationService` validates the content folder; `BuildRunner` uses its root and engine-source paths; the launcher uses the static `summarize()`/`renameProjectFolder()`.

**Beginner note**: this is a very typical "domain object plus persistence" file; read `open()` → `saveContentDocument()` → `renameContentDocument()` in that order. The `fsPath()`/`qPath()` conversions between `std::filesystem::path` and `QString` run through the whole file.

#### `framework/project/BuildRunner.cpp` — driving CMake with QProcess (279 lines)

**What problem it solves**: a generated game project builds itself: its own `CMakeLists.txt` accepts `-DVSTG_ENGINE_DIR` pointing at engine source. The Designer runs configure → compile → run and streams the output into the log dock, which needs a controlled child process.

**Key pieces**:
- The `State` enum — `Idle`, `Configuring`, `Building`, `Running`, `Failed`.
- Constructor — configures `QProcess` (Qt's child-process class) with merged stdout/stderr, connects `readyReadStandardOutput` to logging, `finished` to the state machine, and `errorOccurred` to a start failure.
- `buildEnvironmentPath()` / `findTool(name)` — append common directories such as `/opt/homebrew/bin` to the system PATH and search for executables, so `cmake` and `ninja` are found even when launched from an IDE with a minimal PATH.
- `buildDirectory()` — `project root/build/<preset>`, for example `.../build/RelWithDebInfo`.
- `beginConfigure()` — passes `-S <root> -B <build> -DCMAKE_BUILD_TYPE=... -DVSTG_ENGINE_DIR=... -DVSTG_BUILD_TESTS=OFF -DVSTG_BUILD_EXAMPLES=OFF -DVSTG_BUILD_GLFW_BACKEND=ON`, adds `-G Ninja` when ninja is found, and starts the process.
- `beginBuild()` — triggered when the previous process succeeded: `cmake --build <build> --config <preset> --parallel 8`.
- `handleFinished()` — the core of the state machine: success while `Configuring` starts the build; success while `Building` locates the executable and emits `buildFinished(true, ...)`; `Running` returns to `Idle`; failure goes to `Failed` with the exit code.
- `startRun()` — runs the build product directly when found (working directory set to `Content/`, since the game resolves assets by relative path), otherwise builds first automatically.
- `startClean()` / `cancel()` — remove the build tree recursively / kill the child process and return to `Idle`.
- `findExecutable()` — recursively scans the build directory for executables, skipping `.dylib`, `.so`, `.a`, `.cmake`, `.json`, `.txt` and anything under `CMakeFiles/`, then takes the shortest path (most likely the game itself).
- `appendLog()` / `setState()` — accumulate the log and emit signals.

**How it works**: `startBuild()` → `Configuring` → (success) `Building` → (success) `Idle` plus the executable path; pressing Run enters `Running`; any failure notifies the UI.

```cpp
QStringList arguments = {
    QStringLiteral("-S"), project_->rootPath(), QStringLiteral("-B"),
    buildDir, QStringLiteral("-DCMAKE_BUILD_TYPE=") + preset_,
    QStringLiteral("-DVSTG_ENGINE_DIR=") + project_->engineSourcePath(),
    QStringLiteral("-DVSTG_BUILD_TESTS=OFF"),
    QStringLiteral("-DVSTG_BUILD_EXAMPLES=OFF"),
    QStringLiteral("-DVSTG_BUILD_GLFW_BACKEND=ON")
};
```

These are the configure arguments assembled by `beginConfigure()`: they tell the generated project which build directory, build type and engine source to use.

**How it connects**: `Project` supplies paths; the main window connects `logAppended` to the log panel and `buildFinished` to notifications; the build preferences in `EditorSettings` (preset, job count) are currently fixed values (`RelWithDebInfo`, 8) in this file — a future wiring point.

**Beginner note**: `QProcess` wraps external program execution, and `readyReadStandardOutput` lets output be read while the program runs instead of waiting for it to finish; that is the mechanism behind every "click Build in the IDE" feature.

#### `framework/project/ProjectFolder.cpp` — safety rails around deleting a project (196 lines)

**What problem it solves**: the launcher can delete a project folder, an irreversible operation; if a stale or hostile recents entry points at the user's home directory, a naive recursive delete would be a disaster. The delete logic is therefore an independent, unit-testable function with several layers of checks.

**Key pieces**:
- `projectRoot()` — accepts a folder or manifest path and normalises it to a clean absolute root.
- `isSameOrAncestor()` — compares path segments, so `/home/user2` is not mistaken for a child of `/home/user`.
- `isProtectedFolder()` — refuses the filesystem root, the home directory, the executable directory, the current working directory and all their ancestors.
- `widenPermissions()` — before the second delete attempt, re-grants read/write/execute so read-only files (mostly on Windows) can be removed.
- `deleteProjectFolder()` — checks in order: empty path → root is a symbolic link (refuse, or the link target would be emptied) → already gone (treated as success) → not a directory → protected folder → the folder must contain `project.vstg.json` → recursive delete and verify.

```cpp
if (rootInfo.isSymLink())
{
    setError(error, QStringLiteral("The project folder is a symbolic link; refusing to delete it: %1")
             .arg(QDir::toNativeSeparators(root)));
    return false;
}
```

**How it works**: normalise the path → symlink, presence and type checks → protected-folder check → manifest check → recursive delete (retry after widening permissions) → verify the user-visible path is gone.
**How it connects**: the launcher's project rows call it from the Delete command, and tests use temporary Qt directories to cover every refusal branch; it deliberately does not depend on `Project`, so it works before a project is ever opened.

**Beginner note**: this is defensive programming in action: validate before acting, return a readable error at every failure point, and refuse rather than regret; symlinks and path comparison are classic cross-platform traps.

**Recap**: `Project` handles JSON data and reference consistency; `BuildRunner` turns "self-building generated projects" into an observable state machine; `ProjectFolder` turns the most dangerous operation into a guarded pure function. Together they form the project-management layer.

### 6.9 `framework/settings` — preferences that survive a restart

In this chapter: language, theme, recent projects, canvas switches, build parameters, shortcut overrides and small per-module state all persist in one JSON file in the user's configuration directory.

| File | Lines | Role |
|---|---|---|
| `framework/settings/EditorSettings.hpp` | 139 | Group accessors and the `changed` signal |
| `framework/settings/EditorSettings.cpp` | 385 | Defaults, deep merge, file I/O, dirty tracking |

#### `framework/settings/EditorSettings.cpp` — reading and writing preferences as JSON (385 lines)

**What problem it solves**: the program must restore its previous state after exit. Hand-writing "read file, fall back to defaults, add new keys after an upgrade" is error-prone, so every preference lives in one `QJsonObject` tree with centralised defaults and merging.

**Key pieces**:
- `defaults()` — builds the full default tree: `designer.general` (language `en`, theme `dark`, openLastProject), `designer.canvas` (grid/safe area/FPS/VSync, 960×720, letterbox), `designer.build` (preset, jobs, validate-before-build, engine source directory), `designer.files` (recent array, last project, whether a project was open), `designer.shortcuts` and `designer.modules`.
- `mergeObjects()` — recursive deep merge: keys present in the user's file override defaults, keys missing from the file keep their default. Old configuration files therefore keep working when new keys appear.
- `settingsFilePath()` — `QStandardPaths::AppConfigLocation` plus `designer.json`.
- `load()` — keeps defaults when the file is missing or not an object; otherwise `mergeObjects(defaults(), doc.object())` and clears the dirty flag.
- `save()` — writes only when dirty, using `QSaveFile` (write a temporary file, then `commit()` to replace atomically) so a crash mid-write cannot corrupt settings.
- `restoreDefaults()` — resets but keeps language and the recent-project list, saves immediately and emits `changed()`.
- `groupValue(group)` / `setValue(group, key, value)` — every write goes through one path that marks the tree dirty and emits `changed()`.
- Accessors — `language`, `theme`, `recentProjects` (add/remove, de-duplicate, keep at most 12 entries and update `lastProject`), `lastProject`, `canvas*`, `build*`, `shortcutOverrides` and `moduleState`. `canvasResolutionOverride()` carries compatibility logic: when an old file has no such key, a simulated resolution other than the default 960×720 counts as an explicit choice, so an upgrade does not silently lose it.

```cpp
QJsonObject EditorSettings::groupValue(const QString &group) const
{
    return root_.value(kRootGroup).toObject().value(group).toObject();
}
```

**How it works**: the constructor builds the default tree → `load()` deep-merges the file → UI reads and writes go through `groupValue()`/`setValue()` and mark the tree dirty → `save()` writes atomically with `QSaveFile` at exit.
**How it connects**: `DesignerApplication` calls `load()` at startup and `save()` on exit; `LanguageManager`, `ThemeManager`, `CanvasManager` and `ShortcutManager` read initial values and write back; modules store column widths and last selection through `moduleState(id)`.

**Beginner note**: `QJsonObject` and `QJsonArray` are Qt's JSON value types, and `QSaveFile` is the standard idiom for atomic file writes. Notice the lazy-save policy: changing a setting only marks it dirty, and the caller decides when to actually write.

**Recap**: defaults plus deep merge handles configuration migration; `QSaveFile` guarantees atomic writes; all preferences live in one tree, so a new setting only needs one accessor.

### 6.10 `framework/shortcuts` — one command table, everywhere consistent

In this chapter: menu items, toolbar buttons and shortcut hints must be the same `QAction`, or rebinding a key would not take effect everywhere. This section covers the command table, conflict detection and persistence.

| File | Lines | Role |
|---|---|---|
| `framework/shortcuts/ShortcutManager.hpp` | 126 | `ShortcutSpec`, `ShortcutConflict` and the interface |
| `framework/shortcuts/ShortcutManager.cpp` | 432 | About fifty standard commands, action creation, rebinding, conflicts, settings I/O |

#### `framework/shortcuts/ShortcutManager.cpp` — the single source of truth for commands (432 lines)

**What problem it solves**: one command appears in four places: the menu, a toolbar, the shortcut settings page and the cheat sheet. Maintaining shortcuts separately in each would leave three stale copies. `ShortcutManager` keeps one specification per command id (title key, category, default keys, current keys) and creates one `QAction` from it.

**Key pieces**:
- `kCategoryOrder` — menu category order: file, edit, view, playback, project, tools, help.
- `kStandardSpecs[]` — about fifty built-in commands, each with id, category, i18n title key, default key and description key. Defaults deliberately follow VS Code / Blender habits (`Ctrl+S` save, `Space` play/pause, `F2` rename, `Ctrl+B` build, ...), including two-stroke sequences such as `Ctrl+K, Ctrl+S`.
- `humanizeCommandKey()` — derives an English fallback label from an id: `action.saveAll` → `Save All`.
- `ShortcutSpec` — two lists: `defaults` (factory defaults) and `current` (effective bindings, which may contain several alternatives).
- `defineStandardActions()` — registers every built-in command, then applies user overrides with `loadFromSettings()`.
- `defineAction()` / `ensureAction()` — modules may register their own commands; `ensureAction()` creates the `QAction` on first use, applies text and shortcuts, and returns the same pointer afterwards.
- `applyToAction()` — converts `current` into a `QKeySequence` list, sets the translated text, appends the shortcut to the tooltip and uses `Qt::WindowShortcut` context.
- `setShortcuts()` — checks for conflicts before rebinding: if the target key is already used by another command, it returns an error and leaves everything unchanged; otherwise it persists settings and emits `shortcutsChanged`/`shortcutApplied`.
- `conflicts()` — scans all bindings with a hash table to report duplicates; `resetAction/Category/All()` restore defaults at three levels.
- `loadFromSettings()` / `saveToSettings()` — convert to and from the JSON override table in `EditorSettings`, saving only entries that **differ from the defaults** (including explicit unbinding), and using `loading_` to stop loading from triggering a save.
- `retranslateActions()` — reapplies every action's text after a language change.

```cpp
for (const ShortcutSpec &other: specs_)
{
    if (other.id == id) continue;
    for (const QString &existing: other.current)
    {
        if (wanted.contains(existing))
        {
            if (error != nullptr) *error = QStringLiteral("%1 already uses %2").arg(...);
            return false;
        }
    }
}
```

**How it works**: register the command table → actions are created with their current bindings → rebinding checks conflicts before applying and saving → `retranslateActions()` reapplies text after a language change.
**How it connects**: `MainWindow` builds menus and toolbars with `ensureAction()`; `CanvasManager::createToolbar()` also requests actions from it; the settings and shortcut-editor dialogs use `specs()`, `setShortcuts()` and `reset*()`; `EditorSettings` handles persistence.

**Beginner note**: `QKeySequence::PortableText` is the cross-platform key format (`Ctrl+S`) used for storage, while `NativeText` is used for display (on macOS it renders as ⌘S).

**Recap**: one command table gives "define once, consistent everywhere"; conflict checks give immediate feedback while rebinding; persisting only differences keeps future default changes safe.

### 6.11 `framework/theme` — two palettes plus colours for custom-painted widgets

In this chapter: overall colours come from `ThemeManager`; custom-painted widgets such as the timeline and canvas overlays ask it for colours too, so a theme switch changes everything together.

| File | Lines | Role |
|---|---|---|
| `framework/theme/ThemeManager.hpp` | 60 | `ThemeColorRole` enum and the interface |
| `framework/theme/ThemeManager.cpp` | 168 | Dark and light palettes, Qt palette mapping, QSS loading |

#### `framework/theme/ThemeManager.cpp` — where colours come from (168 lines)

**What problem it solves**: native widgets are painted by Qt's style system, while custom-painted widgets (drawn inside `paintEvent`) must fetch colours themselves. Hard-coding both would produce a half-new, half-old look after a theme switch. The project defines seventeen semantic colour roles (window, surface, border, text, accent, warning, error, success, track, playhead, selection, grid, ...) and fills them for each theme.

**Key pieces**:
- `ThemeColorRole` — `Window`, `Surface`, `SurfaceAlt`, `Border`, `Text`, `TextDim`, `Accent`, `AccentAlt`, `Warning`, `Error`, `Success`, `Track`, `TrackAlt`, `Playhead`, `Selection`, `GridMajor`, `GridMinor`.
- `darkPalette()` / `lightPalette()` — two concrete RGB palettes: dark is neutral grey (no pure black or white, low-contrast borders); light is warm off-white. Their roles correspond one to one.
- `buildQtPalette()` — maps semantic colours onto `QPalette` roles (`Window`, `Base`, `Text`, `Highlight`, the Disabled group, ...) so native widgets follow the theme.
- `apply(app, themeName)` — forces the `Fusion` style for platform consistency, sets the palette, loads `:/themes/dark.qss` or `light.qss` as the style sheet; only the name `light` selects the light theme, everything else becomes `dark`; finally emits `themeChanged`.
- `color(role)` / `withAlpha(role, alpha)` — colour lookup for custom painting; `withAlpha` is handy for translucent selections.

```cpp
void ThemeManager::apply(QApplication &app, const QString &themeName)
{
    theme_ = themeName == QStringLiteral("light") ? QStringLiteral("light") : QStringLiteral("dark");
    const Palette palette = theme_ == QStringLiteral("light") ? lightPalette() : darkPalette();
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    app.setPalette(buildQtPalette(palette));
    QFile qss(QStringLiteral(":/themes/%1.qss").arg(theme_));
    if (qss.open(QIODevice::ReadOnly)) { app.setStyleSheet(QString::fromUtf8(qss.readAll())); }
    emit themeChanged(theme_);
}
```

**How it works**: read the theme name → choose a palette → set the Fusion style and `QPalette` → load the matching QSS → emit `themeChanged` so custom-painted widgets repaint.
**How it connects**: `TimelineWidget`, canvas overlays and the curve editor hold it and listen to `themeChanged`; the launcher and settings page call `apply()` when the theme changes; the theme name comes from `EditorSettings::theme()`.

**Beginner note**: QSS (Qt Style Sheets) uses CSS-like syntax for margins, corners and hover states; `QPalette` decides default colours per palette role. Combining them is the usual way to skin a Qt application.

**Recap**: semantic colour roles decouple "the palette" from "painting code"; Fusion + QPalette + QSS together keep native and custom-painted widgets in sync.

### 6.12 `framework/validation` — plugging the toolchain validator into the UI

In this chapter: the toolchain contains a full content validator (schema, ranges, enums, duplicate ids, cross-file references), while the UI wants a flat issue list. This section looks at the adapter in between.

| File | Lines | Role |
|---|---|---|
| `framework/validation/ValidationService.hpp` | 57 | `ValidationIssue`/`ValidationResult` and the interface |
| `framework/validation/ValidationService.cpp` | 113 | Calls the validator, converts diagnostics, catches exceptions |

#### `framework/validation/ValidationService.cpp` — adapting validation results (113 lines)

**What problem it solves**: validation belongs to the toolchain (the command line needs it too) and must not be embedded in the Qt UI; the UI needs a `QList<ValidationIssue>` and a `validationFinished` signal. This file therefore does pure "call and convert" work: it implements no rules itself.

**Key pieces**:
- `ValidationIssue` — `severity` (0 info, 1 warning, 2 error), `code` (diagnostic code), `file`, `pointer` (the JSON pointer locating the value inside the file) and `message`.
- `ValidationResult` — validity, whether strict mode was used, files checked, error and warning counts, the issue list and a plain-text summary.
- `convert(report)` — converts `vstg::toolchains::ValidationReport` into local structures, mapping the `Severity` enum to an integer and copying every `Diagnostic` field.
- `failureResult(message)` — builds a single `validate.io` error for preconditions such as "no project is open".
- `validateProject(project)` — creates `ContentValidationOptions` (warnings are not errors, check texture references, do not check orphan files), constructs a `ContentValidator`, validates the `Content/` directory, catches exceptions, and always emits `validationFinished`; `validateFile()` validates a single file for the asset panel.
- `validateFile(filePath)` — validates one file, used by the asset panel context menu.

```cpp
vstg::toolchains::ContentValidationOptions options;
options.strictWarnings = false;
options.checkTextureReferences = true;
options.checkOrphanFiles = false;
const vstg::toolchains::ContentValidator validator(options);
```

**How it works**: the panel requests validation → check that a project is open → build options and a validator → validate the content directory → convert diagnostics → emit `validationFinished` (exceptions become one `validate.io` error).
**How it connects**: `Project` supplies the content root; `ValidationPanel` subscribes to `validationFinished` and lists the issues (double-clicking an error jumps to the file); the actual rules live in the toolchain's `content_validator.hpp`.

**Beginner note**: the two catch clauses (`const std::exception &` and `...`) are there so the UI can never crash because the validator threw — a boundary layer should not let lower-layer exceptions escape.

**Recap**: validation rules stay in the toolchain and the UI only consumes diagnostics; the conversion function separates the two type systems so either layer can evolve independently.

### 6.13 `framework/widgets` — inspectors, timeline and small shared widgets

In this chapter: the parts bin of the UI. `PropertyGrid` makes an inspector row one line of code, `TimelineWidget` provides a complete custom-painted timeline, and three small widgets cover colours, 2D values and "open this folder".

| File | Lines | Role |
|---|---|---|
| `framework/widgets/PropertyGrid.hpp` | 141 | Property-grid interface declaration |
| `framework/widgets/PropertyGrid.cpp` | 303 | Scrollable form, row factories, conditional enabling |
| `framework/widgets/TimelineModel.hpp` | 220 | Plain timeline data model (tracks, events, id allocation), implemented inline |
| `framework/widgets/TimelineWidget.hpp` | 314 | Timeline interface, private state, geometry and painting declarations |
| `framework/widgets/TimelineWidget.cpp` | 1480 | Painting, hit testing, dragging, zooming, keyboard handling |
| `framework/widgets/ColorButton.hpp` | 72 | Colour-swatch button declaration |
| `framework/widgets/ColorButton.cpp` | 128 | Painted swatch, alpha checkerboard, colour dialog |
| `framework/widgets/Vector2Edit.hpp` | 57 | X/Y pair editor declaration |
| `framework/widgets/Vector2Edit.cpp` | 83 | Two `QDoubleSpinBox` widgets and silent value updates |
| `framework/widgets/PathActions.hpp` | 96 | Path label and "open folder" button declarations |
| `framework/widgets/PathActions.cpp` | 206 | Opens the system file manager via `QDesktopServices` |

#### `framework/widgets/PropertyGrid.cpp` — the inspector row factory (303 lines)

**What problem it solves**: every inspector panel needs row after row of "label plus editor", plus section headers, full-width buttons and a way to disable the whole form when nothing is selected. Instead of rebuilding a `QFormLayout` everywhere, the project offers a reusable property grid.

**Key pieces**:
- Constructor — a `QScrollArea` (scrollable area) with a content `QWidget`, a `QVBoxLayout` and a `QFormLayout` (a two-column form: label on the left, editor on the right); `AllNonFixedFieldsGrow` lets editors fill the right column.
- Row factories — `addSection()`, `addLabelRow()`, `addLineEdit()`, `addSpinBox()`, `addDoubleSpinBox()`, `addCheckBox()`, `addComboBox()`, `addColor()`, `addVector2()`, `addButtonRow()` and `addWidgetRow()`; each returns the widget so callers can change or hide it later.
- The key guarantee — **set the value first, connect the callback afterwards**: widgets are filled with `setText`/`setValue` before `connect`, so building a panel never fires edit callbacks, never falsely marks a document dirty and never recurses.
- `clear()` — takes rows out with `form_->takeRow(0)` and calls `releaseRowItem()`, which hides the widget and calls `deleteLater()` (deferred deletion). Immediate `delete` would destroy a signal sender whose callback is still on the stack, because inspectors commonly rebuild the grid from inside their own change callback.
- `addSection()` — a container with a one-pixel `SectionSeparator` (drawn with the text colour at 55 alpha so it follows the theme) and a bold caption.
- `setEnabledIf(predicate)` / `refreshEnables()` — store a predicate and enable or disable the whole content block, typically greyed out when "nothing is selected".
- `setRowEnabled()` / `setRowVisible()` — use the `labelForField_` hash to control label and editor together.

```cpp
void PropertyGrid::clear()
{
    rows_.clear();
    labelForField_.clear();
    while (form_->rowCount() > 0)
    {
        const QFormLayout::TakeRowResult row = form_->takeRow(0);
        releaseRowItem(row.labelItem);
        releaseRowItem(row.fieldItem);
    }
}
```

**How it works**: the inspector calls `clear()` first → row factories add rows and return widget pointers → edits trigger callbacks that write the document and mark it dirty → selection changes call `refreshEnables()` or toggle row visibility.
**How it connects**: every feature module's inspector builds on it; `ColorButton` and `Vector2Edit` are created as row editors; theme changes are handled by Qt's style system automatically.

**Beginner note**: `QFormLayout` is Qt's two-column "label and field" layout; `deleteLater()` queues deletion for the next event-loop iteration and is the standard way to destroy an object safely from a signal callback.

#### `framework/widgets/TimelineModel.hpp` — the shape of timeline data (220 lines)

**What problem it solves**: the timeline view shows "several tracks, each with events that have a start and length in ticks", and edits must refer to the same event reliably (`int id` is safer than a pointer). The model is deliberately **not** a `QObject`: it holds data only, is owned by the module, and does not manage the UI.

**Key pieces**:
- `TimelineEvent` — `id`, `startTick`, `lengthTicks`, `label`, `color`, `selected`, `userData` (a `QVariant` holding the module's own back-reference), plus `endTick()` and `containsTick()`.
- `TimelineTrack` — name, colour, `muted` flag, event list, and `containsEvent()`/`findEvent()`.
- `TimelineModel` — `addTrack`, `removeTrack`, `isValidTrack`, `track(index)`, `setLengthTicks` (default 3600), `setTickRate` (default 60 ticks per second), `addEvent`, `removeEvent`, `findEvent`, `trackOfEvent` and `nextEventId`.
- The whole implementation is written `inline` at the bottom of the header, so such a small container needs no separate `.cpp`.
- Id policy: `addEvent` assigns a new id when it receives a negative one; when the caller supplies explicit ids, `nextEventId_` is pushed past them, so ids stay monotonic and are never reused. A stale selection can therefore never alias a newly created event.
- Out-of-range track indexes return a shared empty track, so painting and iteration code needs no null checks.

```cpp
inline int TimelineModel::addEvent(int trackIndex, TimelineEvent event)
{
    if (!isValidTrack(trackIndex)) { return -1; }
    if (event.id < 0) { event.id = nextEventId_++; } else if (event.id >= nextEventId_)
    {
        nextEventId_ = event.id + 1;
    }
    ...
}
```

**How it works**: the module calls `addTrack()` → `addEvent()` assigns ids and clamps times → the view reads while the module mutates → `removeEvent()` on delete → the module then calls `refresh()` on the view.
**How it connects**: modules create and mutate the model (together with their own undo stack) and then call `TimelineWidget::refresh()`; the view only reads it and reports gestures through signals, never mutating it directly.

**Beginner note**: `QVariant` is a container for values of many types; using `userData` here lets one generic timeline carry module-specific data.

#### `framework/widgets/TimelineWidget.cpp` — the custom-painted timeline (1480 lines)

**What problem it solves**: an STG stage is "time → events", which a plain list widget cannot express. This file paints a professional timeline from scratch with `QPainter`: an adaptive ruler, multi-track event blocks, a playhead, zooming, rubber-band selection, drag retiming and cross-track moves.

**Key pieces**:
- Constants — gutter width 160, header height 28, row height 30, minimum event width 6, maximum zoom 32 pixels per tick, minimum label spacing 64 pixels.
- Constructor — enables mouse tracking and strong focus, sets `WA_OpaquePaintEvent`, creates horizontal and vertical `QScrollBar`s wired to the view offset, and listens to `ThemeManager::themeChanged` to repaint.
- Coordinate conversion — `tickToX()`, `xToTick()`, `trackY()`, `trackAt()`, `eventRect()` and `hitTest()` (front-to-back, because later events paint on top).
- View — `fitZoom()`, `zoomAround(anchorTick, factor)` (zoom anchored at the cursor), `clampView()`, `setTickRange()`, `visibleTickRange()` and scrollbar synchronisation.
- Ruler — `labelStepTicks()` picks the first candidate step from "1, 2, 5, 10 ... ticks" and "1, 2, 5, 10 ... seconds" wide enough (at least 64 pixels); `minorStepTicks()` subdivides by 5, 4 or 2; `tickLabel()` converts ticks into `minutes:seconds` (with hundredths when needed).
- Painting pipeline — `paintEvent()` draws, in order: track background → grid → event blocks → gutter → ruler → playhead → selection/hover overlays; `repaintPlayhead()` repaints only the strips around the playhead so playback stays smooth.
- Interaction — five `DragMode` states: `None`, `Playhead` (dragging in the ruler), `MoveEvents` (dragging a block with snapping and cross-track moves), `RubberBand` (drag on empty space) and `Pan` (middle-button drag). `Ctrl+wheel` zooms (`1.0015^delta`), `Shift+wheel` pans horizontally and a plain wheel scrolls vertically.
- Signals — `playheadMoved`/`playheadReleased`, `eventSelected`/`selectionChanged`, `eventDoubleClicked`, `eventMoved`/`eventDragPreview`, `contextMenuRequested`, `deleteRequested`, `zoomChanged` and `visibleRangeChanged`.
- Theme fallback — a built-in dark palette is used when no `ThemeManager` is supplied, so the widget works standalone.

```cpp
int TimelineWidget::labelStepTicks() const
{
    const int tickRate = qMax(1, model_ != nullptr ? model_->tickRate() : 60);
    const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
    QList<int> candidates;
    for (int step: {1, 2, 5, 10, 15, 20, 30, 50}) { if (step < tickRate) { candidates.append(step); } }
    for (int multiplier: {1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1200, 1800, 3600, 7200}) { ... }
    for (int step: candidates) { if (double(step) * actualZoom >= kMinLabelSpacing) { return step; } }
    ...
}
```

**How it works**: the model provides tracks and events → the view converts them to geometry using `zoom_` and `viewStartTick_` → every frame paints → mouse gestures change **view preview state only** and emit signals → the module edits the model (undo-aware) → the module calls `refresh()` → the view repaints the new data.

**How it connects**: `TimelineModel` and `ThemeManager` are its two inputs; each module's `timelineWidget()` returns it; `CanvasManager`'s `playbackTick` signal drives `setPlayhead(tick, fraction)` so the playhead and the canvas stay in sync.

**Beginner note**: `QPainter` is Qt's immediate-mode drawing API — every `paintEvent` redraws everything from the start. The `QScrollBar`s here act only as view-offset controllers, and that "custom painting plus scrollbar proxy" structure is common in large custom widgets. A good reading order is geometry conversion → `paintEvent` → mouse press/move → wheel/key.

#### Small widgets: `ColorButton`, `Vector2Edit` and `PathActions`

| File | What it does / key points |
|---|---|
| `framework/widgets/ColorButton.hpp` / `ColorButton.cpp` | `ColorButton` derives from `QPushButton` and paints a rounded colour swatch plus hex text (with a checkerboard when translucent); clicking opens `QColorDialog`. `setColor()` is silent so inspector refreshes cannot loop, and only a user pick emits `colorChanged`; `setAlphaEnabled(false)` forces opacity. |
| `framework/widgets/Vector2Edit.hpp` / `Vector2Edit.cpp` | `Vector2Edit` puts two `QDoubleSpinBox` editors (with `X ` and `Y ` prefixes) side by side; either change emits one combined `QPointF` through `emitValue()`; `setValue()` updates silently with `QSignalBlocker` and an `updating_` guard; `setRange()` swaps an inverted range. |
| `framework/widgets/PathActions.hpp` / `PathActions.cpp` | `openInFileManager()` opens the system file manager with `QDesktopServices::openUrl(QUrl::fromLocalFile(...))` (opening the containing folder when given a file); `OpenFolderButton` is a flat folder-icon button that disables itself for empty or missing paths; `PathLabel` is a middle-elided, clickable path row with an embedded button that re-translates on `localeChanged`; `createPathRow()` is a convenience factory. |

**Recap**: inspectors are assembled from `PropertyGrid` row factories; the timeline separates `TimelineModel` (data) from `TimelineWidget` (view); colour, 2D value and path widgets turn common interactions into reusable parts. **Neither the timeline nor the inspector mutates data directly — they emit signals, and the module performs the write and the undo step.**

### 6.14 `platform/vulkan` — the only Qt ↔ Vulkan bridge

In this chapter: the previous section explained who draws what; this one explains where it is drawn. One `QWindow` takes over a Vulkan surface, drives a fixed 60 Hz preview clock and renders every editor frame.

| File | Lines | Role |
|---|---|---|
| `platform/vulkan/CanvasWindow.hpp` | 173 | `CanvasWindow` interface, signals and rendering state |
| `platform/vulkan/CanvasWindow.cpp` | 540 | Renderer init, frame loop, overlay drawing, pointer forwarding |

#### `platform/vulkan/CanvasWindow.cpp` — the render loop and the surface handshake (540 lines)

**What problem it solves**: the Vulkan/window-system junction is the lowest layer of this book. Qt creates the `VkInstance` and the `VkSurfaceKHR` (surface); the engine owns the `VkDevice`, the swapchain (a rotating set of presentable images), the render pass and the pipelines. Someone must hand the handles from one side to the other and drive "one frame every 16 milliseconds".

**Key pieces**:
- Constructor — `setSurfaceType(QSurface::VulkanSurface)` and binds the `QVulkanInstance`; creates a 16 ms `QTimer` (`Qt::PreciseTimer`) whose timeout calls `renderFrame()`.
- `ensureRenderer()` — deferred initialisation: wait until the window is exposed and has a valid size, obtain the surface with `QVulkanInstance::surfaceForWindow()`, then fill a `vstg::gfx::ExternalVulkanContext` (instance, surface, the two `vkGet*ProcAddr` function pointers cast to `void*`) and a `SurfaceState` (pixel size, DPI scale, visible flag), and call `renderer_.initializeExternal(...)`. Then it creates the `AssetManager` (texture loading) and the `FontLibrary`, emits `initialized(true)` and notifies `CanvasManager`.
- Failure path — no crash: it records `lastError_`, emits `initialized(false, error)` and `statusChanged`, and the canvas shows placeholder text.
- `renderFrame()` — the whole preview loop:
  1. try to initialise while not ready;
  2. `updateSurfaceState()` (notify the renderer about resize or hiding);
  3. compute `delta` with `QElapsedTimer` and clamp it to 0–0.1 s (so a breakpoint or stall cannot cause a huge catch-up);
  4. while not paused, accumulate with a fixed step: `accumulator_ += delta * speed_`, and every full `1/60` second do `++tick_` and call `scene_->advance(tick_)`, with **at most 8 ticks per frame** (`kMaxCatchUpTicks`, dropping the backlog beyond that to avoid a spiral);
  5. `beginFrame(clear colour)` → apply the content transform → `scene_->draw()` → restore the transform → `drawOverlays()` (editor chrome) → `endFrame()`;
  6. emit `playbackTick(tick_, accumulator_/kTickSeconds)` for the timeline; every 0.5 s compute FPS, emit `frameStats` and pull `statusLine()` from the scene.
- `drawOverlays()` — all drawn with `Renderer2D`: a 60-pixel grid with centre crosshairs, a 5%-inset safe-area box, the canvas border, bottom-right status text (play state, resolution, scaling mode, tick, FPS) and a `PAUSED` label while paused.
- Pointer forwarding — `sendPointer()` maps window pixels (divided by DPR) into logical playfield coordinates through `renderer_.mapWindowToLogical()` and then calls the scene's `onPointerPress/Move/Release`; while dragging it keeps forwarding even outside the bounds so a gesture can finish. Double-click and wheel have their own handlers.
- `setScene()` — calls `onDetached()` on the old scene, `onAttached(services)` plus `seek(tick_)` on the new one, then requests a frame; re-setting the same scene only updates the services.
- `shutdownRendering()` — stops the clock, the timer and the scene pointer. It **must be called before the modules are destroyed**, or a frame during window teardown would dereference a destroyed scene (the file comments record the 0xC0000005 crash on exit this fixed).
- `applyDisplaySettings()` — pushes logical width/height and the scaling mode into the renderer.

```cpp
accumulator_ += delta * speed_;
int steps = 0;
while (accumulator_ >= kTickSeconds && steps < kMaxCatchUpTicks)
{
    accumulator_ -= kTickSeconds;
    ++tick_;
    if (scene_ != nullptr) { scene_->advance(tick_); }
    ++steps;
}
if (steps == kMaxCatchUpTicks) { accumulator_ = 0.0; }
```

That is the classic **fixed timestep**: game logic advances exactly 60 times per second regardless of the display frame rate, so logic does not slow down on slow machines or speed up on fast ones.

**How it works**: the window is shown → `ensureRenderer()` initialises the engine renderer from Qt's instance and surface → a 16 ms timer calls `renderFrame()` → the fixed step advances the scene → scene and editor overlays are drawn → present; `shutdownRendering()` freezes the clock before teardown.
**How it connects**: `CanvasManager` creates and owns it; `PreviewScene` is called by it every frame; the engine's `Renderer2D`, `AssetManager` and `FontLibrary` attach to the instance and surface Qt provides via `initializeExternal()`; the main window wraps it in a widget and puts it in the layout.

**Beginner note**: `QWindow` is a native window, and `QExposeEvent`/`QResizeEvent` mark "first drawable" and "size changed"; `QVulkanInstance::surfaceForWindow()` performs the first Qt–Vulkan handshake. `reinterpret_cast<void *>(instance_->vkInstance())` keeps Vulkan types out of the engine interface.

**Recap**: `CanvasWindow` is the only Qt–Vulkan junction; the fixed 60 Hz clock keeps the preview identical to the runtime; the frame order is "scene, then editor overlays"; the shutdown order (stop rendering, then destroy scenes, then release the instance) is what makes exit stable. **No editor needs to — or may — create its own Vulkan surface.**


### 6.15 The `app` application shell

In this chapter: the outer shell of the Designer. You will see where the program starts, how the launcher and the main editor window take turns being visible, and where the menus and dock panels are created. By the end, you can follow one real start-up from `main` to the editor.

**File map**

| File | Lines | Role |
|---|---|---|
| `designer/app/main.cpp` | 46 | Program entry point: creates `QApplication`, initializes and starts `DesignerApplication`, enters the event loop |
| `designer/app/CanvasGlyphs.hpp` | 36 | Unicode glyph constants for the canvas transport buttons |
| `designer/app/DesignerApplication.hpp` | 170 | Application object declaration: owns every editor service, the launcher and the main window |
| `designer/app/DesignerApplication.cpp` | 605 | Service assembly, session restore, new/open/close project, shutdown and automation switches |
| `designer/app/LauncherWindow.hpp` | 182 | Launcher window declaration: Projects, Settings and About pages |
| `designer/app/LauncherWindow.cpp` | 1066 | Launcher UI, recent-project list, context menu, rename and delete |
| `designer/app/MainWindow.hpp` | 311 | Main window declaration: menus, actions, dock panels, central canvas area, fullscreen state |
| `designer/app/MainWindow.cpp` | 1989 | Full assembly of the main window plus project, document, module switching, fullscreen and window-state logic |

That is eight files and about 4,400 lines. They are the skeleton of the whole Designer: the actual editing features live in modules (starting at 6.18), and these files bolt those modules together into one application.

#### Qt concepts used in this chapter

These ideas come up on every page. A two-minute overview now saves many interruptions later.

- **Widget**: every visible element inherits from `QWidget` — buttons, labels, text fields, trees and tables are widgets; a window is also a widget, only without a parent.
- **Layout**: widgets are placed by layout managers: `QVBoxLayout` stacks vertically, `QHBoxLayout` lays out horizontally, `QFormLayout` places "label + field" rows, and `QGridLayout` builds a grid. The layout recalculates when the window resizes.
- **Signal and slot**: Qt's object communication mechanism. One object emits a signal (for example a button's `clicked`), and another object's slot function is called automatically. `QObject::connect(sender, &Class::signal, receiver, &Class::slot)` creates the connection, so no polling is needed.
- **`QObject` and `Q_OBJECT`**: `QObject` is the base of Qt's object model and provides signals, slots and automatic parent-child destruction. A class declares the `Q_OBJECT` macro so the meta-object compiler (moc) generates the signal/slot code.
- **Action (`QAction`)**: an abstraction of one command. It can be attached to a menu item, a toolbar button and a shortcut at the same time, and it stores the text, icon, checked state and enabled state. Change it once and every entry point updates.
- **Main window and dock panel (`QMainWindow` / `QDockWidget`)**: `QMainWindow` is a window with a menu bar, a status bar and dock areas; a `QDockWidget` is a panel that can be dragged, floated and stacked with other panels as tabs.
- **Settings (`QSettings`) and the Qt resource system**: `QSettings` is a cross-platform key-value store for user preferences. A virtual path starting with `:/` packs icons, translation JSON and style sheets (QSS) into the executable, for example `:/icons/app.png`.

#### `designer/app/main.cpp` — program entry point (46 lines)

**What problem it solves**: every C++ program needs a `main` function. This file does three jobs: create the Qt application object, set the application identity (organization, version, icon), and start the real application object `DesignerApplication`, then shut it down on exit.

**Key pieces**:
- `main()` — the only global function: create `QApplication` → set identity → construct and `initialize()` `DesignerApplication` → `start()` → `exec()` → `shutdown()`.
- `QApplication app(argc, argv)` — a Qt GUI program has exactly one, and it takes over command-line arguments, fonts, DPI and event dispatch.
- `setOrganizationName()` / `setApplicationName()` / `setApplicationVersion()` — decide the `QSettings` configuration directory and the system display name; the version prefers the build-injected `VSTG_DESIGNER_VERSION` macro and falls back to `"2.0.0"`.
- `app.setQuitOnLastWindowClosed(false)` — Qt quits when the last window closes by default, but the launcher and the main window hide each other, so the real exit is owned by `DesignerApplication::requestQuit()`.
- `QApplication::setWindowIcon(QIcon(":/icons/app.png"))` — the taskbar and window icon, loaded from the compiled-in resources.
- `DesignerApplication::prepareVulkanEnvironment()` — called before any Vulkan object exists; it mainly helps macOS find the Vulkan library that Qt does not ship.

**How it works**:

```cpp
QApplication app(argc, argv);
QCoreApplication::setOrganizationName(QStringLiteral("VulkanSTG"));
QCoreApplication::setApplicationName(QStringLiteral("VulkanSTG_Designer"));
// … (version, display name, desktop file name)
app.setQuitOnLastWindowClosed(false);
QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));

vstg::designer::DesignerApplication designer(app);
QString error;
if (!designer.initialize(&error)) { /* show an error box */ return 1; }
designer.start();
const int exitCode = app.exec();
designer.shutdown();
return exitCode;
```

1. Create the `QApplication` and set the organization name, application name, version, display name and desktop file name.
2. Turn off "quit when the last window closes", set the icon, and prepare the Vulkan library path on macOS.
3. Construct `DesignerApplication`, then `initialize()` (on failure show a box and return 1) and `start()`, which decides between the launcher and restoring the last project.
4. `app.exec()` enters the event loop; after it returns, `shutdown()` cleans up in order and the exit code is returned.

**How it connects**: it depends only on `app/DesignerApplication.hpp`. Every window, service and dialog is created indirectly by `DesignerApplication`, so the entry file stays tiny — a good example of "the entry point only assembles, it does not implement features".

**Beginner note**: this file is the best starting point for reading the whole Designer. Notice that `app.exec()` blocks: it returns only when the program exits, which is why `shutdown()` is written after it and not inside `start()`.

#### `designer/app/DesignerApplication.hpp` / `.cpp` — the application object (170 + 605 lines)

**What problem it solves**: a Qt program needs one place that owns the global services (settings, language, theme, shortcuts, canvas, project, asset database, document manager, module registry, build runner, validation service) and decides "show the launcher or show the main window now". `DesignerApplication` is that assembly plant: it creates, connects, starts and destroys a dozen parts in dependency order, so `MainWindow` and `LauncherWindow` never have to look each other up.

**Key pieces**:
- Constructor — creates services in a fixed order: `EditorSettings` (loads the config), `LanguageManager` (sets the language), `ThemeManager` (applies the theme), `ShortcutManager` (defines the standard actions), then `CanvasManager`, `Project`, `AssetDatabase`, `DocumentManager`, `ModuleRegistry` (registers the built-in modules), and finally `BuildRunner` and `ValidationService`. All are held by `std::unique_ptr` members.
- `initialize(QString *error)` — creates the hidden `MainWindow` and calls `initialize()`; hands the services to the modules through `EditorContext`; creates `LauncherWindow`; and connects three global signals: a language change is written back and retranslated, a theme change is saved, and a project open records the "last project".
- `start()` — parses the automation command-line switches (`--project`, `--new-project`, `--launcher`, `--open-dialog`, `--ui-screenshot`, `--exit-after` and others, used by documentation captures and smoke tests), then chooses the start window in three cases: with `--launcher` show the launcher; with project automation show the main window; otherwise restore the last project or show the launcher according to the session rule.
- `shouldRestoreLastProject()` / `persistSession()` — the session rule: auto-restore only when "startup behaviour is restore", "the project was open at the last exit", and `project.vstg.json` still exists; otherwise always go to the launcher.
- `newProject()` / `openProjectDialog()` / `openProject()` / `closeProjectToLauncher()` — the four project-lifecycle entry points. Each first calls `window_->confirmDiscardChanges()` for unsaved work, then operates on `Project`, and only on success switches windows, updates the recent list and shows a status message.
- `requestQuit()` — asks about unsaved changes, saves the shell layout and the session, then calls `QCoreApplication::quit()`; the `quitting_` flag prevents a second prompt.
- `shutdown()` — a strictly ordered cleanup: save the window state and the session → `canvas_->prepareShutdown()` stops the canvas → shut down the modules → close the project → delete the launcher and the main window → `canvas_->finalizeShutdown()` releases Vulkan. A comment explains that a wrong order crashes during destruction (0xC0000005).

**How it works**: the complete path of one "open project":

```cpp
if (!window_->confirmDiscardChanges(parent)) { return false; }
QString error;
if (!project_->open(path, &error)) { /* show a box */ return false; }
const QString root = project_->rootPath();
settings_->addRecentProject(root);
settings_->setLastProject(root);
settings_->setLastProjectWasOpen(true);
settings_->save();
showMainWindow();
window_->showStatus(tr("Project opened: %1").arg(project_->name()), 4000);
```

1. `MainWindow` (or a menu, or the launcher) hands the request to `DesignerApplication`.
2. `confirmDiscardChanges()` checks the documents and modules for unsaved edits and offers Save, Discard or Cancel.
3. `Project::open()` reads the manifest and loads the content database; on failure it shows a box and returns `false`.
4. The recent-project list and the "last project" setting are updated and saved, then `showMainWindow()` hides the launcher and shows the main window.
5. `LauncherWindow::refreshProjects()` refreshes the list and the status bar reports "project opened".

**How it connects**: upstream are `main.cpp` and the two windows; downstream are all the services under `framework/` and `dialogs/NewProjectDialog`. Both windows receive the services by reference and never create their own, which guarantees exactly one settings object, one project and one canvas per process.

**Beginner note**: read the `.cpp` in the order constructor → `initialize` → `start` → the project functions → `shutdown`. The automation branches in `start()` are long, but they only serve documentation screenshots; on a first pass, read only the session block `if (launcherRequested) … else if (mainWindowRun) … else …`.

#### `designer/app/LauncherWindow.hpp` / `.cpp` — the launcher (182 + 1066 lines)

**What problem it solves**: if double-clicking the program dropped you into an empty editor, you would not know what to do. The launcher is a JetBrains-style welcome screen: on the left are Projects, Settings and About navigation entries, and on the right a `QStackedWidget` (a stack of pages that shows only the current one) displays the matching page. The Projects page lists recent projects and offers New, Open, Search and context-menu actions; the Settings page embeds `SettingsPanel`; the About page embeds `HelpCenter`. One window therefore covers everything you do before a project is open.

**Key pieces**:
- Window constants — fixed 960×640 (`static_assert` enforces the 3:2 ratio), a 200 px sidebar and 66 px project rows; `kWindowAnchorWidth = 768` makes the window grow only to the right.
- `buildUi()` / `buildSidebar()` / `buildProjectsPage()` / `buildSettingsPage()` / `buildAboutPage()` — build the UI block by block. A `QButtonGroup` keeps the three navigation buttons mutually exclusive; clicking one calls `switchPage()`.
- `ProjectRow` — a private class inside the file (not a `QObject`; it uses `std::function` callbacks, so no moc is needed): a project initials badge, the name, the path, a metadata line and a "⋯" button; double-click or Enter opens, a click selects, right-click opens the menu, and hover switches the style properties. A custom `ElidedLabel` shortens long paths with a middle ellipsis.
- `rebuildProjectRows()` — deletes the old rows, walks `EditorSettings::recentProjects()`, calls `Project::summarize(path, locale)` for the display name, engine version and modification time, skips invalid projects, keeps the previous selection, and finally applies the search filter.
- `renameProject()` / `revealProject()` / `copyProjectPath()` / `removeProject()` / `deleteProject()` — the context-menu actions. Delete is the most careful: it compares canonical paths to prove the folder is not the currently open project, asks for confirmation in a box whose Yes/No buttons are relabelled Delete/Cancel, and after a successful delete also removes the folder from the recent list and the "last project" setting.
- `updateDeleteShortcutState()` — Cmd+Delete on macOS and Ctrl+D elsewhere delete the selected project; the shortcut must be disabled while focus is in the search field, or it steals the system delete-line shortcut.

**How it works**: from "show the launcher" to "open a recent project":

```cpp
// Delete shortcut: on macOS the main Delete key arrives as Qt::Key_Backspace.
QKeySequence projectDeleteShortcut()
{
#ifdef Q_OS_MACOS
    return QKeySequence(Qt::CTRL | Qt::Key_Backspace);
#else
    return QKeySequence(Qt::CTRL | Qt::Key_D);
#endif
}
```

1. `DesignerApplication::start()` calls `showLauncher()` → `launcher_->refreshProjects()` and `launcher_->present()`.
2. `refreshProjects()` → `rebuildProjectRows()` turns the recent paths into `ProjectRow` widgets and selects the first row.
3. Double-clicking a row → `openProject(path)` → `app_.openProject(path, this)`; on success the application switches to the main window and hides the launcher.
4. Right-click → "Delete Project…" → `deleteProject()` performs path protection, the confirmation box and deletion-result handling, then refreshes the list.
5. The Settings page shows the embedded `SettingsPanel`; its Apply button writes the staged values.
6. Closing the window → `closeEvent()` asks whether to quit.

**How it connects**: it calls `DesignerApplication` for the project session, `SettingsPanel` and `HelpCenter` for settings and help, the static helpers of `Project`/`ProjectFolder` for summaries, rename and delete, and `PathActions::openInFileManager()` to reveal folders. When the theme changes it recolors its icons with `tintedSvgIcon()`: `QSvgRenderer` draws into a `QPixmap`, then a `SourceIn` composition fills it with the theme colour, so one monochrome line icon works in both themes.

**Beginner note**: the private helper classes live in an anonymous namespace. Read the `LauncherWindow::` member functions in the second half of the file first, then go back to `ProjectRow`'s painting and event handling.

#### `designer/app/MainWindow.hpp` / `.cpp` — the main window (311 + 1989 lines)

**What problem it solves**: while editing a project you need a menu bar, shortcuts, a status bar, a project panel, an inspector, timeline/log/validation panels and a single central Vulkan canvas. `MainWindow` is the assembly drawing for all of that: it creates the menus and actions, places the `QDockWidget`s, puts the canvas in the central area, connects modules and document routing, and manages fullscreen and layout persistence. It implements no editor logic itself — that lives in the modules; the main window only displays and routes.

**Key pieces**:
- `createServicesContext()` — copies all service pointers from `DesignerApplication` plus three callbacks (`status`, `error`, `executeAction`) into `EditorContext`. Modules reach the editor through this struct and never depend on `MainWindow` directly.
- `initialize()` — a fixed assembly order: `createActions()` → `createMenus()` → `createToolbars()` → `createDocks()` → `createCanvas()` → `createStatusBar()` → five `connect*Actions()` groups → `restoreWindowState()`; then it repairs leftovers from older layouts (hides the legacy canvas toolbar, puts the editor rail back at the top of the right column) and handles the `VSTG_UI_FULLSCREEN_PREVIEW` automation used by screenshots.
- `createActions()` — creates more than forty actions through `ShortcutManager::ensureAction(id, this)`, with ids such as `file.newProject`, `edit.undo`, `view.fullscreen` and `playback.playPause`; menus, toolbars and shortcuts share the same `QAction`s, so a customized shortcut works everywhere. It also creates the `Escape` action `view.exitFullscreen`, enabled only in fullscreen.
- `createDocks()` — the project panel on the left; the inspector and the "module panel" tabbed together on the right; the timeline, build log and validation panels tabbed at the bottom; and six `ProjectPanel` signals connected to document routing and import slots (`duplicateDocumentRequested` currently has no receiver).
- `createCanvas()` — the central area is a vertical layout: a 34 px canvas header (editor name, document name, resolution quick picker, fullscreen button) + the Vulkan canvas from `CanvasManager::widget()` + a 32 px transport footer. At startup it restores grid/safe-area/FPS/V-Sync/logical resolution/scaling from `EditorSettings` and calls `setPaused(true)`.
- `activateModule(id)` — the heart of editor switching: old module `onDeactivated()` → `modules().setActiveModule(next)` → add the new module's three panels to the matching `QStackedWidget`s (the module owns the widgets; the stack only reparents them, so state survives) → update dock titles and menu check marks → `canvas().setPreviewScene()` → `next->onActivated()`.
- `openDocument(type, id)` / `createDocument(type)` / `deleteDocument(type, id)` — document routing: find the module that can edit the type → module `openDocument()` → activate the module → register the document in `DocumentManager` (with its save callback) → select it in the project panel → refresh the canvas. Before deleting, `AssetDatabase::usagesOf()` lists what still references it.
- `setFullscreenPreview(enabled)` — F11 fullscreen preview: before entering it saves the window layout, window state, visibility of every dock/toolbar/menu bar/status bar, the maximized flag and the current focus; then hides all chrome and calls `showFullScreen()`; on exit it restores everything. `changeEvent()` handles the system leaving fullscreen (for example the macOS green button).

**How it works**: switching editor modules, step by step:

```cpp
if (previous != nullptr) { previous->onDeactivated(); /* uncheck its action */ }
app_.modules().setActiveModule(next);
QWidget *inspector = next->inspectorWidget();
if (inspector != nullptr)
{
    if (inspectorStack_->indexOf(inspector) < 0) { inspectorStack_->addWidget(inspector); }
    inspectorStack_->setCurrentWidget(inspector);
    inspectorDock_->setWindowTitle(localizedDockTitle(next, next->inspectorTitleKey()));
    inspectorDock_->show();
}
// … (the timeline and extra panel switch the same way)
app_.canvas().setPreviewScene(next->previewScene());
next->onActivated();
```

1. The user clicks an icon on the right-hand editor rail (or a module entry in the Tools menu), which calls `activateModule(id)`.
2. The old module receives `onDeactivated()` and its action is unchecked; `ModuleRegistry` records the new active module.
3. The new module's inspector, timeline and extra panel are placed into the matching `QStackedWidget`s and set as current pages; the dock titles become the module titles.
4. The canvas swaps to the new module's preview scene and the module receives `onActivated()` to refresh itself.
5. The canvas header, window title and status bar update.

**How it connects**: it is the consumer of every framework service: `CanvasManager` (canvas), `DocumentManager` (open documents), `ModuleRegistry` (modules), `AssetDatabase` (asset index), `ValidationService` (validation), `BuildRunner` (builds), `ShortcutManager` (actions and shortcuts) and `EditorSettings` (window and canvas preferences). Every dialog is opened from here, and every module panel is attached to a dock from here.

**Beginner note**: this file is nearly 2,000 lines; do not read it line by line on the first pass. Read `initialize()` for the assembly order, then `createDocks()` and `createCanvas()` to picture the layout, then `activateModule()` and `openDocument()` for the routing. Fullscreen and window-state persistence are two self-contained complexes you can read last.

#### `designer/app/CanvasGlyphs.hpp` — transport glyphs (36 lines)

**What problem it solves**: the restart, play/pause and step buttons under the canvas need icons. Image assets would need a set per light/dark theme; instead the icons are UTF-8 Unicode character constants rendered by the font, and the QSS handles colour. The header comment says explicitly: "change the icons here and only here".

**Key pieces**: four `inline constexpr char[]` constants — `kRewindGlyph` (↺ restart), `kPlayGlyph` (▶ play), `kPauseGlyph` (two ❚ pause) and `kStepGlyph` (⏭ step). `inline constexpr` defines them once per header and inlines them at compile time, so no `.cpp` is needed.

**How it works**: `createCanvasFooter()` builds three `QToolButton`s whose text is `QString::fromUtf8(glyphs::kRewindGlyph)` and so on, and binds them to the `playback.restart`/`playPause`/`step` actions; `updateCanvasHeader()` then swaps `kPlayGlyph` and `kPauseGlyph` according to the checked state and keeps tooltips and enabled state in sync.

**How it connects**: only `MainWindow.cpp` includes it; the styling comes from `#canvasFooter QToolButton` plus the object names `canvasRestart`, `canvasPlayPause` and `canvasStep` in `resources/themes/*.qss`.

**Beginner note**: a minimal example of separating data from code — one character constant changes every transport icon in the application, without touching layout or logic.

**Recap**

- `main.cpp` does five things: create the `QApplication`, set the identity, prepare the Vulkan environment, initialize and start `DesignerApplication`, and clean up after the event loop returns.
- `DesignerApplication` owns every service and decides the launcher ⇄ main-window session switch, the project lifecycle and the ordered shutdown; it determines whether the next launch restores a project or shows the welcome screen.
- `LauncherWindow` is the front desk before a project is open: recent projects, search, a context menu (with multiple safety checks before deleting a project), and embedded settings and help.
- `MainWindow` is the assembly drawing after a project is open: actions, menus, dock panels, the central Vulkan canvas, module switching, document routing, fullscreen preview and window-layout persistence.
- The two windows never talk to each other directly; everything goes through `DesignerApplication`.

### 6.16 The `app/dialogs` dialogs

In this chapter: every "temporary task" window in the Designer — the new-project form, the settings panel, resolution simulation, the shortcut editor, the operation manual and the About page. They share one infrastructure (translation binding, geometry persistence, theme-aware colours), so read the common pieces first, then go in the order project → settings → canvas → shortcuts → help.

**File map**

| File | Lines | Role |
|---|---|---|
| `designer/app/dialogs/DialogSupport.hpp` | 226 | Header-only toolbox: translation binding, dialog geometry, colours, shortcut text |
| `designer/app/dialogs/NewProjectDialog.hpp` | 131 | New-project form declaration and accessors |
| `designer/app/dialogs/NewProjectDialog.cpp` | 512 | New-project form: name, ID, location, template, engine bundling, resolution, validation |
| `designer/app/dialogs/SettingsPanel.hpp` | 159 | Reusable settings panel declaration (five tabs) |
| `designer/app/dialogs/SettingsPanel.cpp` | 709 | Settings panel: live vs staged settings, apply logic |
| `designer/app/dialogs/SettingsDialog.hpp` | 62 | Standalone settings dialog declaration |
| `designer/app/dialogs/SettingsDialog.cpp` | 89 | Thin OK/Cancel/Apply shell around `SettingsPanel` |
| `designer/app/dialogs/ResolutionTestDialog.hpp` | 97 | Resolution and scaling simulation dialog declaration |
| `designer/app/dialogs/ResolutionTestDialog.cpp` | 481 | Preset table, scaling modes, DPI info, apply and screenshot |
| `designer/app/dialogs/ShortcutEditorDialog.hpp` | 109 | Shortcut editor declaration |
| `designer/app/dialogs/ShortcutEditorDialog.cpp` | 553 | Command table, `QKeySequenceEdit` recording, conflict highlighting, resets |
| `designer/app/dialogs/ShortcutCheatSheetDialog.hpp` | 82 | Read-only shortcut cheat sheet declaration |
| `designer/app/dialogs/ShortcutCheatSheetDialog.cpp` | 360 | Shortcut tree grouped by category, copy as text, PDF export |
| `designer/app/dialogs/MarkdownDocument.hpp` | 51 | Markdown rendering interface: `Heading`, `RenderedDocument` |
| `designer/app/dialogs/MarkdownDocument.cpp` | 180 | GitHub-style heading anchors, section rendering, placeholder substitution |
| `designer/app/dialogs/HelpCenter.hpp` | 103 | Embedded help centre declaration (manual + About) |
| `designer/app/dialogs/HelpCenter.cpp` | 422 | Help centre: search sidebar, manual tree, page stack, link handling |
| `designer/app/dialogs/ManualDialog.hpp` | 72 | Standalone operation-manual window declaration |
| `designer/app/dialogs/ManualDialog.cpp` | 270 | Table of contents + browser + reload and anchor jumps |
| `designer/app/dialogs/AboutContent.hpp` | 66 | Public interface for generating the About page |
| `designer/app/dialogs/AboutContent.cpp` | 182 | Version/platform/Vulkan values, built-in About page, placeholder substitution |
| `designer/app/dialogs/AboutDialog.hpp` | 58 | About dialog declaration |
| `designer/app/dialogs/AboutDialog.cpp` | 130 | Title, subtitle, `QTextBrowser` About page and link handling |
| `designer/app/dialogs/I18N_KEYS.md` | 225 | Dialog i18n key inventory (170 keys) and maintenance notes |

#### Common dialog skeleton: modal windows, button boxes and `DialogSupport.hpp`

**What problem it solves**: a dozen dialogs with a dozen ad-hoc implementations would repeat translation, position saving and error colours, and would drift apart. `DialogSupport.hpp` collects those repeated moves into inline functions; each dialog only states what it needs.

**Key pieces**:
- **Modal dialogs**: `QDialog::exec()` blocks the caller until the user closes the window, and the main window does not receive input meanwhile. Settings, New Project, Resolution Test and the Shortcut Editor are modal, and their buttons come from `QDialogButtonBox` (Qt's standard button container, which lays out OK/Cancel/Apply per platform and emits `accepted`/`rejected`); the operation manual is the exception (modeless, so you can keep working while reading it).
- `TranslationBinder` — one per dialog. `bind()` registers "how to set the text + i18n key + English fallback"; `bindWindowTitle()`/`bindLabel()`/`bindButton()`/`bindGroupBox()`/`bindTab()` are convenience wrappers; `retranslate()` re-translates and re-applies every entry, so a dialog can change language while it is open.
- `restoreDialogGeometry()` / `saveDialogGeometry()` — store width, height, x and y in the JSON object `EditorSettings::moduleState("<module id>")`; saving preserves other keys (such as the last directory or the tab index) instead of overwriting them. `dialogErrorColor()` / `dialogWarningColor()` / `dialogSuccessColor()` return readable red/yellow/green for the current palette brightness.

**How it works**: after a field changes, the typical chain is "change the widget → validate/stage → user presses a button → write and save settings → emit a completion signal". The translation chain is "`LanguageManager::localeChanged` → dialog slot → `binder_->retranslate()` → every widget sets its text again".

**How it connects**: every dialog in this chapter includes it; it depends on `LanguageManager` (translation) and `EditorSettings` (persistence).

**Beginner note**: understand the binder's "register once, replay later" pattern first — it is the key to dialog i18n: the UI is built once, and a language change only replays text without rebuilding widgets.

#### `designer/app/dialogs/NewProjectDialog.cpp` — the new-project form (512 lines)

**What problem it solves**: creating a new game project needs a set of values that must be given together: display name, project ID (also the folder name and the manifest key), parent folder, template (playable example or blank project), whether to bundle the engine sources, and the initial logical resolution. The dialog collects and **validates them live**, but deliberately creates nothing — creation is left to `DesignerApplication` calling `Project::create()`, which decouples UI from filesystem work and lets automation scripts create projects without the dialog.

**Key pieces**:
- `buildUi()` — four groups: name and ID, template radio buttons, location (parent folder + Browse + open-folder button + path preview), and options (bundle engine, resolution combo); at the bottom are the error label and the button box, and the create button has the object name `npCreate` (screenshots and automated tests find controls by object name).
- `onNameEdited()` / `onProjectIdEdited()` — the ID is derived from the name by default: ASCII letters and digits are kept and lowercased, spaces become underscores, leading and trailing underscores are trimmed. Once the user edits the ID by hand (`idEditedManually_`), name changes no longer overwrite it, and `updatingId_` stops the two fields from triggering each other.
- `validate()` — checks that the name is non-empty, the ID is non-empty and matches `^[a-z0-9_-]+$`, the parent folder exists and the target folder does not exist yet; a failure shows the error text and disables the create button. `updatePreview()` shows the final project path live.

**How it works**:

1. `DesignerApplication::newProject()` first handles unsaved changes, then `NewProjectDialog dialog(...); dialog.exec()`.
2. Pressing Create Project → `accept()` validates once more, saves the state and calls `QDialog::accept()`; the caller assembles `ProjectCreationOptions` from the accessors.
3. `Project::create()` really creates the folders and files; if the target folder is not empty, the caller asks once more whether to create inside it.

```cpp
void NewProjectDialog::onNameEdited(const QString &text)
{
    if (idEditedManually_ || updatingId_) { return; }
    updatingId_ = true;
    projectIdEdit_->setText(derivedProjectId(text));
    updatingId_ = false;
    validate();
}
```

**How it connects**: used by `DesignerApplication::newProject()` (and the `MainWindow` that forwards to it); the validation result feeds `Project::create()`; geometry and recent choices live in `EditorSettings`; the `OpenFolderButton` in the path row comes from `framework/widgets/PathActions.hpp`.

**Beginner note**: a model of "form validation + derived fields + state persistence". Watch the two flags `idEditedManually_` and `updatingId_`: they resolve the conflict between automatic sync and user intent, a classic form-programming problem.

#### `designer/app/dialogs/SettingsPanel.cpp` — the reusable settings panel (709 lines)

**What problem it solves**: the settings UI has two hosts — the standalone settings window (`SettingsDialog`) and the launcher's Settings tab. Hard-coding the logic into the dialog would force the launcher to duplicate it. `SettingsPanel` turns the five tabs and the rule "which settings are live, which are staged until Apply" into a `QWidget`; the host only supplies the buttons.

**Key pieces**:
- Five tabs: **Appearance** (language, theme), **Canvas** (grid/safe area/FPS/V-Sync, logical resolution, scaling, screenshot, Vulkan status), **Build** (CMake preset, parallel jobs, validate before build, engine source directory), **Shortcuts** (Customize button, restore defaults) and **Startup** (restore the last project or always show the launcher).
- `reload()` — reads every control from `EditorSettings`, including restoring the last visited tab from the `tab` key of the `settings` module state; the `loading_` flag stops "the program setting a value" from being treated as "the user changing it" and triggering a live apply.
- `onLanguageActivated()` / `onThemeActivated()` — **live**: the language switches immediately, the theme is applied immediately, and both are written and saved at once; Cancel afterwards does not roll them back (this is documented behaviour).
- All other controls are **staged**: they only change the widgets, and only `apply()` writes them to `EditorSettings` and saves.
- `apply()` / `applyCanvasSettingsToManager()` — after writing the settings, pushes grid/safe area/FPS/V-Sync/scaling to `CanvasManager`; if the chosen resolution equals the current content size it calls `clearSimulatedResolution()` (the canvas follows the content), otherwise `setSimulatedResolution()` (pins the simulated resolution); finally it emits `settingsApplied()`.

**How it works**: switching the language:

```cpp
void SettingsPanel::onLanguageActivated(int index)
{
    if (loading_) { return; }
    const QString code = languageCombo_->itemData(index).toString();
    if (code.isEmpty()) { return; }
    i18n_.setLocale(code);          // switch the translation for the whole app
    settings_.setLanguage(code);
    settings_.save();
    // … (showFeedback, omitted)
    emit settingsApplied();          // host refreshes dependent UI
}
```

1. The host (`SettingsDialog` or `LauncherWindow`) creates and shows the panel.
2. Switching language or theme applies and saves immediately; changing other items only updates the widgets.
3. Apply/OK → `apply()` writes the settings in one go and pushes them to the canvas; the host refreshes dependent UI.
4. When the panel is destroyed it saves the current tab.

**How it connects**: reused by `SettingsDialog` and `LauncherWindow`; it reads and writes `EditorSettings`, calls `LanguageManager`, `ThemeManager`, `CanvasManager` and `ShortcutManager`, and reuses the `DialogSupport` helpers.

**Beginner note**: separate the two kinds of settings — live ones (language, theme) and staged ones (everything saved by Apply). `loading_` is a classic UI trick: do not run business callbacks while the program fills in values.

#### `designer/app/dialogs/SettingsDialog.cpp` — the standalone settings window (89 lines)

**What problem it solves**: the main window's Tools → Settings needs a standalone window, while the launcher's settings are a tab. The dialog therefore does three things: host one `SettingsPanel`, host an OK/Cancel/Apply button box, and forward the `settingsApplied()` signal.

**Key pieces**: the constructor restores its size with `restoreDialogGeometry(..., "settings")`; `QDialogButtonBox::accepted` → `panel_->apply(); accept()`; the Apply button only calls `apply()` without closing; Cancel calls `reject()`; the `finished` signal triggers `saveDialogGeometry()`. The window title is retranslated separately when the language changes.

**How it connects**: it combines `SettingsPanel`, `EditorSettings`, `LanguageManager`, `ThemeManager`, `CanvasManager` and `ShortcutManager`; it is opened by `MainWindow::showSettings()`.

**Beginner note**: an example of the "thin-wrapper dialog" pattern: all content lives in the reusable panel, and the dialog only adds buttons and lifecycle — under 100 lines.

#### `designer/app/dialogs/ResolutionTestDialog.cpp` — resolution and scaling simulation (481 lines)

**What problem it solves**: one game must look reasonable at different resolutions. The designer needs to try the logical playfield in common resolutions or a custom size without modifying the project content, choose one of three mappings — letterbox (keep the aspect ratio, add black bars), stretch (fill the canvas), integer (integer scaling) — and see the real framebuffer size for the current device pixel ratio.

**Key pieces**:
- `buildUi()` — a preset table (5 presets + a Custom row, whole-row selection, not editable); custom width/height `QSpinBox`es (width 320–7680, height 240–4320, step 16); three scaling radio buttons; a DPI information group; an explanatory label; a feedback label; Apply, Capture Screenshot and Close buttons.
- `loadFromSettings()` — first reads the canvas display settings, then overrides them with `canvasLogicalWidth()`/`canvasLogicalHeight()`/`canvasScaling()` from `EditorSettings`, and finally selects the matching preset row.
- `onApply()` — checks Vulkan availability → `canvas_.setSimulatedResolution(w, h)` and `canvas_.setScaling(...)` → writes the logical size, scaling and `canvasResolutionOverride = true` to `EditorSettings` and saves → reports the applied values in the success colour.

**How it works**:

1. `MainWindow::showResolutionTest()` opens the dialog with `dialog.exec()`.
2. The dialog loads the current values from the canvas and settings and selects a preset; when the user picks a preset or edits the custom size, the DPI information refreshes.
3. Apply makes the canvas redraw immediately with the new resolution and scaling and stores the values; Capture Screenshot saves a PNG.
4. After closing, `MainWindow` writes the canvas display settings back once as a defensive sync and stores the scaling enum as a string.

**How it connects**: it depends on `CanvasManager` (applying the simulation, availability, screenshots) and `EditorSettings` (remembering values); it is opened by `MainWindow::showResolutionTest()`; it shares the canvas API with the resolution quick picker in the 6.15 canvas header, only with a fuller preset list.

**Beginner note**: "logical resolution" and "framebuffer resolution" are two different things — the first is the game's design coordinate space, the second is the actual rendered pixels, with the scaling mode and the device pixel ratio in between. This DPI calculation is the smallest useful HiDPI example.

#### `designer/app/dialogs/ShortcutEditorDialog.cpp` — the shortcut editor (553 lines)

**What problem it solves**: the Designer has more than fifty commands, each with a keyboard shortcut, and users often want their own. The dialog lists the `ShortcutManager` command specs in a table, lets you record a new shortcut per command, applies it immediately, refuses collisions with a readable explanation, and supports resetting one action, one category or everything.

**Key pieces**:
- Five columns: **Command** (translated command name), **Category**, **Shortcut** (a `QKeySequenceEdit` recording widget per row), **Default** (native text of the default shortcut) and **Status** (Default / Custom / Unbound / Conflict).
- `reloadTable()` — rebuilds the rows from `shortcuts_.specs()` and keeps a `rowById_` map from command id to row; after rebuilding, the previously selected command is selected again.
- `commitShortcut(id, sequence)` — ignores an unchanged value; clears the binding with `clearShortcuts()` when emptied; otherwise pre-checks duplicates with `specs()` and shows a fully translated message, then calls `shortcuts_.setShortcuts(id, {portable}, &managerError)` for the authoritative check and persistence, and emits `shortcutsEdited()` on success.
- `refreshRows()` — reads `shortcuts_.conflicts()`, paints conflicting rows with a translucent red background and red text, gives the `QKeySequenceEdit` a red border and writes "Conflict" in the status column; it also refreshes Custom/Default/Unbound.

**How it works**:

```cpp
const QString portable = dialogs::portableShortcutText(sequence).trimmed();
if (portable.isEmpty()) { shortcuts_.clearShortcuts(id); /* refresh and notify */ return; }
for (const ShortcutSpec &other: shortcuts_.specs())
{
    if (other.id == id || !other.current.contains(portable)) { continue; }
    showError(translatedText(i18n_, "dialog.shortcuts.conflictWith",
                             "\"%1\" is already assigned to %2.") /* … */);
    return;
}
if (!shortcuts_.setShortcuts(id, QStringList{portable}, &managerError)) { /* show the reason */ }
```

1. The user opens the dialog from the Tools menu; the table is built from `ShortcutManager`.
2. The user presses a key combination in a `QKeySequenceEdit`; finishing editing calls `commitShortcut()`.
3. Pre-check plus manager validation: a success applies and saves immediately, a conflict explains the reason and restores the old value.

**How it connects**: `ShortcutManager` is the only data source (specs, current values, conflicts, persistence); `EditorSettings` stores the geometry; `DialogSupport` provides shortcut text conversion and colours; the "Customize Shortcuts…" button in `SettingsPanel` and the `MainWindow` Tools menu both open it. The neighbouring `ShortcutCheatSheetDialog.cpp` (360 lines) is the read-only version: a two-column `QTreeWidget` lists commands and shortcuts by category, supports search, copying as plain text, and exporting an A4 PDF through `QPdfWriter` + `QTextDocument::print()`; its geometry is stored in the `shortcutCheatSheet` module state.

**Beginner note**: `QTableWidget::setCellWidget()` lets you embed any widget in a cell, which is the standard way to build an editable table; `QKeySequenceEdit` is designed for recording combinations. Keep in mind that the table is only a view of `ShortcutManager` and the logic is simple.

#### `designer/app/dialogs/MarkdownDocument.cpp` — the Markdown rendering engine (180 lines)

**What problem it solves**: the operation manual and the About page are written as Markdown under `docs/*.md`, so they can be edited with a text editor without recompiling. But Qt's built-in Markdown conversion has no stable anchors, so hand-written table-of-contents links such as `[1. Product](#1-product)` do not jump anywhere. This file splits the Markdown into sections, renders each one, and prepends an `<a name="…">` anchor that follows GitHub's slug rules.

**Key pieces**:
- `slugify()` — a GitHub-style slug: lowercase, spaces (including the full-width space) become hyphens, letters and digits (CJK included) are kept, punctuation is dropped and repeated spaces are merged; for example "8.1 Stage Editor" becomes `81-stage-editor`.
- `render(markdown, baseUrl)` — scans line by line and skips "fake headings" inside code fences (three backticks or three tildes); each `#`–`######` opens a new section; each section is rendered with `QTextDocument::setMarkdown(..., MarkdownDialectGitHub)` and its `<body>` content is extracted and concatenated into one HTML document; duplicate slugs get `-1`, `-2` suffixes like GitHub; author link targets whose slug matches a heading are registered as extra anchors; finally a shared CSS block (heading sizes, code font, table borders, image max width, and `palette(text)` so colours follow the light/dark theme) is attached.

**How it works**:

```cpp
QTextDocument document;
document.setMarkdown(text, QTextDocument::MarkdownDialectGitHub);
return htmlBody(document.toHtml());
```

1. The caller (`ManualDialog`, `HelpCenter`, `AboutContent`) passes the Markdown text and a base URL used to resolve relative image paths.
2. `render()` first collects all `](#…)` link targets in the document, then splits by heading, generates anchors and renders section by section.
3. It returns a `RenderedDocument`: `html` goes to `QTextBrowser::setHtml()`, `headings` builds the table-of-contents tree, and `plainTitle` becomes the window title.

**How it connects**: called by `ManualDialog.cpp`, `HelpCenter.cpp` and `AboutContent.cpp`; it depends only on Qt's `QTextDocument` and is a pure functional module. `designer/tests` contains anchor tests for it, and the test target in `designer/CMakeLists.txt` compiles it separately.

**Beginner note**: `QTextDocument::setMarkdown()` turns Markdown into rich text in one line, but anchors must be added by hand. This file shows how to adapt a ready-made tool to a product requirement, and it is good material for reading string-processing and regular-expression code.

#### `designer/app/dialogs/HelpCenter.cpp` — the embedded help centre (422 lines)

**What problem it solves**: the launcher's About page must show the operation manual and the About information together, but it cannot open a second window (the launcher is a fixed-size welcome screen). `HelpCenter` puts both into one `QWidget`: a searchable navigation tree on the left, and a `QStackedWidget` on the right that switches between the manual page and the About page; the manual page also has a Reload button and a path hint underneath.

**Key pieces**:
- Manual tree building `populateManualTree()` — walks `markdown::Heading`, skips level-1 headings (they are represented by the top-level "Operation Manual" entry), and uses a stack to nest level-2 and deeper headings as parent/child items; each item stores its anchor in `Qt::UserRole + 1`.
- `renderManual()` — reads `docs/OPERATION_MANUAL.md` via `DesignerApplication::manualPath()`, renders it into `manualBrowser_`, sets the search paths and base URL so `images/…` resolve, and shows a localized "manual not found" page when the file is missing.
- `retranslate()` — remembers whether the manual or the About page is selected, rebuilds both sides and restores the selection so the user stays in place.
- Link handling — in-page `#fragment` links call `scrollToAnchor()`; `http(s)` links go to the system browser; relative files (for example `../LICENSE`) open in the system viewer when they exist.

**How it works**: open the launcher's About page → `HelpCenter` is created and selects the About entry by default → the user clicks the "Operation Manual" root node and the right side becomes the manual with its footer → the user clicks a level-2 heading and the browser scrolls to the anchor → after editing the document the user clicks Reload, which re-reads the file, rebuilds the tree and tries to stay at the old anchor. The manual is a file on disk, so editing it needs no rebuild.

**How it connects**: embedded by `LauncherWindow::buildAboutPage()`; it shares the rendering and tree-building approach with `ManualDialog` but the layout differs (an embedded page here, a standalone window there); it calls `AboutContent` for the About page.

**Beginner note**: to understand "replay data without rebuilding widgets", compare `retranslate()` with "create a new window instead".

#### `designer/app/dialogs/ManualDialog.cpp` — the standalone manual window (270 lines)

**What problem it solves**: the Help menu needs a manual window that can stay open next to the editor. Compared with `HelpCenter` it adds a `QSplitter` (a draggable divider), a larger default size, and it is **modeless** (`setModal(false)`), so it stays usable while the main window is open.

**Key pieces**:
- `buildUi()` — a title label, a horizontal `QSplitter` (left: search field + table of contents; right: `QTextBrowser`), a status hint, and Reload and Close buttons; automatic link opening is disabled (`setOpenLinks(false)`) and every link is handled by `anchorClicked`.
- `reload()` — re-reads the file, renders it, rebuilds the contents and writes the status hint; it keeps the old anchor and jumps back to it if it still exists, otherwise to the first heading.
- `populateToc()` — the same stack algorithm as `HelpCenter`, but level-1 headings are top-level items here.
- The constructor calls `resize(1180, 820)`; `MainWindow::showManual()` creates the dialog with the `WA_DeleteOnClose` attribute, so closing it frees it.

**How it works**: menu click → a new `ManualDialog` is shown (without blocking the main window) → the left contents and right text come from `docs/OPERATION_MANUAL.md` → the user searches, clicks headings and presses Reload → closing the window destroys it automatically.

**How it connects**: created by `MainWindow::showManual()`; it depends on `LanguageManager`, `MarkdownDocument` and `DesignerApplication::manualPath()`; it shares the rendering and contents approach with `HelpCenter`, but is a standalone modeless window.

**Beginner note**: compare the contents-building functions of `ManualDialog` and `HelpCenter` — almost the same algorithm appears twice. That duplication is reasonable: one is a standalone window and the other an embedded component, with different lifetimes and sizing.

#### `designer/app/dialogs/AboutContent.cpp` / `AboutDialog.cpp` — the About page (182 + 130 lines)

**What problem it solves**: the About page shows the product name, the version of each of the three projects, the Qt version, the platform, whether Vulkan is available, the licence and the credits. Half of that comes from compile-time macros and half from runtime queries, and users may customise it with `docs/ABOUT.md`. `AboutContent` assembles the information into Markdown and renders it; `AboutDialog` is only the shell.

**Key pieces**:
- `aboutDesignerVersion()` / `aboutEngineVersion()` / `aboutToolchainVersion()` — read the `VSTG_DESIGNER_VERSION`, `VSTG_ENGINE_VERSION_STRING` and `VSTG_TOOLCHAIN_VERSION` macros; when blank or undefined they show "development build" or "embedded".
- `aboutQtVersion()` — `qVersion()` plus the compile-time `QT_VERSION_STR`; `aboutPlatform()` — `QSysInfo::prettyProductName()` plus the CPU architecture; `aboutVulkanStatus()` — three cases (no canvas, available, unavailable), with `errorString()` appended when unavailable.
- `buildAboutPage()` — tries `docs/ABOUT.<locale>.md` first, then `docs/ABOUT.md`, reads it, substitutes placeholders and hands it to `markdown::render()`; finally a regular expression adds `width="128"` to images without an explicit width so the 256 px logo does not dominate the dialog.
- `AboutDialog` — title, subtitle (large and bold), `QTextBrowser` and an OK button; `i18n` and `settings` may be null (in that case it builds its own English `LanguageManager` and does not persist geometry); link handling matches `HelpCenter`; `refreshValues()` rebuilds the page on a language change.

**How it connects**: `AboutContent` is shared by `AboutDialog` and `HelpCenter`; it relies on `DesignerApplication::documentationDirectory()` to locate `docs/` and on `CanvasManager` for the Vulkan status.

**Beginner note**: this shows the "editable document first, built-in text as fallback" product idea: a deployment that ships only the executable never shows an empty page. Replacing placeholders with a `QHash<QString, QString>` is the simplest template mechanism.

#### `designer/app/dialogs/I18N_KEYS.md` — the dialog i18n key inventory (225 lines)

**What problem it solves**: the dialog layer looks text up with `translate(key, English fallback)`, and its 170 keys are spread over a dozen source files in `app/dialogs`; remembering them all invites missed translations and typos. This document is generated by a script (see `scripts/extract_i18n.py` in 6.31) and groups every key and its English fallback under seven prefixes: `dialog.common`, `dialog.about`, `dialog.help`, `dialog.newProject`, `dialog.resolution`, `dialog.settings` and `dialog.shortcuts`.

**Key pieces**: the largest group is `dialog.settings` (52 keys), followed by `dialog.shortcuts` (42), `dialog.newProject` (29), `dialog.resolution` (25), `dialog.about` (19), `dialog.help` (2) and `dialog.common` (1). The notes at the end record three maintenance rules: Qt standard buttons are translated by `qtbase_<locale>`, shortcut category keys are generated at runtime from the `ShortcutManager` categories, and CMake preset names such as `Debug`/`Release` are deliberately left untranslated.

**Recap**

- The dialog layer uses `DialogSupport.hpp` to unify three things that would otherwise drift: translation binding (`TranslationBinder`), geometry persistence (`EditorSettings::moduleState`) and readable colours in both themes.
- `NewProjectDialog` is the model of form validation and derived fields, but it only collects parameters; creating the project always belongs to `Project::create()`.
- `SettingsPanel` is the boundary between "live" and "staged until Apply" settings; `SettingsDialog` is only its thin shell, and the launcher and main window reuse the same panel.
- `ResolutionTestDialog` demonstrates the relationship between logical resolution, scaling mode and device pixel ratio; `ShortcutEditorDialog` demonstrates a table view whose only data source is a manager, plus conflict handling.
- The help system is driven by Markdown on disk: `MarkdownDocument` renders sections and GitHub-style anchors, `ManualDialog` and `HelpCenter` provide a standalone window and an embedded page, and `AboutContent` lets the About page be overridden by `docs/ABOUT.md`.
- `I18N_KEYS.md` is the generated inventory of the 170 dialog keys, the checklist for keeping five language catalogs in sync.

### 6.17 The `app/panels` dock panels

In this chapter: the three permanent panels of the main window — the project/asset browser, the build log and the validation report. They are the display layer between the modules (starting at 6.18) and the framework services: panels only draw data, then send user actions to `MainWindow` as signals.

**File map**

| File | Lines | Role |
|---|---|---|
| `designer/app/panels/ProjectPanel.hpp` | 76 | Project panel declaration: refresh, search, selection, seven signals |
| `designer/app/panels/ProjectPanel.cpp` | 341 | Document tree grouped by type, binary asset categories, context menu, rename |
| `designer/app/panels/LogPanel.hpp` | 39 | Log panel declaration: append, clear, read text, `logCleared` signal |
| `designer/app/panels/LogPanel.cpp` | 54 | Read-only `QPlainTextEdit` and a control button |
| `designer/app/panels/ValidationPanel.hpp` | 45 | Validation panel declaration: set project, show result, clear, validate request |
| `designer/app/panels/ValidationPanel.cpp` | 100 | Three-column table of severity/file/message plus a result summary |

All three panels are wrapped in `QDockWidget`s by `MainWindow::createDocks()`: the project panel sits on the left, while the log and validation panels are tabbed with the Timeline at the bottom.

#### `designer/app/panels/ProjectPanel.cpp` — project and asset browser (341 lines)

**What problem it solves**: once a project is open, you need to see what it contains — stages, danmaku patterns, story, characters, backgrounds, audio, fonts, configuration — plus the imported images, sounds and font files. `ProjectPanel` shows `AssetDatabase` entries in a two-column tree (name, ID) grouped by type, and offers search, double-click to open, and a context menu for New/Edit/Rename/Copy ID/Delete/Import. It never changes files directly; it emits signals and lets `MainWindow` decide.

**Key pieces**:
- Constructor and `rebuildTree()` — creates the search field and a `QTreeWidget` (two columns: Name, ID); walks `AssetDatabase::documentTypes()` and adds a category node per type (showing "type name (count)" and the type icon) with one child per `AssetDatabase::entries(type)` document (display name + id); then adds three binary asset categories: Textures, Audio Files, Font Files.
- Tree item data — three custom roles at `Qt::UserRole + 1/2/3` store the node kind, document type and document id; the context menu uses them to tell what was clicked.
- `renameDocument()` — asks for a new id with `QInputDialog` and validates it against `^[a-z0-9][a-z0-9_-]{0,63}$`; when `AssetDatabase::usagesOf()` shows references, it first confirms "rename and update all references", then calls `Project::renameContentDocument()` and emits `documentRenamed` and `documentActivated` on success.
- Signals — `documentActivated`, `createDocumentRequested`, `deleteDocumentRequested`, `duplicateDocumentRequested`, `importRequested(kind)`, `copyIdRequested` and `documentRenamed`; `MainWindow::createDocks()` connects these to document routing and import slots.

**How it works**:

1. When a project opens, `MainWindow::onProjectOpened()` calls `app_.assets().setProject(&project)` and then `projectPanel_->refresh()`.
2. `rebuildTree()` rebuilds the whole tree from the asset database and restores the selection.
3. Double-clicking a stage → `documentActivated` → `MainWindow::openDocument(Stage, id)` → the matching module takes over editing.

**How it connects**: the data comes from `AssetDatabase` (entries, display names, type titles, asset lists, usage queries); write operations are delegated to `Project`; the final routing lives in `MainWindow`. It is the only one of the three panels that is "two-way": it displays data and issues commands.

**Beginner note**: a simple model/view example: the tree only displays data and collects user intent; the real data changes happen in `Project`, and routing happens in `MainWindow`. Storing metadata in a custom `Qt::UserRole` is a common Qt technique.

#### `designer/app/panels/LogPanel.cpp` — the build log (54 lines)

**What problem it solves**: building a project prints a lot of text (CMake configure, compile, link, errors), and the user must be able to follow the whole process and copy an error when it fails. `LogPanel` is a read-only plain-text area plus a Clear button.

**Key pieces**:
- `QPlainTextEdit` — read-only, no automatic wrapping (`NoWrap`, so long command lines are not folded) and `setMaximumBlockCount(20000)` caps the log at twenty thousand lines so one build cannot exhaust memory.
- `append(text)` — moves the cursor to the end, inserts plain text and moves it back to the end; the `BuildRunner::logAppended` signal is connected to `MainWindow::appendLog()`, which calls this.

**How it works**: Project → Build → `MainWindow` raises the log tab → `BuildRunner` emits `logAppended` while it runs → `MainWindow::appendLog()` → `LogPanel::append()` appends to the end; when the build finishes, the `buildFinished` signal summarises the result.

**How it connects**: created by `MainWindow::createDocks()` and wrapped in a `QDockWidget("Build Log")`; `appendLog()` is the main window's public entry point, used by both modules and the build runner.

**Beginner note**: 54 lines show the minimum responsibility of a panel. A setting like `maximumBlockCount` — an explicit upper bound — is the usual way to handle text that can grow without limit.

#### `designer/app/panels/ValidationPanel.cpp` — the validation report (100 lines)

**What problem it solves**: project content can reference missing files, omit required fields or be malformed. The validation service (`ValidationService` in 6.12) returns a list of diagnostics, and the user needs to see, by severity, which problem, in which file, and what it says. This panel turns a `ValidationResult` into a three-column table and adds an overview line.

**Key pieces**:
- `validateRequested` signal — emitted when the button is clicked; `MainWindow::onValidateRequested()` takes over: it calls the `ValidationService`, feeds the result back into the panel, raises the validation tab and summarises the result in the status bar.
- `showResult(result)` — clears the old rows, walks `result.issues` and writes one row each; `severity` is 0=info, 1=warning, 2=error, with error text in red and warnings in yellow; finally it writes the summary from `result.valid`: "Valid · N files · M warnings" in green or "Invalid · N errors · M warnings" in red.

**How it works**: the user clicks Project → Validate or the panel button → `MainWindow` runs validation → `showResult()` fills the table. Validation only reads the project; it never modifies a file.

**How it connects**: the data comes from the `ValidationResult` returned by `ValidationService::validateProject()` (fields `valid`, `filesChecked`, `errorCount`, `warningCount`, `issues`, where each `ValidationIssue` has `severity`, `file` and `message`); the panel is created and driven by `MainWindow` and associated with a project through `setProject()` when the project opens.

**Beginner note**: filling a table is usually "`setRowCount(0)` first, then `insertRow()` per row". Notice that severity is passed as an integer rather than a string and the UI decides which colour to show — separating data from presentation means later i18n or icons never affect the validation service.

**Recap**

- The three panels map to three kinds of read-only data: project content (tree), build output (text) and validation diagnostics (table); all of them only display, and hand modifying actions back to `MainWindow` and the framework services.
- `ProjectPanel` is the only panel with write entry points: New, Rename, Delete and Import all emit signals, the real file work is done by `Project`, and the main window refreshes the asset database and the canvas in one place.
- `LogPanel` caps its `QPlainTextEdit` line count to stop the log growing without limit, and its `retranslate()` is deliberately empty because the log content is data.
- `ValidationPanel` maps a `ValidationResult` into a severity-coloured three-column table, and the summary line makes "can this ship?" visible at a glance.
- All three panels are docked as `QDockWidget`s, so the user can drag, float or tab them; `MainWindow` remembers that layout in `QSettings` and restores it on the next launch.


### 6.18 Functional module overview: how ten editors plug into one shell

In this chapter: this is where the part of the Designer that actually makes a game begins—the feature modules. First learn the module contract, registration and shared services; the next four sections open up `stage`, `danmaku`, `bullet` and `screens`.

#### What a feature module is

Every editor in the Designer (stage, danmaku, bullet designer, screens, …) is a subclass of `EditorModule` stored under `designer/modules/<name>/`. The shell (`designer/app/`) owns the window, menus, dock containers and the single Vulkan canvas; a module owns how one kind of content is shown, edited and previewed. The framework boundary is exactly the `EditorModule` base class, so adding an editor does not require touching shell code.

The architecture files this section refers to:

| File | Lines | Purpose |
|---|---|---|
| `designer/framework/module/EditorModule.hpp` | 141 | module base class and `EditorContext` |
| `designer/framework/module/ModuleRegistry.cpp` / `.hpp` | 118 / 73 | module registration, ordering, initialisation and routing |
| `designer/framework/module/BuiltinModules.hpp` + `designer/modules/BuiltinModules.cpp` | 11 / 35 | registration entry point for the built-in module factories |
| `designer/framework/canvas/PreviewScene.hpp` | 102 | preview-scene contract |
| `designer/MODULE_GUIDE.md` | 240 | module authoring guide |

| Module | `id` / `order` | Documents | Canvas preview |
|---|---|---|---|
| Stage | `stage` / 10 | `Stage` | `StagePreview` (full simulation) |
| Danmaku | `danmaku` / 20 | `DanmakuPattern` | `BulletPreview` (single pattern) |
| Bullet | `bullet` / 20 | `BulletShape`, `BulletMotion`, `LaserSpec`, `AdvancedBulletSpec`, `SpellCard` | engine `BulletPreview` + advanced simulation |
| Screens | `screens` / 30 | `ScreenSpec` | `ScreenPreview` |
| Story | `story` / 40 | `Story` | `StoryPreview` |
| Character | `character` / 50 | `Character` | portrait preview |
| Background | `background` / 55 | `Background` | scrolling-background preview |
| Audio | `audio` / 60 | `AudioAsset` | audio audition |
| Fonts | `fonts` / 70 | `Font` | glyph preview |
| Config | `config` / 80 | `GameConfig` | layout preview |

`order` decides the position on the left switcher rail. `bullet` and `danmaku` both use 20, so `ModuleRegistry::initializeAll()` breaks the tie by `id`; the visual order never depends on the order of factory calls.

#### The `EditorModule` contract

`designer/framework/module/EditorModule.hpp` is the only contract between modules and the shell. It has six groups:

| Group | Functions | Responsibility |
|---|---|---|
| Identity | `id()`, `titleKey()`, `iconText()`, `order()` | unique id, title key, short glyph, sort number |
| Lifecycle | `initialize(EditorContext&)`, `shutdown()`, `onActivated()`, `onDeactivated()` | initialise once; attach/detach undo stack and actions |
| Project events | `onProjectOpened()`, `onProjectClosed()`, `onProjectSaved()` | reset or reload on project changes |
| Dock panels | `inspectorWidget()`, `timelineWidget()`, `extraPanelWidget()` + title keys | panels the module owns; `nullptr` = not needed |
| Documents | `documentTypes()`, `openDocument()`, `hasUnsavedChanges()`, `saveCurrentDocument()`, `currentDocumentName()` | which documents, how to open/check/save |
| Other | `moduleActions()`, `previewScene()`, `retranslate()` | tools actions, canvas scene, text rebuild |

Shared services arrive as a struct owned by `DesignerApplication`, which outlives every module:

```cpp
struct EditorContext
{
    QMainWindow *window{nullptr};
    Project *project{nullptr};          // content database, saving
    AssetDatabase *assets{nullptr};     // texture / asset index
    CanvasManager *canvas{nullptr};     // the single Vulkan canvas
    DocumentManager *documents{nullptr};
    ShortcutManager *shortcuts{nullptr};
    LanguageManager *i18n{nullptr};
    EditorSettings *settings{nullptr};  // module preferences, not game content
    ThemeManager *theme{nullptr};
    std::function<void(const QString &)> status;                 // status bar
    std::function<void(const QString &, const QString &)> error; // error dialog
    std::function<void(const QString &)> executeAction;          // run a shell action
};
```

A module keeps this reference in `initialize()` and then always reaches services through `context()`. It never creates a window and never reads global state.

#### Registration, ordering and switching

Modules are registered statically in `designer/modules/BuiltinModules.cpp`:

```cpp
void registerBuiltinModulesImpl(ModuleRegistry &registry)
{
    if (auto module = createStageModule()) registry.addModule(std::move(module));
    if (auto module = createDanmakuModule()) registry.addModule(std::move(module));
    // …the remaining modules follow the same pattern with their own factories
}
```

`ModuleRegistry` (`framework/module/ModuleRegistry.cpp`) collects the modules, sorts them by `order` then `id` and calls `initialize()`; it maps a `DocumentType` to its owning module (`moduleForDocument()` / `openDocument()`), so project-tree clicks are routed correctly; and it aggregates `hasUnsavedChanges()`, `saveAll()` and `retranslateAll()`, so the shell never needs a list of editors.

On a switch, `MainWindow::activateModule()` calls `onDeactivated()` on the old module, puts the new module's three panels into the matching `QStackedWidget` (only **reparenting, never deleting**, so state survives), calls `app_.canvas().setPreviewScene(next->previewScene())` and finally `onActivated()`.

#### Preview scenes and the single Canvas

The Designer has one Vulkan surface. Modules do not create windows or renderers; they implement `PreviewScene` from `framework/canvas/PreviewScene.hpp`, which the canvas drives every frame:

| Method | Purpose |
|---|---|
| `previewName()`, `logicalSize()` | canvas title and logical resolution |
| `onAttached(PreviewServices&)`, `onDetached()`, `onProjectReloaded()` | load content once the renderer is alive; refresh on reload |
| `usesTimeline()`, `timelineLength()` | whether the canvas shows a ruler and its tick length |
| `seek(tick)`, `advance(tick)` | fixed 60 Hz preview clock; scrubbing must be deterministic |
| `draw(renderer, services, interpolation)` | draw one frame; game rendering is delegated to engine previews |
| `statusLine()`, `pointerHint()`, `onPointer*()`, `wantsPointerInput()` | status text, hints and direct canvas manipulation |

`PreviewServices` supplies the `Renderer2D`, `AssetManager`, `FontLibrary`, `ContentDatabase`, content root and content locale. Scenes never cache GPU objects; textures are cached by the engine. The module's link to the canvas is `CanvasManager`: `refreshProject()` rebuilds the preview and assets, `seekToTick()` moves the playhead, and the `playbackTick(tick, fraction)` signal keeps the module's timeline in sync.

#### Panels, documents and routing

The **inspector** usually sits on the right and derives from `framework/widgets/PropertyGrid.hpp`; `clear()` uses `deleteLater`, so rebuilding the grid from one of its own callbacks is safe. The **timeline** at the bottom uses `TimelineWidget` + `TimelineModel`: the model is plain data and the view only paints and emits signals—it **never edits the document directly**. The **extra panel** is a second right-hand dock (Screens puts its UI-element editor there).

Content documents are owned by the engine's `vstg::data::ContentDatabase`, loaded from JSON under `Content/**` (schema v2). There are 17 `DocumentType` values: `Manifest`, `Project`, `Character`, `Pattern`, `Stage`, `Dialogue`, `Background`, `Audio`, `Screen`, `Story`, `Font`, `BulletShape`, `BulletMotion`, `Laser`, `AdvancedBullet`, `SpellCard`, `GameConfig`. Each type has exactly one owning module, so opening a document from the project tree or from an in-module "open the reference" command both land in the same editor.

The editing pattern is the same everywhere: re-fetch the document by id (never cache raw pointers across edits), save through `Project::saveContentDocument()`, and call `DocumentManager::markDirty(type, id, true)` so the shell shows `*`.

#### Actions and localisation

Commands are registered with `ShortcutManager`: `defineAction(id, "tools", titleKey, defaultKeys, descriptionKey)` declares them, `ensureAction(id, this)` returns the `QAction`, and returning actions from `moduleActions()` puts them under Tools > Editor Tools > <module>. Widgets never hard-code shortcuts; rebinding and conflict handling belong to the manager.

All visible text goes through `context.i18n->translate(key, fallback)` with keys such as `stage.inspector.background`; `retranslate()` rebuilds every string on a language switch. Keep the interface language (`LanguageManager`, five UI catalogs) apart from the content language (`LocalizedText`, per-field text in five languages).

#### How to add a new module

`designer/MODULE_GUIDE.md` is the official guide. About seven steps: create the directory and `XxxModule.hpp/.cpp` deriving from `EditorModule`; declare the factory `createXxxModule()`; write a `PreviewScene` subclass that delegates rendering to an engine preview; write the inspector/timeline widgets (reuse `PropertyGrid`, `TimelineWidget`, `Vector2Edit`); have the framework maintainer add the factory to `BuiltinModules.cpp`; add i18n fallbacks, shortcut actions and save/dirty handling; the CMake glob build picks up new `.cpp` files automatically.

**Recap**

- Each editor is one `EditorModule` subclass; the shell only knows the base class, and `EditorContext` supplies project, canvas, documents, shortcuts, i18n and settings.
- Modules are registered statically in `modules/BuiltinModules.cpp`; `ModuleRegistry` handles ordering, initialisation, routing and batch saving.
- Every game pixel is drawn on one Vulkan canvas; modules implement `PreviewScene` and `seek()` must be deterministic.

### 6.19 `modules/stage`: the stage editor

In this chapter: `stage` edits a whole level from start to finish. We first explain "stage, event, tick", then open every file—it is the most typical of the four modules, and the later modules reuse the same skeleton.

#### Domain concepts: stages, ticks and stage events

A run of a shooting game (STG) is split into **stages**: a scrolling background, music, waves of minor enemies, a multi-phase boss, dialogue before the boss, the boss's "spell cards" (named, time-limited attacks with fixed bullet patterns) and the clear sequence.

The engine counts time in **logic ticks**: by default 60 per second (the manifest's `tickRate`). `length: 5400` means a 90-second stage and `spawnInterval: 24` means one enemy every 24 ticks. Ticks instead of seconds make game logic independent of the display refresh rate, so replays are deterministic across machines.

A stage document (`vstg::data::Stage`) has a **header**—`name` (five locales), `id`, `background`, `music`, `bossMusic`, `bgmStyle`, `length`, `playerSpawn`, `storyScene`, `endingId`—and an **event list**. Each `StageEvent` has only `tick` (absolute time) and `type`; the rest of the payload depends on the type. The list **must be sorted by ascending tick**, because the runtime scans it in order to find the next event to trigger.

| Type | Meaning | Main payload |
|---|---|---|
| `Wave` | a wave of minor enemies | sprite, pattern, count, interval, HP, path, start/end, speed, drop, music/SFX |
| `Boss` | boss arrives | character, name, HP, entry, dialogue, music, phases |
| `Dialogue` | play a dialogue | dialogue document id |
| `SpellCard` | play a spell card | spell-card id |
| `Music` | switch music | audio asset id |
| `Effect` | trigger an effect | effect id |
| `Wait` | do nothing | `duration` |
| `Clear` | stage ends | none |

The 13 files:

| File | Lines | Purpose |
|---|---|---|
| `StageModule.hpp` / `.cpp` | 321 / 676 | main class: document access, editing funnel, commands, canvas drag |
| `StageInspector.hpp` / `.cpp` | 87 / 392 | inspector: stage properties, event section, phase index, warnings |
| `StageEventEditor.cpp` | 590 | inspector rows for the eight event types |
| `StageTimeline.hpp` / `.cpp` | 62 / 319 | eight type tracks, command bar, playhead, context menu |
| `StageSupport.hpp` | 374 | five-locale rows, commit-on-finish widgets, id combos, snapshot undo, enum names |
| `StageValidation.cpp` | 210 | reference-integrity checks |
| `StageContentQuery.cpp` | 133 | content-id lists and localised names |
| `StageCommands.cpp` | 357 | insert/delete/duplicate/move commands + canvas drag transaction |
| `StagePreviewScene.hpp` / `.cpp` | 118 / 316 | engine `StagePreview` adapter, deterministic seek, pointer gestures |

#### `StageModule.cpp` — the stage-editor main class (676 lines)

**What problem it solves**: this file is the module's brain. It holds the current stage id, the selected event, the undo stack and three UI parts, and routes every document change through one flow: push a snapshot → update dirty state → recompute reference issues → refresh panels → throttled preview refresh. Every panel, action and canvas drag edits the document only through it.

**Key pieces**:

- `initialize()`—40 ms single-shot preview timer, the `StagePreviewScene`, undo-stack signal connections, preview preferences, actions, and signal connections for language changes, project content changes and the per-frame canvas playback tick.
- `openDocument()`—validates the type, fetches by id, resets the selection, clears the undo stack and refreshes the UI.
- `editStage(mutator, structural)`—the **only write entry point** (code below): copy `before`, run `mutator`, re-fetch `after` by id, push a snapshot, `afterEdit()`.
- `afterEdit()` / `updateDirty()`—`structural=true` rebuilds the inspector and calls `canvas->refreshProject()`; dirty state is derived from `undo_->isClean()` and forwarded to `DocumentManager`.
- `schedulePreviewRefresh()` / `refreshPreviewNow()`—coalesces edits for 40 ms; re-attaches the whole scene only when the canvas content size differs from the scene's logical size, otherwise seeks the playhead back.
- `layoutCanvasSize()` / `currentLayout()`—the "playfield + sidebar" bounding box from `GameConfig::layout`, used as the canvas logical resolution so preview and generated game match.
- `eventLabel()`, `loadPreviewPrefs()` / `savePreviewPrefs()`—timeline labels; difficulty and random seed are editor preferences stored in `EditorSettings`, not stage content.

```cpp
void StageModule::editStage(const std::function<void(Stage &)> &mutator, bool structural)
{
    Stage *doc = mutableStage();
    if (doc == nullptr || !mutator) { return; }
    Stage before = *doc;
    mutator(*doc);
    const Stage *after = stage();   // re-fetch by id: no cached pointers across edits
    if (after == nullptr) { return; }
    pushSnapshot(before, *after);
    afterEdit(structural);
}
```

**How it works**: `initialize()` → `openDocument()` → panels call `editStage()` (snapshot + dirty flag) → panels and preview refresh with throttling.

**How it connects**: called by `MainWindow`/`ModuleRegistry` through the base-class interface; creates and drives `StageInspector`, `StageTimelinePanel` and `StagePreviewScene`; uses the services in `EditorContext`.

**Beginner note**: this is the best sample for learning modules. Read `initialize()` → `openDocument()` → `editStage()` → `afterEdit()` → `refreshPreviewNow()` in that order.

#### `StageTimeline.cpp` — the event timeline (319 lines)

**What problem it solves**: a stage is an art form in time, so it needs a panel showing all events at once and letting you retime them by dragging. The panel projects `events` into eight `TimelineModel` tracks (one per `StageEventType`), connects the view's signals and turns them into module commands.

**Key pieces**:

- `blockLength(event)`—display length per event type, since `StageEvent` has no generic duration: `max(30, count × spawnInterval)` for waves, summed phase durations (at least 600) for bosses, 180/240/60/300/60 for dialogue/music/effect/spell card/clear, `duration` for waits. Display values only.
- `createUi()`—command bar (type combo + Add/Duplicate/Delete/Jump to/Play from) and the `TimelineWidget`; playhead → `seekCanvas()`, selection → `selectEvent(id - 1)`, drag → `moveEventToTick()`, delete → select and delete, context menu → right-click handler.
- `rebuild()`—rebuilds eight tracks and one block per event (`id = index + 1`, start tick, estimated length, label, selected state; broken references get the warning colour), then restores selection and playhead.
- `showContextMenu()`—insert wave/boss at the playhead on empty space; duplicate/delete/jump/play on an event.

```cpp
[[nodiscard]] int blockLength(const StageEvent &event)
{
    switch (event.type)
    {
        case StageEventType::Wave:
        {
            const int count = std::max(1, event.wave.count);
            return std::max(30, count * std::max(1, event.wave.spawnInterval));
        }
        case StageEventType::Boss:
        {
            int total = 0;
            for (const vstg::data::BossPhaseSpec &phase: event.boss.phases)
            { total += std::max(60, phase.duration); }
            return total > 0 ? total : 600;
        }
        // …other types
    }
}
```

**How it works**: `rebuild()` projects the document into the model → user gestures emit signals → module commands edit the document → the panel rebuilds.

**How it connects**: it talks only to `StageModule` and the framework timeline—never to the `ContentDatabase` or the undo stack, a clean example of "panels only emit signals".

**Beginner note**: `event.id = index + 1` because the model uses 0 for "no event"; real events are numbered from 1 and the panel subtracts one. `createUi()`'s signal connections are the complete interface.

#### `StagePreviewScene.cpp` — the stage preview on the canvas (316 lines)

**What problem it solves**: it runs the stage "like the game" on the single canvas and lets you click events on the picture and drag them to retime them. It barely draws: background, enemies, bullets, boss and HUD come from the engine's `vstg::preview::StagePreview` via `GameSession`; this file is the adapter plus interaction layer.

**Key pieces**:

- `logicalSize()`—the `GameScreenLayout` bounding box from the module, so the preview aspect ratio matches the generated game.
- `rebuild()`—rebuilds the engine simulation from the current (possibly unsaved) document with `preview_.setLayout(layout)` and `preview_.setStage(content, id, playerCharacterId, difficulty)`; failures are stored in `lastError_`.
- `seek()` / `advance()`—forward to the engine, whose `seek()` replays from tick 0, making scrubbing reproducible.
- `draw()`—delegates to the engine preview when valid; otherwise a gradient background and an error message instead of a black frame.
- `onPointerPress()`—hit-test with `pickEventAt(logical)`; select the event and `beginCanvasEventDrag(index)`, or clear the selection on empty space. `onPointerMove()` converts the mouse delta into ticks and calls `updateCanvasEventDrag()` (no undo). `onPointerRelease()` calls `endCanvasEventDrag(dragMoved_)`: one snapshot if moved, nothing for a click. `onPointerDoubleClick()` moves focus to the inspector.
- `pointerHint()` / `statusLine()`—hint and status text at the bottom of the canvas.

```cpp
void StagePreviewScene::onPointerMove(const PreviewPointerEvent &event)
{
    if (!dragging_ || module_ == nullptr || !valid_) { return; }
    const int deltaTicks = tickDeltaForPixels(event.logical.x - static_cast<float>(dragStartX_));
    const int newIndex = module_->updateCanvasEventDrag(dragStartTick_ + deltaTicks);
    if (newIndex < 0) { return; }
    dragMoved_ = true;
    dragEventIndex_ = newIndex;
    const int tick = module_->canvasDragTick();
    if (tick >= 0) { dragCurrentTick_ = tick; }
    preview_.setSelectedEvent(newIndex);
}
```

**How it works**: the module refreshes → `rebuild()` feeds the engine preview → each frame seeks/advances/draws → pointer gestures become module commands.

**How it connects**: created and refreshed by `StageModule`; calls the module's selection/drag API and the engine preview; never reads or writes document content directly.

**Beginner note**: this shows the value of the adapter pattern—editor gestures and engine simulation stay separate. Read `rebuild()`/`draw()` first, then the three `onPointer*` functions.

#### `StageCommands.cpp` — event commands and the canvas drag transaction (357 lines)

**What problem it solves**: insert, delete, duplicate and move are called from three places (Tools menu, timeline bar, canvas gesture). One implementation keeps behaviour consistent: selection follows, the list stays sorted, undo is uniform.

**Key pieces**:

- `makeEvent(type, tick)`—defaults: waves use five `enemy_fairy`, the first pattern and a left-to-right path; bosses use 3000 HP plus a 1000 HP / 1200 tick phase; other types take the first candidate id. A new event that already looks like something is friendlier than an empty one.
- `insertEvent()`—inserts at the first position with a greater tick to keep ascending order; `deleteSelectedEvent()` / `duplicateSelectedEvent()` clamp the selection and move duplicates half a second later; `moveEventToTick()` removes and re-inserts at the new tick.
- `beginCanvasEventDrag()` / `updateCanvasEventDrag()` / `endCanvasEventDrag(commit)`—the drag transaction: begin stores a full `canvasDragBefore_`; updates retime in place and re-sort for live feedback but push no undo; release pushes exactly one snapshot for a real gesture, treats a click as a no-op, and restores everything when `commit=false`.
- `jumpToSelectedEvent()` / `playFromSelectedEvent()` / `validateReferences()` / `notifyIssues()`—jump, play from selection, manual validation, status reporting.

```cpp
void StageModule::endCanvasEventDrag(bool commit)
{
    if (!canvasDragActive_) { return; }
    const bool moved = canvasDragMoved_;
    const int index = canvasDragIndex_;
    canvasDragActive_ = false;
    canvasDragMoved_ = false;
    canvasDragIndex_ = -1;
    Stage *doc = mutableStage();
    if (doc == nullptr) { return; }
    if (!moved) { return; }              // a click: no change, no history
    if (!commit) { *doc = canvasDragBefore_; /* restore and refresh */ return; }
    pushSnapshot(canvasDragBefore_, *doc); // the whole gesture = one undo step
    selectedEvent_ = index;
    afterEdit(true);
}
```

**How it works**: menu/command bar insert, delete, duplicate and move; the canvas uses begin/update/end; both paths end in a snapshot plus `afterEdit()`.

**How it connects**: same `StageModule` class (declared in `StageModule.hpp`); called by the timeline and the canvas scene; uses `SnapshotCommand` from `StageSupport.hpp`.

**Beginner note**: UI feedback and undo granularity are deliberately separate—the document changes live while dragging, but history is written only on release.

#### `StageValidation.cpp` — reference validation (210 lines)

**What problem it solves**: many stage fields are ids of other documents (background, music, pattern, dialogue, spell card, story scene, ending, character), and those documents can disappear. This file finds the broken references so the timeline, inspector and status bar can report them.

**Key pieces**:

- `computeIssues()`—checks the header's `background`, `music` and `bossMusic`; scans every `Story` document for `storyScene` and `endingId`; then checks each event by type (wave pattern/music/SFX, boss character/dialogue/music/phase patterns and spell cards, dialogue, spell card, music).
- `StageReferenceIssue`—`{eventIndex, message}`; `eventIndex < 0` means the problem belongs to the stage header.
- `eventHasIssue()` / `eventIssueMessages()`—feed the timeline colouring and the inspector/status text.

```cpp
if (!doc->background.empty() && db->findBackground(doc->background) == nullptr)
{
    add(-1, tr("stage.warning.missingBackground", "Missing background: %1")
        .arg(stageditor::qs(doc->background)));
}
```

**How it works**: after an edit, `computeIssues()` recomputes everything → a problem list → timeline colouring, inspector text and status reporting.

**How it connects**: reads only the `ContentDatabase` and the current `Stage`; called by the module from `afterEdit()`/`refreshDocumentUi()`.

**Beginner note**: validation never fixes data and never touches the dirty flag; it only produces a problem list. `findXxx()` returning `nullptr` for "not found" is the project convention.

#### `StageSupport.hpp` — the stage module's small toolkit (374 lines)

**What problem it solves**: the inspector and event editor repeat the same small widgets—five-locale text rows, inputs that commit only on Enter/focus loss, content-id combos, the snapshot undo command—so they live in a header-only file.

**Key pieces**: `qs()`/`toStd()`/`toQColor()`/`toColor()`/`vgstgClamp()`/`tr()` conversions; `LocaleFields` (five locale rows, fires on `editingFinished`); `makeSpin()`/`makeLineEdit()`/`makeEditableCombo()`/`makeTextureCombo()` factories (`makeSpin`'s `live` flag controls per-keystroke firing); `ComboEntry`/`fillIdCombo()`/`makeIdCombo()` (unknown ids are preserved as "(missing)" instead of being silently rewritten); `SnapshotCommand<T>` (below); and `eventTypeName()`/`enemyPathName()`/`difficultyName()`.

```cpp
template<typename T>
class SnapshotCommand final : public QUndoCommand
{
public:
    SnapshotCommand(T before, T after, std::function<void(const T &)> apply, bool *suppress)
        : before_(std::move(before)), after_(std::move(after)),
          apply_(std::move(apply)), suppress_(suppress) {}
    void undo() override { if (apply_) { apply_(before_); } }
    void redo() override
    {
        // QUndoStack calls redo() on push, but the change is already in the
        // document, so skip the redundant application.
        if (suppress_ != nullptr && *suppress_) { return; }
        if (apply_) { apply_(after_); }
    }
};
```

**How it connects**: included by the inspector, event editor, timeline, module and canvas scene.

**Beginner note**: `suppress` solves a real Qt detail—`push()` immediately calls `redo()`. That is why a snapshot command must know "am I being pushed right now".

#### `StageInspector.cpp` and `StageEventEditor.cpp` — inspector and event rows

The **inspector** (`StageInspector.cpp`, 392 lines) shows whatever is selected. `rebuild()` clears the grid; with no document it shows a hint, otherwise it builds the stage-properties section (five-locale name, read-only id, background, music/boss music, BGM style, length + seconds, player spawn, story scene, ending, preview difficulty/seed, validate button), the header warnings, and the event section (`buildEventSection()` or a hint). `buildEventSection()` shows type and tick and dispatches by type to the other file's builders, then adds duplicate/delete/jump/play buttons. `mutatePhase()`/`clampPhaseIndex()` keep the boss-phase index safe. The inspector depends only on the module's accessors and `editStage()`, and its full rebuild is fast enough and free of sync bugs.

The **event rows** (`StageEventEditor.cpp`, 590 lines) only implement `buildXxxEditor()`. Helper lists (`patternEntries()`, `audioEntries()`, `dialogueEntries()`, `spellCardEntries()`, `characterEntries()`) turn ids and localised names into combo entries. `buildWaveEditor()` edits sprite, pattern, count, interval, HP, path, start/end, speed, drop, music and SFX; `buildBossEditor()` edits character, name, sprite, HP, entry, dialogue, music and BGM style and calls `buildBossPhaseList()` (add/remove is structural, moving only swaps order); the dialogue/spell card/music/effect/wait editors are thin. Every `mutate` closure re-checks `eventIndex` because Qt callbacks run later.

#### `StageContentQuery.cpp` — content queries (133 lines)

`patternIds()`, `dialogueIds()`, `spellCardIds()`, `audioIds(bool musicOnly)`, `characterIds()` and `textureIds()` provide the inspector lists; `localizedPatternName()`, `localizedDialogueName()`, `localizedSpellCardName()`, `localizedAudioName()`, `localizedCharacterName()` and `localizedBackgroundName()` all go through `localizedOrId()`, using the localised text when it resolves and the id otherwise, so labels are never empty.

**Recap**

- A stage = header + tick-sorted event list; 60 ticks per second by default.
- `StageModule` is the main class; `editStage()` is the only write entry point and owns undo, dirty state, validation and throttled refresh.
- The timeline paints eight type tracks; event ids are `index + 1`.

### 6.20 `modules/danmaku`: the danmaku editor

In this chapter: the stage module decides *when* things happen; the danmaku module decides *what kind of bullets* enemies and bosses fire. This section explains the "emitter" concept and shows how the module ties parameter editing, a timeline and a live preview together.

#### Domain concepts: danmaku, emitters and waves

"Danmaku" means the sheets of bullets in a shooting game. Placing every bullet by hand is impossible, so the data model uses **emitters**: one rule describes "from where, starting at which tick, for how long, every how many ticks, how many bullets per wave, at what angle and speed", and the runtime spawns bullets in batches from it.

A `DanmakuPattern` document has a five-locale `name`, a `loop` flag and a list of `EmitterSpec`. The emitter fields fall into five groups:

| Group | Fields | Meaning |
|---|---|---|
| Timing | `startTick`, `duration`, `interval`, `count` | start time, duration, wave interval, bullets per wave |
| Motion | `angle`, `spread`, `speed`, `speedJitter`, `angleJitter`, `accel`, `maxSpeed`, `angularVelocity`, `spinPerWave` | base angle, fan angle, speed, jitter, acceleration, speed cap, spin, rotation per wave |
| Aiming | `aim`, `aimSpread`, `aimLeadTicks` | aim mode, random spread, lead prediction |
| Position | `origin` | spawn offset |
| Look | `bullet` (inline `BulletSpec`) + `shapeId`/`motionId`/`laserId`/`advancedId` | appearance and motion; empty references mean inline/default behaviour |

There are seven `EmitterType` values (`Ring`, `Fan`, `Aimed`, `Random`, `Spiral`, `Burst`, `Laser`) and five `AimMode` values: `None`, `Player` (aim at the player's position), `PlayerLead` (predict the player's movement), `Fixed`, `Random`. There is no player object in the data—the runtime supplies the position, and in the editor a sandbox target point (a red cross on the canvas) stands in for the player. The pattern length is not a field: it is the latest emitter end time rounded up to whole seconds.

The 12 files:

| File | Lines | Purpose |
|---|---|---|
| `DanmakuModule.hpp` / `.cpp` | 254 / 696 | main class: document access, editing funnel, emitter commands, queries |
| `DanmakuInspector.hpp` / `.cpp` | 71 / 220 | inspector: pattern header, emitter list, emitter header |
| `DanmakuEmitterEditor.cpp` | 337 | emitter timing/motion/aim/origin/bullet/references/warnings |
| `DanmakuSupport.hpp` | 286 | five-locale rows, commit-on-finish widgets, id combos, snapshot undo |
| `DanmakuQuery.cpp` | 98 | shape/motion/laser/advanced/texture ids and localised names |
| `DanmakuValidation.cpp` | 84 | broken v2 reference check + preview error query |
| `EmitterTimeline.hpp` / `.cpp` | 59 / 220 | one track per emitter, drag to retime, command bar |
| `DanmakuPreviewScene.hpp` / `.cpp` | 99 / 251 | engine `BulletPreview` adapter, sandbox target, pointer interaction |

#### `DanmakuModule.cpp` — the danmaku-editor main class (696 lines)

**What problem it solves**: its responsibilities mirror `StageModule`—current pattern, undo stack, three UI parts, one editing funnel. The differences: the commands become emitter add/delete/clone/move, the preview length is computed, and the canvas size comes from the `GameConfig` logical resolution.

**Key pieces**:

- `initialize()`—timer, scene, undo signals, actions and language/project/playback connections, matching the Stage version item by item.
- `editPattern(mutator, structural)`—the only write entry point: copy before → mutate → re-fetch after by id → push `SnapshotCommand<DanmakuPattern>` → `afterEdit()`.
- `patternLengthTicks()`—the maximum `startTick + duration`, at least 300, rounded up to whole seconds (below).
- `previewLogicalSize()`—the `GameConfig` referenced by `manifest.gameConfig`, then the manifest size, then 960×720.
- `makeDefaultEmitter()` / `uniqueEmitterId()`—new emitters default to Ring, 12 bullets, 360°, 8-tick interval; id clashes get `_2`, `_3`.
- `insertEmitter()`/`addEmitter()`/`cloneSelectedEmitter()`/`deleteSelectedEmitter()`/`moveSelectedEmitterUp()`/`moveSelectedEmitterDown()`—emitter commands; cloning gets a new id and starts 30 ticks later; moving refreshes the inspector list.
- `setEmitterStartTick()` / `togglePatternLoop()`—write entry points for timeline dragging and the loop switch.

```cpp
int DanmakuModule::patternLengthTicks() const
{
    const DanmakuPattern *doc = pattern();
    if (doc == nullptr) { return 3600; }
    int longest = 0;
    for (const EmitterSpec &emitter: doc->emitters)
    {
        longest = std::max(longest, std::max(0, emitter.startTick) + std::max(1, emitter.duration));
    }
    if (longest <= 0) { longest = 300; }
    const int rate = std::max(1, tickRate());
    return ((longest + rate - 1) / rate) * rate;  // round up to whole seconds
}
```

**How it works**: `openDocument()` loads → `editPattern()` writes → structural changes rebuild the panels, value changes refresh the preview with throttling.

**How it connects**: called by `MainWindow`/`ModuleRegistry`; creates `DanmakuInspector`, `EmitterTimelinePanel` and `DanmakuPreviewScene`; uses the same framework services as the stage module.

**Beginner note**: read `StageModule.cpp` and `DanmakuModule.cpp` side by side—the skeleton is almost identical, which is the value of the contract from section 6.18.

#### `EmitterTimeline.cpp` — the emitter timeline (220 lines)

**What problem it solves**: it draws each emitter's "start + duration" as a horizontal bar and lets you drag, select, add and delete emitters.

**Key pieces**:

- `createUi()`—Add/Clone/Remove/Up/Down buttons and a `TimelineWidget`; playhead → `seekCanvas()`, selection → `selectEmitter(id - 1)`, drag → `setEmitterStartTick(id - 1, tick)`, delete → select and delete.
- `rebuild()`—clears the model, sets tick rate and pattern length, adds one track per emitter and one block (`id = index + 1`, `lengthTicks = max(6, duration)`); blocks with reference problems get the warning colour.
- `updateCommandEnabled()` / `showContextMenu()`—button states by selection position; clone/delete/up/down on an event, add on empty space.

```cpp
for (int index = 0; index < static_cast<int>(doc->emitters.size()); ++index)
{
    const EmitterSpec &emitter = doc->emitters[static_cast<std::size_t>(index)];
    const QString trackName =
            danmakueditor::tr(*i18n, "danmaku.timeline.track", "%1 · %2")
            .arg(danmakueditor::qs(emitter.id),
                 danmakueditor::emitterTypeName(*i18n, emitter.type));
    model_.addTrack(trackName, QColor());
    TimelineEvent timelineEvent;
    timelineEvent.id = index + 1;               // 0 means "no event"
    timelineEvent.startTick = std::max(0, emitter.startTick);
    timelineEvent.lengthTicks = std::max(6, emitter.duration);
    model_.addEvent(index, timelineEvent);
}
```

**How it works**: `rebuild()` gives each emitter its own track → dragging/selection/deletion emit signals → module commands → rebuild.

**How it connects**: only `DanmakuModule` and the framework timeline; never the document or the undo stack.

**Beginner note**: the block length uses `duration` but dragging only changes `startTick`—"when" and "for how long" are two different operations.

#### `DanmakuPreviewScene.cpp` — the danmaku preview (251 lines)

**What problem it solves**: it puts the engine `BulletPreview` (a single-pattern sandbox) on the canvas and adds an editor-only ability: drag the "fake player" to see how aimed emitters react. That action affects only the preview and never writes the document.

**Key pieces**:

- `rebuild()`—length from `patternLengthTicks()`; `preview_.setPattern(content, id)` binds the content database (v2 references need it), then `preview_.setPatternDocument(*doc)` feeds the in-memory document so unsaved edits appear immediately (below).
- `applyTarget()`—passes the sandbox target position and enable flag to the engine preview.
- `onPointerPress()`/`onPointerMove()`—clamp the point to the logical bounds, set it as the aim target and enable it; `onPointerRelease()` commits nothing; `onPointerDoubleClick()` toggles the target.
- `pointerHint()` / `draw()`—target state; delegate to the engine when valid, otherwise draw a gradient background and a centred error.

```cpp
// rebuild(): the id setter binds the content database, the document setter
// applies the latest in-memory edits.
if (preview_.content() != content) { ok = preview_.setPattern(*content, doc->id, &error); }
if (ok) { preview_.setPatternDocument(*doc); }
```

**How it works**: an edit triggers `refresh()` after 40 ms → `rebuild()` re-applies the document → drawing each frame; the mouse only moves the sandbox target.

**How it connects**: created and refreshed by `DanmakuModule`; calls the engine `BulletPreview` and `PreviewServices`; never writes the `ContentDatabase`.

**Beginner note**: `setPattern` handles "reference resolution needs the content database" and `setPatternDocument` handles "unsaved edits must be visible"—hooks the engine provides for editors.

#### `DanmakuSupport.hpp` — the danmaku module's toolkit (286 lines)

**What problem it solves**: same role as `StageSupport.hpp`, a header-only toolkit using the namespace `vstg::designer::danmakueditor`, parallel to Stage's `stageditor`.

**Key pieces**: conversion and translation helpers; the `LocaleFields` five-locale editor; `makeSpin()`/`makeLineEdit()`/`makeIdCombo()`/`makeTextureCombo()`/`fillIdCombo()` (unknown ids are preserved); the `SnapshotCommand<T>` template; `emitterTypeName()`/`aimModeName()`.

```cpp
inline void fillIdCombo(QComboBox *combo, const QList<ComboEntry> &entries, const QString &current,
                        const QString &noneLabel)
{
    combo->clear();
    if (!noneLabel.isNull()) { combo->addItem(noneLabel, QString()); }
    for (const ComboEntry &entry: entries) { combo->addItem(entry.label, entry.id); }
    int index = current.isEmpty() ? -1 : combo->findData(current);
    if (index < 0 && !current.isEmpty())   // keep unknown ids instead of silently rewriting
    {
        combo->addItem(current, current);
        index = combo->count() - 1;
    }
    if (index < 0) { index = 0; }
    combo->setCurrentIndex(index);
}
```

**How it works**: it has no runtime flow; it is a pure toolkit called by the inspector, timeline and module when building widgets and pushing snapshots.

**How it connects**: included by the inspector, emitter editor, timeline, module, preview scene, query and validation files.

**Beginner note**: compare it with `StageSupport.hpp`—same skeleton, different enum names; modules share patterns but not code.

#### `DanmakuInspector.cpp` and `DanmakuEmitterEditor.cpp` — the inspector (220 + 337 lines)

The **inspector** starts with the pattern header (five-locale name, read-only id, loop switch, computed length, emitter list with five command buttons, preview error), then calls `buildEmitterHeader()` + `buildEmitterIssues()` + six field sections for the selected emitter. The `.hpp` comments split functions into "this file" and "`DanmakuEmitterEditor.cpp`".

The **emitter rows** use one `emitterMutator(module, emitterIndex)` closure meaning "go to emitter N and change a field": timing, motion (angle/spread/speed/jitter/acceleration/cap/spin), aim (mode/spread/lead), origin, bullet look (sprite/colour/size/hitbox/graze/lifetime/shape reference) and the four v2 reference combos. Every change goes through `editPattern()`, so undo, dirty state and preview refresh stay centralised; `makeSpin` fires in real time by default, so pass `live=false` where you want to coalesce.

#### `DanmakuQuery.cpp` and `DanmakuValidation.cpp` — queries and validation

`DanmakuQuery.cpp` provides `shapeIds()`, `motionIds()`, `laserIds()`, `advancedIds()`, `textureIds()` and the matching `localizedXxxName()` functions, falling back to the id when no localised name resolves—the same pattern as `StageContentQuery.cpp`.

`DanmakuValidation.cpp` checks five reference fields per emitter (`shapeId`, `motionId`, `laserId`, `advancedId`, `bullet.shapeId`); a null result from `findShape/findMotion/findLaser/findAdvanced` records a `DanmakuReferenceIssue{emitterIndex, message}`. `emitterHasIssue()`/`emitterIssueMessages()` feed the timeline colouring and the inspector, and `previewError()` exposes the preview load error. The file only reads the content database.

**Recap**

- A pattern = name + loop flag + emitters; the length is computed from the latest emitter end, rounded to seconds.
- `DanmakuModule` mirrors `StageModule`: `editPattern()` is the only write entry point with snapshot undo, throttled preview and validation.
- The timeline has one track per emitter; dragging changes only the start tick.

### 6.21 `modules/bullet`: the bullet designer

In this chapter: the `bullet` module manages five content document types at once (shapes, motions, lasers, advanced bullets, spell cards) with a "document browser + editor pages + canvas sandbox" layout. We fill in the bullet-related domain concepts—especially "describe motion with a math expression"—then open each file, focusing on the math editor, the preview scene and the module's own advanced-bullet simulation.

#### Domain concepts: shapes, motion, lasers, advanced bullets and spell cards

A bullet's **basic look** is a `BulletSpec`: sprite, colour, size, hitbox, graze radius and lifetime in ticks. A danmaku emitter can use it inline.

A **bullet shape** (`BulletShape`) makes that look reusable with seven `ShapeKind` values: `Texture`, `Circle`, `Ellipse`, `Polygon`, `Ring`, `Star`, `Capsule`. Common fields are colour, outline, additive blending, radius, inner radius and sides; polygons and stars can use a vertex list (hull) normalised to `[-1, 1]`, or generate the vertices from an expression that parameterises the radius by angle.

**Bullet motion** (`BulletMotion`) is the hardcore part: not a preset trajectory but six **expression slots**—`speedExpression`, `angleExpression`, `accelExpression`, `xExpression`, `yExpression`, `sizeExpression`. Each takes a plain expression (for example `90 + 40 * sin(t * 0.09)`) or LaTeX, which the Designer lowers to the same expression; `MotionKind` (`Linear`/`Accelerate`/`Curve`/`Sinusoidal`/`Homing`/`Parametric`) is only a tag. Variables: `t`, `tick`, `speed`, `angle`, `x`, `y`, `playerX`, `playerY`, `size`, `count`; an empty expression means "no effect". The document also stores `latexSource`. **This turns authoring a pattern into writing a function**, so the editor must provide live validation, a curve plot and generated C++.

A **laser** (`LaserSpec`) has a lifecycle—warmup → active → cooldown, in ticks—plus width, length, rotation and length speeds, hitbox/graze flags, texture, colour, warmup alpha and an optional `motionId`.

**Advanced bullets** (`AdvancedBulletSpec`) cover "aim at the player, fan out, split in flight": aim mode + spread + lead, count, speed/acceleration/cap/spin, lifetime, hitbox, and the split parameters (`splitShapeId`, `splitAtTick`, `splitCount`, `splitSpeed`, `splitSpread`). The engine `BulletPreview` has no `setAdvanced()`, so the module previews this document with its own deterministic simulation.

A **spell card** (`SpellCard`) is a boss's signature attack: five-locale name and owner, character/pattern references, duration/HP/bonus/time-out, background and portrait, one of seven effects (`None`/`Flash`/`Shake`/`Tint`/`Slowdown`/`Overlay`/`Combined`, each with strength and timing parameters), start SFX, declaration voice and BGM style.

**Sandbox**: the preview can set enemy position (source), player position (target), grid and trails, so you can judge parameters without launching the game.

The 26 files:

| File | Lines | Purpose |
|---|---|---|
| `BulletModule.hpp` / `.cpp` | 192 / 907 | main class: five document types, editor pages, create/clone/delete, saving, actions |
| `BulletEditorSupport.hpp` / `.cpp` | 164 / 187 | `BulletUi` localisation binding, `BulletEditorHost` services, shared helpers |
| `BulletDocumentPanel.hpp` / `.cpp` | 100 / 296 | browser: type combo + document list + New/Clone/Delete |
| `MathMotionEditor.hpp` / `.cpp` | 154 / 829 | math editor: six slot buffers, LaTeX lowering, validation, curve, C++ output, Apply/Revert |
| `CurvePlot.hpp` / `.cpp` | 61 / 222 | sampled curve plot: polyline, grid, zero baseline, labels |
| `BulletPreviewScene.hpp` / `.cpp` | 144 / 589 | six-mode scene: engine preview switching + advanced-bullet drawing |
| `AdvancedBulletSim.hpp` / `.cpp` | 101 / 217 | deterministic simulation: aim/lead, fan, integration, split, cull |
| `ShapeEditor.hpp` / `.cpp` | 74 / 414 | shape editor: seven kinds, vertex table, expression-generated hull |
| `LaserEditor.hpp` / `.cpp` | 87 / 377 | laser editor + lifecycle strip |
| `AdvancedBulletEditor.hpp` / `.cpp` | 58 / 350 | advanced-bullet editor: aim/count/speed/split/appearance |
| `SpellCardEditor.hpp` / `.cpp` | 58 / 448 | spell-card editor: name/references/values/background/portrait/effect/audio/BGM |
| `LocalizedTextEdit.hpp` / `.cpp` | 63 / 93 | single-line five-locale text editor |
| `TexturePicker.hpp` / `.cpp` | 67 / 174 | texture combo + import button |

#### `BulletModule.cpp` — the bullet-designer main class (907 lines)

**What problem it solves**: unlike earlier modules it owns five document types. The UI is a document browser on the left plus a `QStackedWidget` of five editor pages on the right plus a sandbox options group. The module translates "which document the browser selected" into "which editor page to show, which canvas mode to use, and what to register with the DocumentManager".

**Key pieces**:

- `initialize()`—moves the `EditorContext` fields into `host_` (wiring `documentEdited/status/error`), creates `BulletUi` and `BulletPreviewScene`, defines actions and connects language changes.
- `buildInspector()`—builds the UI once: a `QSplitter` with `BulletDocumentPanel` on the left, the editor `QStackedWidget` (five pages + an empty page) and the sandbox group on the right. Each editor page receives a `DocumentAccessor` closure such as `[this]() { return currentShape(); }`, so it always fetches through the module.
- `activateInternal(type, id, registerWithDocuments)`—records type/id, syncs the browser, calls `showEditorPage(type)` (switch page and `loadDocument()`), puts the scene into the matching mode, optionally registers with the `DocumentManager`, and seeks one frame so the preview appears.
- The five accessors (`currentShape()` etc.)—re-fetch by id on every call; never cache pointers.
- `documentEdited()`—marks dirty, calls `scene_->reload()`, seeks one frame and updates the browser label.
- `hasUnsavedChanges()`—iterates documents in the `DocumentManager` owned by this module (below), because several may be open.
- `createDocument()`/`cloneCurrentDocument()`/`deleteCurrentDocument()`—create through `Project::createContentDocument()`; clone creates an empty document, copies the source with `replaceDocument()` and saves; delete lists references via `AssetDatabase::usagesOf()` and asks for confirmation.
- `onActivated()`/`onProjectOpened()`—`selectFirstDocument()` walks shape→motion→laser→advanced→spell when the current document is gone.

```cpp
bool BulletModule::hasUnsavedChanges() const
{
    if (ctx_ == nullptr || ctx_->documents == nullptr) return false;
    const QList<OpenDocument> documents = ctx_->documents->documents();
    for (const OpenDocument &document: documents)
    {
        if (document.owner == const_cast<BulletModule *>(this) && document.dirty) return true;
    }
    return false;
}
```

**How it works**: project opens → UI is built and the first document selected → `activateInternal()` switches page and preview mode → edits call `documentEdited()` → saving.

**How it connects**: creates and coordinates `BulletDocumentPanel`, the five editor pages and `BulletPreviewScene`; shared facilities come from `BulletEditorSupport`; it uses the project, asset, document, canvas and shortcut services.

**Beginner note**: this is the model for "one module, many document types"—editor pages get closures, and dirty state is queried from the `DocumentManager`.

#### `BulletEditorSupport.cpp` — shared editing facilities (187 + 164 lines)

**What problem it solves**: the five editor pages and the browser all need i18n binding, shared services and content-id combo filling, so they live in one `.hpp`/`.cpp` pair.

**Key pieces**:

- `BulletUi`—the i18n binder: `bind()` sets a label text, group title or button text by widget type; `bindTip()` binds tooltips; `bindAction()` binds actions; `bindCombo()` binds combo items; `retranslate()` reapplies everything. Widgets are held through `QPointer`, so destroyed ones are skipped.
- `BulletEditorHost`—the service struct for editor pages: `i18n/project/assets/canvas/theme`, the `documentEdited` callback, `status/error` callbacks and helpers such as `tr()`, `projectOpen()`, `content()`, `notifyEdited()`.
- `fillDocumentCombo()` / `fillEnumCombo()` / `comboDocumentId()`—combo filling and reading; `toQColor()`/`fromQColor()`/`usageSummary()`—colour conversion and a referenced-by summary.

```cpp
void BulletUi::bind(QWidget *widget, const QString &key, const QString &fallback)
{
    if (widget == nullptr) return;
    widgetTexts_.append(WidgetText{widget, key, fallback, false});
    if (auto *label = qobject_cast<QLabel *>(widget)) { label->setText(tr(key, fallback)); }
    else if (auto *group = qobject_cast<QGroupBox *>(widget)) { group->setTitle(tr(key, fallback)); }
    else if (auto *button = qobject_cast<QAbstractButton *>(widget)) { button->setText(tr(key, fallback)); }
}
```

**How it works**: a pure toolkit; on a language switch `retranslate()` reapplies every bound text.

**How it connects**: used by `BulletModule.cpp`, the browser, the five editor pages and `BulletPreviewScene.cpp`.

**Beginner note**: a language switch must re-translate existing widgets; the binding table is that list and `QPointer` prevents dangling pointers.

#### `MathMotionEditor.cpp` — the math/LaTeX motion editor (829 lines)

**What problem it solves**: bullet motion is defined by expressions, so the author needs to write, validate immediately, see the curve and inspect the generated result. Each of the six slots has an editing buffer: switching stores the current slot and loads the target, and **nothing is written until Apply**, so half-typed expressions never corrupt content.

**Key pieces**:

- `SlotBuffer{QString text; bool latex;}` plus `activeSlot_`.
- `buildUi()`—header (name, `MotionKind`, read-only id, referenced-by), slot/mode/preset combos, monospaced editor, status label, variables/functions panel, curve plot, C++ output and Apply/Revert/self-test buttons.
- `refreshFromDocument()`—loads the six slots; if `latexSource` exists, the slot whose lowered form matches it becomes the active LaTeX slot.
- `onSlotChanged()`/`onModeChanged()`—store before switching; switching back from LaTeX lowers the text via `mathexpr::latexToExpression()`.
- `compileBuffer()`—the core: empty is neutral, LaTeX is lowered then compiled, plain text is compiled directly; returns error, lowered expression and compiled result.
- `updateValidation()`—compiles on every keystroke: red error and "invalid" plot on failure; green status, sampled plot and `expression.toCpp()` on success.
- `samplePlot()`—samples tick 0..N with a plausible in-flight context (speed, angle, x, y, player position, size, count), treating non-finite values as 0.
- `apply()`—**compiles all six slots first** and aborts on any error; then writes the document and stores `latexSource` for the active LaTeX slot. `revert()`, `loadPreset()` (six examples) and `runSelfTest()` complete the workflow.

```cpp
bool compileBuffer(const QString &text, bool latex, QString *error, QString *lowered,
                   Expression *expression)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) { /* empty = neutral, valid */ return true; }
    std::string conversionError;
    if (latex)
    {
        const std::string plain = mathexpr::latexToExpression(trimmed.toStdString(), &conversionError);
        if (!conversionError.empty()) { /* report the error */ return false; }
        Expression compiled = Expression::compile(plain, &compileError);
        // …verify compiled.valid() and fill lowered/expression
        return true;
    }
    Expression compiled = Expression::compile(trimmed.toStdString(), &compileError);
    // …plain-expression branch
}
```

**How it works**: `refreshFromDocument()` fills the buffers → typing triggers `updateValidation()` → Apply validates all slots before writing the document.

**How it connects**: uses `Expression`/`EvalContext`/`latexToExpression`/`selfTest` from `framework/mathexpr/Expression.hpp`, `CurvePlot` and `LocalizedTextEdit`, and talks to the module through `BulletEditorHost`.

**Beginner note**: read `compileBuffer()` → `updateValidation()` first, then `apply()`, then the UI. The buffer/document split is what keeps it from writing bad data.

#### `BulletPreviewScene.cpp` — the canvas scene (589 lines)

**What problem it solves**: one scene serves five documents plus an empty state. What the engine `BulletPreview` supports is handled by mode switching; advanced bullets are drawn by this file from `AdvancedBulletSim`.

**Key pieces**:

- `Mode` enum `Empty`/`Shape`/`Motion`/`Laser`/`SpellCard`/`Advanced`; `showShape(id)` and friends set the mode and id, then `loadDocumentIntoPreview()`.
- `loadDocumentIntoPreview()`—normal modes call `setShape/setMotion/setLaser/setSpellCard(content, id, &error)`; advanced mode clears the engine preview, fetches the spec, resolves the primary/split shapes and calls `advanced_.setSpec(spec, shapes)`; then `applyOptions()` and seek back to the previous tick.
- `applyOptions()`—forwards source/target/flags/grid/trails to both previews.
- `draw()`—advanced mode goes to `drawAdvanced()`, empty mode draws a hint, normal modes build `PreviewOptions` and delegate to the engine.
- `drawAdvanced()`—gradient background, optional grid, frame, SOURCE/TARGET markers, trails, bullets (`shapeFor()` picks primary/split and `drawBulletShape()` covers all seven shapes, falling back to a circle when a texture is missing), legend and parameter summary.
- `timelineLength()`—laser lifecycle, spell-card `durationTicks`, `max(lifetime, splitAtTick + 120)` for advanced bullets, fixed values otherwise; `statusLine()` shows mode, tick and bullet count; sandbox switches are exposed through getters/setters.

```cpp
void BulletPreviewScene::drawAdvanced(Renderer2D &renderer, const PreviewServices &services)
{
    renderer.drawGradient(Rect{0.0f, 0.0f, kPlayfieldWidth, kPlayfieldHeight},
                          Color{0.02f, 0.02f, 0.05f, 1.0f}, Color{0.06f, 0.03f, 0.11f, 1.0f});
    if (showGrid_) { /* one grid line every 60 logical pixels */ }
    renderer.drawRectOutline(Rect{0.0f, 0.0f, kPlayfieldWidth, kPlayfieldHeight}, 2.0f,
                             Color{1.0f, 1.0f, 1.0f, 0.14f});
    renderer.drawRing(source_, 16.0f, 2.0f, Color{0.35f, 0.9f, 1.0f, 0.9f});
    renderer.drawText("SOURCE", Vec2f{source_.x + 20.0f, source_.y - 6.0f}, 1.5f,
                      Color{0.45f, 0.85f, 1.0f, 0.85f});
    // …target marker, trails, bullets, legend
}
```

**How it works**: `showXxx(id)` → `loadDocumentIntoPreview()` → each frame seeks/advances/draws; `reload()` after edits.

**How it connects**: created and refreshed by `BulletModule`; calls the engine `BulletPreview` and `AdvancedBulletSim`; gets resources from `PreviewServices`.

**Beginner note**: "one scene, many modes" is cheaper than six subclasses and keeps the sandbox options consistent; only `loadDocumentIntoPreview()` branches.

#### `AdvancedBulletSim.cpp` — the advanced-bullet simulation (217 + 101 lines)

**What problem it solves**: advanced bullets have no engine preview entry point, so the module simulates them itself. The class is a **pure simulation** without renderer dependencies, and it is **deterministic**: `seek(tick)` replays from tick 0, so scrubbing always gives the same result.

**Key pieces**:

- `AdvancedSimBullet{position, previous, angleDegrees, speed, age, split}`—`previous` feeds trails, `split` chooses the shape.
- Every setter that changes initial conditions calls `restart()`, because aiming happens at spawn time; `targetAt(tick)` oscillates the target (amplitude 220, period 180) so `PlayerLead` is visible.
- `nextRandom()`—a fixed-seed linear congruential generator, so replays match.
- `aimAngleDegrees()`—straight down by default; `Random` picks an angle; `Player` uses `atan2(target - source)`; `PlayerLead` shifts the aim point by "oscillation velocity × lead ticks"; then `count` bullets are fanned by `spread` with random `aimSpread`.
- `step()`—integrates existing bullets (`previous`, `age++`, speed += `accel` clamped by `maxSpeed`, angle += `angularVelocity`, position += direction × speed), spawns split children at `splitAtTick`, and culls bullets with `age >= lifetime`.
- `seek()` = `restart()` + repeated `advance(1)`; `advance(n)` loops `step()` and increments the tick.

```cpp
switch (aim)
{
    case vstg::data::AimMode::Player:
    case vstg::data::AimMode::PlayerLead:
    {
        vstg::Vec2f aimPoint = targetEnabled_ ? targetAt(0) : target_;
        if (aim == vstg::data::AimMode::PlayerLead && targetEnabled_ && movingTarget_)
        {
            // Predict where the target will be after leadTicks using the analytic
            // velocity of the sine oscillation.
            const double angularSpeed = 2.0 * kPi / static_cast<double>(oscillationPeriod_);
            const double velocityX = static_cast<double>(oscillationAmplitude_) * angularSpeed;
            aimPoint.x += static_cast<float>(velocityX * std::max(0, spec_->aimLeadTicks));
        }
        base = std::atan2(static_cast<double>(aimPoint.y - source_.y),
                          static_cast<double>(aimPoint.x - source_.x)) * 180.0 / kPi;
        break;
    }
    // …
}
```

**How it works**: `setSpec()` → `restart()` spawns the bullets → each tick `step()` integrates, splits and culls; `seek()` replays from 0.

**How it connects**: owned and driven by `BulletPreviewScene.cpp`; uses `AdvancedBulletSpec`/`BulletShape` and `vstg/core/Math.hpp`.

**Beginner note**: a good lesson in fixed-step simulation—keep state small, bring your own RNG seed, and make `seek` replay. Understand `step()` and you understand most game loops.

#### `CurvePlot.cpp` — the sampled curve plot (222 + 61 lines)

**What problem it solves**: the math editor needs to plot expression values over ticks as a polyline so the author can judge trend, magnitude and zero crossings. It is deliberately small: no engine or math dependency, just `QVector<QPointF>` samples.

**Key pieces**: `setTheme()` reads colours from `ThemeManager`; `setCurve()`/`setTitle()`/`setEmptyText()`/`setInvalidMessage()`; `paintEvent()` computes the y range (**forcing 0 in** so signed functions show the baseline), adds padding, draws a 5×5 grid with labels, maps samples to a polyline, marks the last point with its value, and writes `t = start .. end`. Invalid messages are centred in the error colour.

```cpp
const auto mapY = [&](double value)
{
    return plotArea.bottom() - (value - minimum) / range * plotArea.height();
};
const auto mapX = [&](double tick)
{
    const double span = std::max(1, endTick_ - startTick_);
    return plotArea.left() + (tick - startTick_) / span * plotArea.width();
};
```

**How it works**: the math editor samples → `setCurve()` → `update()` → `paintEvent()` repaints.

**How it connects**: created and driven by `MathMotionEditor.cpp`; colours come from `framework/theme/ThemeManager.hpp`.

**Beginner note**: an entry sample for custom painting—`QPainter` + coordinate mapping + `QPainterPath`. Once you can map a data range onto a widget rectangle, you can draw any chart.

#### The other editor pages and helper widgets

| File | Lines | What it does |
|---|---|---|
| `BulletDocumentPanel.cpp` / `BulletDocumentPanel.hpp` | 296 / 100 | left browser: type combo, document list, New/Clone/Delete; only emits signals; renaming updates the label in place |
| `ShapeEditor.cpp` / `ShapeEditor.hpp` | 414 / 74 | shape editor: seven kinds; vertex table, regular-polygon reset, expression-generated hull |
| `LaserEditor.cpp` / `LaserEditor.hpp` | 377 / 87 | laser editor: type, sizes, phases, speeds, hitbox/graze, look, `motionId`; `LaserLifecycleStrip` paints the phases proportionally |
| `AdvancedBulletEditor.cpp` / `AdvancedBulletEditor.hpp` | 350 / 58 | advanced-bullet editor: aim (lead row enabled for `PlayerLead`), count/spread/speed/acceleration/cap/spin/lifetime/hitbox, split |
| `SpellCardEditor.cpp` / `SpellCardEditor.hpp` | 448 / 58 | spell-card editor: name/owner, references, values, background, portrait, seven effects with parameters, audio, BGM |
| `LocalizedTextEdit.cpp` / `LocalizedTextEdit.hpp` | 93 / 63 | single-line five-locale editor; `setText()` is silent, user edits emit `edited()` |
| `TexturePicker.cpp` / `TexturePicker.hpp` | 174 / 67 | texture combo + "Import texture…" button; `importTexturesDialog()` is the shared import routine |

These pages share a shape: they take a `BulletEditorHost&` and a `DocumentAccessor`, build a `PropertyGrid`, generate rows in `rebuild()`, edit the current document directly in row callbacks and call `host_->notifyEdited()`; `retranslate()` rebuilds. Undo and saving belong to the module and the `DocumentManager`.

**Recap**

- Five document types: shapes (look), motions (motion functions), lasers (lifecycle attacks), advanced bullets (aim/split) and spell cards (boss signature attacks).
- Motion uses six expression slots written as plain expressions or LaTeX, parsed and lowered by `framework/mathexpr`.
- `BulletModule` organises the five types with a browser, stacked editor pages and a canvas sandbox; the `DocumentManager` tracks multi-document dirty state.
- `MathMotionEditor` is the core authoring surface: buffer/document split, live validation, sampled curve, C++ output and all-slot validation before Apply.

### 6.22 `modules/screens`: the screen (UI) editor

In this chapter: this section covers every visible interface except the stage gameplay itself—splash screen, title, main menu, HUD, pause and game over. Its specialties are **many draggable rectangular widgets plus flow fields**, so you meet two things the previous modules did not: direct canvas dragging (with snapping) and a dirty set for "one module, many documents".

#### Domain concepts: screens and UI elements

Every full-screen interface the player sees is a `ScreenSpec` document, identified by `ScreenKind`:

| `ScreenKind` | Meaning | `ScreenKind` | Meaning |
|---|---|---|---|
| `Splash` | boot/logo screen | `Hud` | in-game HUD |
| `Title` | title screen | `Pause` | pause menu |
| `MainMenu` | main menu | `GameOver` | game over |
| `StageSelect` | stage select | `Story` | story backdrop |
| `Ending` | ending screen | `Custom` | custom screen |

A screen document has a five-locale `title`, `kind`, `background`, `music`, `ambience`, the **UI element list** `elements`, and flow fields: `autoAdvanceTicks` (auto-advance wait, 0 = wait for input), `nextScreen`, `skipAction`, `fadeInTicks`/`fadeOutTicks`, and `drawGameWorld` (draw the game world behind the UI, used by HUD-style screens).

Each widget is a `UiElement`: `id`, `name`, `kind` (`Label`/`Button`/`Image`/`Bar`/`Panel`/`Spacer`), `text` (five locales), `texture`, `rect`, `rotation`, `color`/`textColor`, `fontId`/`fontSize`, `zOrder`, `visible`, `action` (`UiAction`: `None`/`StartGame`/`Continue`/`Resume`/`Restart`/`Quit`/`GotoScreen`/`ShowStory`/`OpenSettings`/`Back`), `actionTarget`, `visibleFlag`, and `value`/`barColor` for `Bar`. The HUD is edited here too because it is also "2D elements glued on top of the world", only with `drawGameWorld` set—so the runtime needs a single UI drawing path.

The 10 files:

| File | Lines | Purpose |
|---|---|---|
| `ScreensModule.hpp` / `.cpp` | 170 / 650 | main class: dock panels, dirty set, canvas callbacks, undo binding, actions, settings |
| `ScreensInspector.hpp` / `.cpp` | 135 / 611 | screen tree grouped by kind + screen properties form + label lists |
| `ScreenElementPanel.hpp` / `.cpp` | 124 / 685 | element list, add/duplicate/delete/reorder, alignment, element form |
| `ScreenPreviewScene.hpp` / `.cpp` | 151 / 356 | engine `ScreenPreview` adapter, picking, drag snapping, drag chrome |
| `NarrativeWidgets.hpp` / `.cpp` | 219 / 537 | shared narrative widgets: five-locale editors, reference combos, layout helpers, undo command |

#### `ScreensModule.cpp` — the screen-editor main class (650 + 170 lines)

**What problem it solves**: it connects three panels (screen list, screen properties, UI elements) to the canvas preview and manages the **dirty state of several screen documents**—authors jump between screens through `nextScreen`, so remembering only the current one is not enough.

**Key pieces**:

- `initialize()`—defines actions, gives the preview scene a language manager and three canvas callbacks (pick, double click, drag committed), connects language changes and loads the last opened screen.
- `ensureWidgets()`—builds the panels on first use: a `QSplitter` (`ScreenListPanel` above, `ScreenPropertiesPanel` below) plus `ScreenElementPanel`; a 180 ms timer coalesces label refreshes.
- `wireWidgets()`—selection → `openScreen()`; add/delete → reopen; `edited` → `markDirty(false)`; `kindChanged`/`structureChanged` → `markDirty(true)` (which refreshes the canvas); element selection → sync the preview highlight.
- `openScreen(id)`—sets the id, computes the canvas logical size, hands `Project + id` and the active layout to the preview, notifies the panels, registers with the `DocumentManager` and calls `canvas->refreshProject()`.
- `preferredScreenId()`—manifest `splashScreen`, then `titleScreen`, then the smallest screen id, so a project always opens on something visible.
- `markDirty(structural)`—adds the id to `dirtyIds_`, calls `documents->markDirty(...)`, refreshes the canvas for structural changes and schedules the label refresh.
- `saveCurrentDocument()`—**iterates `dirtyIds_` and saves each screen** (plus the current one as a fallback), removing each on success.
- Canvas callbacks—select and sync panels; a double click focuses the element panel; a drag commit compares the rect before and after and pushes one "Move UI element" snapshot only when it changed.
- `bindUndoActions()`—connects the shell's `edit.undo`/`edit.redo` to the module's stack, but **skips when focus is in a text input** (`isTextEditingFocus()`), so Ctrl+Z in a text box is not stolen (below).
- `applyScreenSnapshot()`/`pushScreenSnapshot()`—snapshot undo: write the whole `ScreenSpec` back, mark dirty, refresh preview and panels.
- `loadSettings()`/`saveSettings()`—remember the last screen under `lastScreen` in `EditorSettings`.

```cpp
connect(undo, &QAction::triggered, this, [this]()
{
    if (undoStack_ == nullptr || isTextEditingFocus()) { return; }
    undoStack_->undo();
});
```

**How it works**: project opens → the preferred screen is opened → panel edits call `markDirty()` → saving iterates `dirtyIds_`; canvas callbacks push snapshots.

**How it connects**: creates `ScreenListPanel`, `ScreenPropertiesPanel`, `ScreenElementPanel` and `ScreenPreviewScene`; reuses `NarrativeWidgets`; uses the project, asset, canvas, document and settings services.

**Beginner note**: `dirtyIds_` exists because screens jump to one another; save paths must iterate the set instead of saving only the current document. The undo binding also avoids text-editing focus—the classic Ctrl+Z fight between editor and text box.

#### `ScreenElementPanel.cpp` — the UI element editor (685 + 124 lines)

**What problem it solves**: a screen can hold dozens of widgets, so it needs a "list + properties" panel: elements listed in draw order above, the selected element's fields below, plus add, duplicate, delete, move up/down and centring.

**Key pieces**:

- Construction—header, `QListWidget`, button rows, centring buttons and a `PropertyGrid`; list selection updates `selected_`, rebuilds the grid and emits `elementSelected(index)`.
- `setScreen(id)`—clears, refreshes and selects the first element, so opening a screen highlights something.
- `refresh()`/`rebuildList()`/`rebuildGrid()`—re-read the document and rebuild; rows show "name · kind "truncated text" z=order".
- `selectElement(index)`—clamps, uses `updating_` to break signal loops, rebuilds and updates button states.
- `mutateElement()`—the only element write path: change the element, update the row text, emit `edited()` without rebuilding (focus is kept).
- `finishStructuralChange()`—called after add/delete/reorder: rebuild and **emit `structureChanged()`** so the module refreshes the canvas.
- `addElement()`—a new `Button`, id/name from `uniqueElementId()` (`element_01` upwards), 200×48, centred, `zOrder = max + 10`.
- `duplicateSelected()`/`deleteSelected()`/`moveSelectedUp()`/`moveSelectedDown()`—duplicate gets a new id, (16,16) offset and z+1; delete clamps the selection; moving also **swaps `zOrder`** so "list order = draw order".
- `rebuildGrid()`—**Element** (read-only id, name, kind, five-locale text, texture reference, position/size, rotation, `zOrder`, visible), **Style** (tint, text colour, font, size) and **Behaviour** (`action`; `GotoScreen` shows a screen reference, `ShowStory` a story reference, otherwise free text; `visibleFlag`; then the `Bar`-only value/colour rows, disabled for other kinds).

```cpp
void ScreenElementPanel::addElement()
{
    vstg::data::ScreenSpec *doc = screen();
    if (doc == nullptr) { return; }
    vstg::data::UiElement element;
    element.id = uniqueElementId().toStdString();
    element.kind = vstg::data::UiElementKind::Button;
    element.name = element.id;
    element.rect = vstg::data::Rect{
        static_cast<float>(logical_.width()) * 0.5f - 100.0f,
        static_cast<float>(logical_.height()) * 0.5f - 24.0f, 200.0f, 48.0f
    };
    element.zOrder = maxZ + 10;
    doc->elements.push_back(element);
    selected_ = static_cast<int>(doc->elements.size()) - 1;
    finishStructuralChange();
    emit elementSelected(selected_);
}
```

**How it works**: `setScreen()`/`refresh()` rebuild list and form → field edits emit `edited()`, structural operations emit `structureChanged()`.

**How it connects**: created by `ScreensModule`; uses `PropertyGrid` and `NarrativeWidgets`; edits the in-memory document directly while undo is handled by the module.

**Beginner note**: list order and `zOrder` differ—the list is edit order, `zOrder` is draw order, and moving up/down swaps both to keep them consistent.

#### `ScreenPreviewScene.cpp` — the screen preview (356 + 151 lines)

**What problem it solves**: it puts the engine `ScreenPreview` (background, music-driven animation time, UI elements) on the canvas and implements "click a widget and drag it into place".

**Key pieces**:

- `setSource(project, screenId)`—records the project and screen; a different screen clears selection/drag state and rebuilds.
- `setSelectedElement()`/`setLogicalSize()`/`setLayout()`/`setContentLocale()`/`setLanguageManager()`—sync highlight, resolution, layout, content locale and i18n.
- `rebuildPreview()`—`preview_.setScreen(*content, id, &error)`; failures are stored in `error_`.
- `draw()`—rebuilds when the content database changes, draws the engine preview, then the drag chrome; when invalid it draws a centred error.
- `onPointerPress()`—`pickElementAt(logical)` selects the topmost element, remembers `dragOriginRect_` and starts dragging.
- `onPointerMove()` → `applyLiveDrag()`—position from the delta snapped by `snapCoordinate()`: 10-pixel coarse snapping with Shift, 1 pixel otherwise; the in-memory rect changes directly so the preview follows in the same frame (below).
- `onPointerRelease()`—if moved, calls `elementDragCommitted_(index, originRect)` so the module can compare and push one undo step; a click commits nothing.
- `drawDragChrome()` / `statusLine()` / `pointerHint()`—drag outline and coordinate hint; screen info and interaction hints.

```cpp
void ScreenPreviewScene::applyLiveDrag(const PreviewPointerEvent &event)
{
    vstg::data::ScreenSpec *screen = currentScreen();
    if (screen == nullptr || dragIndex_ < 0 || dragIndex_ >= static_cast<int>(screen->elements.size()))
    { return; }
    vstg::data::UiElement *element = &screen->elements[static_cast<std::size_t>(dragIndex_)];
    const bool coarse = event.modifiers.testFlag(Qt::ShiftModifier);
    const float targetX = snapCoordinate(dragOriginRect_.x + event.logical.x - pressLogical_.x, coarse);
    const float targetY = snapCoordinate(dragOriginRect_.y + event.logical.y - pressLogical_.y, coarse);
    if (std::fabs(targetX - element->rect.x) < 0.01f &&
        std::fabs(targetY - element->rect.y) < 0.01f) { return; }
    // Edit the in-memory document directly: the preview follows next frame;
    // the module adds the undo step on release.
    element->rect.x = targetX;
    element->rect.y = targetY;
    dragMoved_ = true;
}
```

**How it works**: `setSource()`/`rebuildPreview()` load → each frame draws → press/move/release gestures → callbacks let the module push one snapshot.

**How it connects**: created by `ScreensModule`; calls the engine `ScreenPreview`; uses `snapCoordinate` from `NarrativeWidgets`; reports drags back through callbacks.

**Beginner note**: compare it with the stage drag—time versus space, but the same pattern: press records the origin, move edits memory, release commits one step; Shift for coarse snapping.

#### `NarrativeWidgets.cpp` — shared narrative widgets (537 + 219 lines)

**What problem it solves**: Screens, Story and Character all edit five-locale text, reference content and convert canvas sizes from `GameConfig`. The shared code lives in the Screens directory (the first narrative module in the registry) and the other two include it; the header depends only on frozen framework and engine headers.

**Key pieces**:

- Constants and conversions: `contentLocales()`/`contentLocaleCodes()` (en, zh-CN, zh-TW, ja, ko), `localizedText()` (current → en → first), `toQColor()`/`fromQColor()`, `humanizeId()`, `localeDisplayName()`, `localeShortName()`.
- `LocalizedTextEditor`—five-locale editor with three modes: `Compact` (short-tag tabs, single line), `SingleLine` (native names, single line), `MultiLine` (text areas for story prose). `setValue()` is silent; user edits emit `edited()`; reading drops empty entries but keeps extra locales.
- Reference combos: `RefEntry`, `makeReferenceCombo()` (leading "(none)", item data = content id), `referenceComboId()`, `makeTextureCombo()`/`textureComboValue()`.
- Content entry lists: `backgroundEntries()`, `audioEntries()` (filtered by category), `fontEntries()`, `textureEntries()`, `screenEntries()`, `storyEntries()`, `characterEntries()`—sorted by id with localised labels.
- Layout helpers: `playfieldSize()`, `activeGameConfig()`, `canvasSize()`, `activeScreenLayout()`, `playfieldCanvasSize()`.
- Interaction helpers and undo: `snapCoordinate()` (1 or 10 pixels), `raiseDockFor()` (raise and focus a widget's dock), `isTextEditingFocus()`, and `SnapshotCommand`—the closure-based undo command that merges a whole drag gesture into one step.

```cpp
QComboBox *makeReferenceCombo(QWidget *parent, const QList<RefEntry> &entries,
                              const QString &current, const QString &emptyLabel)
{
    QComboBox *combo = new QComboBox(parent);
    // Leading entry: empty id = "no reference". Item data stores the content id,
    // so the UI never parses display text.
    combo->addItem(emptyLabel, QString());
    for (const RefEntry &entry: entries) { combo->addItem(entry.label, entry.id); }
    if (!current.isEmpty() && !seen.contains(current))
    {
        combo->addItem(current, current);   // keep unknown ids instead of rewriting them
    }
    // …set the current entry
    return combo;
}
```

**How it works**: it has no runtime flow; panels use it for reference entries and layout sizes, and drags use `snapCoordinate()` and `SnapshotCommand`.

**How it connects**: used by `ScreensModule`, `ScreenElementPanel`, `ScreenPreviewScene` and `ScreensInspector`; the Story and Character modules include it as well, since all three share the five-locale editing flow.

**Beginner note**: a real example of "put the shared library in the first user's directory"—the header states it depends only on frozen headers, so these includes never create a dependency cycle between modules.

#### `ScreensInspector.cpp` — screen list and properties (611 + 135 lines)

The inspector has two halves. **`ScreenListPanel`** is a `QTreeWidget` grouping screens by `ScreenKind` (group rows show "kind (count)", leaves show "id — title" with the id in the item data); `createScreen()` uses the kind combo plus `AssetDatabase::suggestNewId()` and writes a default English title; `cloneCurrentScreen()` copies the document and appends " Copy"; `deleteCurrentScreen()` checks references, confirms and selects the next screen; a context menu can clone/delete. **`ScreenPropertiesPanel`** is a `PropertyGrid` form: five-locale title (`SingleLine`), `kind` (emitting `kindChanged` so the tree regroups), background reference, music reference (`Music`), ambience reference (`Ambience`), `autoAdvanceTicks`, `nextScreen`, `skipAction`, fade in/out, `drawGameWorld`, and who references this screen. The file also holds the shared label helpers `screenKindLabels()`, `uiElementKindLabels()`, `uiActionLabels()` and `screenKindEnglishName()`.

**How it works**: the module passes the project and current screen to the panels → tree and form rebuild → user interaction → the panels emit `screenActivated`/`screensChanged`/`edited`/`kindChanged` → the module decides which screen to open, whether to mark dirty, and whether to rebuild the canvas.

**Beginner note**: `kindChanged` and `edited` are separate on purpose—renaming only needs a preview and dirty flag, while changing the kind invalidates the grouped tree and forces a rebuild.

**Recap**

- A `ScreenSpec` is one full-screen interface: kind + background/music/ambience + UI element list + flow fields (auto advance, next screen, skip, fades, draw the game world or not).
- `UiElement` describes a widget with `rect`, `zOrder`, `kind`, `action` and related fields; the HUD and title screen share the same model.
- `ScreensModule` orchestrates editing with list+properties inspectors, an extra element panel and the engine preview; multi-screen dirty state is collected in `dirtyIds_` and saved screen by screen.


### 6.23 `modules/story`: the visual-novel story and endings editor

In this chapter: this section covers the module that writes the story. You will first see what a story document is made of, then how five parts share the work — the navigator panel, the node inspector, the flow view, the endings editor and the canvas preview — and finally how one click travels from a signal to a file.

The story module edits `vstg::data::Story` documents. A story has three kinds of content. **Scenes (StoryScene)** are the unit of staging. Inside a scene, **nodes (StoryNode)** run in order and are the smallest step: one line of dialogue, one choice, one jump. **Endings (EndingSpec)** are the destinations the story can reach. Every user-visible string is a five-locale `LocalizedText` (en, zh-CN, zh-TW, ja, ko), which is why the editor is full of "one tab per language" text widgets.

The nine node kinds (`StoryNodeKind`) decide which fields are meaningful:

| Node kind | Purpose | Fields used |
|---|---|---|
| `Line` | one line of dialogue | speaker, expression, side, text, font, voice, auto-advance |
| `Choice` | let the player choose | text (the question) plus a `choices` list; each choice has a target scene and flags |
| `Jump` | unconditionally jump to another scene | `targetScene` |
| `End` | end this scene (return to the caller) | — |
| `Ending` | trigger an ending | `endingId`, an id in `Story::endings` |
| `MusicChange` / `BackgroundChange` | change music / background mid-scene | `musicId` / `backgroundId` |
| `Effect` | play a visual effect | `effectId` |
| `Wait` | pause for some ticks | `waitTicks` |

| File | Lines | What it does |
|---|---|---|
| `designer/modules/story/StoryModule.hpp` | 172 | module class declaration: the `EditorModule` implementation and the `createStoryModule()` factory |
| `designer/modules/story/StoryModule.cpp` | 630 | module lifecycle, action registration, document open/save, widget wiring, preview sync |
| `designer/modules/story/StoryStructurePanel.hpp` | 127 | scene/node navigator declaration plus node-kind label helpers |
| `designer/modules/story/StoryStructurePanel.cpp` | 601 | story combo box, scene list, node list, add/remove/reorder |
| `designer/modules/story/StoryFlowWidget.hpp` | 56 | flow view declaration |
| `designer/modules/story/StoryFlowWidget.cpp` | 162 | one row per scene summarizing node counts, jump targets and endings |
| `designer/modules/story/StoryNodeInspector.hpp` | 102 | node inspector declaration |
| `designer/modules/story/StoryNodeInspector.cpp` | 588 | scene properties, node properties, five-locale text editing, choice editing |
| `designer/modules/story/StoryPreviewScene.hpp` | 124 | canvas preview scene declaration |
| `designer/modules/story/StoryPreviewScene.cpp` | 252 | adapter around the engine's `vstg::preview::StoryPreview` |
| `designer/modules/story/StoryEndingsEditor.hpp` | 90 | endings editor declaration |
| `designer/modules/story/StoryEndingsEditor.cpp` | 422 | ending list and ending properties (title, condition, scene, screen, music, ...) |

#### `designer/modules/story/StoryModule.cpp` — the module's dispatcher (630 lines)

**What problem it solves**: a feature module has to deal with many outside objects at once — the main window, the project, the document manager, shortcuts, the canvas and the settings. If every widget found the project by itself and refreshed the preview on its own, state would drift quickly. `StoryModule` is the single dispatcher: it owns the current story id, scene id, node index and dirty-document set, wires the widgets together with signals and slots, and decides when the canvas must refresh.

**Key pieces**:
- `id()/titleKey()/iconText()/order()` — identity: id `story`, toolbar glyph `TXT`, order 40 (its position in the module switcher).
- `documentTypes()` — claims only `DocumentType::Story`, so double-clicking a story file in the project tree is routed here.
- `defineActions()` — registers six commands through `ShortcutManager::defineAction()`: `story.addScene`, `story.addLine`, `story.addChoice`, `story.deleteNode`, `story.playStory`, `story.addEnding`; then `ensureAction()` returns the `QAction` and the handler is connected.
- `ensureWidgets()` / `wireWidgets()` — on first use, create four widgets (navigator, node inspector, endings editor, flow view), put them in a `QTabWidget` as the module panel, then wire them.
- `openStory(id)` — switch the current story: call `setStory()` on all four parts, choose the initial scene and node, call `syncPreviewToNode()`, register the document and refresh the canvas.
- `syncPreviewToNode()` — the preview's routing: if the current node is `Ending` with an `endingId`, the preview enters ending-card mode; otherwise it enters scene mode at that node.
- `markDirty(structural)` — one dirty path: add to `dirtyIds_`, notify `DocumentManager`, and for structural changes call `context().canvas->refreshProject()` (reload textures and previews).
- `saveCurrentDocument()` — several story documents may be dirty at once, so it walks `dirtyIds_`, saves each one and clears its flag.

**How it works**: `initialize()` stores the services, installs the "canvas picked a node" callback, registers actions and restores the last story (`loadSettings()`). When a project opens, `refreshProjectState()` picks the document: last story if it still exists, then the `story` entry in the manifest (game.json), then the smallest id. `openDocument()` → `openStory()`. Edits in a widget emit `edited` / `structureChanged`, `markDirty()` records them (structural changes also refresh the flow view and preview), and `saveCurrentDocument()` writes every dirty story back to JSON.

Here is the core of the preview routing — note that an ending node switches the preview into ending-card mode:

```cpp
if (node != nullptr && node->kind == vstg::data::StoryNodeKind::Ending &&
    !node->endingId.empty())
{
    preview_->setEnding(project_, storyId_, QString::fromStdString(node->endingId));
    return;
}
preview_->setSource(project_, storyId_, sceneId_);
preview_->setNodeIndex(nodeIndex_);
```

"Play from the start" does not build a player of its own. It returns to the first node, unpauses the canvas and restarts the canvas clock:

```cpp
if (structurePanel_ != nullptr) { structurePanel_->selectNode(0); }
activateNode(0);
if (preview_ != nullptr) { preview_->seek(0); }
if (context().canvas != nullptr)
{
    context().canvas->setPaused(false);
    context().canvas->restart();
}
```

**How it connects**: the interface in `framework/module/EditorModule.hpp` constrains it upward; `ModuleRegistry` creates and activates it. Downward it drives the four story widgets. It reads and writes documents through `Project` / `ContentDatabase`, keeps the "open / dirty" state through `DocumentManager`, refreshes the canvas through `CanvasManager`, and registers commands through `ShortcutManager`.

**Beginner note**: this file is a textbook sample of "Qt signals and slots plus modularisation". Read it in the order `initialize → ensureWidgets → wireWidgets → openStory → markDirty → saveCurrentDocument`; after that the other modules will look very familiar.

#### `designer/modules/story/StoryStructurePanel.cpp` — the scene and node navigator (601 lines)

**What problem it solves**: a story may have several scenes with dozens of nodes each. The creator needs a table of contents to jump around and reorder things. This panel is that table of contents: choose a story at the top, a scene in the middle, a node at the bottom.

**Key pieces**:
- `storyNodeKindLabels(LanguageManager&)` — the nine kind labels in the current language, shared with the inspector.
- `storyNodeKindEnglishName(StoryNodeKind)` — the stable English kind name, independent of the editor language (not called by other files yet; a utility reserved for stable display).
- `setStory()/refresh()/retranslate()` — rebuild the combo box and the two lists.
- `rebuildSceneList()` / `rebuildNodeList()` — a node row looks like `[kind] speaker: first words…`; jump rows show `→ target`; choice rows show the number of choices.
- `addScene()/duplicateScene()/removeScene()` — scene operations; a new id starts at `scene_01` and increments until unique.
- `addNode(kind)/addLine()/addChoice()/deleteNode()/moveNodeUp()/moveNodeDown()` — node operations; new nodes are inserted after the current one.
- Four signals: `storyActivated`, `sceneSelected`, `nodeSelected`, `structureChanged` — the panel only reports; it does not mark dirty or refresh the preview.

`addNode()` fills sensible defaults for each kind, so the creator always has something to edit:

```cpp
case vstg::data::StoryNodeKind::Line:
    node.text.set("en", std::string("New line"));
    if (project_ != nullptr && !project_->content().characterIds().empty())
    {
        node.speakerId = project_->content().characterIds().front();
    }
    break;
case vstg::data::StoryNodeKind::Choice:
{
    node.text.set("en", std::string("What will you do?"));
    ...
}
```

**How it works**: `setStory()` rebuilds the scene list → a scene is selected → `selectScene()` rebuilds the node list and selects the first node → the user clicks a row → `nodeSelected(index)` is emitted → the module switches the inspector and the preview. Every add/remove/reorder first changes the in-memory document, then calls `rebuildNodeList()`, then emits `structureChanged()`.

**How it connects**: `StoryModule` creates it in the inspector dock; a click in `StoryFlowWidget` calls its `selectScene()` so both panels stay in sync; the node inspector reuses the `storyNodeKindLabels()` it exports.

**Beginner note**: watch the `updating_` flag. While the program rebuilds a list itself, it blocks the selection signals; otherwise "rebuild → selection fires → rebuild again" would recurse. This de-bouncing is very common with Qt list widgets.

#### `designer/modules/story/StoryFlowWidget.cpp` — branches at a glance (162 lines)

**What problem it solves**: a story is a graph, but while editing you usually see one line. This widget squeezes each scene into one summary row, so the creator can see "which scene jumps where, and which one reaches an ending" without opening every node.

**Key pieces**:
- `refresh()` — for every scene, count the nodes and the `Line` nodes, collect all `targetScene` values (including choice targets) and `endingId` values, and assemble one label.
- `selectScene(id)` — highlight the matching row, so the module can push selection in from outside.
- Signal `sceneActivated(id)` — emitted when a row is clicked; the module then calls `activateScene(id)` and keeps the navigator in sync.

```cpp
QString label = QStringLiteral("%1  ·  %2 nodes (%3 lines)")
        .arg(name.isEmpty() ? id : name)
        .arg(static_cast<int>(scene.nodes.size()))
        .arg(lineCount);
if (!targetList.isEmpty()) { label += QStringLiteral("  ·  → ") + targetList.join(QStringLiteral(", ")); }
```

**How it works**: the module calls `refresh()` on `structureChanged`; clicking a row emits `sceneActivated`, and `StoryModule` performs the actual scene switch.

**How it connects**: `StoryModule` places it in the timeline dock under the canvas; it only reads the story document from `ContentDatabase` and writes no data.

**Beginner note**: `findChild<QLabel*>("storyFlowHint")` finds a widget by `objectName`. That is convenient for a small hint inside a composite widget, but it depends on a name string, so the string must be kept in sync when renamed.

#### `designer/modules/story/StoryNodeInspector.cpp` — the writing desk for lines and choices (588 lines)

**What problem it solves**: text is what changes most in a story. The creator needs one panel that shows the scene properties, every field of the current node, all five translations and the choice list, with each edit immediately visible on the canvas.

**Key pieces**:
- `rebuild()` — a "Scene" section at the top (id, localized name, background, music) and a "Node" section below; when there is no scene or node it shows guidance instead of an empty panel.
- `addNodeRows(PropertyGrid&, StoryNode&)` — rows per kind: kind combo, speaker, expression, side, font, auto-advance ticks, voice, plus jump / music change / background change / effect / wait / ending fields.
- `mutateNode()` / `mutateScene()` — every edit goes through these: take the pointer, change it, then emit `edited` (value changes) or `structureChanged` (kind or choice-list changes).
- `buildChoiceEditor()` — one row per choice: five-locale text, target scene, set flag, required flag.
- `focusTextEditor()` / `focusChoice(i)` — after a canvas click on a node or choice, send focus to the matching input.

Speaker and expression are linked: the expression combo is enabled only after a character is chosen, and its candidates come from that character's `portraits`:

```cpp
QComboBox *expression = makeReferenceCombo(&grid, expressionEntries(speaker, locale),
                                           QString::fromStdString(nodeRef.expression),
                                           i18n.translate("story.node.expression.none", "(default)"));
expression->setEnabled(speaker != nullptr && !speaker->portraits.empty());
```

**How it works**: `StoryModule::activateNode()` → `setNode(index)` → `rebuild()` creates the controls → the user edits → `mutateNode()` changes the document and emits `edited` → the module calls `markDirty(false)` and syncs the new state to the preview.

**How it connects**: it relies on the shared widgets in `modules/screens/NarrativeWidgets.hpp` (`LocalizedTextEditor`, `makeReferenceCombo`, `referenceComboId`, and so on, described in section 6.22). It lists referenceable entries from `Character`, `Background`, `Audio` and `Font` documents and hands the result to `StoryModule`.

**Beginner note**: notice the `rebuilding_` guard and the `QPointer`s. The guard stops a callback from re-entering `rebuild()` while the panel is being rebuilt; `QPointer` stops accesses after a widget is destroyed. Both are near-mandatory in "form-style" panels.

#### `designer/modules/story/StoryPreviewScene.cpp` — the story performed on the canvas (252 lines)

**What problem it solves**: the Designer has exactly one Vulkan canvas, and modules may not open windows. The story preview needs background, portraits with expressions, a dialogue box, typewriter text, choices and the ending card. The rendering logic already exists in the engine; the Designer only has to feed it the current document and translate clicks on the canvas into node/choice selection.

**Key pieces**:
- Two modes: `setSource(project, storyId, sceneId)` enters scene mode; `setEnding(project, storyId, endingId)` enters ending-card mode.
- `setNodeIndex()` — tells the engine preview which node to show; `seek(tick)` / `advance(tick)` drive the canvas's fixed clock.
- `draw()` — if the preview is invalid it draws an error line; otherwise it calls `preview_.draw(renderer, assets, fonts, options_)`.
- `onPointerPress()` — the engine's `pickNodeAt(logical)` hit-tests the node, the scene selects it, and `choiceAt()` reports which choice row was hit.
- `choiceAt()` — the engine only exposes "which node was hit", so this function recomputes the choice rectangles with the engine's dialogue-box geometry (44 px rows, 8 px gaps, row width 72% of the box capped at 620 px).
- `rebuildPreview()` — fetch the `ContentDatabase`, call `preview_.setStory()` or `setEnding()`, and on failure keep the error string to show in the middle of the canvas.

```cpp
void StoryPreviewScene::seek(int tick)
{
    tick_ = std::max(0, tick);
    if (preview_.valid()) { preview_.seek(tick_); }
}

void StoryPreviewScene::advance(int tick)
{
    (void) tick;
    if (preview_.valid())
    {
        preview_.advance(1);
        tick_ += 1;
    }
}
```

**How it works**: the module switches node → `setSource` / `setNodeIndex` → the canvas calls `draw()` every frame → the user clicks → `onPointerPress` → callback into the module → the module selects the node and focuses the inspector's text editor.

**How it connects**: upstream is `StoryModule` (assembly, callbacks, logical size); downstream is the engine's `vstg::preview::StoryPreview` and the asset/font services in `PreviewServices`. All drawing happens inside one canvas frame.

**Beginner note**: this is the adapter pattern: the Designer's `PreviewScene` interface and the engine preview class are different interfaces, and this class translates between them. It never keeps a long-lived copy of a `ContentDatabase` pointer; it re-fetches on every rebuild.

#### `designer/modules/story/StoryEndingsEditor.cpp` — endings are part of the story (422 lines)

**What problem it solves**: many visual novels scatter "endings" through the script, where they are easy to forget. This module makes endings an explicit list inside the story document, with title, description, reachability condition, which scene plays, which ending screen is shown, music, background, image and sort order.

**Key pieces**:
- `rebuildList()` — the left-hand ending list, sorted by `sortOrder` and labelled with the title.
- `rebuildGrid()` — the right-hand property grid: id, five-locale title, five-locale description, condition expression, story scene, ending screen, music, background, image texture, true-ending flag, sort value.
- `addEnding()` / `removeEnding()` / `moveEndingUp()/Down()` — add, remove and reorder; a new id starts at `ending_01` and `sortOrder` becomes the current maximum + 1.
- Signal `endingSelected(id)` — the module switches the canvas preview into ending-card mode.

```cpp
endingSpec.title.set("en", (QStringLiteral("Ending %1").arg(number)).toStdString());
int maxOrder = 0;
for (const vstg::data::EndingSpec &candidate: document->endings)
{
    maxOrder = std::max(maxOrder, candidate.sortOrder);
}
endingSpec.sortOrder = maxOrder + 1;
document->endings.push_back(endingSpec);
```

**How it connects**: `StoryModule` puts it in the "Endings" tab of the module panel; `Ending` nodes reference it through `endingId`; `StoryPreviewScene` previews it with `setEnding()`.

**Beginner note**: `condition` is a string that the runtime interprets (a flag expression). The editor only enters the text; it does not evaluate it here. That boundary — "the editor does not re-implement runtime logic" — matters.

**Recap**:
- A story document is scenes (ordered nodes) plus an ending list; every string is a five-locale `LocalizedText`.
- The nine node kinds decide which fields matter; `Jump`, `Choice` and `Ending` are where the flow branches or stops.
- `StoryModule` is the single dispatcher: open, select, dirty-marking, saving and preview sync all meet there.
- The navigator, inspector and flow view only report signals; the endings editor treats endings as story data.
- The preview layer is an adapter: the Designer forwards ids, and the engine `StoryPreview` does rendering and hit-testing.

### 6.24 `modules/character`: characters, portraits and expression animation

In this chapter: the character module edits "who is in the game". It manages two kinds of images: the small in-stage sprites (`sprite` / `focusSprite`) and the portraits shown next to the dialogue box. You will see how one character's data, portrait expressions, frame animation and canvas dragging fit together.

**Domain concepts**: in `vstg::data::Character`, `role` sets the role (`Player`, `Boss`, `Midboss`, `Enemy`, `Narrator`, `Extra`); `sprite` / `focusSprite` are the textures used in stages (normal / focused); `speed`, `focusSpeed`, `hitbox`, `lives` and `bombs` are the player's feel parameters; `nameColor` is the HUD name colour; `defaultFont` selects the font for that character's lines. Portraits live in the `portraits` array. Each `PortraitExpression` has an id, a five-locale label, one base texture, an optional frame animation (`frames`: texture plus duration in ticks), a loop flag, scale, offset and anchors (`anchorX/anchorY`, 0..1, a relative position inside the image).

| File | Lines | What it does |
|---|---|---|
| `designer/modules/character/CharacterModule.hpp` | 174 | module class declaration, including the private undo stack and canvas callbacks |
| `designer/modules/character/CharacterModule.cpp` | 646 | lifecycle, document opening, texture import, snapshot undo, preview sync |
| `designer/modules/character/CharacterInspector.hpp` | 61 | character document inspector declaration |
| `designer/modules/character/CharacterInspector.cpp` | 271 | character combo plus property grid (name, role, sprites, feel values, font, colour) |
| `designer/modules/character/PortraitEditor.hpp` | 134 | portrait editing panel declaration |
| `designer/modules/character/PortraitEditor.cpp` | 703 | portrait list, expression properties, frame animation editor, preview backdrop picker |
| `designer/modules/character/CharacterPreviewScene.hpp` | 151 | canvas portrait preview declaration |
| `designer/modules/character/CharacterPreviewScene.cpp` | 532 | draws background, portrait, guides and name caption itself with `Renderer2D` |

#### `designer/modules/character/CharacterModule.cpp` — module shell and undo (646 lines)

**What problem it solves**: besides the usual "open, save, refresh preview", the character module has two harder jobs: turning a canvas drag into one undoable edit, and picking a sensible preview backdrop when the project sets none.

**Key pieces**:
- `ensureWidgets()` / `wireWidgets()` — create `CharacterInspector` and `PortraitEditor` and connect `edited`, `structureChanged`, `portraitSelected`, `previewBackdropChanged` and `importTextureRequested` to the module.
- `openCharacter(id)` — remembers whether this is the same character: the same character keeps the current expression index, a new one goes back to 0; then it refreshes the inspector, portrait panel and preview and registers the document.
- `resolveBackdrop()` — backdrop priority: last chosen background → the background of the first scene in the project story → the smallest background id.
- `importPortraitTexture()` — pick images with `QFileDialog`, let `Project::importTexture()` copy them into the content directory, then write the imported relative path into the current expression.
- `onCanvasExpressionPicked()/DoubleClicked()` — a canvas click on the portrait selects the matching expression; a double click also focuses the portrait panel.
- `onCanvasOffsetCommitted()` — after a drag, build two snapshots ("offset before the drag" and "offset now") and push an undo command.
- `pushCharacterSnapshot()` / `applyCharacterSnapshot()` — snapshot undo commands: record the `Character` value before and after, and write the whole value back on undo/redo.

```cpp
vstg::data::Character after = *doc;
vstg::data::Character before = after;
before.portraits[static_cast<std::size_t>(index)].offset = beforeOffset;
...
pushCharacterSnapshot(undoText, before, after);
```

**How it works**: open project → `refreshProjectState()` chooses a default character → `openCharacter()` → the user changes properties (value edits emit `edited`, structural ones emit `structureChanged`) → `markDirty()` → save writes JSON. On activation `bindUndoActions()` connects `edit.undo` / `edit.redo` to the module's own `QUndoStack` and disconnects on deactivation.

**How it connects**: like every `EditorModule` it is managed by `ModuleRegistry`; it imports textures and reads/writes documents through `Project`, keeps dirty state through `DocumentManager`, refreshes the canvas through `CanvasManager`, and owns its undo stack as a private Qt `QUndoStack`.

**Beginner note**: snapshot undo (store the whole document before/after) is simpler and safer than command-based undo for medium-sized documents; the price is one document copy per edit. `onCanvasOffsetCommitted()` shows the common requirement "a continuous drag produces exactly one undo step".

#### `designer/modules/character/PortraitEditor.cpp` — portraits and frame animation (703 lines)

**What problem it solves**: one character has several expressions (normal, smile, angry...), and each expression is either a still texture or a short frame animation (for example a blink). This panel manages that "expression → texture/frames" data.

**Key pieces**:
- `rebuildPortraitList()` — the portrait list shows the expression id and localized label.
- `rebuildGrid()` — expression properties: preview backdrop, id, five-locale label, texture chooser (free text allowed), import button, loop flag, scale, offset, anchor X/Y.
- `rebuildFrames()` / `updateFrameEditor()` — the frame list (texture plus duration ticks), add/remove, move up/down.
- `addPortrait()` — a new expression is named `expression_01`, `expression_02`, ... and copies the current expression's texture/scale/offset/anchors so consecutive expressions are quick to make.
- `addFrame()` — insert a frame after the current one; with no frames yet, the base texture becomes the first frame.
- Signals `edited` (a value changed), `structureChanged` (list structure changed), `portraitSelected`, `previewBackdropChanged`, `importTextureRequested`.

Frame durations directly set the animation speed. Every canvas tick converts them to a current frame through `frameAtTick()`:

```cpp
int total = 0;
for (const vstg::data::PortraitFrame &frame: current->frames) { total += std::max(1, frame.durationTicks); }
if (total <= 0) { return 0; }
int position = 0;
if (current->loop) { position = tick % total; } else { position = std::min(tick, total - 1); }
```

**How it works**: `CharacterModule::openCharacter()` → `setCharacter()` → rebuild list/grid/frames → the user edits → change the in-memory document and emit signals → the module marks dirty and syncs the canvas → the preview picks the frame for the current tick.

**How it connects**: `CharacterModule` places it in the module panel (extra panel); texture candidates come from `AssetDatabase`; it does not paint anything itself — `CharacterPreviewScene` draws the picture.

**Beginner note**: the `updating_` flag and the "change data first, rebuild widgets second" order are the heart of this kind of editor. Note the loop semantics: with `loop == false` the animation stops on the last frame, which is exactly what a one-shot expression change needs.

#### `designer/modules/character/CharacterPreviewScene.cpp` — a hand-written portrait preview (532 lines)

**What problem it solves**: the engine has no "single character portrait" preview class, so this scene draws directly with `vstg::gfx::Renderer2D`: background, portrait, animation frame, anchor crosshair, frame counter and name caption, and it supports dragging the portrait on the canvas.

**Key pieces**:
- `draw()` — calls `drawBackground()`, `drawPortrait()` and `drawGuides()` in order.
- `drawBackground()` — uses the preview background (`Background` document): gradient and texture layers; without a background it draws a placeholder gradient.
- `drawPortrait()` — computes the destination rectangle from `anchor` and `offset`, picks the frame with `frameAtTick()`, loads the texture and calls `drawSprite()`; when the texture is missing it draws a placeholder box and an error text; finally it draws the name and expression caption with the project font (or the embedded ASCII font).
- `frameAtTick()` — frame animation evaluation: sum each frame's `durationTicks`, use modulo when `loop`, clamp to the last frame otherwise.
- `onPointerPress()/Move()/Release()` — click the portrait to drag; `Shift` snaps coarsely; the drag edits the document offset directly (live preview), and on release the callback hands "offset before the drag" to the module so it can create one undo step.
- `timelineLength()` — with a frame animation the timeline length is the total frame duration (at least 60), otherwise 600.

```cpp
const vstg::Vec2f anchorPoint{
    width * ex->anchorX + ex->offset.x,
    height * ex->anchorY + ex->offset.y
};
...
const vstg::Rect destination{
    anchorPoint.x - spriteWidth * ex->anchorX,
    anchorPoint.y - spriteHeight * ex->anchorY, spriteWidth, spriteHeight
};
```

**How it works**: the module sets character/expression/backdrop → the canvas calls `draw()` every frame → the user drags → the document is edited directly and redrawn → on release the module pushes an undo command.

**How it connects**: upstream is `CharacterModule` (`setSource`, `setExpressionIndex`, `setBackdrop`, three callbacks); downstream are `PreviewServices`' `AssetManager`, `FontLibrary` and `ContentDatabase`.

**Beginner note**: note "edit the document during the drag, record undo only on release". This keeps the preview accurate without creating one undo step per mouse move. Anchors are the key to texture placement: `anchorX=0.5, anchorY=1` means "the bottom centre of the image sits at the anchor point".

#### `designer/modules/character/CharacterInspector.cpp` — character document properties (271 lines)

**What problem it solves**: it gathers the properties unrelated to portraits in one place, so the inspector does not grow too long.

**Key pieces**: a character combo box at the top (signal `characterActivated`) and a `PropertyGrid`: id, five-locale name, role (`roleLabels`), sprite/focusSprite texture choosers, speed/focus speed/hitbox/lives/bombs, default font and HUD name colour. Every edit changes the document through a pointer and emits `edited`; the module marks dirty centrally.

**How it connects**: it complements `PortraitEditor`: the inspector handles "what the character is", the portrait panel handles "what the character looks like". Texture candidates come from `AssetDatabase`, font candidates from `ContentDatabase`.

**Beginner note**: `makeTextureCombo()` connects both `currentIndexChanged` and `editTextChanged`, so choosing from the list and typing a path both work. That is the usual handling for an editable combo box.

**Recap**:
- A character document contains both stage feel parameters and story portraits; they serve different purposes.
- Portraits are organised as "expression → texture or frame animation"; frame durations set the rhythm and anchors place the image.
- `CharacterModule` opens, saves and marks dirty, and turns canvas drags into snapshot undo commands.
- `CharacterPreviewScene` draws the portrait content by hand (most other previews delegate to the engine), demonstrating the basics of `Renderer2D`.
- The inspector and the portrait panel have clear boundaries; both hand their results back to the module through signals.

### 6.25 `modules/background`: parallax scrolling backgrounds

In this chapter: an STG background is not one still image; it is a "sky gradient + star field + several scrolling texture layers" stack. This section explains which layers a background document has, how each layer scrolls, and why the preview matches what the game renders.

**Domain concepts**: a `vstg::data::Background` has three parts. First the sky: `topColor` and `bottomColor` form a vertical gradient. Second the stars: `starCount`, `starSpeed` and `starColor`; star positions come from a deterministic hash, so every run looks the same. Third the scrolling layers: each `BgLayer` has a texture, a scroll speed (`scroll`, in pixels per logical tick, fractions allowed), a repeat flag, alpha, tint, scale and offset. Different scroll speeds create **parallax**: the "farther" a layer is, the slower it scrolls, and the picture gains depth.

| File | Lines | What it does |
|---|---|---|
| `designer/modules/background/BackgroundModule.hpp` | 133 | module declaration, including create/delete background actions |
| `designer/modules/background/BackgroundModule.cpp` | 427 | lifecycle, document selection, create/delete, preview update |
| `designer/modules/background/BackgroundInspector.hpp` | 100 | library panel and property grid declaration |
| `designer/modules/background/BackgroundInspector.cpp` | 572 | searchable background library, sky/star properties, layer list and layer editing, usage list |
| `designer/modules/background/BackgroundPreviewScene.hpp` | 72 | preview scene declaration |
| `designer/modules/background/BackgroundPreviewScene.cpp` | 190 | reproduces the game frame with the engine's `drawStageBackground()`, plus an info overlay |
| `designer/modules/background/BackgroundSupport.hpp` | 36 | shared helper declaration |
| `designer/modules/background/BackgroundSupport.cpp` | 44 | display-name fallback, `QColor` ↔ `vstg::Color`, star hash |
| `designer/modules/background/BackgroundLocalizedTextEdit.hpp` | 41 | five-locale name editor declaration |
| `designer/modules/background/BackgroundLocalizedTextEdit.cpp` | 61 | one input per language, silent refill |

#### `designer/modules/background/BackgroundModule.cpp` — module shell (427 lines)

**What problem it solves**: document operations in the background module are more "file-system-like" than in other modules: creating and deleting touch project content and confirmation dialogs, and deletion has to handle "which documents still reference this background".

**Key pieces**:
- `initialize()` — create the preview scene and the actions; listen for language changes, asset rebuilds (`AssetDatabase::rebuilt`) and shortcut changes.
- `openDocument(type, id)` / `selectFirstDocument()` — routing and a fallback selection.
- `createBackground()` — build an id with `AssetDatabase::suggestNewId()`, create the document with `Project::createContentDocument()`, refresh the library and open it.
- `deleteCurrent()` — first ask `AssetDatabase::usagesOf()`, list the remaining references in the confirmation dialog, then `deleteContentDocument()` and clear the selection.
- `saveCurrentDocument()` / `hasUnsavedChanges()` — single-document dirty flag, cleared after saving.
- `updatePreview()` — hands a **value copy** of the current document to the preview scene (`setBackground(*background)`).

**How it connects**: registered by `ModuleRegistry`; it talks to `BackgroundInspector` through signals (`documentSelected`, `documentEdited`, `createRequested`, `deleteRequested`) so widgets never touch the filesystem; the preview is driven by `CanvasManager` on the canvas.

**Beginner note**: `BackgroundPreviewScene::setBackground()` receives a copy, not a pointer. "A preview scene never keeps a database pointer long-term" is a shared convention in this code; re-feeding data after a project reload is enough.

#### `designer/modules/background/BackgroundInspector.cpp` — library and layer editor (572 lines)

**What problem it solves**: the core background edit is "a layer list plus the parameters of the selected layer". A single huge property table would hide the idea of layers, so the structure is "layer list + per-layer parameters".

**Key pieces**:
- `refreshLibrary()` — rebuild the searchable list; each row shows "display name · N layer(s)", and the selection is kept when possible.
- `rebuildInspector()` — four sections: background (id, five-locale name), sky and stars (top/bottom colour, star count, star speed, star colour), scroll layers (list + add/remove + parameters of the selected layer: texture, scroll, repeat, alpha, tint, scale, offset) and "used by" (`usagesOf`).
- `applyEdit(mutator)` — the single edit entry: change the document, immediately call `DocumentManager::markDirty()`, refresh list labels and emit `documentEdited`.
- `addLayer()` — a new layer takes the first texture in the asset library and a slow upward scroll of `(0, 0.10)`.
- `removeLayer()` — remove it and fix the selected index.

```cpp
BgLayer layer;
if (context_.assets != nullptr)
{
    const QStringList textures = context_.assets->textures();
    if (!textures.isEmpty()) { layer.texture = textures.first().toStdString(); }
}
layer.scroll = vstg::Vec2f{0.0f, 0.10f};
```

**How it connects**: created by `BackgroundModule`; colour conversion uses `backgroundeditor::toQColor/toColor` (`BackgroundSupport.cpp`); the module saves the result.

**Beginner note**: the property-grid code is long but follows one pattern: `addSection` for groups, `addXxx` for controls, a callback that calls `applyEdit`. Read it in the order background → sky → layers → usages.

#### `designer/modules/background/BackgroundPreviewScene.cpp` — a preview that matches the game (190 lines)

**What problem it solves**: scroll speeds and colours can only be judged in motion. Instead of re-implementing the drawing, this preview calls the engine renderer, which guarantees "what you see in the editor is what the game shows".

**Key pieces**:
- `draw()` — with a background and a ready asset manager it calls `vstg::render::drawStageBackground(&background_, assets, renderer, tick, rect)`; otherwise it falls back to drawing the gradient and stars itself, so even the first frame shows something.
- `seek(tick)` / `advance(tick)` — timeline length 600 ticks (a ten-second loop); scrubbing or playing both show the scroll.
- `drawOverlay()` — an info card in the top-left: name, id, tick, star count and layer count. It stays translucent so the background itself remains the focus.
- `statusLine()` — a one-line summary in the status bar.

```cpp
if (services.assets != nullptr)
{
    vstg::render::drawStageBackground(&background_, *services.assets, renderer,
                                      static_cast<float>(tick_),
                                      Rect{0.0f, 0.0f, width, height});
} else { drawFallbackGradient(renderer, width, height); }
```

**How it connects**: upstream is `BackgroundModule::updatePreview()`; downstream is the engine's `vstg::render::drawStageBackground()` and the `PreviewServices.assets` injected by the canvas.

**Beginner note**: the stars in `drawFallbackGradient()` come from `hash01(seed)` — the same hash the engine uses (provided by `BackgroundSupport.cpp`), so the fallback frame and the real frame agree on star placement. Determinism here is not just cosmetic: replays and screenshot comparison depend on it.

#### `designer/modules/background/BackgroundSupport.cpp` — three small helpers (44 lines)

**What problem it solves**: the display name, colour conversion and star hash are needed by both the inspector and the preview; keeping them here prevents two implementations from drifting apart.

**Key pieces**: `displayName()` falls back "current locale → English → id"; `toQColor()/toColor()` convert between the engine's float `Color` and Qt's `QColor` (a straight component copy, because authored values are treated as sRGB); `hash01()` hashes an integer into `[0,1)` and is used by the star field.

**How it connects**: referenced by both `BackgroundInspector.cpp` and `BackgroundPreviewScene.cpp`.

**Beginner note**: the three-level fallback in `displayName()` is the general rule for content editors. A missing translation must not become blank text: fall back to English, and then to the id.

#### `designer/modules/background/BackgroundLocalizedTextEdit.cpp` — five-locale name (61 lines)

**Key pieces**: five `QLineEdit`s (one per language, labelled in that language's own script); `setText()` refills them silently with `QSignalBlocker`; user typing calls back `onValueChanged(locale, value)` and optionally `onEdited()` so the library list refreshes. **How it connects**: used only by `BackgroundInspector`. **Beginner note**: `QSignalBlocker` is the standard way to say "a programmatic change must not look like a user edit". Several `*LocalizedTextEdit` files in this part use the same pattern.

**Recap**:
- A background is a sky gradient, a deterministic star field and an ordered list of parallax layers; layer parameters create the sense of depth.
- `BackgroundModule` owns the document lifecycle and protects deletion by reporting remaining references.
- The inspector uses a "layer list + selected-layer parameters" structure and routes every edit through `applyEdit()`.
- The preview calls the engine's `drawStageBackground()` directly, so the editor and the game render the same frame.
- `BackgroundSupport` centralizes the display-name fallback, colour conversion and deterministic hash.

### 6.26 `modules/audio`: music, sound effects, ambience and voice library

In this chapter: you cannot tell whether audio is right by looking at it, so the audio editor must support **auditioning**. This section explains the fields of the four audio asset categories (music, SFX, ambience, voice), how the module's private audio device makes auditioning work, and how the canvas card shows the waveform and playback state.

**Domain concepts**: the key fields of `vstg::data::AudioAsset` are `category` (four kinds), `path` (content-relative), `volume`, `loop`, `fadeInTicks/fadeOutTicks` (in ticks), `loopStartTick`, `durationTicks` (probed at import) and `styleTags` (calm / battle / boss / spell). **Style tags** drive runtime BGM switching: when the game enters a style, it prefers the rules in `GameConfig::bgmStyles`, and with no rule it falls back to "the first music track carrying that tag". Volume is a layered multiply: the GameConfig master/music/sfx/voice levels × the asset's own `volume`.

| File | Lines | What it does |
|---|---|---|
| `designer/modules/audio/AudioModule.hpp` | 153 | module declaration: library, import, audition, delete |
| `designer/modules/audio/AudioModule.cpp` | 634 | lifecycle, import document creation, audition control, delete protection |
| `designer/modules/audio/AudioInspector.hpp` | 122 | single dock panel declaration |
| `designer/modules/audio/AudioInspector.cpp` | 671 | grouped library tree, property grid, waveform widget, audition buttons |
| `designer/modules/audio/AudioAuditioner.hpp` | 92 | auditioner declaration (the module's private audio device) |
| `designer/modules/audio/AudioAuditioner.cpp` | 276 | lazy device, 60 Hz pump, music / one-shot playback |
| `designer/modules/audio/AudioPreviewScene.hpp` | 79 | canvas sound-card declaration |
| `designer/modules/audio/AudioPreviewScene.cpp` | 408 | background, info card, waveform, playback badge |
| `designer/modules/audio/AudioSupport.hpp` | 48 | category labels, duration, path helpers declaration |
| `designer/modules/audio/AudioSupport.cpp` | 74 | implementations of the helpers above |
| `designer/modules/audio/AudioTagEditor.hpp` | 66 | style-tag editor declaration |
| `designer/modules/audio/AudioTagEditor.cpp` | 123 | comma-separated tags plus suggestion toggle buttons |
| `designer/modules/audio/AudioLocalizedTextEdit.hpp` | 42 | five-locale title editor declaration |
| `designer/modules/audio/AudioLocalizedTextEdit.cpp` | 60 | five-locale title inputs |

#### `designer/modules/audio/AudioModule.cpp` — library management and importing (634 lines)

**What problem it solves**: audio assets usually arrive as "import a batch of files, then tune each one". Creating documents and filling paths by hand would be a huge amount of work, so the module offers a batch flow of "import creates the documents", and makes sure the copied files and their metadata are persisted right away.

**Key pieces**:
- `createActions()` — registers import / play / stop / delete actions; `moduleActions()` returns them so the shell can show them in the Tools menu.
- `createAsset()` / `importAssets()` / `deleteCurrent()` — create an empty asset, batch import, and deletion with a reference check.
- `importAssets()` — multi-select with `QFileDialog` → `Project::importAudio()` copies the files into `Content/audio/{bgm,sfx}` → one `AudioAsset` per file: id cleaned from the file name, title seeded, path set to the content-relative path, category-specific defaults for loop/fades/tags, then **saved immediately**.
- `playCurrent()` / `pausePlayback()` / `stopPlayback()` — all delegated to `AudioAuditioner`; when stopping the currently playing document, its own `fadeOutTicks` is used.
- `updatePlaybackUi()` — pushes playback state to the inspector buttons and the canvas card.
- `shutdownAudio()` — closes the audition device (called from module shutdown and the destructor).

Different categories get different defaults after import:

```cpp
case AudioCategory::Music:
    doc->loop = true;
    doc->fadeInTicks = 60.0f;
    doc->fadeOutTicks = 60.0f;
    doc->styleTags = {"calm"};
    break;
case AudioCategory::Sfx:
    doc->loop = false;
    ...
    doc->styleTags.clear();
```

**How it connects**: registered by `ModuleRegistry`; relies on project-level file operations such as `Project::importAudio`; hands auditioning to `AudioAuditioner`, the library UI to `AudioInspector` and the canvas to `AudioPreviewScene`.

**Beginner note**: importing is a three-step "filesystem → project content → content-database document": copy the file, create the document, save it at once. The source comment says why: a copied file without a document simply "disappears" when the project is reloaded.

#### `designer/modules/audio/AudioAuditioner.cpp` — the module's private audition device (276 lines)

**What problem it solves**: auditioning must not take over the game runtime's or another module's audio device, and "no sound card" must not crash the editor. This class therefore owns a private `vstg::audio::AudioEngine`: created lazily, and failures are reported as status only.

**Key pieces**:
- `ensureDevice()` — creates and initializes `AudioEngine` on the first audition; on success it starts a 60 Hz `QTimer` pump.
- `applyConfigVolumes()` — reads master/music/sfx/voice from the current `GameConfig` and applies them to the engine; the config id comes from the manifest's `gameConfig`, falling back to the first configuration.
- `updateClock()` — measures real elapsed time with `QElapsedTimer` and calls `AudioEngine::update(dt)` to advance crossfades (dt capped at 0.25 s so a pause cannot cause a jump).
- `play(asset, absoluteFile, displayTitle, status)` — checks the path and device, then branches by category: music/ambience go through the music channel (load, set volume, `playMusic(key, fadeIn, loop)`), SFX/voice go through the one-shot path (`loadSfx` + `playSfx`/`playVoice`).
- `pause()` / `stop(status, fadeOutTicks)` — pause, or stop with a fade.
- `probeDurationTicks()` — decode the file at import time to get its duration in ticks, so asset metadata is complete from the start.
- Device state is reported through return values and status strings; it never throws and never crashes.

```cpp
double delta = static_cast<double>(clock_.restart()) / 1000.0;
if (delta < 0.0) { delta = 0.0; }
engine_->update(std::min(delta, 0.25));
```

**How it works**: the user presses play → `AudioModule::playCurrent()` computes the absolute path and display name → `AudioAuditioner::play()` → the lazy device opens → playback starts by category → the timer keeps calling `update()` to advance fades → the UI syncs its state.

**How it connects**: owned only by `AudioModule`; uses the engine's `vstg::audio::AudioEngine` and `vstg::data::GameConfig`; contains no UI code.

**Beginner note**: this is "facade plus resource ownership": the module controls audio through a small interface, while device lifetime, error handling and the tick pump hide inside the implementation.

#### `designer/modules/audio/AudioInspector.cpp` — one dock does everything (671 lines)

**What problem it solves**: the audio module has only one dock panel (unlike the story module), so this panel has to carry library browsing, property editing and audition control at once.

**Key pieces**:
- Top action row: New / Import… / Delete; below it a search box.
- `refreshLibrary()` — a `QTreeWidget` grouped into four categories, each heading carrying a count; entries show the localized title; an empty library shows a guidance item.
- `rebuildInspector()` — the property grid: five-locale title, audio file (candidates from `AssetDatabase::audioFiles()`), file status (found under `Content/` or not), category, playback parameters (volume/loop/fade in/fade out/loop start/duration), an `AudioWaveformView`, the style-tag editor (`AudioTagEditor`) and a "referenced by" list.
- The internal class `AudioWaveformView` — a `QPainter`-drawn waveform placeholder (drawn from asset parameters, not a real decoded waveform).
- Signals `documentSelected/documentEdited/playRequested/pauseRequested/stopRequested/importRequested/createRequested/deleteRequested` — every operation that changes the project is handed back to the module.

```cpp
tagEditor->onTagsChanged = [this](const QStringList &tags)
{
    applyEdit([&tags](AudioAsset &doc)
    {
        doc.styleTags.clear();
        for (const QString &tag: tags) { doc.styleTags.push_back(tag.toStdString()); }
    }, false);
};
```

**How it connects**: created and wired by `AudioModule`; file candidates and reference information come from `AssetDatabase`; it never saves or deletes documents directly.

**Beginner note**: this file shows the simplest form of "custom QWidget + paintEvent" (`AudioWaveformView`). Note that it is only a visual placeholder; the real decoding happens in the engine's `AudioEngine`.

#### `designer/modules/audio/AudioPreviewScene.cpp` — the sound card on the canvas (408 lines)

**What problem it solves**: sound has no shape, but the creator needs to see at a glance "which track is selected, how long it is, whether the file exists and whether it is playing". This scene draws an info card on the canvas and uses the project's own splash background to set the mood.

**Key pieces**:
- `drawBackground()` — prefers the background of the manifest's splash or title screen and draws its gradient and star field; without one it uses default colours.
- `drawCard()` — a translucent card: title, playback badge (STOPPED / PLAYING / PAUSED), id, category, style tags, file, duration, loop and volume, fade in/out, loop start, and whether the file exists.
- `drawWaveform()` — a parameterized waveform strip (showing the loop region and fades).
- `draw()` — background → card → waveform; with no selection it draws a centred hint.
- `statusLine()` — a one-line summary at the bottom.

**How it connects**: upstream are `AudioModule::updatePreview()` and `updatePlaybackUi()`; downstream are `PreviewServices.content` (for the splash background) and the canvas renderer.

**Beginner note**: the whole card is drawn with the embedded ASCII font and digits, so ids and durations stay verbatim. Localized titles go through `localizedAscii`, which degrades to ASCII when the canvas font cannot show a glyph, instead of drawing boxes. This is the usual trade-off for previews that use the built-in font.

#### `designer/modules/audio/AudioTagEditor.cpp`, `AudioSupport.cpp` and `AudioLocalizedTextEdit.cpp`

`AudioTagEditor` edits `styleTags` as one comma-separated line and offers four suggestion toggles (calm/battle/boss/spell); `parseAudioTags()` and `joinAudioTags()` are pure helper functions it exports, `setTags()` refills silently and `pushTags()` is the one that notifies. `AudioSupport.cpp` provides category labels, title fallback, `1:30`-style duration text, joined style tags, the tick rate from the manifest, and content-relative → absolute path conversion. `AudioLocalizedTextEdit.cpp` is the five-locale title editor: one row per language, silent `setText()`, a callback on typing.

**Recap**:
- The four audio categories share one set of fields; the category decides the post-import defaults and the playback channel.
- Auditioning is done by the module-private `AudioAuditioner`: lazy device, 60 Hz pump, volumes following GameConfig.
- Importing is a three-step "copy file → create document → save immediately", so assets survive a project reload.
- The audio inspector merges library, properties and audition control into a single dock panel.
- Style tags are the hook for runtime BGM switching; the rule table lives in GameConfig (keep that in mind for the next section).

### 6.27 `modules/fonts`: in-game fonts (TTF/OTF)

In this chapter: one misunderstanding comes up often, so be clear first. **In-game fonts are not the Designer's own UI font.** The Designer's menus and buttons use the theme font. This module edits the fonts that the **generated game** uses at runtime for dialogue, HUD and titles. The creator imports a TTF/OTF, sets its pixel size, line height, locale coverage and usage tags, and the canvas renders a real specimen with that font.

**Domain concepts**: the fields of `vstg::data::FontSpec` fall into four groups. Identity: `id`, `name` (five locales), `family`, `file` (a `Content/fonts/...` relative path). Rasterization: `pixelSize` (rendering size), `weight`, `italic`, `pixelArt` (crisp, nearest-neighbour sampling), `lineHeight` (a multiplier) and `letterSpacing`. Coverage and usage: `locales` (which languages this font claims to support), `usages` (ui / hud / story / ending / splash) and `fallbackId` (the fallback font when a glyph is missing). The engine's `FontLibrary` caches fonts by "file + pixel size", so the same file at a new size is rasterized again; `pixelArt` only applies to the first load at a given size. That is a documented limitation of the engine's public API, and the preview comment states it too: after toggling the flag a new size shows the change immediately, while an already cached size may keep the old rasterization.

| File | Lines | What it does |
|---|---|---|
| `designer/modules/fonts/FontsModule.hpp` | 134 | module declaration: library, import, set as default UI font |
| `designer/modules/fonts/FontsModule.cpp` | 569 | lifecycle, import document creation, default font written to GameConfig and the manifest |
| `designer/modules/fonts/FontsInspector.hpp` | 109 | font library and property grid declaration |
| `designer/modules/fonts/FontsInspector.cpp` | 600 | searchable font library, font properties, locale coverage, usage tags, file status |
| `designer/modules/fonts/FontPreviewScene.hpp` | 100 | canvas specimen scene declaration |
| `designer/modules/fonts/FontPreviewScene.cpp` | 486 | renders five-locale specimens, metric lines and fallback notices with the engine `GameFont` |
| `designer/modules/fonts/FontsSupport.hpp` | 57 | locale/usage helper declaration |
| `designer/modules/fonts/FontsSupport.cpp` | 135 | native locale names, usage labels, sample lines, paths, coverage check |
| `designer/modules/fonts/FontLocalizedTextEdit.hpp` | 39 | five-locale name editor declaration |
| `designer/modules/fonts/FontLocalizedTextEdit.cpp` | 44 | five input boxes |

#### `designer/modules/fonts/FontsModule.cpp` — importing and "set as default" (569 lines)

**What problem it solves**: besides the usual create/read/update/delete, the fonts module has a cross-module job: the game config has a `defaultFont` pointing at a font document, and the fonts module must be able to rewrite it safely while keeping the game manifest pointing at the same configuration.

**Key pieces**:
- `importFonts()` — multi-select TTF/OTF/TTC → `Project::importFont()` copies them into `Content/fonts/` → one `FontSpec` per file: name/family from the file name, `file` pointing at `fonts/<file>`, `locales` covering all five languages by default, `usages` set to `ui`, then saved immediately.
- `createFont()` / `deleteCurrent()` — create an empty font document / delete one (same flow as the audio module).
- `setAsDefaultUiFont()` — find the `GameConfig` the manifest points at (or the first one), set `defaultFont` to the current font id and save the config; if the manifest's `gameConfig` is not that config, point the manifest at it and save that too.
- `updatePreview()` — compute the absolute font path, check whether the file exists, then `scene_->setFont(*font, absolute, exists)`; when the file is missing it updates the inspector status.
- `saveCurrentDocument()` / `hasUnsavedChanges()` — single-document dirty flag.

```cpp
config->defaultFont = font->id;
if (!context().project->saveContentDocument(DocumentType::GameConfig,
                                            QString::fromStdString(configId), &error)) { ... }
vstg::data::GameManifest &manifest = db->manifest();
if (manifest.gameConfig != configId)
{
    manifest.gameConfig = configId;
    context().project->saveContentDocument(DocumentType::Manifest, QString(), &manifestError);
}
```

**How it connects**: registered by `ModuleRegistry`; writes two documents, `GameConfig` and `GameManifest`; the inspector and the preview do the display; path resolution always goes through `fontAbsolutePath()`.

**Beginner note**: `GameManifest` (`Content/game.json`) is the entry manifest the runtime reads; `GameConfig` is the configuration document. "Set the default font" therefore has to change both, which is why the function is longer than it looks.

#### `designer/modules/fonts/FontsInspector.cpp` — font property panel (600 lines)

**What problem it solves**: fonts have many interacting parameters (size affects metrics, spacing affects layout), so a grouped property panel is needed, and "locale coverage / usage" should be checkable sets rather than free text.

**Key pieces**:
- `refreshLibrary()` — list entries show "display name · N px" and a pixel-art marker; the tooltip shows the id and the file path.
- `rebuildInspector()` — sections: font (id, five-locale name, family, file combo plus file status), metrics (pixel size, weight combo, italic, pixel art, line height, letter spacing), coverage (five locale checkboxes), usages (ui/hud/story/ending/splash checkboxes), fallback font combo and a reference list.
- `weightLabel()` — turns CSS-style weight numbers into Thin/Light/Regular/Medium/Bold... labels.
- `applyEdit()` — change the document → mark dirty → notify the module with `documentEdited`.
- Signals `documentSelected/documentEdited/createRequested/importRequested/deleteRequested/setDefaultUiRequested`.

**How it connects**: created by `FontsModule`; locale ids and native names come from `FontsSupport`; the canvas specimen is rendered by `FontPreviewScene`.

**Beginner note**: `locales` is a **declaration** of coverage, not a glyph scan. The preview honestly marks "covered / not in coverage", but it does not scan the TTF's cmap table. That is the editor's deliberate position: help the author declare intent; the final truth is how the game renders.

#### `designer/modules/fonts/FontPreviewScene.cpp` — a real glyph specimen (486 lines)

**What problem it solves**: to judge whether a font can be used for Chinese, Japanese or Korean, the file name is not enough; you have to render those characters with that font. This scene loads a `GameFont` through the engine `FontLibrary` and then draws a multilingual specimen with metric lines.

**Key pieces**:
- `ensureFont(services)` — decides whether a reload is needed based on "file + pixel size + pixelArt"; a failed load is remembered once (`loadAttempted_`) so it does not retry every frame.
- `drawBackground()/drawHeader()/drawSpecimen()/drawMetrics()/drawFooter()` — background and heading, a five-locale specimen on the left (two lines per language, distributed over the available height), the metrics on the right (ascent/descent/lineHeight/letterSpacing values plus baseline guides), and coverage/usage summary at the bottom.
- `drawSpecimen()` — renders with `GameFont::drawText()`; with letter spacing it draws codepoint by codepoint and adds `letterSpacing`; it also draws the ascent baseline and the descent line; when `fontCoversLocale()` is false it uses a warning colour and labels "not in coverage".
- When the font fails to load it falls back to the renderer's built-in 5x7 ASCII font, so the preview never goes blank.

```cpp
if (gameFont_ != nullptr && loadedFile_ == file && loadedPixelSize_ == pixelSize &&
    loadedPixelArt_ == font_.pixelArt) { return; }
...
gameFont_ = services.fonts->load(request);
lastFontError_ = gameFont_ != nullptr ? QString()
                                     : QString::fromStdString(services.fonts->lastError());
```

**How it connects**: upstream is `FontsModule::updatePreview()`; downstream are `PreviewServices.fonts` (`vstg::gfx::FontLibrary`), `vstg::gfx::GameFont` and the `vstg::core::Utf8Codepoint` helpers (for per-codepoint letter spacing).

**Beginner note**: the `mutable` members (`gameFont_`, `loadedFile_`, ...) exist because `draw()` is logically `const` yet performs lazy loading; the cache only affects performance, not observable behaviour. Understanding that explains the C++ trick "mutable cache inside a const function".

#### `designer/modules/fonts/FontsSupport.cpp` — the locale and usage dictionary (135 lines)

**Key pieces**: `fontLocaleIds()` returns the engine's five locale ids in order; `fontLocaleNativeName()` gives native names such as "简体中文" and "日本語"; `fontUsageIds()` / `fontUsageLabel()` turn ui/hud/story/ending/splash into UI labels; `fontDisplayName()` falls back to the id; `fontAbsolutePath()` joins the content root; `fontSampleLines()` prepares two sample lines per language (English "The quick brown fox...", Chinese "永葆青春的弹幕艺术..." and so on); `fontCoversLocale()` checks coverage; `fontEditorTickRate()` reads the tick rate from the manifest.

**How it connects**: shared by `FontsInspector.cpp`, `FontPreviewScene.cpp` and `FontLocalizedTextEdit.cpp`. **Beginner note**: separating "English ids in the content model" from "localized labels in the UI" is a shared principle of every module in this project: JSON always stores ids, never translations.

#### `designer/modules/fonts/FontLocalizedTextEdit.cpp` — five-locale name (44 lines)

**Key pieces**: the same five-input pattern as the other `*LocalizedTextEdit` widgets, with labels written in each language's own native name (language names are not translated), and silent refill through `QSignalBlocker`.

**Recap**:
- In-game fonts are content assets, not the Designer's UI font; they decide how the running game looks.
- `FontSpec` groups identity, rasterization parameters, locale coverage and usages; the engine caches by file and size.
- Import = copy the file + create the FontSpec + save at once; "set as default" changes both GameConfig and the manifest.
- The specimen renders real five-locale text with a `GameFont` and draws metric lines; a missing file falls back to the built-in ASCII font.
- Locale coverage is a declaration by the author, not a cmap scan; that is the clear boundary between editor and runtime.

### 6.28 `modules/config`: game configuration, keys, resolution and screen layout

In this chapter: every document produced by the modules so far is tied together by one "game configuration": how the window is displayed, how loud the audio is, how the BGM switches, how keys are bound, which screen starts the game, and whether the canvas is 960x720 or a wider one with a sidebar. This is the largest section of this part. It first explains the configuration document, then walks through the six tabs of the config inspector, three custom tables and the screen-layout editor, and finally the "config summary board" on the canvas.

**Domain concepts**: `vstg::data::GameConfig` is one document with six groups:
- **Display**: `logicalWidth/Height` (the logical resolution, i.e. the size of the game's own coordinate space), `resolutionMode` (Letterbox / Stretch / IntegerScale), `resolutionPresets` (a list of window resolution presets), `vsync`, `frameRateLimit` and `integerScaling`.
- **Audio**: master/music/sfx/voice volumes, `bgmCrossFade`, `bgmFadeTicks`, and `bgmStyles` (the BGM style-switching rule table).
- **Input**: `allowPlayerRebinding`, `arrowKeyMode`, and `keyBindings` (each row is action + primary key + secondary key; key values are platform-independent integers such as 87=W, 90=Z, 27=Esc).
- **Gameplay**: starting lives/bombs, default difficulty, hitbox visibility and scale, continue count.
- **Startup flow**: splash / title screens, the opening story, the startup stage, the ending screen and the default font — the entry points the game reads at launch.
- **Screen layout**: `layout` (`GameScreenLayout`) decides that the canvas is "playfield + optional sidebar". The built-in presets are `full_canvas`, `touhou_classic`, `touhou_wide`, `pc98_classic` and `custom`. `vstg::data::layoutMetrics()` converts the layout into a canvas size and concrete rectangles; the canvas is the bounding box of the playfield and the visible sidebar (minimum 320x240).

One point is easy to mix up: **the logical resolution is the playfield size, while the canvas may be wider**. The classic Touhou layout, for example, is a 960x720 playfield plus a 320-pixel right sidebar, so the canvas is 1280x720. `ConfigPreviewScene::logicalSize()` returns the canvas size derived from the layout, so the preview shows the sidebar faithfully.

| File | Lines | What it does |
|---|---|---|
| `designer/modules/config/ConfigModule.hpp` | 138 | module declaration: generate runtime config, reset key bindings |
| `designer/modules/config/ConfigModule.cpp` | 711 | lifecycle, save and manifest sync, runtime summary generation |
| `designer/modules/config/ConfigInspector.hpp` | 109 | six-tab config panel declaration |
| `designer/modules/config/ConfigInspector.cpp` | 634 | screen layout / display / audio / input / gameplay / startup tabs |
| `designer/modules/config/ConfigPreviewScene.hpp` | 71 | config summary board declaration |
| `designer/modules/config/ConfigPreviewScene.cpp` | 532 | draws playfield, sidebar, summary cards and LAYOUT annotations from the layout |
| `designer/modules/config/ConfigSupport.hpp` | 74 | enum labels, action table, key-code mapping declaration |
| `designer/modules/config/ConfigSupport.cpp` | 294 | the helper functions above and the default bindings |
| `designer/modules/config/ScreenLayoutEditor.hpp` | 113 | screen layout editor declaration |
| `designer/modules/config/ScreenLayoutEditor.cpp` | 617 | five preset buttons, custom geometry editing, preset re-detection |
| `designer/modules/config/KeyBindingTable.hpp` | 65 | key binding table declaration |
| `designer/modules/config/KeyBindingTable.cpp` | 223 | one row per action with primary/secondary capture buttons |
| `designer/modules/config/KeyCaptureButton.hpp` | 60 | single-slot key capture button declaration |
| `designer/modules/config/KeyCaptureButton.cpp` | 122 | click to capture, right-click to clear, focus-out to cancel |
| `designer/modules/config/ResolutionPresetTable.hpp` | 64 | resolution preset table declaration |
| `designer/modules/config/ResolutionPresetTable.cpp` | 260 | one card per preset: label, width/height, high-DPI flag, ordering |
| `designer/modules/config/BgmStyleTable.hpp` | 65 | BGM style rule table declaration |
| `designer/modules/config/BgmStyleTable.cpp` | 284 | one rule per card: style, track, fade, priority, required flag |
| `designer/modules/config/ConfigLocalizedTextEdit.hpp` | 38 | five-locale text editor declaration |
| `designer/modules/config/ConfigLocalizedTextEdit.cpp` | 56 | five-locale inputs |

#### `designer/modules/config/ConfigModule.cpp` — save, manifest sync and summary generation (711 lines)

**What problem it solves**: the configuration is the data the runtime actually reads, so saving it is not just writing one JSON file. It also has to sync the startup entry points into the game manifest, and can generate a human-readable `runtime_summary.json` for the creator to check.

**Key pieces**:
- `saveCurrentDocument()` — after saving the `GameConfig` document it **always** calls `syncGameManifest()`, writing `gameConfig`, `splashScreen`, `titleScreen`, `story` and `startupStage` into `Content/game.json`. In other words: the config's entry fields are the single source of truth and the manifest is their projection.
- `syncGameManifest()` — the actual sync logic; a failed save returns a readable error.
- `generateRuntimeConfig()` — the action entry: save first, then `writeRuntimeSummary()`, then show the output path in the status bar and at the bottom of the panel.
- `writeRuntimeSummary()` — writes `Content/config/runtime_summary.json` with `QJsonObject`: project name, config id, display, audio, BGM rules (with track title and path), input (with key names), gameplay, startup, layout (with derived canvas size and rectangles) and explanatory notes.
- `createConfiguration()` — create a new configuration. Because the engine's `ContentDatabase::makeDefaultGameConfig()` still writes legacy logical-button masks, this normalises them with `defaultKeyBindings()` into the platform-independent key codes the project generator uses.
- `resetKeybindings()` — reset the current config's bindings to the default list and mark it dirty.
- `onActivated()` / `updatePreview()` — refresh the document list on activation and hand the config to the preview scene.

```cpp
if (!saveCurrentDocument(&error)) { ... return; }
if (!writeRuntimeSummary(&error)) { ... return; }
const QString summaryPath = QDir(context().project->contentRootPath())
        .filePath(QStringLiteral("config/runtime_summary.json"));
```

**How it connects**: registered by `ModuleRegistry`; reads and writes `GameConfig` and the manifest; the summary uses helpers such as `keyCodeName()`, `gameplayActionLabel()` and `layoutMetrics()`; the inspector provides six editing tabs and the preview provides the visual check.

**Beginner note**: "single truth + derived files" is the key to this module: the `GameConfig` JSON is the only truth, and both the manifest's entry fields and `runtime_summary.json` are derived from it. It never introduces a second config format.

#### `designer/modules/config/ConfigInspector.cpp` — six tabs (634 lines)

**What problem it solves**: the configuration has too many fields to browse flat, so it is split into six tabs: Screen Layout / Display / Audio / Input / Gameplay / Startup; the panel can be rebuilt whenever the document changes.

**Key pieces**:
- `buildUi()` — a document combo plus a new button at the top, a `QTabWidget` in the middle, and a "Generate runtime config" button with a status label at the bottom.
- `rebuild()` — calls `clearTabs()` first, then creates the six pages in order; with no project, no document or no language service it shows the matching guidance page.
- Screen Layout tab: `ScreenLayoutEditor`; `onChanged` writes back `config->layout`; `onSyncLogicalRequested` sets the logical resolution to the playfield size and rebuilds.
- Display tab: logical width/height, resolution mode combo, vsync, frame-rate limit, integer scaling, plus `ResolutionPresetTable`.
- Audio tab: four volumes, crossfade switch and default fade ticks, plus `BgmStyleTable`.
- Input tab: allow player rebinding, arrow-key mode, plus `KeyBindingTable`.
- Gameplay tab: lives, bombs, default difficulty, continues, hitbox visibility and scale.
- Startup tab: six entry-point combo boxes (splash/title screen, story, startup stage, ending screen, default font) and the config display title.
- `applyEdit(mutator)` — the single edit entry: change the document → `DocumentManager::markDirty()` → emit `documentEdited`.

**How it works**: the module sets the current config → `refreshDocuments()` builds the combo → `rebuild()` builds the tabs → the user changes any control → the matching table/grid callback → `applyEdit` changes the document → `ConfigModule::onDocumentEdited()` marks dirty and refreshes the preview.

**How it connects**: created by `ConfigModule`; the table widgets hand back whole lists through `onChanged`; the preview is `ConfigPreviewScene`.

**Beginner note**: tab contents are "rebuilt entirely on every rebuild" rather than "created once, then updated in place". For a settings screen of this size, rebuilding is simpler and less prone to state bugs; the cost is frequent rebuilding, so it only happens on document switches or structural changes.

#### `designer/modules/config/ScreenLayoutEditor.cpp` — screen layout and presets (617 lines)

**What problem it solves**: different STGs compose the screen differently (a full-screen playfield, a right sidebar, a PC-98-style bottom info bar). The editor must let the creator pick a preset or edit the geometry by hand, and always show how big the canvas actually is.

**Key pieces**:
- Five preset buttons (`LayoutPresetButton`, with thumbnails): full canvas, Touhou classic (right sidebar), Touhou wide, PC-98 classic (bottom info bar), custom.
- `applyPreset(presetId)` — calls `vstg::data::applyScreenLayoutPreset()`, which changes only the geometry and keeps decoration such as colours, title and overlay.
- `rebuildGeometryGrid()` — the custom geometry grid: playfield x/y/width/height, sidebar visibility and rectangle, sidebar colour/texture/title, HUD overlay screen, whether to draw the sidebar HUD and whether to show a frame border.
- `mutate(mutator)` — change the layout → `normalizePreset()` (re-detect whether it exactly matches a built-in preset) → refresh buttons/info/enabled state → `onChanged(layout_)` so the inspector writes it into the document.
- `effectivePresetIndex()` — the reverse detection: apply each built-in preset to a copy of the current layout; if the geometry is identical, it matches that preset.

```cpp
void ScreenLayoutEditor::normalizePreset()
{
    layout_.preset = "custom";
    for (int index = 0; index < PresetCustom; ++index)
    {
        GameScreenLayout candidate = layout_;
        vstg::data::applyScreenLayoutPreset(candidate, kPresetIds[index]);
        if (sameGeometry(candidate, layout_))
        {
            layout_.preset = kPresetIds[index];
            return;
        }
    }
}
```

**How it connects**: used by the "Screen Layout" page of `ConfigInspector`; geometry calculation and preset application come from the engine data layer (`vstg::data::applyScreenLayoutPreset`, `layoutMetrics`); the canvas side is drawn by `ConfigPreviewScene` from the same layout.

**Beginner note**: notice "editing geometry turns the preset into custom, but if it happens to equal a preset it is detected back". This is preset re-detection. It lets the user drag freely without losing the preset name forever.

#### `designer/modules/config/KeyBindingTable.cpp` + `KeyCaptureButton.cpp` — key editing (223 + 122 lines)

**What problem it solves**: the game needs rebindable keys. Key values must be cross-platform (storing Qt key enums would not do), so the code uses platform-independent integer key codes and displays them as names such as "W", "Esc" or "Shift".

**Key pieces**: `KeyBindingTable` draws one card per binding: an action combo (the eleven runtime actions shoot/bomb/focus/pause/up/down/left/right/skip/confirm/cancel), a primary capture button, a secondary capture button and a delete button; `resetToDefaults()` restores the engine defaults; `addBinding()` prefers an action that is not used yet. `KeyCaptureButton` is a custom `QPushButton`: a left click enters capture mode (the text becomes "Press a key…"), pressing a representable key emits `codeCaptured(code)`; a right click clears the slot; focus-out cancels capture. Escape cancels only when the slot is currently empty; otherwise Escape itself can be bound as pause.

```cpp
if (event->key() == Qt::Key_Escape && code_ == 0)
{
    // Esc is a valid binding (pause); only use it to cancel an empty slot.
    endCapture();
    event->accept();
    return;
}
const int code = keyCodeFromQtKey(event->key());
```

**How it connects**: used by the Input page of `ConfigInspector`; key codes and display names come from `ConfigSupport.cpp` (`keyCodeName()`, `keyCodeFromQtKey()`, `defaultKeyCodeForAction()`); the default binding list comes from `defaultKeyBindings()`.

**Beginner note**: a "capture the keyboard" button is a common Qt requirement. The trick here is: after entering capture, handle `keyPressEvent` yourself and `accept()` it, so the key does not travel to parent widgets (where it would trigger menu shortcuts).

#### `designer/modules/config/ResolutionPresetTable.cpp` — resolution preset cards (260 lines)

**Key pieces**: each card edits the preset label (current language), width, height, the "simulate high DPI" checkbox, move up/down and delete; the "…" button opens a five-locale label dialog (`ConfigLocalizedTextEdit`); `addPreset()` inserts 1280x720 and sorts by area; every change reports the complete new list through `onChanged`.

**How it connects**: used by the Display page of `ConfigInspector`; labels are stored as `LocalizedText`; `ConfigLocalizedTextEdit` provides the five-locale input. **Beginner note**: every table widget uses the "hold an internal copy, emit the whole list after a change" pattern, so the upper layer only needs one `applyEdit` and never handles per-item events.

#### `designer/modules/config/BgmStyleTable.cpp` — BGM style-switching rules (284 lines)

**What problem it solves**: during a fight the music has to follow the state (calm → battle → boss → spell card). Hard-coding that would lose flexibility, so a "style rule table" describes the switching.

**Key pieces**: one card per rule: style id (editable combo with calm/battle/boss/spell suggestions), track (combo over all music assets in the project), fade ticks, priority and a required flag; priority decides which rule the runtime picks; `musicTrackIds()` collects music asset ids from `ContentDatabase`. **How it connects**: used by the audio tab; it complements the audio module's `styleTags` — the rule table is explicit, the tags are the fallback path; `writeRuntimeSummary()` writes the rules together with track titles and paths. **Beginner note**: understand the three elements "priority + required flag + style" and you understand runtime track selection.

#### `designer/modules/config/ConfigPreviewScene.cpp` — the config summary board (532 lines)

**What problem it solves**: a configuration is all numbers and ids, so it is hard to see how the game will look. This canvas scene draws the playfield, sidebar and summary cards from the real layout, letting the creator do a sanity check before running the game.

**Key pieces**:
- `logicalSize()` — returns the canvas size derived from `layoutMetrics(config_.layout)` (falling back to the logical resolution when there is no config).
- `draw()` — first the checkerboard canvas backdrop, then `drawPlayfield()` (playfield grid plus summary cards: display/scaling, audio, BGM rules, keys, gameplay, startup flow), then `drawSidebar()` when the sidebar is visible (sidebar title/texture, sample HUD, key list), and finally `drawChrome()` for the playfield outline, PLAYFIELD/LAYOUT tags and the optional frame border.
- Summary text uses the built-in ASCII font so ids and numbers stay verbatim; localized labels degrade to English on the canvas to avoid missing-glyph boxes.

```cpp
const ScreenLayoutMetrics layout =
        hasConfig_ ? vstg::data::layoutMetrics(config_.layout) : ScreenLayoutMetrics{};
const float width = static_cast<float>(std::max(1, layout.canvasWidth));
const float height = static_cast<float>(std::max(1, layout.canvasHeight));
```

**How it connects**: upstream is `ConfigModule::updatePreview()`; layout conversion and sidebar information come from the data layer; it is the last link in "configuration → visualisation".

**Beginner note**: `draw()` works entirely in layout coordinates and the canvas scales the result into the window. So every size must come from `layoutMetrics()`; never read the window size inside the scene, or it would be scaled twice.

#### `designer/modules/config/ConfigSupport.cpp` and `ConfigLocalizedTextEdit.cpp`

`ConfigSupport.cpp` is the config module's "dictionary and defaults": localized labels for resolution modes/difficulties/audio categories, the eleven runtime action ids and labels, the default key code for each action (WASD + Z/X + Shift/Esc/Tab/Enter/Backspace), key-code display names and Qt key conversion, arrow-key mode labels, `activeGameConfig()` (manifest first, otherwise the first config), `documentIdChoices()/documentIdIndex()` (combo boxes with a "(none)" entry that stay in sync with ids) and `defaultKeyBindings()` (eleven default bindings in the same order as the project generator). `ConfigLocalizedTextEdit.cpp` is the five-locale input used by the config title and the resolution-preset label dialog.

**Recap**:
- One `GameConfig` document covers display, audio, input, gameplay, startup and layout; it is the single source of truth.
- Saving the config also syncs the startup entry points into `Content/game.json`; "Generate runtime config" additionally writes a human-readable `runtime_summary.json`.
- The canvas size comes from the screen layout; the logical resolution is the playfield size. Do not confuse the two.
- Keys are stored as platform-independent integer codes; `KeyCaptureButton` captures them, and the default bindings match the project generator.
- The three custom tables (resolution, BGM, keys) all use "internal copy + whole-table callback", and the layout editor keeps the experience smooth with preset re-detection.

### 6.29 Module registration and the module authoring guide

In this chapter: the previous sections covered the story, character, background, audio, fonts and config modules one by one, but you may wonder: who creates these modules, who sorts them, and who routes a project-tree click to the right one? The answer is the framework's `EditorModule` interface plus the `ModuleRegistry` registry, and `BuiltinModules.cpp` is the one place where all ten modules are installed. The second half of this section explains the repository's module authoring guide `MODULE_GUIDE.md` rule by rule: if you want to write an eleventh module, these are the conventions to follow.

| File | Lines | What it does |
|---|---|---|
| `designer/modules/BuiltinModules.cpp` | 35 | the single assembly point for ten built-in modules: factory functions → `ModuleRegistry::addModule()` |
| `designer/framework/module/BuiltinModules.hpp` | 11 | declares `registerBuiltinModulesImpl()` so the framework does not depend on concrete modules |
| `designer/framework/module/EditorModule.hpp` | 141 | the module interface and the `EditorContext` service bundle |
| `designer/framework/module/ModuleRegistry.hpp` | 73 | registration, ordering, document routing, global save and language switching |
| `designer/framework/module/ModuleRegistry.cpp` | 118 | implementation of that interface (including the sort in `initializeAll`) |
| `designer/MODULE_GUIDE.md` | 240 | the contract module authors must follow: interfaces, canvas, data, i18n, shortcuts, building, quality |

#### `designer/modules/BuiltinModules.cpp` — the single assembly point for ten modules (35 lines)

**What problem it solves**: if the framework headers `#include` every concrete module, then "add an editor" means changing the framework, and framework and features depend on each other. This file puts "which modules exist" into one ordinary function; the framework only declares the function and does not care about the module types.

**Key pieces**:
- Includes the ten module headers: stage, danmaku, bullet, screens, story, character, background, audio, fonts, config.
- Defines `registerBuiltinModulesImpl(ModuleRegistry &registry)`: calls each factory in turn — `createStageModule()`, `createDanmakuModule()` and so on — and moves the returned `std::unique_ptr<EditorModule>` into `registry.addModule()`.
- Its declaration lives in `designer/framework/module/BuiltinModules.hpp`; `ModuleRegistry::registerBuiltinModules()` calls it internally.
- The comment on the registration order says "mirrors the toolbar order", but the real display order is decided by `EditorModule::order()`: `ModuleRegistry::initializeAll()` sorts by ascending `order()`, and breaks ties by `id()` string comparison.

```cpp
if (auto module = createStoryModule()) registry.addModule(std::move(module));
if (auto module = createCharacterModule()) registry.addModule(std::move(module));
...
if (auto module = createConfigModule()) registry.addModule(std::move(module));
```

**How it works**: application startup → `ModuleRegistry::registerBuiltinModules()` → `registerBuiltinModulesImpl()` → each factory `make_unique<XxxModule>()` → `addModule()` stores it and emits the `moduleAdded` signal (the main window builds its module switcher from it) → `initializeAll(context)` sorts by `order()` and calls `initialize(context)` on each.

**How it connects**: above it are `framework/module/ModuleRegistry.hpp` and `EditorModule.hpp`; below it are the `createXxxModule()` factories exposed by every module header. **Beginner note**: this is the most direct illustration of dependency inversion in the project: the framework defines interfaces, the modules implement them, and the assembly code lives on the module side. A new module therefore needs no framework change at all.

#### `designer/framework/module/EditorModule.hpp` and `ModuleRegistry` — the contract every module follows

`EditorModule` is a pure abstract base class. It says that a feature editor must provide at least:

| Category | Interface | Meaning |
|---|---|---|
| Identity | `id()`, `titleKey()`, `iconText()`, `order()` | id for routing and settings; `titleKey` is an i18n key; `iconText` is the short switcher label; `order` decides position |
| Lifecycle | `initialize(EditorContext&)`, `shutdown()`, `retranslate()` | initialise once, release resources on shutdown, refresh every visible string on a language change |
| Document routing | `documentTypes()`, `openDocument(type, id)` | declare which document types it edits; receive open requests |
| Docks | `inspectorWidget()`, `timelineWidget()`, `extraPanelWidget()` plus three title keys | return module-owned widgets; the main window reparents them |
| Actions | `moduleActions()` | returns a list of `QAction*` for the shell's Tools menu |
| Canvas | `previewScene()` | returns a `PreviewScene*` driven by the single Vulkan canvas |
| Activation / project | `onActivated()`, `onDeactivated()`, `onProjectOpened()`, `onProjectClosed()`, `onProjectSaved()` | state hooks |
| Dirty state | `hasUnsavedChanges()`, `saveCurrentDocument()`, `currentDocumentName()` | supports File > Save, Save All and close confirmation |

`EditorContext` is a service bundle: `window`, `project`, `assets`, `canvas`, `documents`, `shortcuts`, `i18n`, `settings`, `theme`, `modules`, `builder`, `validation`, plus three callbacks `status`, `error` and `executeAction`. Modules reach it through the protected `context()`; they never look up a global singleton themselves.

`ModuleRegistry` is the registry and dispatcher: `addModule()` collects modules; `initializeAll()` sorts and initialises them; `shutdownAll()` closes them in reverse; `moduleForDocument(type)` finds a document's owning module; `openDocument(type, id)` performs the "project-tree click → correct editor" routing; `hasUnsavedChanges()/saveAll()` support global saving; `retranslateAll()` calls every module on a language change; `setActiveModule()` keeps the active module.

**Beginner note**: after reading this table, look back at the six `.hpp` files in this part. They are all just filling in the blanks: `order()`, `documentTypes()`, `inspectorWidget()`, `saveCurrentDocument()` repeat in every module — that repetition is the interface at work.

#### `designer/MODULE_GUIDE.md` — the module authoring guide (240 lines)

**What problem it solves**: there is more than one module. Without shared conventions, ten editors would be written in ten different styles. This guide is "the contract between module authors and the framework", covering interfaces, the canvas, data, internationalisation, shortcuts, building and quality.

**Key pieces** (following the guide's own chapters):
1. **What a module is**: each feature editor is one `EditorModule` subclass; the opening of the guide lists what the ten modules are responsible for (stage, danmaku, screens, story, character, background, audio, fonts, config, bullet).
2. **Required interfaces**: a complete class skeleton (`id/titleKey/iconText/order`, `initialize`, `retranslate`, `documentTypes`, `openDocument`, three dock widgets, actions, preview, lifecycle, dirty state) plus rules: `initialize()` runs once after the main window exists; dock widgets are module-owned, created once and never deleted, reparented by the main window, created with `context.window` as parent; `retranslate()` rebuilds every visible string on each language switch; `openDocument()` must load the document into the editing state, reset its preview and return true; edits must call `markDirty`; the `createXxxModule()` factory is declared in the module header and wired centrally by `BuiltinModules.cpp`.
3. **Preview scenes and the single canvas**: the Designer has exactly one Vulkan surface; a module must not create a window, surface or renderer but implements `PreviewScene` and delegates drawing to the engine preview classes. `seek(tick)` must be deterministic; `logicalSize()` returns the authored logical resolution; after structural document changes call `refreshProject()`; all drawing happens inside the canvas frame, never call `Renderer2D` from a widget's `paintEvent`.
4. **Data and persistence**: the engine `ContentDatabase` (owned by `Project`) is the single source of truth, loaded from `<project>/Content/**/*.json`; use `findXxx(id)` for mutable documents; call `markDirty` after editing; save with `saveContentDocument()`; create/delete with `createContentDocument()` / `deleteContentDocument()`; usage information with `assets->usagesOf()`; call `refreshProject()` after structural changes; undo uses `QUndoStack` plus a snapshot command template, and continuous drags must be coalesced into one step.
5. **i18n rules**: every visible string goes through `context.i18n->tr("key", "English fallback")`; keys use `<module>.<area>.<name>`; do not translate content ids, file names or JSON keys; `retranslate()` must cover at least dock titles, labels, buttons, combo items, table headers, tooltips and action texts; the five supported languages are en, zh-CN, zh-TW, ja and ko.
6. **Shortcuts / actions**: define with `context.shortcuts->defineAction(id, category, titleKey, default key, description key)`, get the `QAction` with `ensureAction(id, this)` and connect it; use the `tools` category for module commands; return actions from `moduleActions()`; never hard-code shortcuts inside widgets.
7. **Reusable widgets**: prefer `framework/widgets/PropertyGrid.hpp` (sectioned property rows), `TimelineWidget` + `TimelineModel` (multi-track timeline), `ColorButton` and `Vector2Edit`; if a widget has not landed yet, use plain Qt layout widgets and switch later.
8. **Building and verifying**: gives the superproject CMake + Ninja commands, how to run the build output, and the `QT_QPA_PLATFORM=offscreen` headless smoke-test hint; the build is CMake-glob based, so new `.cpp` files are picked up automatically (an old Ninja needs a cmake re-run); it also explains a single-file syntax check using the compile database.
9. **Quality bar**: C++17, Qt 6.12 Widgets, no exceptions for control flow, no raw `new` without a parent, warning-clean builds; editors must be **functional**, not mockups: selecting a document must populate the inspector and the canvas, edits must persist through the ContentDatabase, and the module must survive a project reload; handle "no project", "document missing" and "invalid reference" without crashing, and re-fetch documents by id after structural changes so no pointers dangle; one widget class per file, each file preferably under about 800 lines.

**How it works** (the order the guide recommends for a new module):
1. Create `XxxModule.hpp/.cpp` under `designer/modules/<name>/`, implement `EditorModule` and export `createXxxModule()`.
2. Write the inspector widget (prefer `PropertyGrid`), following "edit → change the document → `markDirty` → emit a signal".
3. Implement `PreviewScene`: `onAttached` takes the services, `logicalSize` returns the authored resolution, `draw` delegates to the engine, `seek/advance` drive time deterministically.
4. Define the actions with `ShortcutManager` and add them to `moduleActions()`.
5. Implement `openDocument` / `saveCurrentDocument` / `hasUnsavedChanges` / `currentDocumentName`.
6. Add one registration line in `BuiltinModules.cpp` (the guide notes that file is wired by the maintainer; module authors do not edit it directly).
7. Build with the guide's commands, run the headless smoke test, and check that the i18n fallback strings are complete.

**How it connects**: the guide constrains exactly how the six modules in this part are implemented — `StoryModule::defineActions()` corresponds to rule 6, `CharacterPreviewScene`'s hand drawing to rule 3, each inspector's `applyEdit()` to rule 4, and `retranslate()` to rule 5. Reading the guide next to any module in this part lets you see both "the rule" and "how the rule lands in code".

**Beginner note**: the best way to use the guide is in reverse: read one module first (for example `background`, the smallest complete one in this section), then come back and check the guide line by line, seeing which code each rule maps to. Re-read rules 4 and 5 afterwards and you will see that "single source of truth" and "ids are never translated" run through the whole Designer.

**Recap**:
- `BuiltinModules.cpp` is the single assembly point: factory functions → `ModuleRegistry::addModule()` → the framework sorts by `order()` and initialises.
- `EditorModule` defines the eight interface groups a module must implement; `EditorContext` is the service bundle reached through `context()`.
- `ModuleRegistry` handles registration, ordering, document routing, global saving, language switching and the active module.
- `MODULE_GUIDE.md` is the module author's contract: interfaces, the single canvas, persistence, i18n, shortcuts, building and quality.
- The six modules in this part all follow the same pattern: the module owns state, widgets emit signals, inspectors route edits through `applyEdit`, previews only read document values, and errors are reported as status strings.


### 6.30 `designer/tests`: unit tests that insure the framework

**In this chapter**: this section answers two questions: how a project without a third-party test framework writes its own tests, and what each of these ten test files protects. After reading it you should be able to read any test and add one for your own change.

`designer/tests` holds ten files and 66 `TEST(...)` cases. They open no windows, touch no network and use no timers, so a full run takes only a few seconds. The test target `vstg_designer_tests` is built separately by `designer/CMakeLists.txt`, links only the few framework source files it needs, and is registered with `ctest` through `add_test()`.

| File | Lines | Role |
|---|---|---|
| `TestHarness.hpp` | 211 | Dependency-free test framework: `TEST` macro, assertions, registry declarations |
| `TestMain.cpp` | 261 | Test process entry point: isolates the environment, runs every case, prints the report |
| `TestCanvasGeometry.cpp` | 133 | Canvas content scaling and the timeline playhead (5 tests) |
| `TestExpression.cpp` | 754 | Math expression interpreter (15 tests) |
| `TestI18n.cpp` | 713 | Language manager and the five translation catalogs (10 tests) |
| `TestShortcuts.cpp` | 495 | Shortcut manager (11 tests) |
| `TestSettings.cpp` | 462 | Editor settings persistence (10 tests) |
| `TestTheme.cpp` | 230 | Themes and `QPalette` (6 tests) |
| `TestProjectFolder.cpp` | 151 | Safety contract of deleting a project folder (6 tests) |
| `TestMarkdown.cpp` | 77 | Markdown anchors for the help manual (3 tests) |

#### `TestHarness.hpp` — a minimal test framework (211 lines)

**What problem it solves**: the repository has not adopted Catch2 or GoogleTest, yet a Qt test still needs to register cases, compare values, print `file:line` and decide the process exit code. This 211-line header does all of that with no extra dependency.

**Key pieces**:

- `TestCase` (name plus function pointer) and `Registrar` — `TEST(name)` expands into a `Registrar` static object, so registration happens before `main()`; `registry()` returns a function-local static `std::vector<TestCase>&`, which guarantees one registry across translation units.
- The `EXPECT` family (`EXPECT`, `EXPECT_TRUE/FALSE`, `EXPECT_EQ/NE/NEAR`) records a failure and keeps going; the `CHECK` family records a failure and returns immediately, for checks that later assertions depend on.
- `WARN` records a "known framework defect": a warning by default, a failure when `VSTG_DESIGNER_TESTS_STRICT=1`. `NOTE` prints information and never fails.
- `describe()` renders `QString`, `QStringList`, `QJsonObject`, `QJsonArray`, booleans, enums and arithmetic types into readable text; anything else degrades to `"<value>"` so printing can never break compilation.
- `checkCondition()` and `checkNear()` are only declared here; the implementation lives in `TestMain.cpp`, keeping assertion logic and runner state in one place.

**How it works**: `TEST` defines both the function and the registering object:

```cpp
#define TEST(name) \
    static void VSTG_TEST_DETAIL_CONCAT(vstgTest_, name)(); \
    [[maybe_unused]] static const ::vstg_test::Registrar \
        VSTG_TEST_DETAIL_CONCAT(vstgTestRegistrar_, name)(#name, &VSTG_TEST_DETAIL_CONCAT(vstgTest_, name)); \
    static void VSTG_TEST_DETAIL_CONCAT(vstgTest_, name)()
```

(`VSTG_TEST_DETAIL_CONCAT` is a two-level `##` macro whose only job is to paste identifiers into a legal function name.) The assertion path is: `EXPECT` → `checkCondition(__FILE__, __LINE__, ...)` → `recordFailure()` on failure → `endTest()` summarises when the case ends.

**How it connects**: every test `.cpp` includes it; the functions it declares are implemented in `TestMain.cpp`; all `tests/*.cpp` are compiled into the test target.

**Beginner note**: this is a good sample for learning C++ macros, static initialisation and templates. The `do { ... } while (false)` idiom in `CHECK` lets the macro be used safely inside an `if`.

#### `TestMain.cpp` — process entry point and runner (261 lines)

**What problem it solves**: the classes under test need a real `QApplication` (`QAction`, `QPalette` and `QStyle` depend on it), but a test machine may have no display. The settings tests read and write a configuration file, which must never overwrite the developer's real settings, and two test processes running in parallel must not disturb each other.

**Key pieces**:

- `main()` — sets up a headless environment, creates the `QApplication`, runs the cases, prints the summary, cleans up and returns the exit code.
- `State` — process-wide state: failure list, warning list, assertion count, strict-mode flag.
- `recordFailure/recordWarning/recordNote` — three kinds of records; in strict mode `recordWarning` becomes a failure prefixed with `[known framework defect]`.
- `checkCondition/checkNear` — the assertion implementations; `checkNear` compares floating point values with an absolute tolerance.
- `matchesFilters()` — treats command-line arguments as substring filters, so `vstg_designer_tests expression i18n` runs only cases whose names contain either word.

**How it works**: isolation must happen before any Qt platform code:

```cpp
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication::setOrganizationName(QStringLiteral("VSTG"));
    QCoreApplication::setApplicationName(
        QStringLiteral("VulkanSTG_Designer_Tests_%1").arg(QCoreApplication::applicationPid()));
    QStandardPaths::setTestModeEnabled(true);
    QApplication application(argc, argv);
```

1. Force the offscreen platform; set the organisation name and a per-process application name, then enable `QStandardPaths` test mode so configuration goes to the `qttest` directory under the system temp area.
2. Check `settingsPath.contains("qttest")`. If isolation is inactive the runner prints a warning and the on-disk tests refuse to run.
3. Read `VSTG_DESIGNER_TESTS_STRICT` and delete a settings file left behind by an earlier aborted run.
4. Run each case: print `[ RUN ]`, wrap the call in `try/catch` for `std::exception` and `...`, then call `endTest()`.
5. Print `[ SUMMARY ]`/`[ RESULT ]`, remove the settings file and directory, and return `0` (all passed), `1` (failures) or `2` (the filter matched nothing, so an empty CI run is not mistaken for success).

**How it connects**: `TestSettings.cpp` and `TestShortcuts.cpp` rely on its path isolation and cleanup; `designer/CMakeLists.txt` registers the executable with `add_test()`.

**Beginner note**: `setApplicationName()` and `setTestModeEnabled()` must be called before `QApplication` is constructed, otherwise Qt has already cached the old values. This is typical order-sensitive Qt code.

#### `TestCanvasGeometry.cpp` — canvas scaling and the timeline playhead (133 lines, 5 tests)

**What problem it solves**: the preview canvas simulates the player's resolution. A 1280×720 layout viewed at 1920×1080 must scale by 1.5 and fill the frame instead of sitting in the top-left corner. And the timeline playhead needs sub-tick positions so playback looks continuous rather than stepping once per tick.

**Key pieces**: `computeContentTransform()` (from `framework/canvas/CanvasGeometry.hpp`) takes the content size, the frame size and a `ContentScaling` mode (`Letterbox`, `Stretch`, `IntegerScale`) and returns `scale`/`offset`. `TimelineModel`/`TimelineWidget` own the tracks, length and playhead.

The five tests pin down: an identity transform when no simulated resolution is set; 1280×720 → 1920×1080 scaling by 1.5 with content corners on frame corners; 16:9 content in a 4:3 frame scaled by 0.75 and centred vertically (offset 90); `Stretch` and `IntegerScale` (rounding up to 1× and centring, keeping 0.75 when scaling down); and the playhead's sub-tick fraction, clamping and exact final value.

```cpp
    view.setPlayhead(120, 0.5);
    EXPECT_EQ(120, view.playhead());
    EXPECT_NEAR(120.5, view.playheadPosition(), 1e-9);
```

`playhead()` is the integer tick; `playheadPosition()` is the continuous position with a fraction.

**How it connects**: it includes `framework/canvas/CanvasGeometry.hpp` and the two timeline headers from `framework/widgets`; the test target only additionally compiles `TimelineWidget.cpp`, so no Vulkan is needed.

**Beginner note**: tolerances such as `1e-6` and `1e-9` are the standard way to compare floating point values; never use `==` for floats.

#### `TestExpression.cpp` — the math expression interpreter (754 lines, 15 tests)

**What problem it solves**: bullet motion, the curve editor and screen animation can all be written as math expressions. Those expressions must be interpreted, translated to C++ and converted from LaTeX. This is the largest test file in the project and doubles as living documentation of the interpreter.

**Key pieces**: `Expression` offers `compile(source, &error)`, `compileLatex()`, `valid()/error()`, `at(t)`/`evaluate(ctx)`, `toCpp()` and `variables()`; `EvalContext` supplies values for `t`, `tick`, `speed` and friends. The helpers at the top (`expectValueAt`, `expectInvalidAt`, `expectLatexLoweringAt`, `expectLatexValueAt`) are wrapped in `EXPECT_VALUE`, `EXPECT_INVALID`, `EXPECT_LATEX` and similar macros, so most lines in the 15 tests are one assertion each.

The groups are: constants and number formats (including right-associative `^` and unary minus precedence), arithmetic precedence, comparisons and logic, ternary and `if()`, the function library (26 functions), variables and context, invalid input, LaTeX lowering/compiling/unsupported syntax, C++ emission, copy/move semantics, self-test and reflection, and non-finite values and division by zero.

Known defects are reported as `WARN` rather than failing, so the rest of the suite keeps running:

```cpp
    const Expression modulo = Expression::compile("t % 2");
    CHECK(modulo.valid());
    if (modulo.toCpp().find("fmod") == std::string::npos)
    {
        WARN("toCpp() emits the raw '%' operator for double operands (invalid C++): '" + modulo.toCpp() + "'");
    }
```

Division by zero and non-finite results have a defined answer, so NaN never leaks into the canvas preview:

```cpp
    EXPECT_VALUE("1 / 0", 0.0);
    EXPECT_VALUE("0 / 0", 0.0);
    EXPECT_VALUE("exp(1000)", 0.0);
```

`expression_self_test_and_reflection` also pins the public surface: `knownVariables()` has exactly 13 entries, `knownFunctions()` exactly 26, and `selfTest()` must return an empty string.

**How it connects**: it includes `framework/mathexpr/Expression.hpp`; the test target explicitly compiles `Expression.cpp`; strict-mode upgrading of `WARN` is handled by `TestMain.cpp`.

**Beginner note**: read the helper functions and macros at the top before the cases — the remaining 700 lines are almost tabular data.

#### `TestI18n.cpp` — language manager and translation catalogs (713 lines, 10 tests)

**What problem it solves**: the UI supports five languages and the translations live in JSON catalogs. This file protects two things at once: the API behaviour of `LanguageManager`, and the structural quality of the catalog files themselves (key coverage, no empty translations, `%1` placeholders not mangled).

**Key pieces**:

- `Catalog`/`loadCatalog()` — reads one catalog with up to three attempts and 25 ms pauses, because the generator may be rewriting the file; one torn read must not count as a test failure.
- `countTopLevelKeyLines()` — counts lines starting with two spaces and a quote, catching duplicate keys (`QJsonDocument` silently keeps the last duplicate).
- `formatTokens()` — finds numbered placeholders with the regex `%[0-9]`; `identityKeys()`/`catalogOnlyKeys()` split English keys into "value equals key" and "catalog-only" entries.

The ten tests work on two layers. API layer: `availableLanguages()` returns exactly `en, zh-CN, zh-TW, ja, ko`; `setLocale()` normalises input and emits the signal; `translate()` looks up the active locale, then English, then any authored value. File layer: all five catalogs exist, every value is a string, there are no empty values, each locale covers the English source keys, numbered placeholders match English, and non-English catalogs may not blank a translation. One design rule matters: module titles are not translated through hand-written `module.stage.title` keys but by using the English label (`Stage Editor`) as the lookup key, and the test verifies that path while only noting the absence of manual keys.

```cpp
        for (int attempt = 0; attempt < 3; ++attempt)
        {
            catalog = Catalog{};
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) { catalog.error = ...; }
            ...
            if (attempt < 2) QThread::msleep(25);
        }
```

**How it connects**: it includes `framework/i18n/LanguageManager.hpp` and relies on the compile definition `VSTG_DESIGNER_I18N_DIR` to read the five JSON files from the source tree; in the application, `LanguageManager` reads the `:/i18n/<code>.json` resources instead.

**Beginner note**: this file shows that tests protect data as well as code. Read the helper functions first, then the API cases, then the catalog cases.

#### `TestShortcuts.cpp` — the shortcut manager (495 lines, 11 tests)

**What problem it solves**: shortcuts form a chain — command id, default keys, user customisation, conflict checking, persistence. If any link breaks, Ctrl+S may trigger the wrong action.

**Key pieces**: `Fixture` combines `EditorSettings`, `LanguageManager` and a `ShortcutManager` with the standard actions registered; `SettingsFileGuard` deletes the settings file on construction and destruction; `portable()` compares keys in `QKeySequence::PortableText`, so Cmd on macOS versus Ctrl on Windows cannot invalidate an assertion.

The eleven tests cover: registration and grouping of 54 standard actions (`file` 8, `edit` 9, `view` 13, `playback` 7, `project` 9, `tools` 5, `help` 3); `ensureAction()` creating actions on demand and being idempotent; display text and primary key; `setShortcut()` applying and persisting; conflicts rejected while the old binding survives; `clearShortcuts()`/`resetAction()`/`resetAll()`; custom actions; a load-from-settings round trip; conflicts still found after manual settings edits; and unknown action ids.

```cpp
    EXPECT_EQ(defaultsOf(QStringLiteral("file.save")), QStringList{QStringLiteral("Ctrl+S")});
    EXPECT_EQ(defaultsOf(QStringLiteral("tools.shortcutEditor")),
              QStringList{QStringLiteral("Ctrl+K, Ctrl+S")});
```

The second line shows the multi-chord convention: press Ctrl+K then Ctrl+S, stored as one portable sequence string.

**How it connects**: it includes `ShortcutManager.hpp`, `EditorSettings.hpp` and `LanguageManager.hpp`; the test target explicitly compiles the first two `.cpp` files.

**Beginner note**: `portable()` is the key to understanding why one physical key has different names on different systems; `QStringLiteral` avoids runtime string construction.

#### `TestSettings.cpp` — settings persistence (462 lines, 10 tests)

**What problem it solves**: language, theme, canvas options, build preset and the recent-project list are saved as JSON and restored on the next start. This file validates defaults, in-memory access, the disk round trip, forward compatibility and "restore defaults".

**Key pieces**: `SettingsFileGuard` (RAII file removal), `writeSettingsFile()`/`readSettingsFile()` (build a partial configuration, inspect the written structure) and `makeRecentPaths()`. The ten tests cover: defaults without a file; every setter/getter; recent projects deduplicated and capped at 12; module state and shortcut overrides; the `changed` signal (setting the same value emits nothing); save/load round trip; loading merges defaults and preserves unknown fields; invalid JSON is ignored; a clean instance writes nothing (and a reload followed by save leaves the modification time unchanged); and `restoreDefaults()`.

```cpp
    EditorSettings settings;
    settings.load();
    EXPECT_EQ(settings.language(), QStringLiteral("ja"));
    EXPECT_TRUE(settings.canvasGrid());
    EXPECT_EQ(settings.theme(), QStringLiteral("dark"));
```

The last line illustrates "a partial file only overrides the keys it mentions": the language comes from the file, the theme falls back to the default `dark`. The saved file has a `designer` root object with `general`, `canvas`, `build` and other groups; `restoreDefaults()` resets preferences only, while language and recent projects are user data and survive.

**How it connects**: it includes `EditorSettings.hpp`; path isolation comes from `TestMain.cpp`; `TestShortcuts.cpp` reuses the same guard pattern.

**Beginner note**: `SettingsFileGuard` is a textbook RAII use: cleanup lives in the destructor, so a failing assertion cannot leave files behind.

#### `TestTheme.cpp` — themes and the system palette (230 lines, 6 tests)

**What problem it solves**: the editor has dark and light themes, each exposing 17 semantic colour roles. Custom-painted widgets read the roles while standard widgets read the system palette through `QPalette`. The tests ensure both themes are complete, distinguishable and correctly installed into `QApplication`.

**Key pieces**: `kRoles` lists all 17 `ThemeColorRole` values and every test confirms they are valid `QColor`s. The six tests cover: dark is the default, its window luminance is neither near-black nor light, and distinct roles have distinct colours; switching theme emits `themeChanged` once and `QPalette::Window` follows; unknown names (`neon`, empty string, wrong-case `Light`) fall back to dark; `QPalette::Window/Base/WindowText/Highlight/Button` map to `Window/Surface/Text/Accent/SurfaceAlt`; `withAlpha()` changes only the alpha channel; applying a theme installs the `fusion` style and re-applying still emits.

```cpp
    EXPECT_EQ(palette.color(QPalette::Window).name(),
              theme.color(ThemeColorRole::Window).name());
    EXPECT_EQ(palette.color(QPalette::Base).name(),
              theme.color(ThemeColorRole::Surface).name());
```

`name()` returns a `#rrggbb` string, so comparing it compares the colour value.

**How it connects**: it includes `ThemeManager.hpp`; the test target explicitly compiles `ThemeManager.cpp`; when applying a theme, `ThemeManager` loads `:/themes/<name>.qss`, so this test and the theme files in 6.31 are two sides of the same feature.

**Beginner note**: `QPalette` is Qt's "system colour table". Custom widgets should read `ThemeManager` roles, standard widgets follow `QPalette`, and the tests verify both paths so they cannot drift apart.

#### `TestMarkdown.cpp` — Markdown rendering for the help manual (77 lines, 3 tests)

**What problem it solves**: the help centre renders `docs/OPERATION_MANUAL.md` and builds a clickable table of contents from the headings. The links are hand-written as `](#1-产品简介)`, so the heading-to-anchor rule must match GitHub's or the links do nothing.

**Key pieces**: `slugify()` turns a heading into an anchor (`1. 产品简介` → `1-产品简介`, `8.1 关卡编辑器 Stage` → `81-关卡编辑器-stage`, `Getting Started!` → `getting-started`); `render()` returns a `MarkdownDocument` with `headings`, `plainTitle` and `html`. The three tests cover: the four slug rules; duplicate headings get a `-1` suffix and a `#` inside a fenced code block is not a heading; and, when the manual exists, every `](#...)` link has a matching `<a name="...">` (if the manual is absent the test records a `NOTE` and returns).

```cpp
    EXPECT_EQ(QStringLiteral("1-产品简介"), slugify(QStringLiteral("1. 产品简介")));
    EXPECT_EQ(QStringLiteral("81-关卡编辑器-stage"), slugify(QStringLiteral("8.1 关卡编辑器 Stage")));
```

**How it connects**: it includes `app/dialogs/MarkdownDocument.hpp`; the test target explicitly compiles `MarkdownDocument.cpp`; the manual path is built from the compile definition `VSTG_DESIGNER_SOURCE_DIR` plus `../docs/OPERATION_MANUAL.md`.

**Beginner note**: this is a "test depends on real documentation" example — after editing the manual, run the test and broken anchors show up early.

#### `TestProjectFolder.cpp` — the delete-project safety contract (151 lines, 6 tests)

**What problem it solves**: the launcher's "Delete Project" is the only Designer code path that recursively deletes a user directory, so a mistake means data loss. The tests treat it as a safety contract: removable folders are fully removed, and everything else is refused.

**Key pieces**: `writeFile()`/`makeProjectTree()` create a miniature project inside a `QTemporaryDir` (manifest, nested content, `.git/config`, `.DS_Store`, `vendor/` files, an empty `Builds/debug/bin`). The six tests cover: a successful delete removes the folder while the parent survives; a manifest path or a path with a trailing separator is accepted; an already-missing folder counts as success (cleaning stale recent projects); a plain folder without a manifest is never deleted; a symlink root is refused (non-Windows builds only); and the filesystem root, the home directory and the current working directory are refused.

```cpp
    QString error;
    EXPECT_FALSE(vstg::designer::deleteProjectFolder(folder, &error));
    EXPECT_FALSE(error.isEmpty());
    // A folder without project.vstg.json is never removed.
    EXPECT_TRUE(QFileInfo::exists(folder + QStringLiteral("/notes.txt")));
```

**How it connects**: it includes `framework/project/ProjectFolder.hpp`; the test target explicitly compiles `ProjectFolder.cpp`; the launcher's delete button calls the same function.

**Beginner note**: `QTemporaryDir` is the standard tool for tests that touch the file system, and `#ifndef Q_OS_WIN` shows how to write platform-specific tests.

#### How the test target is assembled

Tests are not part of the Designer's default build; they are a separate executable controlled by the option `VSTG_DESIGNER_BUILD_TESTS` (default `ON`). `designer/CMakeLists.txt` collects the sources with `file(GLOB ... tests/*.cpp)` and creates the target with `qt_add_executable(vstg_designer_tests ...)`; the target links only the few `.cpp` files under test plus `Qt6::Core/Gui/Widgets`, and `add_test()` registers it with `ctest` (run it alone with `ctest -R vstg_designer_tests`). Two compile definitions pass the source paths to the tests: `VSTG_DESIGNER_SOURCE_DIR` and `VSTG_DESIGNER_I18N_DIR`. The trade-off is that a newly tested source file must be added to the target list by hand.

**Recap**:

- `TestHarness.hpp` + `TestMain.cpp` implement a dependency-free framework in about 470 lines: static registration, `EXPECT`/`CHECK` failure semantics, and `WARN`/`NOTE` non-failing records.
- The environment is isolated with the offscreen platform, `QStandardPaths` test mode and a per-process application name, so real user configuration is never touched.
- The ten files contain 66 cases covering canvas geometry, expressions, translation catalogs, shortcuts, settings, themes, Markdown and folder deletion.
- The tests protect both code and data: catalog structure, manual anchors and the default configuration are all in scope.
- Known defects are recorded as `WARN` and can all be promoted to failures with `VSTG_DESIGNER_TESTS_STRICT=1`; the test target is not part of the default application build.

### 6.31 `resources`: translation catalogs, themes and the application icon

**In this chapter**: `designer/resources` contains no code, yet it decides what the application looks like and what language it speaks. This section explains the key/value structure of the five translation catalogs, the split between the dark and light QSS files, and how the Windows executable icon gets embedded.

The directory holds eight non-icon files (one Windows resource script, five translation catalogs and two themes) plus a set of icons. Five catalogs, two QSS files and thirteen icons are compiled into the executable by `designer/CMakeLists.txt` with `qt_add_resources()`, and at runtime they are read through virtual `:/` paths such as `:/i18n/en.json`. The benefit is that distribution needs only one binary; the price is that editing a translation or a style requires a rebuild.

| File | Lines / count | Role |
|---|---|---|
| `designer/resources/app.rc.in` | 7 | Windows icon resource script template; the absolute path is filled in at configure time |
| `designer/resources/i18n/en.json` | 1289 lines (1287 entries) | English source catalog; keys and values are identical (identity mapping) |
| `designer/resources/i18n/zh-CN.json` | 1289 lines (1287 entries) | Simplified Chinese translations |
| `designer/resources/i18n/zh-TW.json` | 1289 lines (1287 entries) | Traditional Chinese translations |
| `designer/resources/i18n/ja.json` | 1289 lines (1287 entries) | Japanese translations |
| `designer/resources/i18n/ko.json` | 1289 lines (1287 entries) | Korean translations |
| `designer/resources/themes/dark.qss` | 808 lines (131 rules) | Dark theme stylesheet |
| `designer/resources/themes/light.qss` | 802 lines (131 rules) | Light theme stylesheet |
| `designer/resources/icons/` | 15 files (13 SVG + `app.png` + `app.ico`) | Check/radio/arrow glyphs, launcher icons, application icon |

#### The catalog format: English source text as the key

**What problem it solves**: UI text is scattered across hundreds of `.cpp` files. If every string needed a hand-made key such as `dialog.about.title`, the code author would maintain two names per string; keying on the English text lets code write `tr("Save failed")` directly. The project chose the latter: **a catalog key is the English source text**, which makes `en.json` an identity catalog where value equals key.

**Key pieces**:

- Key: one English source string, possibly containing spaces, punctuation, `%1`/`%2` numbered placeholders and `\n` escapes, up to a full dialog sentence. Value: the translation in the target language.
- Ten exception keys (`module.short.stage`, `module.short.danmaku` … `module.short.bullet`): catalog-only keys whose values are the short labels of the editor's module rail (`STG`/`DAN`/`UI` in English, `关卡`/`弹幕`/`界面` in Chinese). Code builds these key names dynamically, so the extractor cannot find them and the generator writes them by hand.
- Fixed file format: a JSON object, keys sorted, two-space indent, UTF-8 (Chinese/Japanese/Korean are not escaped to `\uXXXX`) and a trailing newline. This keeps diffs stable and lets tests check the file line by line.

Three real entries (from `en.json` and `zh-CN.json`):

```json
  "Create Project": "创建项目",
  "%1  ·  %2 layer(s)": "%1  ·  %2 layer(s)",
  "module.short.stage": "关卡",
```

The first is ordinary text; the second shows a key with numbered placeholders — its translation must keep `%1` and `%2` in the same order or the assembled sentence is wrong (`TestI18n.cpp` compares the placeholder sequence); the third is a catalog-only key.

**How it works**: the catalog is not hand-written. `scripts/extract_i18n.py` scans the sources and generates it (see 6.32), and translators only edit the non-English files. At runtime `LanguageManager` loads `:/i18n/<code>.json` into a hash map, so `tr(key, fallback)` and `QObject::tr()` query the same table and fall back to English. During development, if the resources have not been recompiled, the `VSTG_DESIGNER_I18N_DIR` branch in `LanguageManager.cpp` reads the source directory directly.

**How it connects**: `framework/i18n/LanguageManager` loads and looks up; `TestI18n.cpp` checks structure; `extract_i18n.py` generates; `qt_add_resources` packages.

**Beginner note**: do not edit `en.json` as if it were "English translations" — it is the source-text list, so changing it rekeys every language. To change English wording, edit the string in the sources and rerun the generator.

#### `dark.qss` and `light.qss`: two mirrored stylesheets

**What problem it solves**: Qt's default look differs a lot from the design. QSS (Qt Style Sheets) rewrites widget appearance with CSS-like syntax. The two files are the dark and light themes, mapped role for role so switching themes does not shift the layout.

**Key pieces**:

- 131 rules each, covering `QMainWindow`, `QMenuBar`, `QMenu`, `QToolBar`, `QDockWidget`, `QTabBar`, `QTreeView`, `QTableView`, `QSplitter`, `QScrollBar`, `QLineEdit`, `QPushButton`, `QCheckBox`, `QRadioButton`, `QComboBox` and other common widgets.
- The dark file's comment states the design rules: no pure-black backgrounds or pure-white text; surfaces rise in small steps from `#2b2c2f` (window) to `#303134` (panel) to `#37393d` (raised); borders are 1-pixel low-contrast `#3f4146` lines; selection is muted slate blue rather than a saturated colour.
- The light file mirrors it role for role: window `#e9eaec`, text `#2c2d30`, selection `#b9cbdb`, with the same structural rules.
- Icons referenced from QSS: `chevron-down.svg`/`chevron-up.svg` (combo arrows), `check.svg` (check box), `dash.svg` (tri-state box) and `radio-dot.svg` (radio button). That is why `designer/CMakeLists.txt` must link `Qt6::Svg` and include these SVGs in the resources.

```css
QWidget {
    color: #d9dadd;
    selection-background-color: #3d4d5f;
    selection-color: #e3e6ea;
}
```

This is the global rule in `dark.qss`; the light file uses `#2c2d30`, `#b9cbdb` and `#1f2933` in the same place.

**How it works**: `ThemeManager::apply(app, name)` validates the name (unknown names fall back to `dark`), calls `app.setStyle("fusion")`, sets the 17 colour roles on `QPalette`, and finally reads `:/themes/<name>.qss` and calls `app.setStyleSheet(...)`. Colours therefore have two sources: `QPalette` for standard widgets and QSS for detailed appearance, with equal values but different responsibilities.

**How it connects**: `ThemeManager` loads and applies; `TestTheme.cpp` verifies the palette matches the roles after loading; `qt_add_resources` compiles both `.qss` files into the binary and treats them as build dependencies.

**Beginner note**: when tuning colours, change the QSS and the `ThemeManager` role values together; otherwise standard widgets and custom-painted widgets look like two different applications.

#### `app.rc.in` and the icon resources

**What problem it solves**: on Windows, the icon shown in Explorer and the taskbar must be compiled into the PE resource section; it cannot be loaded at runtime like a Qt window icon. `app.rc.in` is the resource-script template into which the `.ico` path is substituted before handing it to the resource compiler.

**Key pieces**:

- Only one meaningful line: `IDI_APPICON ICON "@VSTG_DESIGNER_APP_ICON_ICO@"`; `@...@` is a CMake `configure_file(... @ONLY)` placeholder.
- `designer/CMakeLists.txt` only enables this on `WIN32`: `enable_language(RC)`, set the icon path, generate `vstg_designer_icon.rc` with `configure_file()`, and add it to the `vstg_designer` sources.
- MinGW has a special branch: `windres` passes its preprocessor command line to the shell without quoting, so a path containing spaces (for example a CLion-bundled MinGW under `E:/Software/JetBrains/CLion <version>/...`) fails. CMake therefore invokes `windres -O coff --use-temp-file` separately to produce an `.obj` and links it through the `EXTERNAL_OBJECT` property.
- The icon set: `app.png` is the 256×256 Qt window icon (used by `designer/app/main.cpp` and `LauncherWindow.cpp`); `app.ico` is the Windows executable icon; `check`, `dash`, `radio-dot` and the chevrons are referenced by QSS; `folder.svg` is used by `framework/widgets/PathActions.cpp`; the six `launcher-*.svg` files are the launcher icons, tinted at runtime.
- `VulkanSD.svg` in the same directory is not listed in `qt_add_resources` and is referenced by no code; it is a leftover asset and never enters the binary.

```cmake
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc.in"
            "${CMAKE_CURRENT_BINARY_DIR}/vstg_designer_icon.rc" @ONLY)
```

**How it connects**: `scripts/make_app_icon.py` produces `app.png` and `app.ico` (see 6.32); `designer/CMakeLists.txt` owns resource configuration and the Windows branch; `LauncherWindow.cpp`, `PathActions.cpp` and the two QSS files reference the icons at runtime.

**Beginner note**: the `.in` suffix is the CMake convention for "a template processed by `configure_file`"; `@ONLY` means only `@VAR@` placeholders are replaced and `${VAR}` is left alone.

**Recap**:

- Translations, themes and icons are all compiled into the binary by `qt_add_resources` and read through `:/` virtual paths.
- The five JSON catalogs each hold 1287 keys; `en.json` is the identity English catalog and ten `module.short.*` keys are catalog-only.
- Translations must keep the `%1`/`%2` order; files are sorted, two-space indented UTF-8.
- Both themes have 131 rules and mirror each other role for role; colours come from both `QPalette` and QSS.
- `app.rc.in` is only used on Windows, where the absolute `app.ico` path is substituted; MinGW gets a separate `windres` call to avoid the space-in-path bug.

### 6.32 `scripts`: build, run, test and two Python generators

**In this chapter**: the repository's `scripts/` directory is the developer shortcut shelf. Three shell scripts hide the tedious CMake arguments, and two Python scripts handle one-off but reproducible jobs: generating the translation catalogs from source and generating the application icon. `extract_i18n.py` gets the deep dive.

These scripts serve development only and are never packaged into the application. They assume they are run from the repository root (each script `cd`s there first) and they fail loudly on errors.

| File | Lines | Role |
|---|---|---|
| `scripts/build.sh` | 39 | Configure and build the Designer (engine and toolchain included) |
| `scripts/run.sh` | 15 | Find the Vulkan loader and launch the Designer |
| `scripts/test.sh` | 26 | Run the engine tests, the toolchain tests and the catalog check |
| `scripts/extract_i18n.py` | 238 | Scan sources, generate `en.json` and sync the other four catalogs |
| `scripts/make_app_icon.py` | 118 | Draw and export `app.png` / `app.ico` with Pillow |

#### `scripts/build.sh` — the build entry point with defaults (39 lines)

**What problem it solves**: after installing Qt with Homebrew on macOS, every `cmake` invocation needs `-DCMAKE_PREFIX_PATH=$(brew --prefix qt)`; it is also easy to forget the build directory, the build type and whether reconfiguration is needed. The script fixes those defaults and still accepts extra arguments.

**Key pieces**:

- `set -euo pipefail` stops at the first failure; `cd "$(dirname "$0")/.."` always moves to the repository root.
- The first argument is `debug` or `release`, mapped to `Debug` and `RelWithDebInfo`; any other value prints usage and exits with code 2.
- `QT_PREFIX` wins if set; otherwise the script probes `/opt/homebrew/opt/qt`, `/usr/local/opt/qt` and `/opt/qt6`, and exits with code 1 if none exists.
- The build directory defaults to `build/<preset>` (override with `BUILD_DIR`); reconfiguration only happens when `CMakeCache.txt` is missing; the job count falls back to `sysctl`/`nproc` or 8; `"$@"` passes the remaining arguments to CMake.

```bash
build_dir="${BUILD_DIR:-build/$preset}"
if [[ ! -f "$build_dir/CMakeCache.txt" ]]; then
    cmake -S . -B "$build_dir" -G Ninja \
          -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
          -DCMAKE_BUILD_TYPE="$build_type" "$@"
fi
```

**How it connects**: it calls the root `CMakeLists.txt`; `scripts/run.sh` looks for the `build/debug/bin/vstg_designer` it produces; the quick start in `README.md` and `docs/` references it too.

**Beginner note**: `shift || true` handles "no argument was given" without tripping `set -e`.

#### `scripts/run.sh` — completing the Vulkan runtime before launch (15 lines)

**What problem it solves**: Qt's Vulkan integration on macOS needs the MoltenVK loader path (`QT_VULKAN_LIB`) explicitly; without it the application reports that Vulkan cannot be found. The script probes the usual locations and sets the variable before launching.

**Key pieces**: the first argument is the executable path (default `build/debug/bin/vstg_designer`); if it does not exist the script asks for a build and exits with code 1. When `QT_VULKAN_LIB` is unset it probes `/opt/homebrew/lib/libvulkan.1.dylib` and `/usr/local/lib/libvulkan.1.dylib`; finally `exec "$binary" "${@:2}"` replaces the shell with the binary and forwards the remaining arguments.

**How it connects**: it cooperates with `DesignerApplication::prepareVulkanEnvironment()` — the application finds the loader itself too, but setting it before launch is simpler.

**Beginner note**: `exec` delivers signals such as Ctrl+C directly to the target process; `"${@:2}"` forwards everything from the second argument onward.

#### `scripts/test.sh` — every automated check in one run (26 lines)

**What problem it solves**: CI or a pre-commit check must verify three things: the engine tests, the toolchain tests and the translation catalogs. Configuring and building two separate projects by hand is tedious.

**Key pieces**: the engine build directory defaults to `/tmp/vstg_engine_build` (override with `ENGINE_BUILD_DIR`) and is configured with `-DVSTG_BUILD_GLFW_BACKEND=ON -DVSTG_BUILD_AUDIO=ON -DVSTG_BUILD_TESTS=ON`, then run with `ctest --output-on-failure`; the toolchain build directory defaults to `/tmp/vstg_tc_build` (override with `TOOLCHAIN_BUILD_DIR`) and also runs `ctest`; finally `python3 scripts/extract_i18n.py --check` runs, and on success the script prints `all checks passed`.

```bash
echo "==> i18n catalogs"
python3 scripts/extract_i18n.py --check

echo "all checks passed"
```

Note that it runs the engine's and toolchain's own tests and does **not** build the Designer's `vstg_designer_tests` (that needs Qt); run that one separately from the root build directory with `ctest -R vstg_designer_tests`.

**How it connects**: it calls the CMake projects in `engine/` and `toolchain/`, calls `extract_i18n.py`, and serves as the single entry point for CI and local checks.

**Beginner note**: the temp build directories are deliberate — they keep the repository clean and are not governed by `.gitignore`, at the cost of reconfiguring on a new machine.

#### `scripts/extract_i18n.py` — extracting translatable text from source (238 lines)

**What problem it solves**: UI text lives in C++ sources, but translators only want to edit JSON. This script scans the English strings, writes an identity `en.json`, and synchronises the four non-English catalogs: missing keys get English placeholders, stale keys are dropped and existing translations are kept. Translation can therefore progress incrementally while the catalogs stay complete.

**Key pieces**:

- Path constants: `ROOT`, `DESIGNER` (`designer/`) and `I18N` (`designer/resources/i18n`); locale list `LOCALES = ["en", "zh-CN", "zh-TW", "ja", "ko"]`.
- A set of regular expressions: `TR_TWO` (two-argument `tr("key", "English fallback")`, where the second argument is the English text), `TR_ONE` (one-argument `tr("text")`), `KEY_LIKE` (recognises dotted lookup keys to skip), `DOTTED_KEY` (matches ids such as `"action.stage.insertWave"`) and `KEY_FALLBACK_PAIR` (adjacent string pairs in dialog binders).
- `join_adjacent_literals()` — C++ concatenates adjacent literals (`tr("first " "second")`), so they are merged first; otherwise the catalog would get a half key.
- `humanize()` — turns `action.saveAll` into `Save All` by splitting camel case and capitalising words, because the shortcut manager derives English titles from action ids.
- `unescape()` — handles `\uXXXX`, `\n`, `\t`, `\"` and `\\` so the catalog key matches what `tr()` sees at runtime.
- `collect()` starts from `MODULE_TITLES` (ten module titles) and `ASSET_TYPE_NAMES` (18 asset type names), plus the ten `MODULE_SHORT` catalog-only keys.
- `write()` — sorted keys, `ensure_ascii=False`, `indent=2`, trailing newline.

```python
STRING = r'"((?:[^"\\]|\\.)*)"'
TR_TWO = re.compile(r"\b(?:tr|translate)\(\s*" + STRING + r"\s*,\s*" + STRING + r"\s*\)", re.S)
TR_ONE = re.compile(r"\b(?:tr|translate)\(\s*" + STRING + r"\s*[,)]", re.S)
KEY_LIKE = re.compile(r"^[a-zA-Z0-9_]+(\.[a-zA-Z0-9_]+)+$")
```

These four lines define the script's world view: a `tr()` call either carries an English fallback or is English itself, and a dotted-key-shaped string is not translatable text.

`collect()` walks every `.cpp`/`.hpp` under `designer/` (skipping files whose path contains `resources`) and adds the four sources to a set. The synchronisation logic in `main()` is the most important part:

```python
        # Keep existing translations, add English placeholders for new strings so
        # the file stays complete and diffable during development.
        merged = {key: catalog.get(key, expected[key]) for key in expected}
        write(path, merged)
        untranslated = sum(1 for text in strings if merged.get(text, text) == text)
```

`expected` is the full key set and `catalog` is what is on disk; because `merged` keeps only keys from `expected`, stale keys from deleted source strings disappear, and missing new keys get English placeholders.

**How it works**: scan sources into a set of English strings → write `en.json` (identity mapping) → for each non-English locale read the old catalog, merge, write back, report missing/stale/untranslated counts → in `--check` mode aggregate the result and exit with code 1 on gaps.

**How it connects**: it writes `designer/resources/i18n/*.json` (6.31); `scripts/test.sh` calls it with `--check`; `TestI18n.cpp` validates the structure it produces. Because extraction is regex-based, a `tr(...)` literal that happens to appear in a comment may be collected too — an extra key never breaks the UI, a missing one does.

**Beginner note**: read it in this order: constants and regexes, then `humanize`/`unescape`, then `collect()`, then `write()`/`main()`. Pay attention to the `while previous != source` loop in `join_adjacent_literals`: repeating until the text stops changing is the reliable way to merge all adjacent literals.

#### `scripts/make_app_icon.py` — drawing the application icon in code (118 lines)

**What problem it solves**: the repository wants as few binary assets as possible, while the icon must still follow design changes. This script draws the icon with Pillow and exports two formats, so anyone who runs it gets the same result.

**Key pieces**: it draws at 4× size (1024×1024) and downsamples with `Image.LANCZOS` to 256×256 for smooth edges; `vertical_gradient()` paints a deep-indigo-to-plum vertical gradient behind a rounded mask; `bullet_ring()` places ellipses around a circle with `math.cos/sin`, drawing three "danmaku rings" with different radii and phases; the player ship is a white triangle with a Gaussian-blurred pale blue glow. It outputs `app.png` (256×256 RGBA) and `app.ico` (Pillow writes a multi-size ICO when `sizes` is given: 16/24/32/48/64/128/256).

```python
    png = icon.resize((SIZE, SIZE), Image.LANCZOS)
    png.save(ICON_DIR / "app.png")
    # Pillow writes a multi-size ICO when `sizes` is given.
    icon.resize((256, 256), Image.LANCZOS).save(
        ICON_DIR / "app.ico",
        sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)],
    )
```

**How it connects**: the outputs are referenced by `app.rc.in` (Windows icon) and by `LauncherWindow.cpp`/`main.cpp` (window icon); the script comment also explains the alternative — replace the art with your own files of the same names and sizes and skip the script.

**Beginner note**: this is "programmatic art": colours, ring counts and ship size are constants, so changing a constant changes the icon. It requires `pip install pillow`.

**Recap**:

- `build.sh` finds Qt, configures Ninja and builds incrementally; `run.sh` sets the Vulkan loader path; `test.sh` chains the engine, toolchain and catalog checks.
- All three shell scripts use `set -euo pipefail` and `cd "$(dirname "$0")/.."`, so they fail fast and work from any directory.
- `extract_i18n.py` keys catalogs by English source text, handles adjacent literals, escapes and humanised action ids, and supports a `--check` mode for CI.
- The generator keeps existing translations, fills new keys with English placeholders and removes keys whose source strings are gone.
- `make_app_icon.py` draws at 4× size and exports PNG and a multi-size ICO, so the repository stores no hand-made binary artwork.

### 6.33 `examples/StarterProject`: a generated project that builds itself

**In this chapter**: what the Designer ultimately produces is not the editor but a game project you can open, build and play. `examples/StarterProject` is the sample written by the toolchain's `vstg init`: it has its own content, its own C++ entry point and its own CMake build system, and the Designer can open it directly for editing.

The project root is both "a Designer project" and "a standalone C++ project": the former is identified by `project.vstg.json`, the latter by `CMakeLists.txt`, and both share the same `Content/` directory.

| File / directory | Role |
|---|---|
| `project.vstg.json` | Project manifest (lets the Designer recognise the project and record content root and engine path) |
| `Content/` | All game content: 27 JSON documents plus textures and audio |
| `Source/` | Generated game C++ (`main.cpp`, `GameApp.*`, `GameInfo.hpp`, `HudStrings.hpp`) |
| `CMakeLists.txt` | Standalone build entry point: find the engine and produce the `starter_project` executable |
| `CMakePresets.json` | `debug` / `release` presets writing to `Builds/<preset>` |
| `cmake/ProjectDefaults.cmake` | Engine path recorded at generation time (this example points at `../../../engine`) |
| `scripts/build.sh`, `scripts/build.bat` | One-command build (POSIX / Windows) |
| `scripts/run.sh`, `scripts/run.bat` | Build then run; extra arguments go to the game |
| `vendor/VulkanSTG_Engine/` | Optional vendored engine copy (not present in this example) |
| `Builds/`, `Cache/` | Build output and regenerable caches, both ignored by `.gitignore` |

#### `project.vstg.json` — the project's identity card

**What problem it solves**: when the Designer opens an ordinary folder it must know whether this is a project, where the content lives, which engine is used and which language is the default. This 27-line JSON does exactly that, with format version 1.

**Key pieces**: `projectId` (a unique id, a UUID in this example); `name` (the project name as a five-language localised object); `engineVersion` (`2.0.0` here, matching content schema v2); `contentRoot`/`sourceRoot`/`buildRoot`/`cacheRoot` (`Content`/`Source`/`Builds`/`Cache`); `enginePath` (`../../engine`, because the project sits in `examples/StarterProject`) plus `vendoredEngine: false`; `defaultLocale` and `locales`; `gameManifest` (`Content/game.json`); `buildPreset` (`release` here).

```json
  "engineVersion": "2.0.0",
  "contentRoot": "Content",
  "sourceRoot": "Source",
  "buildRoot": "Builds",
  "cacheRoot": "Cache",
  "enginePath": "../../engine",
  "vendoredEngine": false,
```

**How it connects**: the Designer's launcher and project system read it (`framework/project`); `Content/game.json` is its next-level manifest; `Source/main.cpp` depends on its location indirectly through compile-time paths.

**Beginner note**: this file is metadata — the game does not read it at runtime; the game reads `Content/game.json`. Telling "the Designer's project manifest" apart from "the game's manifest" is the first step to understanding the layout.

#### `CMakeLists.txt`, `CMakePresets.json` and `cmake/ProjectDefaults.cmake`

**What problem it solves**: the generated project must build without the Designer: find the VulkanSTG_Engine source tree (an external directory or a copy under `vendor/`), add the engine as a subproject, and compile the two files in `Source/`.

**Key pieces**:

- `cmake_minimum_required(VERSION 3.20)`, `project(starter_project VERSION 1.0.0 LANGUAGES CXX)`, C++17 forced with compiler extensions off; a single-config generator with no build type defaults to `Debug`.
- **Engine lookup order** (in the header comment and implemented step by step): `-DVSTG_ENGINE_DIR=...` → the `VSTG_ENGINE_DIR` environment variable → the value recorded in `cmake/ProjectDefaults.cmake` → `vendor/VulkanSTG_Engine/`. If none works, `message(FATAL_ERROR ...)` gives actionable advice.
- It force-disables the engine's test, example and install rules (`VSTG_BUILD_TESTS`, `VSTG_BUILD_EXAMPLES`, `VSTG_INSTALL`) so a game build does not build the engine test suite.
- `add_subdirectory("${VSTG_ENGINE_DIR}" "${CMAKE_BINARY_DIR}/vstg_engine")` builds the engine into a subdirectory of the build tree, then checks that `TARGET vstg_engine` exists.
- The game target `starter_project` contains only `Source/main.cpp` and `Source/GameApp.cpp`, links `vstg_engine`, and receives two compile definitions: `VSTG_GAME_CONTENT_DIR` (the absolute `Content` path) and `VSTG_GAME_PROJECT_FILE` (the manifest path, currently unused by the generated code — a reserved definition).
- The output name is fixed to `starter_project` and the output directory is `${CMAKE_BINARY_DIR}/bin`, so scripts can predict the binary location.

```cmake
if (NOT VSTG_ENGINE_DIR)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ProjectDefaults.cmake" OPTIONAL)
    if (DEFINED VSTG_PROJECT_ENGINE_DIR AND NOT "${VSTG_PROJECT_ENGINE_DIR}" STREQUAL "")
        ...
        set(VSTG_ENGINE_DIR "${VSTG_PROJECT_ENGINE_DIR}")
```

`CMakePresets.json` fixes the common arguments into `debug` and `release` presets: both use Ninja, write to `Builds/debug` and `Builds/release`, and map `VSTG_ENGINE_DIR` from the environment variable of the same name (empty when unset, so CMake continues with the later lookup steps).

```json
      "name": "debug",
      "generator": "Ninja",
      "binaryDir": "${sourceDir}/Builds/debug",
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug",
        "VSTG_ENGINE_DIR": "$env{VSTG_ENGINE_DIR}"
      }
```

`cmake/ProjectDefaults.cmake` is a 12-line "record" file: it resolves `VSTG_PROJECT_ENGINE_DIR` to an absolute path relative to itself. In this repository it intentionally points at `../../../engine`, so a fresh clone builds with no arguments.

**How it connects**: `scripts/build.sh`/`build.bat` call the CMake presets; the Designer's build task (`BuildRunner`) calls the same `CMakeLists.txt`; the toolchain generator writes these files.

**Beginner note**: a CMake `CACHE PATH` variable is stored after the first configure. Read this file in three parts: find the engine, add the subdirectory, define the target.

#### `scripts/build.sh`, `build.bat`, `run.sh`, `run.bat` (generated project scripts)

**What problem it solves**: not every user wants to type five CMake commands. The generator writes an independent set of scripts for each project: they need only `cmake` (and optionally `ninja`), return non-zero on failure, and never silently skip a step.

**Key pieces**: `build.sh` uses `set -euo pipefail`, accepts `debug|release` (any other value exits 2), checks that `cmake` exists, appends `-DVSTG_ENGINE_DIR=...` when `VSTG_ENGINE_DIR` is set, uses `cmake --preset` when `ninja` is available and falls back to a plain configure/build otherwise, and finally verifies that `Builds/<preset>/bin/starter_project` exists, exiting 1 if not. `build.bat` implements the same flow in batch syntax. `run.sh` calls `build.sh` (preset overridable with `VSTG_PRESET`) and then `exec`s the game with the remaining arguments, for example `scripts/run.sh --locale ja --content "$PWD/Content"`; `run.bat` calls `scripts\build.bat` and then runs `starter_project.exe`. All four files are produced by the toolchain generator (their first comment line says so), so edits are overwritten on regeneration — change the generator template instead.

**How it connects**: these are a different pair from the repository scripts in 6.32: the repository scripts serve the Designer, these serve one game project. `examples/README.md` and the project `README.md` both start with `./scripts/build.sh`.

**Beginner note**: `run.sh` builds before running, so "edit content and run" always shows the latest result; CMake skips recompilation when nothing changed, so it is fast.

#### `Source/main.cpp` — game entry point and content-root resolution (172 lines)

**What problem it solves**: the game must find `Content/`, set the window size and logical canvas, and hand control to the engine's `vstg::Application`. The project can be moved, launched by a script, or started from any working directory, so content-root resolution needs several fallbacks.

**Key pieces**: command-line parsing for `--content <dir>`, `--locale <code>`, `--smoke [ticks]` (default 240; run a bounded number of ticks unattended and exit) and `--help`; `looksLikeContentRoot()` checks for `game.json`; `resolveContentRoot()` tries the command line, then `VSTG_CONTENT_DIR`, then the compile-time `VSTG_GAME_CONTENT_DIR`, then `Content/` next to the executable, then `Content/` in the working directory. It then pre-loads `ContentDatabase` only to read `GameConfig::layout` and size the logical canvas and window (for example, the `touhou_classic` canvas is 1280×720 rather than the manifest's 960×720); on failure it falls back to the manifest's `logicalWidth/Height`. Finally it assembles `vstg::AppConfig` (title, content root, logical/window size, 60 ticks, vsync, validation), constructs `vstg::Application` and `game::GameApp`, calls `run()`, and catches exceptions to return 1.

```cpp
    std::filesystem::path resolveContentRoot(const std::string &overridePath)
    {
        if (!overridePath.empty()) { return std::filesystem::path(overridePath); }
        if (const char *fromEnvironment = std::getenv("VSTG_CONTENT_DIR"); fromEnvironment != nullptr)
        {
            if (looksLikeContentRoot(fromEnvironment)) { return std::filesystem::path(fromEnvironment); }
        }
        const std::filesystem::path compiled = std::filesystem::path(VSTG_GAME_CONTENT_DIR);
        if (looksLikeContentRoot(compiled)) { return compiled; }
```

**How it connects**: it includes `GameApp.hpp`, `GameInfo.hpp` and engine public headers (`vstg/app/Application.hpp`, `vstg/data/ContentDatabase.hpp`, `vstg/data/Types.hpp`), and calls `layoutMetrics()`.

**Beginner note**: this is typical generated-code style — explicit, predictable, and with almost no omitted error branches. `std::filesystem` is the C++17 standard file-system library.

#### `Source/GameInfo.hpp` and `Source/HudStrings.hpp` (120 lines)

**What problem it solves**: generation-time facts become compile-time constants (game id, window title, default resolution, tick rate), and the sidebar HUD's seven labels and four difficulty names are translated into five languages. These are "the game's own UI strings", so they do not live in the Designer's catalogs.

**Key pieces**: `GameInfo.hpp` defines seven `inline constexpr` constants in `namespace game_info`: `kGameId`, `kWindowTitle`, `kExecutableName`, `kDefaultLocale`, `kLogicalWidth=960`, `kLogicalHeight=720` and `kTickRate=60`. `HudStrings.hpp` defines `game_hud::Labels` (high score, score, lives, bombs, power, graze, difficulty) plus `labels(locale)`/`difficulty(locale, value)`; the file comment explains that UTF-8 text is written as octal escapes so the source compiles correctly under any source-charset setting of MSVC/GCC/Clang.

```cpp
        if (locale == "zh-CN")
        {
            return Labels{
                "\346\234\200\351\253\230\345\210\206", "\345\276\227\345\210\206", "\346\256\213\346\234\272",
                "\347\254\246\345\215\241", "\347\201\253\345\212\233", "\346\223\246\345\274\271",
                "\351\232\276\345\272\246"
            };
        }
```

Every three octal escapes form one Chinese character's byte sequence — readability traded for portability.

**How it connects**: `main.cpp` uses `game_info` to fill `AppConfig`; `GameApp.cpp` uses `game_hud::labels(locale_)` to draw the sidebar HUD. Both files are the landing point of template parameters, so regenerating the project changes their values.

**Beginner note**: `inline constexpr` is the recommended C++17 way to define constants in a header without duplicate-definition errors at link time.

#### `Source/GameApp.hpp` and `Source/GameApp.cpp` — the generated game loop (212 + 1356 lines)

**What problem it solves**: this is the reference implementation of "write a complete danmaku game with the engine API": how to organise a state machine, respond to menu input, start a stage, play a story, draw a HUD and switch music with the boss. Anyone building a game with this engine will mostly edit this file.

**Key pieces**:

- `GameApp` implements the engine's `vstg::Game` interface: `onStart()`, `onFixedUpdate()` (every logical frame), `onRender()` (every frame) and `onShutdown()`.
- The state machine `enum class Mode { Splash, Title, Menu, Story, Stage, Paused, Result, Ending }`; `StoryPurpose { Prologue, Ending }` distinguishes the opening story from the ending.
- Flow methods: `enterScreen()`, `gotoTitle()`, `gotoMenu()`, `beginStory()`, `beginStoryScene()`, `finishStory()`, `startStage()`, `startEnding()`, `restartStage()`; per-mode updates `updateSplash/Title/Menu/Story/Stage/Paused/Result/Ending`.
- Rendering: `renderScreen()` draws generic screen elements, `renderStory()` draws dialogue, `renderStage()` draws the engine `GameSession` into the playfield, and `drawSidebarHud()`/`drawHudOverlay()`/`drawFrameBorder()` draw the sidebar and HUD.
- Input: helpers such as `buttonForAction("bomb")` translate the physical key codes in `Content/config/default.json`'s `keyBindings` into the engine's `vstg::Button`.
- Audio: `initializeAudio()`, `playMusicAsset()`, `playBgmStyle()`, `playSfxAsset()`, `updateAudio()`; audio code only exists when the engine is built with `VSTG_ENGINE_WITH_AUDIO`, otherwise the calls become no-ops. In `--smoke` mode `automatedInput(tick)` holds fire, strafes and drops bombs in the stage, and pulses confirm in menus, so CI can run the whole flow unattended.

```cpp
    void GameApp::onFixedUpdate(vstg::Application &app, const vstg::InputFrame &input, int tick)
    {
        if (smokeTicks_ > 0 && tick >= smokeTicks_) { app.quit(); return; }
        updateAudio(1.0 / 60.0);
        ++modeTicks_;
        const vstg::InputFrame effectiveInput = smokeTicks_ > 0 ? automatedInput(tick) : input;
        switch (mode_)
        {
            case Mode::Splash: updateSplash(app, effectiveInput); break;
            // ... Title / Menu / Story / Stage / Paused / Result / Ending ...
        }
        previousInput_ = effectiveInput;
    }
```

(The other seven `case` labels are omitted; each is one line in the real file.) Note that a tick is an integer logical frame while audio advances by `1.0/60.0` seconds — fixed-timestep games usually convert frames to seconds like this.

Starting a stage takes only a few lines: build a `vstg::stg::SessionConfig` (character, stage, difficulty, non-preview mode, random seed), hand the `hiScore` to the session, and pick music from the stage configuration. When the boss appears, `updateStage()` calls `playBgmStyle("boss")`, and when a spell-card pattern is detected it calls `playBgmStyle("spell")`. `playBgmStyle()` chooses the highest-priority rule in `GameConfig::bgmStyles` whose `requireFlag` is satisfied, then falls back to the first music asset tagged with that style.

**How it connects**: it depends on the engine's `Application`, `Renderer2D`, `stg::GameSession`, `data::ContentDatabase` and `audio::AudioEngine`, all through public headers; `HudStrings.hpp` supplies sidebar text; every document in `Content/` is queried through `ContentDatabase`.

**Beginner note**: do not read line 1 to line 1356. Start with `onStart`, then the `onFixedUpdate` switch, then `enterScreen`, `updateMenu`, `updateStage`, `renderScreen` and `drawSidebarHud`. Those seven functions make the rest of the file understandable.

#### `Content/` — all 27 JSON documents

**What problem it solves**: content is fully data-driven and the code only interprets it. A generated project's depth is mostly decided by its content. The table lists every document by directory (all are schema v2, `formatVersion: 2`, and the file name is the document id).

| File | Document type | Content and role |
|---|---|---|
| `Content/game.json` | GameManifest | Game manifest: id `starter_project`, 960×720 logical resolution, 60 ticks, entry points (`splash`/`title`/`main_story`/`stage_01`/`default`) and character list |
| `Content/config/default.json` | GameConfig | Defaults: resolution presets, the `touhou_classic` layout (1280×720 canvas = 960×720 playfield + 320-wide sidebar), volumes, `bgmStyles` rules, 11 `keyBindings`, starting lives/bombs/difficulty |
| `Content/stages/stage_01.json` | Stage | Stage 1: 3600 ticks (60 s), background `bg_night`, music `bgm_night`/boss track `bgm_boss`, 7 events (dialogue/wave/boss/music/clear), clear ending `ending_clear` |
| `Content/characters/player.json` | Character | Player "Reimu": sprite `player_ship`, focus sprite, speed 4.4/2.2, hitbox 3, 3 lives, 3 bombs, portrait list |
| `Content/characters/boss.json` | Character | Boss "Night Empress": sprite `boss_night`, boss role, 2 portraits |
| `Content/backgrounds/bg_night.json` | Background | Night shrine: top/bottom gradient colours, 140 stars, star scroll speed, 1 layer |
| `Content/danmaku/pattern_intro.json` | DanmakuPattern | Opening fairy pattern: 2 emitters, not looping |
| `Content/danmaku/pattern_boss.json` | DanmakuPattern | Boss main pattern: 3 emitters, looping |
| `Content/dialogue/intro.json` | Dialogue | Stage opening dialogue (2 lines) |
| `Content/dialogue/boss_intro.json` | Dialogue | Boss introduction dialogue (2 lines) |
| `Content/bullets/shapes/bullet_orb.json` | BulletShape | Round bullet "Night Orb": radius 7, outline 1.5, additive blending |
| `Content/bullets/motions/drift_a.json` | BulletMotion | Expression-driven drift motion: speed/angle/acceleration expressions plus `latexSource` |
| `Content/bullets/lasers/boss_laser.json` | LaserSpec | Boss laser: width, length, warm-up/active/cooldown ticks, rotation and growth speed |
| `Content/bullets/advanced/bullet_burst.json` | AdvancedBulletSpec | Advanced bullet: count/spread/aim plus split count and timing |
| `Content/spellcards/boss_spell.json` | SpellCard | Spell card "Crimson Moon": owner `boss`, pattern `pattern_boss`, 1200 ticks, HP 800, bonus 2,000,000 |
| `Content/screens/splash.json` | ScreenSpec | Splash screen: advances to `title` after 180 ticks |
| `Content/screens/title.json` | ScreenSpec | Title screen: confirm goes to `main_menu` |
| `Content/screens/main_menu.json` | ScreenSpec | Main menu: title, start, story, quit and control hints — 5 elements |
| `Content/screens/hud.json` | ScreenSpec | HUD overlay: score/lives/bombs/graze labels and bars — 7 elements |
| `Content/screens/game_over.json` | ScreenSpec | Game-over screen: returns to `title` |
| `Content/screens/ending.json` | ScreenSpec | Ending screen: returns to `title` |
| `Content/stories/main_story.json` | Story | Story: start scene `prologue`, 3 scenes (`prologue`/`departure`/`epilogue`), 1 ending |
| `Content/fonts/main_font.json` | FontSpec | Main font: Sans, 24 px, empty `file` (engine built-in font), used for ui/hud/story/ending |
| `Content/audio/bgm_night.json` | AudioAsset | Night BGM: `audio/bgm/night_theme.wav`, looping, fade in/out, `styleTags: calm` |
| `Content/audio/bgm_battle.json` | AudioAsset | Battle BGM: `audio/bgm/battle_theme.wav`, `styleTags: battle` |
| `Content/audio/bgm_boss.json` | AudioAsset | Boss BGM: `audio/bgm/boss_theme.wav`, `styleTags: boss`/`spell` |
| `Content/audio/sfx_shot.json` | AudioAsset | Shot sound effect: `audio/sfx/shot.wav`, `category: sfx` |

Besides JSON, `Content/` holds two kinds of binary assets:

- `Content/textures/` — nine PNGs: `player_ship`, `player_ship_focus`, `portrait_player`, `portrait_boss`, `bullet_orb`, `bullet_player`, `enemy_fairy`, `boss_night` and `bg_stars`. **The texture name is the file-name stem** (`player_ship.png` becomes `player_ship`), and JSON `sprite`/`texture` fields reference it.
- `Content/audio/bgm/*.wav` and `Content/audio/sfx/*.wav` — three looping BGM tracks and one shot sound; audio documents reference them with relative `path` values.

The documents reference each other: `stage_01` references `bg_night` and `pattern_intro`; `boss_spell` references `boss` and `pattern_boss`; the ending in `main_story` references `bg_night` and `bgm_night`; `game.json` ties all entry points together. **Check who references a document before deleting or renaming it** — the Designer's validator reports "missing reference".

**How it connects**: `Source/GameApp.cpp` queries this content through `ContentDatabase` (`findScreen/findStage/findStory/findGameConfig/...`); the logical size in `game.json` and the `layout` in `config/default.json` decide the canvas size, and `main.cpp` pre-loads once to read the layout.

**Beginner note**: content naming follows "file name = id" with `[a-z0-9_-]+`; all player-facing text is a `LocalizedText` (a locale-to-string object); time is measured in ticks (60 per second by default); colours are `[r,g,b,a]` arrays in 0..1; angles are degrees. Those four rules let you read all 27 files.

#### How this project is verified

The toolchain includes a generated-project test: it generates a project with `vstg init`, configures and builds it with `-DVSTG_ENGINE_DIR=<engine dir>`, and runs `--smoke 900` (900 ticks unattended) against both the `touhou_classic` and `full_canvas` layouts. The project `README.md` records this procedure. It also explains why `main.cpp` and `GameApp.cpp` fall back instead of crashing: generated code must run in unfamiliar environments.

**Recap**:

- A generated project has three layers: `project.vstg.json` (Designer view), `Content/` (data-driven content) and `Source/ + CMakeLists.txt` (a standalone game).
- Engine lookup has four fallbacks (CMake variable, environment variable, recorded file, `vendor/`), so the project still builds after being moved.
- `main.cpp` resolves the content root and canvas size (from `layout`); `GameApp` is an eight-mode state machine chaining menus, story, stage and ending into a playable game.
- The 27 content JSON files each have a clear document type; texture names are file stems, audio documents reference WAVs by relative path, and documents reference each other by id.
- Generated code compiles audio conditionally with `VSTG_ENGINE_WITH_AUDIO` and supports unattended verification with `--smoke`.

### 6.34 `templates` and repository auxiliary files

**In this chapter**: the last section looks at two kinds of file that are not compiled but decide how the project is used. `templates/` explains which kinds of project the generator can produce, while the root README, LICENSE, ignore rules and documentation directory tell readers what the repository is and how to use it.

| File / directory | Lines | Role |
|---|---|---|
| `templates/README.md` | 21 | Explains the difference between the `starter` and `empty` project templates |
| `examples/README.md` | 26 | Explains what `StarterProject` is and how to open it directly |
| `examples/StarterProject/README.md` | 211 | The example project's own manual (build, gameplay, layout, troubleshooting) |
| `examples/StarterProject/.gitignore` | 9 | Ignores `Builds/`, `Cache/`, IDE files and so on |
| `README.md` (root) | 281 | Suite overview, screenshots, quick start |
| `LICENSE` | 21 | MIT licence template |
| `.gitignore` (root) | 47 | Build output, caches, Python, macOS temp files |
| `"Todo list"` | 6 | Three long-term goals (cross-platform toolchain, engine improvements, font display) |
| `docs/` | about 2050 | Six formal documents plus a screenshot directory |
| `CMakePresets.json` (root) | 85 | Debug/release presets for the root project |

#### `templates/README.md` — the two kinds of generated project

**What problem it solves**: the generator does not produce only one kind of project — some people want a playable sample, others want a clean empty project. This 21-line document explains the difference in a table and states what both have in common: they write a runnable `Source/`, `CMakeLists.txt`, CMake presets, build/run scripts and a README, so **every generated folder builds itself and opens directly in the Designer**.

**Key pieces**: `starter` (the default) is a playable vertical slice — splash → title → main menu → story prologue → stage (waves, boss, spell card) → clear → ending story → ending screen, with sample PNG art and WAV music/SFX. `empty` is a blank content tree: `project.vstg.json`, `Content/game.json`, `Content/config/default.json`, a gradient background `bg_default`, splash/title screens and `fonts/main_font.json`; there is no stage, character, story, dialogue, danmaku, audio or binary asset, and creators add content in the Designer before pointing the configuration entry points (`startupStage`, `story`, `endingScreen`) at it. The Designer's **File → New Project…** offers the same choice, and `examples/StarterProject` is the checked-in sample of the starter template.

**How it connects**: the generator lives in the toolchain project (`vstg init`), and the template choice determines how many content files are written; `examples/README.md` points at the sample; 6.33 describes exactly the starter output.

**Beginner note**: the most effective way to learn the content format is to generate the `empty` template once and see how few files make a valid project.

#### `examples/README.md` and the example project's own README

`examples/README.md` (26 lines) explains that `StarterProject/` is the vertical slice created by **File → New Project…** in the Designer: it opens directly in the Designer (the folder contains `project.vstg.json`) and also builds by itself with `cd examples/StarterProject && ./scripts/build.sh`. Unlike a project generated with "Vendor engine" enabled, it carries no engine copy; `cmake/ProjectDefaults.cmake` points three levels up to `engine/`. The project's own `README.md` (211 lines) is a complete manual (quick start, gameplay, layout table, troubleshooting), and `.gitignore` (9 lines) keeps the checked-in example to sources and content only.

#### Repository auxiliary files at a glance

**What problem it solves**: a multi-project repository needs "entry documents" and hygiene rules: newcomers start with the README, the licence states the terms, ignore rules keep build output out of commits, `docs/` holds the formal documentation, and root CMake presets shorten build commands.

**Key pieces**:

| File | Highlights |
|---|---|
| `README.md` (root) | Suite positioning (Qt 6 editor + Vulkan engine + embedded toolchain + self-building project format), component versions, five UI languages, screenshots and page descriptions |
| `LICENSE` | MIT licence template (the copyright line is still the placeholder `[year] [fullname]` and must be filled in before release) |
| `.gitignore` (root) | Grouped ignores: build output (`build/`, `Builds/`, `cmake-build-*`), IDE files, macOS temp files, caches and package output (`Cache/`, `*.vstgpack`, `*.vstgreplay`), Python (`__pycache__/`) |
| `"Todo list"` | Three long-term directions: cross-platform build toolchain, engine improvements, blurred canvas fonts |
| `docs/ABOUT.md`, `docs/ABOUT.zh-CN.md` | Project introduction in English and Chinese |
| `docs/ARCHITECTURE.md` (481 lines) | Suite architecture: processes, threads, canvas, modules, data flow |
| `docs/OPERATION_MANUAL.md` (1023 lines) | Operation manual, and the real document whose navigation `TestMarkdown` verifies |
| `docs/PROJECT_FORMAT.md` (242 lines) | Project and content format v2 reference (directory layout, `project.vstg.json`, document types, common value types, validation) |
| `docs/UPGRADE_SPEC.md` (227 lines) | Upgrade/migration spec; the layout fields in `Content/config/default.json` come from here |
| `docs/images/` | Screenshots referenced by the README and the manual |
| `CMakePresets.json` (root) | Hidden `base` preset (Ninja, `build/<presetName>`, export `compile_commands.json`), `debug`/`release` (`RelWithDebInfo`), two variants that pin the Homebrew Qt path, plus `buildPresets` and `testPresets` with `outputOnFailure` |
| `engine/`, `toolchain/` | Git submodules (the root `CMakeLists.txt` tells you to run `git submodule update --init --recursive` when they are missing) |

**How it connects**: the root README links to `docs/` and the quick start; `scripts/build.sh` works with the root CMake presets; `docs/OPERATION_MANUAL.md` is used by the help centre and by `TestMarkdown.cpp`; `.gitignore` keeps the `Builds/` output from 6.33 out of commits.

**Beginner note**: when you pick up an unfamiliar repository, read in this order: root README → `docs/ARCHITECTURE.md` → this guide → the actual code. The entries in `Todo list` show which directions are still in progress, so a related TODO is not mistaken for finished work.

**Recap**:

- `templates/README.md` defines two project templates: the playable `starter` and the minimal, extendable `empty`; both build themselves and open in the Designer.
- The two READMEs under `examples/` explain what the sample project is and how to open or build it; the example also ships a complete 211-line manual.
- The root README is the suite's entry point, and `docs/` holds six formal documents (architecture, operation manual, project format, upgrade spec, English and Chinese introductions).
- `LICENSE` is an MIT template whose copyright line still needs filling in; `.gitignore` groups build output, IDE files, caches and Python.
- The root `CMakePresets.json` provides `debug`/`release` and Homebrew Qt variants, and configures `ctest` with `outputOnFailure`.

### 6.35 Chapter 6 recap

**In this chapter**: chapter 6 walked from the build system all the way to tests, resources, scripts and the sample project. This section turns the whole chapter into a map and suggests where to go deeper.

| Sections | Topic |
|---|---|
| 6.1–6.2 | Build system, repository skeleton, `framework/assets`: the root CMake pulls in engine and toolchain, `AssetDatabase` manages assets |
| 6.3–6.6 | `framework/canvas`, `documents`, `i18n`, `mathexpr`: the canvas, document model, translations, expression interpreter |
| 6.7–6.14 | `framework/module`, `project`, `settings`, `shortcuts`, `theme`, `validation`, `widgets`, `platform/vulkan` |
| 6.15–6.17 | `app`, `app/dialogs`, `app/panels`: application object, launcher, main window, dialogs and dock panels |
| 6.18–6.29 | `modules/*`: the ten feature modules and how to write a new one |
| 6.30–6.34 | Tests, resources, scripts, the sample project, templates and auxiliary files |

Read together, the dependency direction is clear: the **build system** produces executables; the **framework** provides editor capabilities; the **application layer** composes the framework into windows; the **modules** implement the concrete editing features; and **tests/resources/scripts/examples** provide quality, appearance, reproducibility and verifiability. A broken layer shows up in its neighbour — a broken catalog shows in `TestI18n`, drifting theme colours in `TestTheme`, and an unbuildable generated project in the toolchain's generated-project test.

**Recap**:

- The core thread of chapter 6 is "how a Qt 6 application is organised to be buildable, testable, extensible and generatable".
- The framework layer provides infrastructure, the application layer assembles windows, and the module layer implements ten editing features.
- Tests and resources are the guard rails: 66 cases, five language catalogs, two themes and one icon set.
- Scripts and the toolchain guarantee that everything generated is reproducible and verifiable, and the sample project is living proof of that chain.
- The natural next stop is chapter 7, the end-to-end walkthrough, which places these parts in the time order of one real operation.


## 7. End-to-end walkthroughs

Chapter 6 explains the code file by file; this chapter does the opposite and follows what the user does. Seven flows cover almost every main path, from double-clicking the icon to quitting the program. Each flow names real functions across layers, so after reading it the static structure in your head should start to move.

### 7.1 Flow one: startup — from double-click to first screen

This is the shortest and most critical part of the program's life. The entry point is `designer/app/main.cpp`, orchestrated by `DesignerApplication`.

```text
double-click vstg_designer
  │
  ▼
main()                                    designer/app/main.cpp
  ├─ QApplication app(argc, argv)
  ├─ set organization name / application name / version / display name / icon
  ├─ app.setQuitOnLastWindowClosed(false)   ← two windows take turns; hiding one must not quit
  ├─ DesignerApplication::prepareVulkanEnvironment()   ← locate MoltenVK loader on macOS
  ├─ DesignerApplication designer(app)
  ├─ designer.initialize(&error)          ← builds all services, the main window, the launcher
  ├─ designer.start()                     ← decides the first screen: restore or launcher
  ├─ app.exec()                           ← enter the Qt event loop
  └─ designer.shutdown()                  ← ordered teardown (see 7.7)
```

The order inside `initialize()` is fixed:

1. prepare the Vulkan environment again (idempotent, safe to repeat);
2. `new MainWindow(*this)` and `initialize()` — the main window creates the central canvas (`CanvasManager` initializes the `QVulkanInstance` and `CanvasWindow`) and all dock panels; the window is hidden at this point;
3. `ModuleRegistry::initializeAll(context_)` — the ten modules initialize in order and create their inspector/timeline widgets (parented to the main window but kept hidden);
4. `window_->finalizeModules()` — the main window finishes wiring the module switcher and actions;
5. `new LauncherWindow(*this)` — create the launcher;
6. connect global signals for language changes, theme changes, and project-opened events.

Then `start()` parses the automation switches first (`--project`, `--new-project`, `--launcher`, etc., see §2.5). Without switches, the normal session logic runs: `shouldRestoreLastProject()` decides whether to reopen the last project.

```text
start()
  │
  ├─ --project / --new-project given ──────► open/create directly ──► showMainWindow()
  │
  ├─ --launcher given ─────────────────────► showLauncher()
  │
  └─ normal startup: shouldRestoreLastProject()?
       condition = startup preference openLastProject (default true)
                   && session flag lastProjectWasOpen
                   && <lastProject>/project.vstg.json is still readable
       ├─ yes ──► Project::open(lastProject) ──► showMainWindow()
       └─ no  ──► showLauncher()
```

Note that `shouldRestoreLastProject()` only checks that the manifest file exists; it does not parse it. A moved or deleted project quietly falls back to the launcher and never pops an error dialog during startup.

When the launcher appears, `LauncherWindow::refreshProjects()` walks the recent-project paths stored in `EditorSettings` and calls the static function `Project::summarize()` for each: it reads only `project.vstg.json`, extracting the display name, project id, engine version, and last-modified time, without loading content. So the launcher opens fast, and a broken folder in the recent list cannot block it.

### 7.2 Flow two: creating a project — from dialog to playable folder

This is the full path for "generate a game project", crossing the Designer and the toolchain.

```text
launcher "New Project" button / File → New Project…
  │
  ▼
DesignerApplication::newProject(dialogParent)
  ├─ window_->confirmDiscardChanges(parent)     ← ask first if there are unsaved changes
  ├─ open NewProjectDialog: project name, project ID/folder, template, vendor engine, resolution
  ├─ ask again if the target folder is not empty
  ├─ ProjectCreationOptions{ directory, name, vendorEngine, templateId,
  │                          logicalWidth, logicalHeight }
  └─ project_->create(options, &error)
        │
        ▼
      Project::create()                             designer/framework/project/Project.cpp
        └─ vstg::toolchains::generateProject(options)   ← toolchain in-process API (never throws)
              │
              ├─ validate arguments (name, id, template name, writable directory)
              ├─ write project.vstg.json (ProjectManifest)
              ├─ write the Content/ template (starter or empty)
              ├─ write Source/ (main.cpp, GameApp.*, GameInfo.hpp, HudStrings.hpp)
              ├─ write CMakeLists.txt, CMakePresets.json, cmake/ProjectDefaults.cmake
              ├─ write scripts/build.sh|.bat, run.sh|.bat, README, .gitignore
              └─ with vendorEngine=true, copy the engine to vendor/VulkanSTG_Engine/
        │
        ├─ Project::open(directory)               ← open the generated project as a normal project
        └─ success
  ├─ settings_->addRecentProject(root)
  ├─ setLastProject(root) + setLastProjectWasOpen(true)   ← persist the session
  ├─ showMainWindow() (hide the launcher)
  ├─ launcher_->refreshProjects()
  └─ status bar: "Project created: …"
```

The templates differ as follows: `starter` writes a complete playable slice (splash → title → main menu → story prologue → stage → clear → ending), while `empty` writes only the project manifest, `game.json`, a default config, one gradient background, splash/title screens, and the main font — the creator adds everything else. Either way the generated project carries build scripts and a CMake project, so it builds standalone with `scripts/build.sh`.

After the project opens, the main window's `onProjectOpened` hook lets each module populate its data, the project tree refreshes, the canvas receives the new content root and refreshes its preview, and the first module is activated. At that moment the user has a complete project that can already play a preview with the space bar.

### 7.3 Flow three: opening an existing project

Opening a project is shorter than creating one, but a few defensive details matter.

```text
double-click a launcher row / File → Open Project… / recent project
  │
  ▼
DesignerApplication::openProject(path, dialogParent)
  ├─ window_->confirmDiscardChanges(parent)      ← ask first if the current project is dirty
  ├─ project_->open(path, &error)
  │     ├─ accept a folder or a project.vstg.json file; resolve the root folder
  │     ├─ read and validate ProjectManifest (missing fields use defaults)
  │     ├─ compute contentRoot / sourceRoot / buildRoot / cacheRoot
  │     ├─ ContentDatabase::load(contentRoot)    ← load every JSON document at once
  │     │     └─ on failure, return an error with file:line (no crash)
  │     └─ emit opened()
  ├─ update recent projects, lastProject, lastProjectWasOpen=true; save settings
  ├─ showMainWindow()
  └─ launcher_->refreshProjects()
```

If opening fails (no manifest in the folder, JSON syntax error, missing required field), `Project::open()` returns false plus an error message, and the shell shows "Could not open project". There is **no** half-open state where the UI is up but data is only partly loaded — a failure rolls back and leaves the previous project untouched.

The `opened()` signal is received by the main window's `MainWindow::onProjectOpened()`: the asset database rescans categorized assets and binary resources, the project tree groups and lists all documents by `DocumentType`, the canvas sets the content root and refreshes the current scene, every module receives `onProjectOpened()`, and finally the main window calls `hideInactiveModulePanels()` so that inactive module widgets cannot appear at the window origin (see §5.6).

### 7.4 Flow four: switching editors and editing documents

This is the most frequent flow: double-click a row in the project tree, edit parameters in that editor, switch to another editor.

```text
user double-clicks a document in the project tree
  │
  ▼
ProjectPanel::documentActivated(type, id)                designer/app/panels/ProjectPanel.cpp
  │
  ▼
MainWindow::openDocument(type, id)                       designer/app/MainWindow.cpp
  ├─ ModuleRegistry::moduleForDocument(type)   ← the single owning module for that document type
  ├─ module->openDocument(type, id)
  │     ├─ fetch the document from ContentDatabase (e.g. findStage(id)) into editing state
  │     ├─ rebuild inspector widgets, refresh the timeline, reset the canvas preview
  │     └─ return true (on failure: show "Open failed" and stop)
  ├─ activateModule(module->id())
  │     ├─ old module onDeactivated()
  │     ├─ old module panels removed from the dock stacks (still owned by the module, hidden)
  │     ├─ new module panels mounted into the inspector/timeline docks
  │     ├─ CanvasManager::setPreviewScene(module->previewScene())
  │     └─ new module onActivated()
  ├─ DocumentManager::openDocument(type, id, display name, module, save callback)
  ├─ select the document in the project tree, refresh the canvas preview, update the canvas header
  └─ done
```

Edits follow the same data path every time:

1. the user moves a slider or edits a text field; the module's slot runs;
2. the module modifies the corresponding field in the `ContentDatabase` document (in place, through the pointer obtained when the document was fetched);
3. the module calls `context.documents->markDirty(type, id, true)`; `DocumentManager` records the dirty flag, the title shows `*`, and the `Save` action becomes enabled;
4. for continuous edits (dragging an event on the timeline, dragging a screen element), only temporary state changes during the drag and **one undo command is committed on release**;
5. after structural changes (adding/removing elements, changing references), the module calls `context.canvas->refreshProject()` so textures and previews reload.

Undo/redo is handled by one `QUndoStack` per document; `edit.undo`/`edit.redo` are global commands, and a module connects its stack to the global actions in `onActivated()` and disconnects in `onDeactivated()`. This is why undo always applies to the current document of the current editor.

### 7.5 Flow five: canvas preview and direct manipulation

The canvas is the heart of the editor, and it runs two parallel paths: playback and interaction.

**The playback path** is driven by `CanvasWindow`'s render clock:

```text
QTimer (~16 ms) fires a frame
  │
  ▼
CanvasWindow
  ├─ if not paused: advance the simulation clock by fixed steps (exactly 60 Hz)
  │     └─ scene->advance(1)            ← engine preview advances one tick
  ├─ scene->seek/previewTick            ← playhead position (timeline follows)
  ├─ renderer.beginFrame()
  ├─ scene->draw(renderer, services, interpolation)
  │     └─ engine StagePreview/ScreenPreview/… draws the game
  ├─ canvas overlays (grid, safe area, FPS, status line)
  ├─ renderer.endFrame() + present
  └─ emit playbackTick(tick, fraction)  ← timeline playhead moves smoothly
```

All playback controls (play/pause, step, restart, jump to start/end, speed) are forwarded by `CanvasManager` to `CanvasWindow`; the shortcuts are registered through `ShortcutManager`. The contract of `seek(tick)` is "deterministic rebuild": wherever you jump from, the scene must be able to reconstruct that moment independently instead of relying on history from playing forward.

**The interaction path** is used for direct canvas editing:

```text
mouse event (QWindow)
  │
  ▼
CanvasWindow
  ├─ Renderer2D::mapWindowToLogical()      ← inverse transform: window pixels → logical coordinates
  ├─ scene->onPointerPress/Move/Release
  │     ├─ the scene hit-tests with the same geometry it draws
  │     │   (StagePreview::pickEventAt, ScreenPreview::pickElementAt,
  │     │     StoryPreview::pickNodeAt, …)
  │     └─ on a hit: update the module's selection → sync timeline and inspector
  └─ drag: temporary state only; commit one undo command on mouse release
```

Only scenes whose `wantsPointerInput()` returns true show an edit cursor and receive pointer events. Hit-testing geometry must match drawing exactly, otherwise clicks land somewhere other than what you see — an invariant the architecture document stresses repeatedly.

**Resolution simulation and fullscreen**: the resolution combo in the canvas header calls `CanvasManager::setSimulatedResolution()` to lock the simulated frame; `F11` fullscreen preview hides every panel and shows only the canvas, and `Esc` restores the saved layout. Screenshots (`Ctrl+Shift+P`) read the current frame back from the swapchain into a PNG for resolution comparisons.

### 7.6 Flow six: save, validate, build, run

These four steps are the whole "content becomes a game" chain, and where the Designer collaborates most closely with the toolchain and the engine.

**Save** (`Ctrl+S` / `Ctrl+Alt+S`):

```text
Save action
  └─ ModuleRegistry::saveAll() or the active module's saveCurrentDocument()
        └─ module->saveCurrentDocument(error)
              └─ Project::saveContentDocument(type, id, &error)
                    ├─ ContentDatabase serializes the document (sorted keys, 2-space indent)
                    ├─ atomic write: write a temp file, then rename over the target
                    └─ emit documentSaved(type, id)
        └─ DocumentManager::markDirty(type, id, false)
```

There is only one save path: modules never write JSON directly, so uniform formatting, atomic writes, and error handling have exactly one implementation.

**Validate** (`Ctrl+Shift+V`):

```text
ValidationService::validateProject(project)
  └─ vstg::toolchains::ContentValidator::validate(contentRoot)
        ├─ schema/type/range/enum/formatVersion checks
        ├─ duplicate ids, filename-vs-id consistency
        ├─ cross-file references (stage → background/dialogue/danmaku/spell card,
        │   story → character/audio/font, …)
        └─ return issues with severity, diagnostic code, file, and JSON pointer
  └─ ValidationPanel shows them in a table (severity, file, message; a "Validate now" button and a summary line sit in its toolbar)
```

Validation is read-only and never modifies content. `--strict` (command line) promotes warnings to failures, while the Designer groups issues by severity.

**Build** (`Ctrl+B`):

```text
BuildRunner::startBuild()
  ├─ findTool("cmake"), findTool("ninja")     ← search PATH and common install locations
  ├─ state Configuring: cmake -S <project> -B Builds/<preset>
  │     -DCMAKE_BUILD_TYPE=RelWithDebInfo
  │     -DVSTG_ENGINE_DIR=<the engine source the project points at>
  │     -DVSTG_BUILD_TESTS=OFF -DVSTG_BUILD_EXAMPLES=OFF -DVSTG_BUILD_GLFW_BACKEND=ON
  │     -G Ninja
  ├─ state Building: cmake --build Builds/<preset> --parallel
  ├─ stdout/stderr stream into LogPanel in real time
  └─ finish: emit buildFinished(true) on success; on failure show an error box and keep the log
```

The build uses the project's own `CMakeLists.txt`, and the engine location is passed explicitly through `VSTG_ENGINE_DIR`; if the project vendors the engine, `vendor/VulkanSTG_Engine/` is used. This means "build in the editor" and "run `scripts/build.sh` in the project folder" drive the same CMake logic — there are no two build configurations.

**Run** (`Ctrl+Shift+R`): `BuildRunner::startRun()` looks for the built executable first; if it is missing it falls back to the build flow, and once found it launches the executable as a separate process with the content root as working directory. The generated game's entry point is the project's `Source/main.cpp`: it resolves the content root, reads `game.json` and `GameConfig.layout` to choose the window/logical size, constructs a `vstg::Application` (GLFW window + Vulkan renderer + fixed-step main loop), and runs. **It reads the same `Content/` and uses the same engine, so the editor preview and the running game behave the same.**

### 7.7 Flow seven: closing the project and shutting down — order is correctness

This is the one flow where a wrong order means a crash, so it deserves its own section.

**Closing the project** (`Ctrl+W`) returns to the launcher:

```text
File → Close Project
  └─ DesignerApplication::closeProjectToLauncher()
        ├─ if there are unsaved changes, ask (save / discard / cancel)
        ├─ project_->close(): clear the ContentDatabase, paths, and name; emit closed()
        ├─ MainWindow::onProjectClosed()
        │     ├─ every module's onProjectClosed(); DocumentManager::closeAll()
        │     ├─ canvas.setProjectServices(nullptr, "", locale)   ← clear content services
        │     ├─ refresh the project tree, clear validation, update title and action states
        │     └─ status bar: "Project closed."
        ├─ setLastProjectWasOpen(false)      ← the next launch shows the launcher
        └─ showLauncher() (hide the main window)
```

**Quitting the program** (`Ctrl+Q` or closing the window) follows a stricter order:

```text
DesignerApplication::shutdown()                     designer/app/DesignerApplication.cpp
  ├─ window_->saveShellState()                      ← save window/dock layout
  ├─ persistSession()                               ← write lastProjectWasOpen
  ├─ settings_->save()
  ├─ CanvasManager::prepareShutdown()
  │     ├─ CanvasWindow::setScene(nullptr, {})      ← detach the preview scene first
  │     └─ CanvasWindow::shutdownRendering()        ← then stop the render clock
  ├─ ModuleRegistry::shutdownAll()                  ← destroy the modules that own scenes and preview resources
  ├─ project_->close()
  ├─ delete launcher_; delete window_;              ← destroy windows (the canvas container goes with them)
  └─ CanvasManager::finalizeShutdown()              ← release the QVulkanInstance last
```

Why must the order be exactly this? The root cause of the historical crash was: while the window was closing, the canvas render clock could still fire one more frame, and that frame touched a **destroyed** `PreviewScene` (the scene belongs to a module, and if the module is destroyed before the window, the pointer is dangling), causing an access violation (`0xC0000005` on Windows). The fix was not "add a null check" but to fix the order:

1. after `prepareShutdown()`, no frame may be presented and no `PreviewScene` may be dereferenced;
2. preview scenes and their resources belong to modules, so module destruction must happen **after** the canvas is detached and **before** the window is destroyed;
3. the `QVulkanInstance` is released last, never before the canvas container `QWindow` created from it.

That order later became an architectural invariant (§5.9, item 11): any new teardown step that touches the canvas, a scene, or a module must be inserted into the `shutdown()` sequence, not hidden in a destructor or a `QTimer` callback.

### 7.8 One causal chain

Compressing the seven flows into one chain gives the data-flow picture of the whole project:

```text
user action (menu / panel / canvas)
   │
   ▼
MainWindow → ModuleRegistry → EditorModule (feature module)
   │                                      │
   │                                      ├─► ContentDatabase (edit documents in memory)
   │                                      └─► PreviewScene (update the canvas display)
   │                                               │
   │                                               ▼
   │                                      CanvasWindow + Renderer2D (the only render surface)
   ▼
Project  ──save──►  Content/*.json (schema v2, atomic writes)
   │
   └──validate/build──►  toolchain (ContentValidator, ProjectGenerator)
                              │
                              ▼
                        generated game project ──► engine (Application + GameSession)
                              │
                              ▼
                        the STG game players run (same Content, same simulation)
```

**Recap**

- Startup is orchestrated by `main.cpp` and `DesignerApplication`; the first screen is decided by "restore preference + session flag + manifest readable".
- Creating a project = the toolchain generator writes a self-building project, then `Project::open` opens it like any other project.
- Opening a project = read the manifest and load the content database at once; failures roll back entirely.
- Editing = route from the project tree to a module → modify the content database → mark dirty → undo snapshots.
- The canvas = a 60 Hz simulation clock plus a render-frame clock; pointer events go through the inverse transform into scene hit-testing.
- Save/validate/build/run each have a single entry point, and editor previews share the engine with the shipped game.
- The shutdown order is a hard constraint: stop rendering → detach the scene → destroy modules → destroy windows → release the Vulkan instance.

## 8. Study path and hands-on exercises

This chapter gives an executable reading path and ten exercises from easy to hard. Do not read Chapter 6 page by page from the start; follow the stages below, and treat "you can explain or change one behaviour yourself" as the completion criterion for each stage.

### 8.1 A staged study path

| Stage | What to read | Goal | Suggested effort |
|---|---|---|---|
| Stage 0: use it | Chapter 2 + the first six chapters of `docs/OPERATION_MANUAL.md` | build it, create a project, switch editors, build and run a game | half a day |
| Stage 1: the big picture | Chapters 1, 4, 5 | draw the relationship between launcher/main window/modules/canvas/content database | 1 day |
| Stage 2: the shell | `app/main.cpp`, `DesignerApplication.*`, `MainWindow.*`, `LauncherWindow.*` | retell the startup, project-open, and shutdown orders | 2 days |
| Stage 3: the framework | the module, canvas, project, and documents subsystems in `framework/` | understand the `EditorModule` and `PreviewScene` contracts | 2–3 days |
| Stage 4: one module | read either `modules/stage/` or `modules/screens/` completely | explain what files a module is made of and what each does | 2 days |
| Stage 5: engine interfaces | public headers in `engine/include/vstg/` (with the engine guide) | know the entry points of previews, rendering, content, and simulation | 2 days |
| Stage 6: change things | exercises 5–10 below | complete at least one runnable feature change | 1 week |

A practical tip: for each class you read, write three sentences in your notes — "what problem it solves → who creates it → who it talks to". If you cannot, you have not understood it yet; go back to the call sites.

### 8.2 Ten hands-on exercises

The exercises get harder as you go. Each lists a goal, the files involved, and the acceptance criterion. Commit your work to git before changing code so you can always roll back.

| # | Exercise | Files involved | Acceptance |
|---|---|---|---|
| 1 | Change the version number and watch three places | `VSTG_DESIGNER_VERSION_STRING` in the top-level `CMakeLists.txt` | after reconfiguring, the launcher sidebar, window title, and About page show the new version |
| 2 | Add a launcher command-line switch | `start()` in `designer/app/DesignerApplication.cpp` | e.g. `--launcher-page about` opens the About page directly |
| 3 | Add a UI string and translate it | any module source + `designer/resources/i18n/*.json` | `python3 scripts/extract_i18n.py --check` passes; the string shows correctly in all five languages |
| 4 | Customize a shortcut | `defineStandardActions()` in `framework/shortcuts/ShortcutManager.cpp` | the new command appears in the shortcut editor, conflict detection works, the binding survives a restart |
| 5 | Add a canvas display toggle | `CanvasDisplaySettings`, `CanvasWindow`, `CanvasManager::createToolbar` | the toggle controls a canvas guide, its state persists in settings across restarts |
| 6 | Add a read-only info block to a module | the `XxxInspector.cpp` of your chosen module | the inspector shows one more piece of content info, refreshes on document switch, does not crash |
| 7 | Build a tiny (read-only) module | a new `designer/modules/mymodule/` + registration in `BuiltinModules.cpp` | the module appears in the editor switcher, its panels mount correctly on activation, the canvas does not crash |
| 8 | Create a document through the content database | `Project::createContentDocument()`, the project tree panel | the project tree can create a new document, it saves under `Content/`, and reopening the project shows it |
| 9 | Do one direct canvas edit | a `XxxPreviewScene` pointer callback + module selection sync | clicking the canvas selects content, and dragging commits exactly one undo step on release |
| 10 | Add a content validation rule | `toolchain/src/content_validator.cpp` and its tests | the new invalid content is reported by both `vstg validate` and the Designer validation panel, with test coverage |

### 8.3 Reading and debugging tips

- **Read upward from call sites**: do not start with a class's member variables. Find where it is created (`new Xxx`, `make_unique<Xxx>`) and where it is called, then look at the implementation.
- **Use the build artifacts**: CMake generates `build/<preset>/compile_commands.json`, which any editor can use for jump-to-definition. When `ctest --output-on-failure` fails, first look at which test and which assertion.
- **Run headless**: `QT_QPA_PLATFORM=offscreen` runs UI tests without a display; `--exit-after` lets an automation run quit by itself.
- **Use logs and the status bar**: `context.status(...)` shows a status-bar message and `BuildRunner::logAppended` feeds the LogPanel; when a flow misbehaves, check these two first.
- **For crashes, check order**: for canvas/module/window crashes, first check whether the teardown order in §5.5 and §7.7 was violated; for content-pointer crashes, check whether the document is re-fetched by id after structural changes (never hold a `ContentDatabase` pointer for long).
- **Never guess an API**: the public headers are authoritative; engine and toolchain behaviour is defined by their READMEs and tests.

## 9. FAQ

**Q1: You know no C++ at all. Can you still read this book?**
Mostly yes. The C++17 features listed in Chapter 3 are the minimum set, and Chapter 6 gives them context. If you have never written C++, learn classes, pointers, references, and the compile/link cycle first, then do exercises 1–3 in Chapter 8.

**Q2: Why are there two "projects" in the repository? What did you clone?**
You cloned the Designer main repository, which references `engine/` (the game engine) and `toolchain/` (the build toolchain) as git submodules. Clone with `--recurse-submodules` and all three are present; without it those directories are empty and you run `git submodule update --init --recursive`.

**Q3: Can it run without a dedicated GPU or without Vulkan?**
The editor starts, but the canvas shows a "Vulkan unavailable" placeholder. Content editing, the project tree, inspectors, saving, and validation all still work, and building/running the game works too (the game needs Vulkan to display, but the command-line tools and tests do not). On macOS, Vulkan goes through MoltenVK to Metal; install Homebrew's `vulkan-loader` and `molten-vk`.

**Q4: Why does the first launch show the launcher instead of the editor?**
That is by design: with no project open, the launcher is the welcome screen. If a project was open when you last quit and the startup preference is "Restore the last project", the next launch goes straight to the main window. You can switch this in the launcher's Settings page or *Tools → Settings → Startup*.

**Q5: You edited content but nothing was saved. Why?**
Editing only changes the in-memory `ContentDatabase`; you must press `Ctrl+S` to save. A `*` in the title means there are unsaved changes, and closing the project or quitting prompts you. There is only one save path (module → `Project` → `ContentDatabase`); if the file on disk does not change, check that `hasUnsavedChanges()` and the save action are wired up.

**Q6: The build says it cannot find the engine. Why?**
If the project was generated without "Bundle engine sources", it must find the engine at build time through one of: `-DVSTG_ENGINE_DIR`, the `VSTG_ENGINE_DIR` environment variable, `enginePath` in the manifest, or a `vendor/VulkanSTG_Engine/` copy. The built-in build passes `VSTG_ENGINE_DIR` automatically; for a manual build inside the project folder, make sure one of those sources is available.

**Q7: Can the editor preview differ from the real game?**
Normally no: previews use the engine's `StagePreview` and similar classes, while the game uses the same engine's `Application`/`GameSession`, and both read the same content JSON. The only differences to keep in mind are editor-only overlays (event markers, grid, safe area) and the fact that playback speed/pause are editor behaviours.

**Q8: After switching the language, some text is still English. Why?**
That string has no entry in that language catalog yet. Catalogs are keyed by the English source text, with fallback order current language → English catalog → call-site fallback. Run `python3 scripts/extract_i18n.py --check` to list the gaps.

**Q9: On the canvas, the object you click is not the one you see selected. Why?**
Hit-testing must reuse the drawing geometry (`pickEventAt`, `pickElementAt`, etc.), and with scaling the click coordinate must go through the inverse of `mapWindowToLogical()`. A new scene that computes drawing and hit-testing from two different geometries will show that offset.

**Q10: The program crashes on exit, or occasionally at other times. Why?**
A crash during shutdown is almost always a teardown-order problem (a render frame touching a `PreviewScene` after its module was destroyed). Check whether the steps of `DesignerApplication::shutdown()` were changed, and whether anything touches the canvas or a scene from a destructor or a timer callback.

**Q11: Can you edit the JSON under `Content/` with an external editor?**
Yes. The content format is public schema v2 (see `docs/PROJECT_FORMAT.md`) and saves are deterministic. Note that the editor loads content once when a project opens, so external changes need a reopen or reload to take effect; hand edits must follow the id rules and `formatVersion`.

**Q12: Why are modules registered statically? Can you write a plugin?**
Version 2.0 registers the ten modules at compile time in `BuiltinModules.cpp`; there is no dynamic ABI plugin loading yet. The `EditorModule` boundary is designed for future plugin support (the architecture document lists dynamic plugins as an explicit non-goal), but today a new editor requires source changes and a rebuild.

**Q13: Why is the canvas not 960×720?**
The game screen layout (`vstg::data::GameScreenLayout`) can add a sidebar or bottom bar, and the canvas logical size is the bounding box of that layout (the Touhou classic layout, for example, is 1280×720). This is by design: do not hard-code 960×720; layout-dependent code must read `data::layoutMetrics()`.

**Q14: You want to contribute. Where should you start?**
Read `docs/ARCHITECTURE.md` and `designer/MODULE_GUIDE.md`, get the build and tests green, then start with exercises 1–5 from Chapter 8. Before submitting, make sure the build is warning-clean, `ctest` passes, and `extract_i18n.py --check` passes.

## 10. Glossary

| Chinese | English | Meaning |
|---|---|---|
| 项目 | project | a folder containing `project.vstg.json`, openable and buildable in the Designer |
| 项目清单 | project manifest | `project.vstg.json`, recording the project id, localized name, content/source/build roots, and engine path |
| 内容 | content | all game data of a project, under `Content/`: schema-v2 JSON documents plus binary assets |
| 内容数据库 | content database | `vstg::data::ContentDatabase`, the in-memory content source and the only I/O entry point |
| 清单 | manifest | same as project manifest; `Content/game.json` is the game manifest (entry points, resolution, tick rate) |
| 文档 | document | one content file in the content database (a stage, a danmaku pattern, …) |
| 模块 | module | one feature editor, a subclass of `EditorModule`; there are ten |
| 检查器 | inspector | the right-hand dock panel that edits the selected object's properties |
| 时间轴 | timeline | the bottom widget that arranges events by tick (stage, danmaku, story, …) |
| 画布 | canvas | the central Vulkan render surface of the main window; the only place game pixels are drawn |
| 预览场景 | preview scene | `PreviewScene`, the interface a module hands to the canvas; drawing is delegated to engine previews |
| 启动器 | launcher | the welcome window shown when no project is open (Projects/Settings/About pages) |
| 撤销栈 | undo stack | Qt `QUndoStack`, one per document, holding snapshot commands |
| 固定步长 | fixed timestep | simulation advances at a fixed interval (60 Hz by default), guaranteeing determinism |
| 逻辑帧 / tick | tick | one simulation update; 60 ticks = 1 second by default |
| 确定性 | deterministic | same content + same input + same seed ⇒ same `stateHash()` at the same tick |
| 精灵批处理 | sprite batch | a 2D rendering technique that batches quads by texture/pipeline (engine `Renderer2D`) |
| 交换链 | swapchain | a set of images presented to the screen in turn; Vulkan's presentation mechanism |
| 渲染通道 | render pass | a Vulkan object describing one rendering pass (clear, draw, present) |
| 管线 | pipeline | the combination of render state and compiled shaders |
| 着色器 | shader | a small program running on the GPU (the engine has sprite vertex/fragment shaders) |
| 校验 | validation | checking content schema, references, and id consistency with the toolchain |
| 诊断信息 | diagnostic | one validation result: severity, code, file, JSON pointer, message |
| 打包 / 归档 | pack / archive | the toolchain packing content into a deterministic `.vstgpack` (with CRC32) |
| 回放 | replay | a deterministic input record `.vstgreplay`, used for regression tests and player replays |
| 脚手架 / 生成器 | scaffold / generator | the toolchain component that writes a project folder and its content (`ProjectGenerator`) |
| 退出码 | exit code | command-line return value: 0 success, 1 validation failure, 2 usage error, etc. (see the toolchain README) |
| 本地化文本 | LocalizedText | a multi-language text value of the form `{"en": "...", "zh-CN": "..."}` |
| 子模块 | submodule | a git submodule referenced by the main repository (`engine/`, `toolchain/`) |
| 布局 | layout | the game screen layout (playfield + sidebar/bottom bar), which affects the canvas logical size |
| 逻辑分辨率 | logical resolution | the game coordinate space size, 960×720 by default; layout may make the canvas larger |
| CMake 目标 | CMake target | one executable or library (e.g. `vstg_designer`, `vstg::engine`) |

**Recap**

- Seven end-to-end flows cover every main path from startup to shutdown; the emphasis is on who calls whom and why order matters.
- The study path has six stages, from "use it" to "change it", with ten exercises from easy to hard.
- The FAQ answers frequent questions about environment, builds, preview consistency, crash investigation, localization, and plugins.
- The glossary standardizes the vocabulary used throughout the book; come back to it whenever a term is unfamiliar.

The Designer guide is now complete: Chapters 1–5 build the big picture and the background knowledge, Chapter 6 walks through the code file by file, and Chapters 7–10 connect the flows and provide a study path and reference material. The next step is to open the editor and change one piece of code following the exercises in Chapter 8 — that is where really understanding a project begins.

## Appendix A — File index

This index maps every code file in this project to the chapter that explains it, so you can study or look up files quickly. Line counts were measured when this guide was written and are only a reading-size indicator.

| Section | File | Lines |
|---|---|---|
| 6.1 | `CMakeLists.txt` | 153 |
| 6.1 | `CMakePresets.json` | 85 |
| 6.1 | `designer/CMakeLists.txt` | 241 |
| 6.10 | `designer/framework/shortcuts/ShortcutManager.cpp` | 432 |
| 6.10 | `designer/framework/shortcuts/ShortcutManager.hpp` | 126 |
| 6.11 | `designer/framework/theme/ThemeManager.cpp` | 168 |
| 6.11 | `designer/framework/theme/ThemeManager.hpp` | 60 |
| 6.12 | `designer/framework/validation/ValidationService.cpp` | 113 |
| 6.12 | `designer/framework/validation/ValidationService.hpp` | 57 |
| 6.13 | `designer/framework/widgets/ColorButton.cpp` | 128 |
| 6.13 | `designer/framework/widgets/ColorButton.hpp` | 72 |
| 6.13 | `designer/framework/widgets/PathActions.cpp` | 206 |
| 6.13 | `designer/framework/widgets/PathActions.hpp` | 96 |
| 6.13 | `designer/framework/widgets/PropertyGrid.cpp` | 303 |
| 6.13 | `designer/framework/widgets/PropertyGrid.hpp` | 141 |
| 6.13 | `designer/framework/widgets/TimelineModel.hpp` | 220 |
| 6.13 | `designer/framework/widgets/TimelineWidget.cpp` | 1480 |
| 6.13 | `designer/framework/widgets/TimelineWidget.hpp` | 314 |
| 6.13 | `designer/framework/widgets/Vector2Edit.cpp` | 83 |
| 6.13 | `designer/framework/widgets/Vector2Edit.hpp` | 57 |
| 6.14 | `designer/platform/vulkan/CanvasWindow.cpp` | 540 |
| 6.14 | `designer/platform/vulkan/CanvasWindow.hpp` | 173 |
| 6.15 | `designer/app/CanvasGlyphs.hpp` | 36 |
| 6.15 | `designer/app/DesignerApplication.cpp` | 605 |
| 6.15 | `designer/app/DesignerApplication.hpp` | 170 |
| 6.15 | `designer/app/LauncherWindow.cpp` | 1066 |
| 6.15 | `designer/app/LauncherWindow.hpp` | 182 |
| 6.15 | `designer/app/MainWindow.cpp` | 1989 |
| 6.15 | `designer/app/MainWindow.hpp` | 311 |
| 6.15 | `designer/app/main.cpp` | 46 |
| 6.16 | `designer/app/dialogs/AboutContent.cpp` | 182 |
| 6.16 | `designer/app/dialogs/AboutContent.hpp` | 66 |
| 6.16 | `designer/app/dialogs/AboutDialog.cpp` | 130 |
| 6.16 | `designer/app/dialogs/AboutDialog.hpp` | 58 |
| 6.16 | `designer/app/dialogs/DialogSupport.hpp` | 226 |
| 6.16 | `designer/app/dialogs/HelpCenter.cpp` | 422 |
| 6.16 | `designer/app/dialogs/HelpCenter.hpp` | 103 |
| 6.16 | `designer/app/dialogs/I18N_KEYS.md` | 225 |
| 6.16 | `designer/app/dialogs/ManualDialog.cpp` | 270 |
| 6.16 | `designer/app/dialogs/ManualDialog.hpp` | 72 |
| 6.16 | `designer/app/dialogs/MarkdownDocument.cpp` | 180 |
| 6.16 | `designer/app/dialogs/MarkdownDocument.hpp` | 51 |
| 6.16 | `designer/app/dialogs/NewProjectDialog.cpp` | 512 |
| 6.16 | `designer/app/dialogs/NewProjectDialog.hpp` | 131 |
| 6.16 | `designer/app/dialogs/ResolutionTestDialog.cpp` | 481 |
| 6.16 | `designer/app/dialogs/ResolutionTestDialog.hpp` | 97 |
| 6.16 | `designer/app/dialogs/SettingsDialog.cpp` | 89 |
| 6.16 | `designer/app/dialogs/SettingsDialog.hpp` | 62 |
| 6.16 | `designer/app/dialogs/SettingsPanel.cpp` | 709 |
| 6.16 | `designer/app/dialogs/SettingsPanel.hpp` | 159 |
| 6.16 | `designer/app/dialogs/ShortcutCheatSheetDialog.cpp` | 360 |
| 6.16 | `designer/app/dialogs/ShortcutCheatSheetDialog.hpp` | 82 |
| 6.16 | `designer/app/dialogs/ShortcutEditorDialog.cpp` | 553 |
| 6.16 | `designer/app/dialogs/ShortcutEditorDialog.hpp` | 109 |
| 6.17 | `designer/app/panels/LogPanel.cpp` | 54 |
| 6.17 | `designer/app/panels/LogPanel.hpp` | 39 |
| 6.17 | `designer/app/panels/ProjectPanel.cpp` | 341 |
| 6.17 | `designer/app/panels/ProjectPanel.hpp` | 76 |
| 6.17 | `designer/app/panels/ValidationPanel.cpp` | 100 |
| 6.17 | `designer/app/panels/ValidationPanel.hpp` | 45 |
| 6.19 | `designer/modules/stage/StageCommands.cpp` | 357 |
| 6.19 | `designer/modules/stage/StageContentQuery.cpp` | 133 |
| 6.19 | `designer/modules/stage/StageEventEditor.cpp` | 590 |
| 6.19 | `designer/modules/stage/StageInspector.cpp` | 392 |
| 6.19 | `designer/modules/stage/StageInspector.hpp` | 87 |
| 6.19 | `designer/modules/stage/StageModule.cpp` | 676 |
| 6.19 | `designer/modules/stage/StageModule.hpp` | 321 |
| 6.19 | `designer/modules/stage/StagePreviewScene.cpp` | 316 |
| 6.19 | `designer/modules/stage/StagePreviewScene.hpp` | 118 |
| 6.19 | `designer/modules/stage/StageSupport.hpp` | 374 |
| 6.19 | `designer/modules/stage/StageTimeline.cpp` | 319 |
| 6.19 | `designer/modules/stage/StageTimeline.hpp` | 62 |
| 6.19 | `designer/modules/stage/StageValidation.cpp` | 210 |
| 6.2 | `designer/framework/assets/AssetDatabase.cpp` | 398 |
| 6.2 | `designer/framework/assets/AssetDatabase.hpp` | 92 |
| 6.20 | `designer/modules/danmaku/DanmakuEmitterEditor.cpp` | 337 |
| 6.20 | `designer/modules/danmaku/DanmakuInspector.cpp` | 220 |
| 6.20 | `designer/modules/danmaku/DanmakuInspector.hpp` | 71 |
| 6.20 | `designer/modules/danmaku/DanmakuModule.cpp` | 696 |
| 6.20 | `designer/modules/danmaku/DanmakuModule.hpp` | 254 |
| 6.20 | `designer/modules/danmaku/DanmakuPreviewScene.cpp` | 251 |
| 6.20 | `designer/modules/danmaku/DanmakuPreviewScene.hpp` | 99 |
| 6.20 | `designer/modules/danmaku/DanmakuQuery.cpp` | 98 |
| 6.20 | `designer/modules/danmaku/DanmakuSupport.hpp` | 286 |
| 6.20 | `designer/modules/danmaku/DanmakuValidation.cpp` | 84 |
| 6.20 | `designer/modules/danmaku/EmitterTimeline.cpp` | 220 |
| 6.20 | `designer/modules/danmaku/EmitterTimeline.hpp` | 59 |
| 6.21 | `designer/modules/bullet/AdvancedBulletEditor.cpp` | 350 |
| 6.21 | `designer/modules/bullet/AdvancedBulletEditor.hpp` | 58 |
| 6.21 | `designer/modules/bullet/AdvancedBulletSim.cpp` | 217 |
| 6.21 | `designer/modules/bullet/AdvancedBulletSim.hpp` | 101 |
| 6.21 | `designer/modules/bullet/BulletDocumentPanel.cpp` | 296 |
| 6.21 | `designer/modules/bullet/BulletDocumentPanel.hpp` | 100 |
| 6.21 | `designer/modules/bullet/BulletEditorSupport.cpp` | 187 |
| 6.21 | `designer/modules/bullet/BulletEditorSupport.hpp` | 164 |
| 6.21 | `designer/modules/bullet/BulletModule.cpp` | 907 |
| 6.21 | `designer/modules/bullet/BulletModule.hpp` | 192 |
| 6.21 | `designer/modules/bullet/BulletPreviewScene.cpp` | 589 |
| 6.21 | `designer/modules/bullet/BulletPreviewScene.hpp` | 144 |
| 6.21 | `designer/modules/bullet/CurvePlot.cpp` | 222 |
| 6.21 | `designer/modules/bullet/CurvePlot.hpp` | 61 |
| 6.21 | `designer/modules/bullet/LaserEditor.cpp` | 377 |
| 6.21 | `designer/modules/bullet/LaserEditor.hpp` | 87 |
| 6.21 | `designer/modules/bullet/LocalizedTextEdit.cpp` | 93 |
| 6.21 | `designer/modules/bullet/LocalizedTextEdit.hpp` | 63 |
| 6.21 | `designer/modules/bullet/MathMotionEditor.cpp` | 829 |
| 6.21 | `designer/modules/bullet/MathMotionEditor.hpp` | 154 |
| 6.21 | `designer/modules/bullet/ShapeEditor.cpp` | 414 |
| 6.21 | `designer/modules/bullet/ShapeEditor.hpp` | 74 |
| 6.21 | `designer/modules/bullet/SpellCardEditor.cpp` | 448 |
| 6.21 | `designer/modules/bullet/SpellCardEditor.hpp` | 58 |
| 6.21 | `designer/modules/bullet/TexturePicker.cpp` | 174 |
| 6.21 | `designer/modules/bullet/TexturePicker.hpp` | 67 |
| 6.22 | `designer/modules/screens/NarrativeWidgets.cpp` | 537 |
| 6.22 | `designer/modules/screens/NarrativeWidgets.hpp` | 219 |
| 6.22 | `designer/modules/screens/ScreenElementPanel.cpp` | 685 |
| 6.22 | `designer/modules/screens/ScreenElementPanel.hpp` | 124 |
| 6.22 | `designer/modules/screens/ScreenPreviewScene.cpp` | 356 |
| 6.22 | `designer/modules/screens/ScreenPreviewScene.hpp` | 151 |
| 6.22 | `designer/modules/screens/ScreensInspector.cpp` | 611 |
| 6.22 | `designer/modules/screens/ScreensInspector.hpp` | 135 |
| 6.22 | `designer/modules/screens/ScreensModule.cpp` | 650 |
| 6.22 | `designer/modules/screens/ScreensModule.hpp` | 170 |
| 6.23 | `designer/modules/story/StoryEndingsEditor.cpp` | 422 |
| 6.23 | `designer/modules/story/StoryEndingsEditor.hpp` | 90 |
| 6.23 | `designer/modules/story/StoryFlowWidget.cpp` | 162 |
| 6.23 | `designer/modules/story/StoryFlowWidget.hpp` | 56 |
| 6.23 | `designer/modules/story/StoryModule.cpp` | 630 |
| 6.23 | `designer/modules/story/StoryModule.hpp` | 172 |
| 6.23 | `designer/modules/story/StoryNodeInspector.cpp` | 588 |
| 6.23 | `designer/modules/story/StoryNodeInspector.hpp` | 102 |
| 6.23 | `designer/modules/story/StoryPreviewScene.cpp` | 252 |
| 6.23 | `designer/modules/story/StoryPreviewScene.hpp` | 124 |
| 6.23 | `designer/modules/story/StoryStructurePanel.cpp` | 601 |
| 6.23 | `designer/modules/story/StoryStructurePanel.hpp` | 127 |
| 6.24 | `designer/modules/character/CharacterInspector.cpp` | 271 |
| 6.24 | `designer/modules/character/CharacterInspector.hpp` | 61 |
| 6.24 | `designer/modules/character/CharacterModule.cpp` | 646 |
| 6.24 | `designer/modules/character/CharacterModule.hpp` | 174 |
| 6.24 | `designer/modules/character/CharacterPreviewScene.cpp` | 532 |
| 6.24 | `designer/modules/character/CharacterPreviewScene.hpp` | 151 |
| 6.24 | `designer/modules/character/PortraitEditor.cpp` | 703 |
| 6.24 | `designer/modules/character/PortraitEditor.hpp` | 134 |
| 6.25 | `designer/modules/background/BackgroundInspector.cpp` | 572 |
| 6.25 | `designer/modules/background/BackgroundInspector.hpp` | 100 |
| 6.25 | `designer/modules/background/BackgroundLocalizedTextEdit.cpp` | 61 |
| 6.25 | `designer/modules/background/BackgroundLocalizedTextEdit.hpp` | 41 |
| 6.25 | `designer/modules/background/BackgroundModule.cpp` | 427 |
| 6.25 | `designer/modules/background/BackgroundModule.hpp` | 133 |
| 6.25 | `designer/modules/background/BackgroundPreviewScene.cpp` | 190 |
| 6.25 | `designer/modules/background/BackgroundPreviewScene.hpp` | 72 |
| 6.25 | `designer/modules/background/BackgroundSupport.cpp` | 44 |
| 6.25 | `designer/modules/background/BackgroundSupport.hpp` | 36 |
| 6.26 | `designer/modules/audio/AudioAuditioner.cpp` | 276 |
| 6.26 | `designer/modules/audio/AudioAuditioner.hpp` | 92 |
| 6.26 | `designer/modules/audio/AudioInspector.cpp` | 671 |
| 6.26 | `designer/modules/audio/AudioInspector.hpp` | 122 |
| 6.26 | `designer/modules/audio/AudioLocalizedTextEdit.cpp` | 60 |
| 6.26 | `designer/modules/audio/AudioLocalizedTextEdit.hpp` | 42 |
| 6.26 | `designer/modules/audio/AudioModule.cpp` | 634 |
| 6.26 | `designer/modules/audio/AudioModule.hpp` | 153 |
| 6.26 | `designer/modules/audio/AudioPreviewScene.cpp` | 408 |
| 6.26 | `designer/modules/audio/AudioPreviewScene.hpp` | 79 |
| 6.26 | `designer/modules/audio/AudioSupport.cpp` | 74 |
| 6.26 | `designer/modules/audio/AudioSupport.hpp` | 48 |
| 6.26 | `designer/modules/audio/AudioTagEditor.cpp` | 123 |
| 6.26 | `designer/modules/audio/AudioTagEditor.hpp` | 66 |
| 6.27 | `designer/modules/fonts/FontLocalizedTextEdit.cpp` | 44 |
| 6.27 | `designer/modules/fonts/FontLocalizedTextEdit.hpp` | 39 |
| 6.27 | `designer/modules/fonts/FontPreviewScene.cpp` | 486 |
| 6.27 | `designer/modules/fonts/FontPreviewScene.hpp` | 100 |
| 6.27 | `designer/modules/fonts/FontsInspector.cpp` | 600 |
| 6.27 | `designer/modules/fonts/FontsInspector.hpp` | 109 |
| 6.27 | `designer/modules/fonts/FontsModule.cpp` | 569 |
| 6.27 | `designer/modules/fonts/FontsModule.hpp` | 134 |
| 6.27 | `designer/modules/fonts/FontsSupport.cpp` | 135 |
| 6.27 | `designer/modules/fonts/FontsSupport.hpp` | 57 |
| 6.28 | `designer/modules/config/BgmStyleTable.cpp` | 284 |
| 6.28 | `designer/modules/config/BgmStyleTable.hpp` | 65 |
| 6.28 | `designer/modules/config/ConfigInspector.cpp` | 634 |
| 6.28 | `designer/modules/config/ConfigInspector.hpp` | 109 |
| 6.28 | `designer/modules/config/ConfigLocalizedTextEdit.cpp` | 56 |
| 6.28 | `designer/modules/config/ConfigLocalizedTextEdit.hpp` | 38 |
| 6.28 | `designer/modules/config/ConfigModule.cpp` | 711 |
| 6.28 | `designer/modules/config/ConfigModule.hpp` | 138 |
| 6.28 | `designer/modules/config/ConfigPreviewScene.cpp` | 532 |
| 6.28 | `designer/modules/config/ConfigPreviewScene.hpp` | 71 |
| 6.28 | `designer/modules/config/ConfigSupport.cpp` | 294 |
| 6.28 | `designer/modules/config/ConfigSupport.hpp` | 74 |
| 6.28 | `designer/modules/config/KeyBindingTable.cpp` | 223 |
| 6.28 | `designer/modules/config/KeyBindingTable.hpp` | 65 |
| 6.28 | `designer/modules/config/KeyCaptureButton.cpp` | 122 |
| 6.28 | `designer/modules/config/KeyCaptureButton.hpp` | 60 |
| 6.28 | `designer/modules/config/ResolutionPresetTable.cpp` | 260 |
| 6.28 | `designer/modules/config/ResolutionPresetTable.hpp` | 64 |
| 6.28 | `designer/modules/config/ScreenLayoutEditor.cpp` | 617 |
| 6.28 | `designer/modules/config/ScreenLayoutEditor.hpp` | 113 |
| 6.29 | `designer/MODULE_GUIDE.md` | 240 |
| 6.29 | `designer/modules/BuiltinModules.cpp` | 35 |
| 6.3 | `designer/framework/canvas/CanvasGeometry.hpp` | 94 |
| 6.3 | `designer/framework/canvas/CanvasManager.cpp` | 401 |
| 6.3 | `designer/framework/canvas/CanvasManager.hpp` | 212 |
| 6.3 | `designer/framework/canvas/PreviewScene.hpp` | 102 |
| 6.30 | `designer/tests/TestCanvasGeometry.cpp` | 133 |
| 6.30 | `designer/tests/TestExpression.cpp` | 754 |
| 6.30 | `designer/tests/TestHarness.hpp` | 211 |
| 6.30 | `designer/tests/TestI18n.cpp` | 713 |
| 6.30 | `designer/tests/TestMain.cpp` | 261 |
| 6.30 | `designer/tests/TestMarkdown.cpp` | 77 |
| 6.30 | `designer/tests/TestProjectFolder.cpp` | 151 |
| 6.30 | `designer/tests/TestSettings.cpp` | 462 |
| 6.30 | `designer/tests/TestShortcuts.cpp` | 495 |
| 6.30 | `designer/tests/TestTheme.cpp` | 230 |
| 6.31 | `designer/resources/app.rc.in` | 7 |
| 6.31 | `designer/resources/i18n/en.json` | 1289 |
| 6.31 | `designer/resources/i18n/ja.json` | 1289 |
| 6.31 | `designer/resources/i18n/ko.json` | 1289 |
| 6.31 | `designer/resources/i18n/zh-CN.json` | 1289 |
| 6.31 | `designer/resources/i18n/zh-TW.json` | 1289 |
| 6.31 | `designer/resources/themes/dark.qss` | 808 |
| 6.31 | `designer/resources/themes/light.qss` | 802 |
| 6.32 | `scripts/build.sh` | 39 |
| 6.32 | `scripts/extract_i18n.py` | 238 |
| 6.32 | `scripts/make_app_icon.py` | 118 |
| 6.32 | `scripts/run.sh` | 15 |
| 6.32 | `scripts/test.sh` | 26 |
| 6.33 | `examples/StarterProject/CMakeLists.txt` | 110 |
| 6.33 | `examples/StarterProject/CMakePresets.json` | 42 |
| 6.33 | `examples/StarterProject/Content/audio/bgm_battle.json` | 22 |
| 6.33 | `examples/StarterProject/Content/audio/bgm_boss.json` | 23 |
| 6.33 | `examples/StarterProject/Content/audio/bgm_night.json` | 22 |
| 6.33 | `examples/StarterProject/Content/audio/sfx_shot.json` | 20 |
| 6.33 | `examples/StarterProject/Content/backgrounds/bg_night.json` | 53 |
| 6.33 | `examples/StarterProject/Content/bullets/advanced/bullet_burst.json` | 30 |
| 6.33 | `examples/StarterProject/Content/bullets/lasers/boss_laser.json` | 30 |
| 6.33 | `examples/StarterProject/Content/bullets/motions/drift_a.json` | 28 |
| 6.33 | `examples/StarterProject/Content/bullets/shapes/bullet_orb.json` | 26 |
| 6.33 | `examples/StarterProject/Content/characters/boss.json` | 68 |
| 6.33 | `examples/StarterProject/Content/characters/player.json` | 68 |
| 6.33 | `examples/StarterProject/Content/config/default.json` | 195 |
| 6.33 | `examples/StarterProject/Content/danmaku/pattern_boss.json` | 140 |
| 6.33 | `examples/StarterProject/Content/danmaku/pattern_intro.json` | 98 |
| 6.33 | `examples/StarterProject/Content/dialogue/boss_intro.json` | 45 |
| 6.33 | `examples/StarterProject/Content/dialogue/intro.json` | 45 |
| 6.33 | `examples/StarterProject/Content/fonts/main_font.json` | 34 |
| 6.33 | `examples/StarterProject/Content/game.json` | 34 |
| 6.33 | `examples/StarterProject/Content/screens/ending.json` | 161 |
| 6.33 | `examples/StarterProject/Content/screens/game_over.json` | 161 |
| 6.33 | `examples/StarterProject/Content/screens/hud.json` | 345 |
| 6.33 | `examples/StarterProject/Content/screens/main_menu.json` | 253 |
| 6.33 | `examples/StarterProject/Content/screens/splash.json` | 161 |
| 6.33 | `examples/StarterProject/Content/screens/title.json` | 161 |
| 6.33 | `examples/StarterProject/Content/spellcards/boss_spell.json` | 49 |
| 6.33 | `examples/StarterProject/Content/stages/stage_01.json` | 174 |
| 6.33 | `examples/StarterProject/Content/stories/main_story.json` | 308 |
| 6.33 | `examples/StarterProject/Source/GameApp.cpp` | 1356 |
| 6.33 | `examples/StarterProject/Source/GameApp.hpp` | 212 |
| 6.33 | `examples/StarterProject/Source/GameInfo.hpp` | 15 |
| 6.33 | `examples/StarterProject/Source/HudStrings.hpp` | 105 |
| 6.33 | `examples/StarterProject/Source/main.cpp` | 172 |
| 6.33 | `examples/StarterProject/cmake/ProjectDefaults.cmake` | 12 |
| 6.33 | `examples/StarterProject/project.vstg.json` | 28 |
| 6.33 | `examples/StarterProject/scripts/build.bat` | 38 |
| 6.33 | `examples/StarterProject/scripts/build.sh` | 52 |
| 6.33 | `examples/StarterProject/scripts/run.bat` | 15 |
| 6.33 | `examples/StarterProject/scripts/run.sh` | 18 |
| 6.4 | `designer/framework/documents/DocumentManager.cpp` | 180 |
| 6.4 | `designer/framework/documents/DocumentManager.hpp` | 82 |
| 6.5 | `designer/framework/i18n/LanguageManager.cpp` | 210 |
| 6.5 | `designer/framework/i18n/LanguageManager.hpp` | 83 |
| 6.6 | `designer/framework/mathexpr/Expression.cpp` | 1167 |
| 6.6 | `designer/framework/mathexpr/Expression.hpp` | 102 |
| 6.7 | `designer/framework/module/BuiltinModules.hpp` | 11 |
| 6.7 | `designer/framework/module/EditorModule.hpp` | 141 |
| 6.7 | `designer/framework/module/ModuleRegistry.cpp` | 118 |
| 6.7 | `designer/framework/module/ModuleRegistry.hpp` | 73 |
| 6.8 | `designer/framework/project/BuildRunner.cpp` | 279 |
| 6.8 | `designer/framework/project/BuildRunner.hpp` | 90 |
| 6.8 | `designer/framework/project/Project.cpp` | 1164 |
| 6.8 | `designer/framework/project/Project.hpp` | 173 |
| 6.8 | `designer/framework/project/ProjectFolder.cpp` | 196 |
| 6.8 | `designer/framework/project/ProjectFolder.hpp` | 39 |
| 6.9 | `designer/framework/settings/EditorSettings.cpp` | 385 |
| 6.9 | `designer/framework/settings/EditorSettings.hpp` | 139 |

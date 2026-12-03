# VulkanSTG Designer

A unified **bullet-hell (STG) creation suite**: one Qt 6 desktop application with
a Vulkan canvas, an embedded game engine, an embedded build toolchain and a
self-building project format. Design levels, danmaku, screens, story, characters,
audio, fonts, configuration and spell cards — then build and play the game from
the same project folder.

- **Engine:** VulkanSTG Engine 2.0 (C++17, Vulkan, deterministic 60 Hz simulation)
- **Editor:** Qt 6 Widgets (`zh-CN`, `zh-TW`, `ja`, `en`, `ko`)
- **Toolchain:** embedded `vstg` (validate · pack · replay · shader · project
  generation)
- **Output:** self-building game projects that open directly in the Designer

![Launcher — Projects page](docs/images/launcher.png)

*The launcher (Projects page): recent projects with monogram badges, folder path,
engine version and last-modified metadata, plus a three-dot menu (open, show in
file manager, copy path, rename, remove), project search and New/Open Project.*

![Launcher — Settings page](docs/images/launcher-settings.png)

*The full settings UI embedded in the launcher as its own page: staged values are
committed with Apply, while language and theme apply immediately.*

![Launcher — About page and help center](docs/images/launcher-help.png)

*The About page embeds the help center: a navigation sidebar with the operation
manual's heading tree and search above the editable About page.*

![VulkanSTG Designer main window](docs/images/designer-main-window.png)

*The Designer with the Stage Editor active: project tree, the single Vulkan Canvas in
the centre, the Stage inspector on the right and the multi-track timeline below.*

![Stage preview on the central canvas](docs/images/stage-preview.png)

*The canvas simulating the starter stage (HUD, player, event markers, letterboxed
960×720 playfield).*

![Designer UI in Simplified Chinese](docs/images/designer-main-window-zh-CN.png)

*The same window with the UI switched to 简体中文 — every editor, dock, timeline and
inspector is localized (the project content itself is localized separately per
document).*

![Screen layout editor](docs/images/screen-layout-editor.png)

*Game screen layout editing: preset swatches (full canvas / Touhou classic / wide /
PC-98 / custom), playfield + sidebar geometry, sidebar title/colour/texture and HUD
overlay, with the canvas preview using the derived canvas size.*

![PC-98 layout preview](docs/images/layout-pc98.png)

*The PC-98 style layout rendered by the engine preview: 960×720 playfield with a
960×140 bottom information bar.*

![Canvas direct selection](docs/images/canvas-selection.png)

*Clicking the canvas selects rendered content (here a stage event marker) and syncs
the timeline and inspector; dragging retimes it as a single undo step.*

![Fullscreen preview](docs/images/fullscreen-preview.png)

*Fullscreen preview (F11): only the Vulkan canvas is visible; Escape restores the
editor exactly.*

![Screens editor with canvas picking](docs/images/screens-canvas-picking.png)

*Screens editor: click-to-select and drag-to-move UI elements directly on the canvas.*

---

## Feature overview

| Area                       | What you can do                                                                                                                                                                                                                                     |
|----------------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Levels**                 | Multi-track stage timeline, waves, boss phases, dialogue, music/effect events, spell cards, background/music/SFX assignment, live simulated preview                                                                                                 |
| **Danmaku**                | Emitter/bullet inspectors, emitter timeline, shape/motion/laser/advanced references, live bullet preview                                                                                                                                            |
| **Screens & main UI**      | Every screen (splash, title, main menu, stage select, HUD, pause, game over, ending, custom): background, music, ambience, UI element layout editor with live preview                                                                               |
| **Splash screens**         | Dedicated splash authoring: fade timing, auto-advance, skip action, logo/text elements                                                                                                                                                              |
| **Story line**             | Scenes, dialogue nodes, choices, branches, flags, jumps, per-locale story text, in-game font per node, portrait expression per line, typewriter preview                                                                                             |
| **Endings**                | Endings are part of the story: title/description, condition flags, ending scene, ending screen, music/art, true-ending flag                                                                                                                         |
| **Characters & portraits** | Character stats/roles, localized names, portrait expressions, frame animations (blink/idle), scale/offset/anchor, portrait preview                                                                                                                  |
| **Backgrounds**            | Scrolling background editor: sky gradient, deterministic star field, ordered texture layers (scroll, repeat, alpha, tint, scale, offset), usage list, runtime-accurate canvas preview                                                               |
| **Bullet design**          | User-defined math motion functions with a safe expression language **and LaTeX math recognition**, live curve plot, C++ code generation, texture import for bullets, custom shapes                                                                  |
| **Advanced bullets**       | Lasers (straight/rotating/sweeping/homing/bent), aimed-at-player shots with spread/lead, custom-shape bullets, split bullets                                                                                                                        |
| **Spell cards**            | Spell card definitions plus screen effects: flash, shake, tint, slowdown, overlay, declare voice, BGM style switch                                                                                                                                  |
| **Music & SFX**            | Audio library (music/SFX/ambience/voice), import, loop/fade, BGM style tags, style-switching rules, auditioning                                                                                                                                     |
| **In-game fonts**          | Import TTF/OTF, size/line-height/locale coverage/usage tags/fallback chain, glyph specimen preview in all five locales                                                                                                                              |
| **Game config**            | Display/resolution presets, volumes, BGM style switching, gameplay key bindings, difficulty/lives/bombs/continues, startup flow — generates the runtime configuration                                                                               |
| **Direct canvas editing**  | Click any rendered content in the canvas to select it and edit it in the inspector — stage events (drag to retime), screen UI elements (drag to move), story nodes/choices, character portrait expressions, danmaku aim targets                     |
| **Game screen layouts**    | Full canvas · Touhou classic (960 playfield + 320 sidebar) · Touhou wide (480 sidebar) · PC-98 (bottom info bar) · fully custom playfield/sidebar geometry with colours, textures, titles and HUD overlays; generated games honour the same layout  |
| **Resolution simulation**  | Test the game at authored resolutions and aspect modes (letterbox/stretch/pixel-perfect integer), DPI-aware framebuffer readout, PNG capture                                                                                                        |
| **Fullscreen preview**     | One-key canvas-only fullscreen (F11), Escape restores the exact window, docks and chrome                                                                                                                                                            |
| **Modern shell**           | JetBrains-style launcher + editor window with session restore; neutral dark-gray theme with soft low-contrast borders, top editor rail, canvas header with playback controls, SVG checkmarks, "open folder" next to paths, sidebar Edit/Rename      |
| **Launcher**               | Launcher (960×640, 3:2): Projects/Settings/About sidebar; recent projects with search, badge, path, engine version, last modified and a three-dot menu (open, reveal, copy path, rename, remove, delete project folder from disk — ⌘⌫ / Ctrl+D); embedded settings + help center; Close Project returns here |
| **Shortcuts**              | Modern defaults for every command, fully customizable bindings with conflict detection, shortcut display in menus/tooltips, cheat sheet, restore defaults per action/category/all                                                                   |
| **Settings**               | Language, theme, canvas, build and startup preferences (Restore the last project / Always show the launcher), shortcut restore, persisted per user; the same panel is embedded as a page inside the launcher                                        |
| **Validation**             | Toolchain-backed content validation (schema, ranges, duplicate ids, cross-file references) in a dock with severity filter                                                                                                                           |
| **Build & run**            | Build/Run the project's game from the editor (CMake + Ninja), streamed build log; the project can also build itself without the editor                                                                                                              |

## Requirements

| Platform             | Dependencies                                                                                                            |
|----------------------|-------------------------------------------------------------------------------------------------------------------------|
| macOS (arm64/x86_64) | Xcode command line tools, CMake ≥ 3.24, Ninja, Qt 6.5+, Vulkan loader + MoltenVK, glslc (shaderc)                       |
| Linux                | GCC ≥ 11 or Clang ≥ 14, CMake ≥ 3.24, Ninja, Qt 6.5+ (Core/Gui/Widgets/Concurrent), Vulkan SDK (headers, loader, glslc) |
| Windows              | MSVC 2022 or MinGW-w64 (GCC ≥ 13), CMake ≥ 3.24, Ninja, Qt 6.5+ (MinGW build), Vulkan SDK                              |

macOS quick install:

```sh
brew install qt ninja cmake vulkan-loader vulkan-headers molten-vk shaderc
```

Windows quick install (Qt's official MinGW build, no Qt account needed):

```powershell
pip install aqtinstall
aqt install-qt windows desktop 6.8.3 win64_mingw -O E:\Software\Qt
```

## Build

```sh
git clone --recurse-submodules https://github.com/frchans/VulkanSTG_Designer.git
cd VulkanSTG_Designer
cmake -S . -B build/dev -G Ninja \
      -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/dev -j 8
```

`engine/` and `toolchain/` are git submodules
([VulkanSTG_Engine](https://github.com/frchans/VulkanSTG_Engine) and
[VulkanSTG_BuildToolchains](https://github.com/frchans/VulkanSTG_BuildToolchains)).
In an existing checkout that was cloned without them, run
`git submodule update --init --recursive` before configuring.

On Windows point `CMAKE_PREFIX_PATH` at the Qt MinGW kit and build with the
MinGW toolchain (CLion's bundled one works):

```bat
cmake -S . -B cmake-build-debug -G Ninja ^
      -DCMAKE_PREFIX_PATH=E:/Software/Qt/6.8.3/mingw_64 ^
      -DCMAKE_BUILD_TYPE=Debug
cmake --build cmake-build-debug --parallel 16
```

The Windows build copies the Qt DLLs, plugins and the MinGW runtime next to the
executables, so Run/Debug from the IDE (and `ctest`) need no Qt entry in `PATH`.

Or with presets:

```sh
cmake --preset release-homebrew-qt
cmake --build --preset release-homebrew-qt
```

Outputs:

- `build/dev/bin/vstg_designer` — the editor
- `build/dev/bin/vstg` — the `vstg` command line toolchain
- `build/dev/bin/vstg_engine_demo` — engine demo game (GLFW backend)
- `build/dev/bin/vstg_tests`, `build/dev/bin/vstg_designer_tests` — test suites
  (`ctest --test-dir build/dev`)
- `build/dev/bin/libvstg_core.*`, `build/dev/bin/libvstg_engine.*` — the engine as a
  shared library, used by every executable above (import libraries in `lib/`)

The engine is built as a shared library by default (`-DVSTG_ENGINE_SHARED=OFF` for a
single-binary build). Games generated by the Designer link the same libraries and
ship through `cmake --build <build-dir> --target package`, which assembles a
`dist/` folder with only the executable, the runtime libraries and `Content/` —
no sources and no object files. See `docs/OPERATION_MANUAL.md` §16 for the app/game
icon and help-page customization.

## Run

```sh
# macOS: point Qt at the Vulkan loader/MoltenVK before the first window is created
QT_VULKAN_LIB=/opt/homebrew/lib/libvulkan.1.dylib ./build/dev/bin/vstg_designer
```

The Designer detects the Homebrew loader automatically when it exists; the
environment variable remains available as an override.

The first window is the launcher unless the previous session ended with a project
open (see [First project](#first-project)). Automation and diagnostic runs can
drive that choice explicitly: `--launcher` starts in the launcher instead of
restoring the last project, and `--launcher-page projects|settings|about` selects
the initial launcher page (use it together with `--launcher`). Other switches used
by CI and the documentation captures include `--project <folder>`,
`--new-project <dir>`, `--new-project-template starter|empty`,
`--rename-project <dir> --rename-to <name>` (renames a project's display name, as
the launcher's *Rename…* does), `--open-project <dir>` (opens a project through
the launcher, exercising the launcher → editor session switch),
`--ui-screenshot <png>` and `--exit-after <ms>`.

## First project

On startup the Designer shows the launcher (Projects page) unless the previous
session ended with a project open — in that case the same project is reopened
directly in the main editor window. **Tools → Settings… → Startup** controls this:
*Restore the last project* (default) or *Always show the launcher*.

1. **New Project** in the launcher (or **File → New Project…**): enter one project
   name (used for every UI locale and as the generated game title), the project ID
   (the folder name), the parent folder and a logical resolution, then pick the
   template: *Example project* (a playable starter slice) or *Blank project* (a
   blank content tree). Keep *Bundle engine sources* enabled for a fully
   self-contained project (recommended).

   ![New Project dialog](docs/images/new-project-dialog.png)

   *The New Project dialog: a single project name, the project ID, the template,
   parent folder, logical resolution and the Bundle engine sources option.*

2. The toolchain generates `project.vstg.json`, the selected `Content/` template,
   the game `Source/`, `CMakeLists.txt` and `scripts/build.sh|.bat`.
3. The project opens in the main editor window. Use the editor switcher in the
   toolbar.
4. **Project → Build** (`Ctrl+B`) and **Project → Run** (`Ctrl+Shift+R`), or close
   the Designer and run `scripts/build.sh` inside the project folder — the folder
   builds itself because it carries (or points at) the embedded engine.
5. **Close Project** (`Ctrl+W`) returns to the launcher. Reopen a recent project
   with a double-click (or `Enter`), use its three-dot menu (*Rename...*, *Show in
   File Manager*, *Remove from Recent Projects*, *Delete Project...*, …), or
   **File → Open Project…** for any project folder that contains
   `project.vstg.json`. *Delete Project...* permanently removes the whole project
   folder from disk (confirmation required; ⌘⌫ on macOS, Ctrl+D on Windows/Linux).

## Documentation

- [docs/CODE_GUIDE.zh-CN.md](docs/CODE_GUIDE.zh-CN.md) — **中文源码导读（零基础）**：
  从项目全景、环境搭建到逐目录逐文件讲解整个 Designer 的代码，并附端到端流程、
  学习路线、常见问题与术语表。
- [docs/CODE_GUIDE.en.md](docs/CODE_GUIDE.en.md) — **English code guide for
  complete beginners**: the same from-scratch, file-by-file walkthrough of the
  Designer codebase, with end-to-end flows, a study path, FAQ and glossary.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — layering, Vulkan canvas
  ownership, launcher/session shell, content model, module framework, project
  system, shutdown invariants.
- [docs/OPERATION_MANUAL.md](docs/OPERATION_MANUAL.md) — the complete creator's
  manual (installation, every editor, shortcuts, project format, troubleshooting).
- [designer/MODULE_GUIDE.md](designer/MODULE_GUIDE.md) — how to write a new feature
  editor module.
- [docs/PROJECT_FORMAT.md](docs/PROJECT_FORMAT.md) — file-by-file project/content
  reference.

The manual is also available inside the application: **Help → Operation Manual**
(`F1`), and from the launcher's **About** page (embedded help center).

## Repository layout

```
VulkanSTG_Designer/
├── engine/      game engine — git submodule, VulkanSTG_Engine
├── toolchain/   build toolchain — git submodule, VulkanSTG_BuildToolchains
├── designer/    Qt 6 editor application (framework + feature modules)
├── docs/        architecture, operation manual, project format
├── scripts/     i18n extraction/validation, helper scripts
├── examples/    sample generated projects
└── templates/   project templates
```

The previous separate editors and engine live untouched under
`../VulkanSTG_Old/` for reference and migration history:
`VulkanSTG_Engine/`, `VulkanSTG_Editor/`, `VulknaSTG_StageEditor/`,
`VulkanSTG_BuildToolchains/`.

## Legacy migration notes

- Old ImGui editors are archived; all editing workflows are now modules of the
  unified Designer.
- The engine API keeps the `vstg::` namespaces (`core`, `data`, `stg`, `gfx`,
  `render`, `preview`, `replay`, `audio`, `app`) so existing game code ports with
  small changes; `vstg::tools::ToolApplication` (ImGui host) was removed.
- Content JSON migrates automatically: `formatVersion: 1` documents are upgraded
  on load (plain names become English `LocalizedText`, new schema fields get
  defaults).

## License

MIT — see [LICENSE](LICENSE). Third-party components keep their own licenses:
nlohmann/json (MIT), stb (public domain/MIT), miniaudio (public domain/MIT-0),
Qt 6 (LGPLv3/GPLv3/commercial — installed separately, not vendored).

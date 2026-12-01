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
| **Modern shell**           | Neutral dark-gray theme with soft low-contrast borders, horizontal editor rail at the top, canvas header with document + playback controls, SVG checkmark indicators, "open folder" next to paths, sidebar Edit/Rename with reference-safe renaming |
| **Shortcuts**              | Modern defaults for every command, fully customizable bindings with conflict detection, shortcut display in menus/tooltips, cheat sheet, restore defaults per action/category/all                                                                   |
| **Settings**               | Language, theme, canvas, build and startup preferences, shortcut restore, persisted per user                                                                                                                                                        |
| **Validation**             | Toolchain-backed content validation (schema, ranges, duplicate ids, cross-file references) in a dock with severity filter                                                                                                                           |
| **Build & run**            | Build/Run the project's game from the editor (CMake + Ninja), streamed build log; the project can also build itself without the editor                                                                                                              |

## Requirements

| Platform             | Dependencies                                                                                                            |
|----------------------|-------------------------------------------------------------------------------------------------------------------------|
| macOS (arm64/x86_64) | Xcode command line tools, CMake ≥ 3.24, Ninja, Qt 6.5+, Vulkan loader + MoltenVK, glslc (shaderc)                       |
| Linux                | GCC ≥ 11 or Clang ≥ 14, CMake ≥ 3.24, Ninja, Qt 6.5+ (Core/Gui/Widgets/Concurrent), Vulkan SDK (headers, loader, glslc) |
| Windows              | MSVC 2022, CMake ≥ 3.24, Ninja, Qt 6.5+, Vulkan SDK                                                                     |

macOS quick install:

```sh
brew install qt ninja cmake vulkan-loader vulkan-headers molten-vk shaderc
```

## Build

```sh
cd VulkanSTG_Designer
cmake -S . -B build/dev -G Ninja \
      -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/dev -j 8
```

Or with presets:

```sh
cmake --preset release-homebrew-qt
cmake --build --preset release-homebrew-qt
```

Outputs:

- `build/dev/bin/vstg_designer` — the editor
- `build/dev/bin/vstg_engine_demo` — engine demo game (GLFW backend)
- `build/dev/vstg_tests` — engine test suite (`ctest --test-dir build/dev`)

## Run

```sh
# macOS: point Qt at the Vulkan loader/MoltenVK before the first window is created
QT_VULKAN_LIB=/opt/homebrew/lib/libvulkan.1.dylib ./build/dev/bin/vstg_designer
```

The Designer detects the Homebrew loader automatically when it exists; the
environment variable remains available as an override.

## First project

1. **File → New Project…** choose a parent folder and a name. Keep *Vendor engine* enabled for a fully self-contained
   project (recommended).
2. The toolchain generates `project.vstg.json`, starter `Content/`, the game
   `Source/`, `CMakeLists.txt` and `scripts/build.sh|.bat`.
3. The project opens automatically. Use the editor switcher in the toolbar.
4. **Project → Build** (`Ctrl+B`) and **Project → Run** (`Ctrl+Shift+R`), or close
   the Designer and run `scripts/build.sh` inside the project folder — the folder
   builds itself because it carries (or points at) the embedded engine.
5. **File → Open Project…** re-opens any project folder that contains
   `project.vstg.json`.

## Documentation

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — layering, Vulkan canvas
  ownership, content model, module framework, project system, invariants.
- [docs/OPERATION_MANUAL.md](docs/OPERATION_MANUAL.md) — the complete creator's
  manual (installation, every editor, shortcuts, project format, troubleshooting).
- [designer/MODULE_GUIDE.md](designer/MODULE_GUIDE.md) — how to write a new feature
  editor module.
- [docs/PROJECT_FORMAT.md](docs/PROJECT_FORMAT.md) — file-by-file project/content
  reference.

The manual is also available inside the application: **Help → Operation Manual**
(`F1`).

## Repository layout

```
VulkanSTG_Designer/
├── engine/      embedded game engine (Vulkan renderer, simulation, content, audio)
├── toolchain/   embedded build toolchain (validation, packing, project generation)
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

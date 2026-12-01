# VulkanSTG Designer — Module Authoring Guide

This document is the contract for every feature module in `designer/modules/`.
Read it completely before writing code. The framework headers are frozen; if you
need an API change, message the lead instead of editing framework files.

## 1. What a module is

Each feature editor is one `EditorModule` subclass:

- **Stage** (`stage`) — levels: multi-track timeline, waves, boss + phases, spell
  cards, background/music/SFX assignment, stage properties, live stage simulation.
- **Danmaku** (`danmaku`) — bullet patterns: emitter inspector, bullet inspector,
  emitter timeline, live pattern preview.
- **Screens** (`screens`) — main UI and every screen (splash, title, main menu,
  stage select, HUD, pause, game-over, custom): background, music, ambience, UI
  element layout editor and preview. Splash screens are screens with
  `ScreenKind::Splash` and are edited here.
- **Story** (`story`) — story-line design, story text writing, scenes, choices,
  branches, endings (endings are part of the story), per-locale text, in-game font
  selection per node, portrait expression per line, live story preview.
- **Character** (`character`) — characters, portraits and portrait animation (expression → texture/frames), name
  localization, shot/bomb, HUD name colour.
- **Background** (`background`) — scrolling backgrounds: library, localized name,
  sky gradient, star field and the ordered scroll-layer list (texture, scroll,
  repeat, alpha, tint, scale, offset), usage list and a runtime-accurate canvas
  preview.
- **Audio** (`audio`) — music/SFX/voice library: import, metadata, loop/fade,
  BGM style tags; BGM style-switching rules live in the Config module.
- **Fonts** (`fonts`) — in-game fonts: import TTF/OTF, pixel size, line height,
  locale coverage, usage tags, fallback chain; live glyph preview.
- **Config** (`config`) — game configuration: display/resolution presets, audio
  volumes + BGM style-switching rules, key bindings (gameplay), gameplay values,
  startup flow; generates the runtime `game.json`/config that the game reads.
- **Bullet** (`bullet`) — bullet designer: custom mathematical motion functions (plain expressions + LaTeX
  authoring/recognition), bullet shapes with imported
  textures, advanced bullets (lasers, aimed-at-player, custom shapes), spell card
  effects, live sandbox preview.

## 2. Required interfaces

```cpp
#include "framework/module/EditorModule.hpp"

class StageModule final : public vstg::designer::EditorModule {
public:
    QString id() const override { return QStringLiteral("stage"); }
    QString titleKey() const override { return QStringLiteral("module.stage.title"); }
    QString iconText() const override { return QStringLiteral("STG"); }
    int order() const override { return 10; }

    void initialize(EditorContext& context) override;   // build widgets, define actions
    void retranslate() override;                        // all user-visible text
    QList<vstg::data::DocumentType> documentTypes() const override;
    bool openDocument(vstg::data::DocumentType type, const QString& id) override;

    QWidget* inspectorWidget() override;                // created lazily, module-owned
    QWidget* timelineWidget() override;                 // may return nullptr
    QWidget* extraPanelWidget() override;               // optional
    QString inspectorTitleKey() const override;
    QString timelineTitleKey() const override;

    QList<QAction*> moduleActions() override;
    PreviewScene* previewScene() override;

    void onActivated() override;
    void onProjectOpened() override;
    void onProjectClosed() override;

    bool hasUnsavedChanges() const override;
    bool saveCurrentDocument(QString* error) override;
    QString currentDocumentName() const override;
};
```

Rules:

- `initialize()` runs once after the main window exists. Store `EditorContext&`.
- Widgets returned from `inspectorWidget()/timelineWidget()/extraPanelWidget()`
  are **module-owned**: create them once (lazily), do not delete them, and expect
  the main window to reparent them when the module is activated/deactivated.
  Parent them to `context.window` at creation.
- `retranslate()` is called on every language switch; rebuild every visible label
  from `i18n.tr(key, fallback)`.
- `openDocument(type, id)` must load the document into the module's editing state,
  reset its preview, and return true. It is called both by the project tree and by
  other modules (e.g. stage → "open referenced pattern").
- `hasUnsavedChanges()/saveCurrentDocument()` power File > Save and the close
  confirmation. Also call `context.documents->markDirty(type, id, true)` whenever
  the user edits, so the shell shows `*` and Save All works.
- Register a factory in your module header:
  `std::unique_ptr<EditorModule> createStageModule();`
  The lead wires it into `designer/modules/BuiltinModules.cpp`; do not edit that
  file yourself.

## 3. Preview scenes and the single Canvas

The Designer has **one** Vulkan rendering surface (the central Canvas). Modules
never create a window, surface or renderer. Instead implement `PreviewScene`
(`framework/canvas/PreviewScene.hpp`) and delegate drawing to the engine preview
classes in `engine/include/vstg/preview/Previews.hpp`:

```cpp
class StagePreviewScene final : public PreviewScene {
    QString previewName() const override { return tr("stage"); }
    QSize logicalSize() const override { return QSize(config.logicalWidth, config.logicalHeight); }
    bool usesTimeline() const override { return true; }
    int timelineLength() const override { return preview.timelineLength(); }
    void onAttached(PreviewServices& services) override;      // load content / textures
    void onProjectReloaded() override;                       // documents changed
    void seek(int tick) override { preview.seek(tick); }
    void advance(int tick) override { preview.advance(1); }
    void draw(vstg::gfx::Renderer2D& r, const PreviewServices& s, double interpolation) override {
        preview.draw(r, *s.assets, *s.fonts, options);
    }
    QString statusLine(int tick) const override;
};
```

- `seek(tick)` must be deterministic: call the engine preview's `seek()` (stage
  and bullet previews rebuild their simulation from tick 0 or use
  `GameSession::seekToTick`).
- Return the document's authored logical resolution from `logicalSize()` — the
  canvas uses it for the resolution simulation.
- Recreate/refresh the preview when the document is edited. Call
  `context.canvas->refreshProject()` after structural changes and update the
  preview object from the module's current document.
- All drawing happens inside the canvas frame; never call Renderer2D yourself
  from a widget paintEvent.

## 4. Data and persistence

The engine `vstg::data::ContentDatabase` (owned by `Project`) is the single source
of truth, loaded from `<project>/Content/**/*.json` (schema v2).

- Read/write documents with the typed finders:
  `context.project->content().findStage(id)` returns `Stage*` (mutable).
- After editing call `context.documents->markDirty(type, id, true)`.
- Saving: `context.project->saveContentDocument(type, id, &error)` (the framework
  does this from the Module's `saveCurrentDocument`; call it there).
- Creating: `context.project->createContentDocument(type, suggestedId, &error)`.
- Deleting: `context.project->deleteContentDocument(type, id, &error)`.
- Reference/usage info: `context.assets->usagesOf(type, id)`.
- Structural JSON changes (adding/removing elements) must be followed by
  `context.canvas->refreshProject()` so textures and previews reload.
- Undo: use `QUndoStack` per document with snapshot commands. A simple template is
  acceptable:

```cpp
class StageSnapshotCommand : public QUndoCommand {
public:
    StageSnapshotCommand(vstg::data::Stage before, vstg::data::Stage after,
                         std::function<void(const vstg::data::Stage&)> apply);
    void undo() override { apply(before_); }
    void redo() override { apply(after_); }
};
```

Bind the module's undo/redo to the shell's `edit.undo`/`edit.redo` actions while
the module is active by connecting in `onActivated()` (disconnect in
`onDeactivated()`), or expose the stack through the inspector widget's focus.
Snapshot-per-edit is acceptable for documents of this size; coalesce continuous
drags (see the timeline widget's `eventMoved` release-only signal).

## 5. i18n rules

- Every user-visible string: `context.i18n->tr("key", "English fallback")`.
- Keys: `<module>.<area>.<name>` e.g. `stage.inspector.background`,
  `story.node.addLine`, `bullet.latex.invalidExpression`.
- Never translate content ids, file names, or JSON keys.
- `retranslate()` must update at least: dock widget titles, labels, buttons,
  combo box item texts, table headers, tooltips, action texts (actions created by
  the module itself; shortcut-managed actions are retranslated by the shell).
- Locales: en, zh-CN, zh-TW, ja, ko. The lead generates/validates catalogs from
  the fallback strings; keep fallbacks concise and stable.

## 6. Shortcuts / actions

```cpp
context.shortcuts->defineAction("stage.insertWave", "tools", "action.stage.insertWave",
                                QKeySequence("Ctrl+Shift+W"), "action.stage.insertWave.desc");
QAction* action = context.shortcuts->ensureAction("stage.insertWave", this);
connect(action, &QAction::triggered, this, &StageModule::insertWave);
```

- Use category `tools` for module commands unless a better existing category fits.
- Return your actions in `moduleActions()`; the shell shows them under
  Tools > Editor Tools > <Module>.
- Do not hardcode shortcuts in widgets; the ShortcutManager owns them.

## 7. Reusable widgets

When available, use:

- `framework/widgets/PropertyGrid.hpp` — sectioned property inspector rows.
- `framework/widgets/TimelineWidget.hpp` + `TimelineModel` — tick-based multi-track
  timeline with playhead/zoom/drag/selection for stage and danmaku editing.
- `framework/widgets/ColorButton.hpp`, `Vector2Edit.hpp`.
  If a widget header is not present yet, use plain Qt layout widgets and switch to
  PropertyGrid/TimelineWidget once they land (they are being written concurrently).

## 8. Building and verifying

Superproject (this is the real build):

```sh
cmake -S "." \
      -B ".build/dev" \
      -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt -DVSTG_DESIGNER_BUILD_TESTS=OFF
cmake --build ".build/dev" -j 8
```

The build is CMake-glob based: new `.cpp` files are picked up automatically (re-run cmake after adding files if your
Ninja is old).

While other agents are concurrently writing files, transient build failures
outside your directory are expected. Fix only errors in your own files and report
the rest. You can compile just your translation units with the flags from
`build/dev/compile_commands.json` (e.g. `clang++ -fsyntax-only ...`).

The application runs with:

```sh
QT_VULKAN_LIB=/opt/homebrew/lib/libvulkan.1.dylib ./build/dev/bin/vstg_designer
```

(Use `QT_QPA_PLATFORM=offscreen` for headless smoke tests where possible.)

## 9. Quality bar

- C++17, Qt 6.12 Widgets, no exceptions for control flow, no raw `new` without a
  parent, warning-clean (`-Wall -Wextra -Wpedantic`).
- Functional editors, not mockups: selecting a document must populate the
  inspector and the canvas preview; editing must persist to JSON through the
  ContentDatabase; the module must survive project reload.
- Handle "no project open", "document missing" and "invalid reference" states
  without crashing. Never leave dangling pointers to `ContentDatabase` entries:
  re-fetch by id after structural changes.
- Keep files focused: one widget class per file is preferred; keep each file under
  ~800 lines.

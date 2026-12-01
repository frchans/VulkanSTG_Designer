# Upgrade round — interaction, layouts and visual refresh (contract)

This document is the frozen contract for the second upgrade round. Every agent
and the lead code against it; do not change a public signature without messaging
the lead.

The round adds:

1. **Canvas direct manipulation** — clicking/dragging content inside the central
   Vulkan Canvas selects it and drives the active module's inspector.
2. **Game screen layouts** — Touhou-style playfield + sidebar layouts, presets and
   fully custom layouts.
3. **Visual refresh** — modern dark-gray shell, checkmark selection style,
   softened borders/low contrast, compact layout with a horizontal editor rail.
4. **Fullscreen preview** with Escape to exit.
5. **"Open folder" actions** next to displayed paths.
6. **Sidebar context menu** gains Edit / Rename (with real id renaming).
7. Everything builds, tests pass, and generated games honor the selected layout.

---

## 1. Canvas pointer contract (`designer/framework/canvas/PreviewScene.hpp`)

The lead adds these to `PreviewScene` (default no-ops, so existing scenes keep
working):

```cpp
struct PreviewPointerEvent {
    vstg::Vec2f logical{};                 // playfield logical coordinates
    QPointF pixel{};                       // canvas pixel coordinates (debug)
    Qt::MouseButton button{Qt::LeftButton};
    Qt::KeyboardModifiers modifiers{};
    bool doubleClick{false};
    int wheelDelta{0};
};

class PreviewScene {
    // ... existing API unchanged ...
    virtual void onPointerPress(const PreviewPointerEvent&) {}
    virtual void onPointerMove(const PreviewPointerEvent&) {}   // only while a button is held
    virtual void onPointerRelease(const PreviewPointerEvent&) {}
    virtual void onPointerDoubleClick(const PreviewPointerEvent&) {}
    virtual void onPointerWheel(const PreviewPointerEvent&) {}
    // Scenes report whether the canvas should show a selection/edit cursor.
    [[nodiscard]] virtual bool wantsPointerInput() const { return false; }
    [[nodiscard]] virtual QString pointerHint() const { return {}; }
};
```

Rules:

- Mapping from window pixels to logical playfield coordinates is done by the
  framework; scenes only ever see logical coordinates.
- Scenes must hit-test against the *rendered* geometry (the same rectangles the
  engine preview draws), select the topmost/highest-priority item, update their
  module's selection and the inspector, and mark the canvas dirty.
- Drags should only commit on release (single undo step per gesture).
- Hit testing must be cheap and allocation-free in the common case.

## 2. Game screen layout (`engine/include/vstg/data/Types.hpp`)

New value types (serialized as part of `GameConfig`):

```cpp
struct ScreenLayoutRect { int x{0}; int y{0}; int width{0}; int height{0}; };

struct GameScreenLayout {
    // Built-in preset id: "full_canvas" | "touhou_classic" | "touhou_wide"
    //                      | "pc98_classic" | "custom"
    std::string preset{"full_canvas"};
    ScreenLayoutRect playfield{0, 0, 960, 720};   // game area inside the canvas
    bool sidebarVisible{false};
    ScreenLayoutRect sidebar{960, 0, 320, 720};
    Color sidebarColor{0.06f, 0.05f, 0.08f, 1.0f};
    std::string sidebarTexture{};
    LocalizedText sidebarTitle{};
    // Optional ScreenSpec id whose UiElements are drawn over the sidebar HUD.
    std::string hudOverlayScreen{};
    bool drawSidebarHud{true};
    bool showFrameBorder{false};                   // thin decorative frame
};

struct GameConfig {
    // ... existing fields ...
    GameScreenLayout layout{};
};
```

Built-in presets (the editor must offer these by name, localized):

| preset id        | canvas   | playfield     | sidebar                      |
|------------------|----------|---------------|------------------------------|
| `full_canvas`    | 960×720  | (0,0,960,720) | hidden                       |
| `touhou_classic` | 1280×720 | (0,0,960,720) | (960,0,320,720)              |
| `touhou_wide`    | 1440×720 | (0,0,960,720) | (960,0,480,720)              |
| `pc98_classic`   | 1440×960 | (0,0,960,720) | (960,0,480,720) panel below? |
| `custom`         | user     | user          | user                         |

`pc98_classic` uses a bottom info bar: canvas 960×860, playfield (0,0,960,720),
sidebar (0,720,960,140) with `sidebarVisible=true`. Use that definition.

Derived canvas size = bounding box of playfield and (if visible) sidebar; the
engine and the Designer canvas use it as the logical canvas size.

Serialization: camelCase (`layout`, `preset`, `playfield`, `sidebarVisible`,
`sidebar`, `sidebarColor`, `sidebarTexture`, `sidebarTitle`, `hudOverlayScreen`,
`drawSidebarHud`, `showFrameBorder`; rects as `{x,y,width,height}` objects).
Loading a `GameConfig` without `layout` fills `full_canvas` defaults (v1/v2
back-compat). `ContentDatabase::makeDefaultGameConfig()` returns
`touhou_classic`.

Engine helpers (in `vstg::data`, implemented by content-engine):

```cpp
namespace vstg::data {
struct ScreenLayoutMetrics {
    int canvasWidth{960};
    int canvasHeight{720};
    Rect playfield{};
    Rect sidebar{};
    bool sidebarVisible{false};
};
[[nodiscard]] ScreenLayoutMetrics layoutMetrics(const GameScreenLayout& layout) noexcept;
// Applies a preset in place (geometry + flags), keeping colors/title/overlay.
void applyScreenLayoutPreset(GameScreenLayout& layout, std::string_view presetId);
[[nodiscard]] std::vector<std::string_view> screenLayoutPresetIds();
}
```

## 3. Engine preview additions (`engine/include/vstg/preview/Previews.hpp`)

```cpp
class StagePreview {
    // Existing API unchanged. New:
    void setLayout(const data::GameScreenLayout& layout);
    [[nodiscard]] data::ScreenLayoutMetrics layoutMetrics() const;
    // Returns the index of the stage event under `logical`, or -1. Uses the
    // rendered event marker strip / event tick lines, tolerant radius ~8px.
    [[nodiscard]] int pickEventAt(Vec2f logical) const;
    // Selection highlight for the given event (draws a selection ring/label).
    void setSelectedEvent(int eventIndex);   // already exists, keep
};

class ScreenPreview {
    // New:
    void setLayout(const data::GameScreenLayout& layout);
    [[nodiscard]] int pickElementAt(Vec2f logical) const;   // index or -1
};

class StoryPreview {
    // New:
    [[nodiscard]] int pickNodeAt(Vec2f logical) const;   // dialogue box/choice hit -> node index
};
```

Rendering rules:

- `StagePreview::draw` renders the game into `layout.playfield` (offset, no
  scaling — the game's authored logical size must equal the playfield size; if
  they differ, fit by centering and report a status warning) and, when
  `sidebarVisible`, draws the sidebar background (color/texture), the
  `hudOverlayScreen` elements (if set) and a default sidebar HUD (HI-SCORE/SCORE/LIVES/BOMBS/POWER/GRAZE, localized
  labels, values from the
  GameSession) inside `layout.sidebar`.
- Draw order: playfield background → playfield content → sidebar background (so
  bullets cannot leak into the sidebar) → sidebar HUD/overlay.
- `ScreenPreview` with `drawGameWorld` renders the game backdrop inside
  `layout.playfield` only, and screen `UiElements` in canvas coordinates.
- Everything remains inside the single Canvas; no extra surfaces.

## 4. Designer shell / UX changes

- **Horizontal editor rail** above the central area (icon glyphs + tooltips,
  checkable, exclusive) replacing the horizontal module toolbar; it uses the
  neutral dark-gray palette. The canvas gets a compact header/tab strip showing
  the active editor + current document name.
- **Theme**: neutral dark gray (Aseprite-like), not near-black. Borders softened (low-contrast 1px separators, no bright
  outlines), selection highlight muted,
  alternating rows subtle. Both `dark` (default) and `light` themes updated.
- **Checkmark style**: `QCheckBox` indicators use an SVG checkmark glyph;
  radio buttons use a filled dot; tri-state uses a dash. New SVG resources (`:/icons/check.svg`, `:/icons/dash.svg`,
  `:/icons/radio-dot.svg`) compiled in;
  Qt6 `Svg` component may be added for rendering (or QSS `image:` with SVG works
  through the image plugin — verify both; prefer adding `Qt6::Svg`).
- **Fullscreen preview**: `View → Fullscreen Preview` (default `F11`), hides all
  docks/menus/toolbars and shows the canvas fullscreen; `Escape` exits; the
  action state stays in sync. On macOS use `showFullScreen()` on the main window
  and restore the previous dock visibility/state on exit.
- **Open folder**: every displayed path gets an adjacent "open folder" action (status bar project path, Settings →
  engine source dir, New Project parent
  directory, About/version paths if shown). Use one reusable helper (`framework/widgets/PathActions.hpp` or similar) so
  behavior is consistent.
- **Left sidebar context menu**: document items get **Edit** (same as open) and **Rename…** in addition to the existing
  entries. Rename changes the document id (`[a-z0-9_-]+`, unique), renames the file through
  `Project::renameContentDocument(type, oldId, newId, error)`, updates references
  inside the project content where the id is used, refreshes the asset database,
  open documents and canvas.

## 5. Project rename API (`designer/framework/project/Project.hpp`)

```cpp
bool renameContentDocument(vstg::data::DocumentType type, const QString& oldId,
                           const QString& newId, QString* error = nullptr);
```

Behavior: validates the new id; ensures uniqueness within the document type;
updates the in-memory document id; writes the new file; deletes the old file;
updates id lists; scans all content documents and rewrites string references
equal to `oldId` for that document type (stage/pattern/dialogue/spellcard/audio/
background/screen/story/font/shape/motion/laser/advanced references), saving
touched documents; emits `documentRenamed(type, oldId, newId)` and
`contentChanged()`. Must be crash-safe (write new file before deleting the old).

---

## 6. Verification requirements

- `cmake --build build/dev -j 8` green, 0 warnings.
- `ctest --test-dir build/dev` green; engine suite green; toolchain suite green.
- `scripts/extract_i18n.py --check` OK.
- App runs with `examples/StarterProject`; canvas pick selection works in
  Screens/Stage/Story at least; layout presets change the canvas (1280×720 /
  1440×720 / 960×860); fullscreen toggles on F11 and exits on Escape.
- Generated project (toolchain) validates strictly, builds, and its runtime uses
  the configured layout (playfield + sidebar at the chosen canvas size).
- Screenshots for the manual: main window (dark gray, rail), layout preset
  preview, fullscreen preview.

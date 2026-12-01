# Bullet Designer module (`designer/modules/bullet`)

The Bullet Designer is the creator-facing authoring surface for every bullet
document type in the content model: **shapes, math/LaTeX motion functions,
lasers, advanced bullets (aim / lead / split) and spell cards** with their
effects. It is one `EditorModule` (`id = "bullet"`, order 20) registered by the
shell through `createBulletModule()` in `BulletModule.hpp`.

## Layout

| File                     | Responsibility                                                                                                                                           |
|--------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------|
| `BulletModule.*`         | module shell: document browser wiring, open/create/clone/delete, dirty state, save, actions, retranslate, preview scene ownership                        |
| `BulletDocumentPanel.*`  | left-hand type combo + document list + New/Clone/Delete                                                                                                  |
| `MathMotionEditor.*`     | **core requirement**: plain-expression and LaTeX authoring for the six `BulletMotion` slots, live validation, curve plot, C++ output, presets, self-test |
| `CurvePlot.*`            | custom-painted sampled-curve widget (auto Y scale, tick grid, error state)                                                                               |
| `ShapeEditor.*`          | `BulletShape` kind/texture/colour/outline/hull + mathexpr hull generator + texture import                                                                |
| `LaserEditor.*`          | `LaserSpec` fields + warmup/active/cooldown lifecycle strip + motion reference                                                                           |
| `AdvancedBulletEditor.*` | `AdvancedBulletSpec` fields (aim, lead, fan, split)                                                                                                      |
| `SpellCardEditor.*`      | `SpellCard` fields (card data, background/portrait, effect parameters, audio)                                                                            |
| `BulletPreviewScene.*`   | the single `PreviewScene`; switches engine `BulletPreview` modes (shape/motion/laser/spellcard) and runs the module's own advanced-bullet simulation     |
| `AdvancedBulletSim.*`    | deterministic advanced-bullet simulation (aim/lead/fan/accel/angular velocity/lifetime/split), seek-replayable                                           |
| `LocalizedTextEdit.*`    | compact per-locale `LocalizedText` editor (five shipped locales)                                                                                         |
| `TexturePicker.*`        | project texture combo + `Import texture…` (calls `Project::importTexture`, refreshes the asset index and canvas)                                         |
| `BulletEditorSupport.*`  | shared editor host (services/callbacks), `BulletUi` i18n binder, reference-combo/colour helpers                                                          |

## Math and LaTeX authoring

`MathMotionEditor` never parses mathematics itself: it drives
`designer/framework/mathexpr/Expression` only.

* **Modes**: *Expression* (`4 + sin(t * 0.05) * 2`) and *LaTeX*
  (`\frac{4 + \sin(t \cdot 0.05)}{2}`). Switching LaTeX → Expression lowers the
  current source with `latexToExpression()`; switching Expression → LaTeX keeps
  the text and validates it as LaTeX.
* **Slots**: speed / angle / accel / x / y / size. Each slot keeps its own
  authoring buffer and mode while the module is open.
* **Validation**: `compile()` / `compileLatex()` with the exact parser error in
  the status label (red) or `LaTeX recognised → <lowered>` (green).
* **Apply** validates *all six* slots first, writes the lowered plain
  expressions into the `BulletMotion` document and stores the active LaTeX
  source in `latexSource`; a single invalid slot opens a warning and writes
  nothing. **Revert** reloads from the document. Applying marks the document
  dirty through `DocumentManager`.
* **Curve plot**: samples the active slot over `t = 0…N` (default 240 ticks,
  spin box up to 20000), auto-scaled with a zero baseline, live on every edit.
* **Generated C++**: `Expression::toCpp()` for the active slot, read-only.
* **Reference panel**: `knownVariables()` / `knownFunctions()`; clicking inserts
  the identifier (functions insert `name(|)` with the caret inside the call).
* **Presets**: spiral, sine wave, accelerating, aimed spread, parametric orbit,
  pulsing size.
* **Run self-test** calls `mathexpr::selfTest()` and reports pass/fail; the same
  command is available as the `bullet.mathSelfTest` action.

## Preview

`BulletPreviewScene` (logical size 960×720) picks the mode from the selected
document:

* `Shape`, `Motion`, `Laser`, `SpellCard` → `vstg::preview::BulletPreview`
  (`setShape`/`setMotion`/`setLaser`/`setSpellCard`), followed by
  `seek(currentTick)` so scrubbing survives edits.
* `AdvancedBullet` → the engine contract has no `setAdvanced`, so the module
  simulates and draws advanced bullets inside the canvas frame itself:
  aim (none/player/player-lead/fixed/random), fan count/spread, speed, accel,
  max speed, angular velocity, lifetime, and a mid-flight split that spawns
  `splitCount` bullets with `splitShapeId`/`splitSpeed`/`splitSpread`.
  `seek()` replays from tick 0, so scrubbing is deterministic.

The inspector's **Preview sandbox** section controls target enabled, player (target) position, enemy (source) position,
a moving-target toggle that makes
`PlayerLead` visible, grid and motion trails. Edits reload the preview
immediately and force a canvas frame (`CanvasManager::seekToTick`).

## i18n

All user-visible strings go through `LanguageManager::translate(key, English)` with
keys under `bullet.*` / `module.bullet.*`. `BulletUi` binds widget texts once and
re-applies them from `retranslate()`; the module also listens to
`LanguageManager::localeChanged` directly because the shell currently only
retranslates shortcut-managed actions and dock titles. Catalogs are generated
from English fallbacks by `scripts/extract_i18n.py`; the module's literal
key/fallback pairs (including the enum label tables) are picked up by it.

Key groups: `module.bullet.title`, `module.bullet.inspector`, `bullet.browser.*`,
`bullet.type.*`, `bullet.common.*`, `bullet.motion.*`, `bullet.shape.*`,
`bullet.laser.*`, `bullet.adv.*`, `bullet.aim.*`, `bullet.spell.*`,
`bullet.effect.*`, `bullet.preview.*`, `bullet.texture.*`, `bullet.saved`,
`bullet.created`, `bullet.cloned`, `bullet.deleted`, `bullet.noProject`,
`action.bullet.*`.

## Known limitations

* `BulletMotion` stores a single `latexSource`; only one slot can persist its
  LaTeX source at a time. The other slots persist the validated lowered
  expressions (their LaTeX buffers stay in the editor session until Apply).
* Apply refuses to write while any of the six slots is invalid (deliberate: a
  typo cannot corrupt the other slots).
* The advanced-bullet preview simulates motion and splitting visually; it does
  not implement player collision/graze resolution (engine hitbox fields are
  authored, and the other preview modes are rendered by the engine).
* Shape hull generator convention: the expression is evaluated once per hull
  point over `t = 0…1` (`tick`, `count`, `pi` available) and returns that
  point's radius on a unit circle. `sides` sets the sample count.
* Fixed/random aim modes use the default downward heading plus the authored
  spread (there is no per-bullet fixed angle field in the content model).
* Target dragging directly on the canvas is not implemented; the target/source
  positions are edited in the inspector sandbox.
* No timeline dock: playback is driven by the canvas toolbar; the scene reports
  a document-derived `timelineLength()` (motion 600, laser lifecycle, spell
  duration, advanced lifetime + split window).
* Texture import copies files into `Content/textures` and stores the
  content-relative path (`textures/<file>`); the engine `AssetManager` loads it.

## Verification

* `ninja -C build/dev vstg_designer` builds and links the whole Designer with
  all 13 Bullet Designer TUs compiled against `-Wall -Wextra -Wpedantic` and no
  warnings from this directory; `build/dev/bin/vstg_designer` links
  successfully with `createBulletModule()` registered by `BuiltinModules.cpp`.
* `QT_QPA_PLATFORM=offscreen build/dev/bin/vstg_designer` stays alive with the
  auto-opened `examples/StarterProject` (Vulkan is unavailable on the offscreen
  platform, which the canvas degrades gracefully), so module init/project-open
  paths run without crashes.
* A headless smoke harness (`/tmp/bullet_harness`, not part of the repo) links
  the real module, framework (`Project`, `AssetDatabase`, `DocumentManager`,
  `ShortcutManager`, `LanguageManager`), the real `resources/i18n` catalogs and
  the engine `BulletPreview`, opens `examples/StarterProject`, and runs 131
  assertions: every document type opens/queues its preview, math/LaTeX
  apply-revert-preset-C++ output, reference insertion, hull table writes,
  deterministic advanced-bullet seek, create/clone/save actions, JSON
  persistence through a fresh `Project`, zh-CN/en retranslation, and safe
  no-project/project-close states.

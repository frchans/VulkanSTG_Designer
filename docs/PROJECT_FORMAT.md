# VulkanSTG Project & Content Format (v2)

Reference for the on-disk project layout, the JSON documents and the conventions
every editor module and generated game follows. Companion documents:
[ARCHITECTURE.md](ARCHITECTURE.md), [OPERATION_MANUAL.md](OPERATION_MANUAL.md).

## 1. Project folder

```
MyGame/
├── project.vstg.json
├── Content/                     content root (schema v2)
├── Source/                      generated game C++ (main.cpp, GameApp.*)
├── CMakeLists.txt               standalone build entry (-DVSTG_ENGINE_DIR)
├── CMakePresets.json
├── cmake/ProjectDefaults.cmake
├── scripts/build.sh|.bat
├── scripts/run.sh|.bat
├── vendor/VulkanSTG_Engine/     optional engine copy (self-build)
├── Builds/<preset>/             build output (git-ignored)
└── Cache/                       regenerable data (git-ignored)
```

### project.vstg.json — ProjectManifest

```json
{
  "formatVersion": 1,
  "projectId": "my_stg",
  "name": { "en": "My STG", "zh-CN": "我的弹幕游戏" },
  "engineVersion": "2.0.0",
  "contentRoot": "Content",
  "sourceRoot": "Source",
  "buildRoot": "Builds",
  "cacheRoot": "Cache",
  "enginePath": "vendor/VulkanSTG_Engine",
  "vendoredEngine": true,
  "defaultLocale": "en",
  "locales": ["en", "zh-CN", "zh-TW", "ja", "ko"],
  "gameManifest": "Content/game.json",
  "buildPreset": "release"
}
```

| Field                       | Meaning                                                |
|-----------------------------|--------------------------------------------------------|
| `projectId`                 | stable id, `[a-z0-9_-]+`, also the default folder name |
| `name`                      | localized project name (LocalizedText)                 |
| `contentRoot`               | content root relative to the project                   |
| `enginePath`                | engine location used when the project is built         |
| `vendoredEngine`            | project carries its own engine copy (`vendor/…`)       |
| `defaultLocale` / `locales` | content localization set                               |

## 2. Content root

```
Content/
├── game.json                       GameManifest
├── characters/<id>.json            Character
├── danmaku/<id>.json               DanmakuPattern
├── stages/<id>.json                Stage
├── dialogue/<id>.json              Dialogue
├── backgrounds/<id>.json           Background
├── audio/<id>.json                 AudioAsset
├── screens/<id>.json               ScreenSpec
├── stories/<id>.json               Story (scenes + endings)
├── fonts/<id>.json                 FontSpec
├── bullets/shapes/<id>.json        BulletShape
├── bullets/motions/<id>.json       BulletMotion
├── bullets/lasers/<id>.json        LaserSpec
├── bullets/advanced/<id>.json      AdvancedBulletSpec
├── spellcards/<id>.json            SpellCard
├── config/<id>.json                GameConfig
├── textures/                       imported images (png/jpg/bmp/tga)
├── audio/bgm/  audio/sfx/          imported music / sound effects
└── fonts/                          imported TTF/OTF/TTC
```

Rules:

- **id = filename stem**, `[a-z0-9_-]+`, unique per directory. References are ids.
- Every document has `"formatVersion": 2`. Version 1 documents load and migrate
  transparently (plain `name`/`title` strings become English `LocalizedText`,
  missing fields receive defaults).
- Writes are atomic and deterministic (sorted keys, 2-space indent) so diffs and
  rebuilds are stable.
- Unknown fields are preserved on load where the schema allows it; unknown
  `formatVersion` is rejected with `file:line` diagnostics.

## 3. Common value types

| Type            | JSON                                                      | Example                           |
|-----------------|-----------------------------------------------------------|-----------------------------------|
| `LocalizedText` | object locale→string (a plain string is accepted as `en`) | `{"en":"Boss","zh-CN":"Boss 战"}` |
| `Color`         | `[r,g,b,a]` floats 0..1                                   | `[1,0.35,0.35,1]`                 |
| `Vec2`          | `[x,y]`                                                   | `[480,640]`                       |
| `Rect`          | `[x,y,w,h]`                                               | `[0,0,200,48]`                    |
| enum            | lower_snake_case string                                   | `"left_to_right"`                 |
| tick time       | integer ticks at `tickRate` (default 60)                  | `120` = 2 s                       |
| angles          | degrees                                                   | `45`                              |

Locales: `en`, `zh-CN`, `zh-TW`, `ja`, `ko`. Resolution order:
active locale → `en` → first authored entry.

## 4. game.json — GameManifest

```json
{
  "formatVersion": 2,
  "id": "game",
  "title": {"en": "Vulkan STG"},
  "logicalWidth": 960,
  "logicalHeight": 720,
  "tickRate": 60,
  "defaultLocale": "en",
  "locales": ["en","zh-CN","zh-TW","ja","ko"],
  "splashScreen": "splash",
  "titleScreen": "title",
  "story": "story_main",
  "startupStage": "stage1",
  "gameConfig": "default"
}
```

`logicalWidth/Height` define the game coordinate space and the default canvas
resolution simulation size. Empty entry points fall back to the first authored
document of that type.

## 5. Document quick reference

### Stage (`stages/<id>.json`)

```json
{
  "formatVersion": 2,
  "id": "stage1",
  "name": {"en": "Night Forest"},
  "background": "bg_forest",
  "music": "bgm_stage1",
  "bossMusic": "bgm_boss",
  "bgmStyle": "calm",
  "length": 5400,
  "playerSpawn": [480, 640],
  "storyScene": "",
  "endingId": "",
  "events": [
    {"tick": 120, "type": "wave",
     "wave": {"sprite":"enemy_fairy","pattern":"spiral_orbs","count":6,
              "spawnInterval":30,"hp":30,"path":"left_to_right",
              "start":[80,160],"end":[880,160],"speed":1.6,"dropItem":"point"}},
    {"tick": 2400, "type": "boss",
     "boss": {"characterId":"remilia","name":{"en":"Remilia"},"hp":3000,
              "enter":[480,180],"music":"bgm_boss","bgmStyle":"boss",
              "phases":[{"hp":1000,"duration":1200,"pattern":"arrow_storm",
                         "spellCard":"spell_starfall","label":{"en":"Starfall"}}]}},
    {"tick": 5200, "type": "clear"}
  ]
}
```

Event `type`: `wave` · `dialogue` · `boss` · `clear` · `music` · `effect` ·
`spellcard` · `wait`.

### DanmakuPattern (`danmaku/<id>.json`)

```json
{
  "formatVersion": 2, "id": "spiral_orbs", "name": {"en": "Spiral Orbs"}, "loop": true,
  "emitters": [
    {"id":"e1","type":"spiral","startTick":0,"duration":300,"interval":6,"count":8,
     "angle":0,"spread":360,"speed":2.6,"speedJitter":0.2,"angleJitter":0,
     "accel":0,"maxSpeed":0,"angularVelocity":0,"aim":"none","aimSpread":0,
     "aimLeadTicks":0,"spinPerWave":6,"origin":[0,0],
     "bullet":{"sprite":"bullet_orb_red","color":[1,0.35,0.35,1],"size":12,
               "hitbox":2.6,"grazeRadius":10,"lifetime":420,"shapeId":""},
     "shapeId":"","motionId":"","laserId":"","advancedId":""}
  ]
}
```

### Other documents

| Type                 | Key fields                                                                                                                                                                                                                                                                                  |
|----------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `Character`          | `name`, `role`, `sprite`, `focusSprite`, `speed`, `focusSpeed`, `hitbox`, `lives`, `bombs`, `defaultFont`, `nameColor`, `portraits[]` (`id`, `label`, `texture`, `frames[{texture,durationTicks}]`, `loop`, `scale`, `offset`, `anchorX/Y`)                                                 |
| `Dialogue`           | `name`, `lines[]` (`speaker`, `portrait`, `side`, `text`, `duration`, `fontId`, `voiceId`, `expression`)                                                                                                                                                                                    |
| `Background`         | `name`, `topColor`, `bottomColor`, `starCount`, `starSpeed`, `starColor`, `layers[]` (`texture`, `scroll`, `repeat`, `alpha`, `tint`, `scale`, `offset`)                                                                                                                                    |
| `AudioAsset`         | `title`, `path`, `category` (`music/sfx/ambience/voice`), `volume`, `loop`, `fadeInTicks`, `fadeOutTicks`, `styleTags[]`, `loopStartTick`, `durationTicks`                                                                                                                                  |
| `ScreenSpec`         | `title`, `kind` (`splash/title/main_menu/stage_select/hud/pause/game_over/story/ending/custom`), `background`, `music`, `ambience`, `elements[]`, `autoAdvanceTicks`, `nextScreen`, `skipAction`, `fadeInTicks`, `fadeOutTicks`, `drawGameWorld`                                            |
| `UiElement`          | `id`, `kind` (`label/button/image/bar/panel/spacer`), `text`, `texture`, `rect`, `rotation`, `color`, `textColor`, `fontId`, `fontSize`, `zOrder`, `visible`, `action`, `actionTarget`, `visibleFlag`, `name`, `value`, `barColor`                                                          |
| `Story`              | `title`, `startScene`, `scenes[]` (`id`, `name`, `backgroundId`, `musicId`, `nodes[]`), `endings[]`                                                                                                                                                                                         |
| `StoryNode`          | `kind` (`line/choice/jump/end/ending/music_change/background_change/effect/wait`), `speakerId`, `expression`, `side`, `text`, `fontId`, `autoAdvanceTicks`, `voiceId`, `backgroundId`, `musicId`, `effectId`, `choices[]`, `targetScene`, `setFlag`, `requireFlag`, `endingId`, `waitTicks` |
| `EndingSpec`         | `id`, `title`, `description`, `condition`, `sceneId`, `screenId`, `musicId`, `backgroundId`, `imageTexture`, `trueEnding`, `sortOrder`                                                                                                                                                      |
| `FontSpec`           | `name`, `family`, `file`, `pixelSize`, `weight`, `italic`, `pixelArt`, `lineHeight`, `letterSpacing`, `locales[]`, `usages[]`, `fallbackId`                                                                                                                                                 |
| `BulletShape`        | `name`, `kind` (`texture/circle/ellipse/polygon/ring/star/capsule`), `texture`, `color`, `radius`, `outline`, `additive`, `sides`, `innerRadius`, `points[]`, `generatorExpression`                                                                                                         |
| `BulletMotion`       | `name`, `kind`, `speedExpression`, `angleExpression`, `accelExpression`, `xExpression`, `yExpression`, `sizeExpression`, `latexSource`, `variables[]`                                                                                                                                       |
| `LaserSpec`          | `name`, `kind`, `width`, `length`, `warmupTicks`, `activeTicks`, `cooldownTicks`, `rotateSpeed`, `lengthSpeed`, `hitboxEnabled`, `grazeEnabled`, `texture`, `color`, `warmupAlpha`, `motionId`                                                                                              |
| `AdvancedBulletSpec` | `name`, `shapeId`, `motionId`, `aim`, `aimSpread`, `aimLeadTicks`, `count`, `spread`, `speed`, `accel`, `maxSpeed`, `angularVelocity`, `lifetime`, `hitbox`, `grazeRadius`, `splitShapeId`, `splitAtTick`, `splitCount`, `splitSpeed`, `splitSpread`                                        |
| `SpellCard`          | `name`, `owner`, `characterId`, `patternId`, `durationTicks`, `hp`, `bonus`, `timeOut`, `backgroundTexture`, `backgroundTint`, `portraitExpression`, `effectKind`, effect parameters, `startSfx`, `declareVoice`, `bgmStyle`                                                                |
| `GameConfig`         | `title`, display fields, audio volumes + `bgmStyles[]`, `keyBindings[]`, gameplay fields, startup entry points                                                                                                                                                                              |

## 6. Motion expressions (BulletMotion)

Expressions are parsed and validated by the Designer (`framework/mathexpr`) and
also evaluated by the game runtime for motion documents.

- Variables: `t` (ticks since spawn), `tick`, `speed`, `angle`, `x`, `y`,
  `playerX`, `playerY`, `size`, `count`.
- Constants: `pi`, `e`, `tau`.
- Operators: `+ - * / % ^`, comparisons, `&& || !`, ternary `?:`.
- Functions: `sin cos tan asin acos atan atan2 sqrt abs min max clamp floor ceil
  round trunc exp ln log log10 pow sign step smoothstep lerp if`.
- LaTeX authoring supports `\frac`, `\sqrt`, `\cdot`, `\times`, `\div`, `\sin`,
  `\cos`, `\tan`, `\arcsin`, `\arccos`, `\arctan`, `\log`, `\ln`, `\exp`,
  `\pi`, `^{...}`, `\left( \right)`, `\le \ge \ne`, `\operatorname{name}(…)`.
  Matrices, sums, integrals and limits are rejected with an explicit error.

`latexSource` keeps the authored LaTeX for documentation; the compiled expression
slots are what the runtime evaluates.

## 7. Validation

`vstg validate <Content>` (toolchain) / Project → Validate (Designer) checks:

- schema, required fields, types, ranges, enum values, `formatVersion`;
- duplicate ids and filename/id mismatches;
- cross-file references (all id fields must resolve);
- texture references when `textures/` is non-empty;
- event ordering and the presence of a clear event (warnings);
- unreferenced documents (optional warnings).

Diagnostics are `{severity, code, file, pointer, message}`; `--strict` promotes
warnings to failures. Exit codes and JSON reports are documented in the toolchain
README.

## 8. Replays and packs

- `.vstgreplay` — deterministic input record (`160-byte header + 8-byte input
  records`, CRC checked) used for regression tests and player replays.
- `.vstgpack` — deterministic content archive (magic, version, per-entry CRC32,
  4-byte aligned payloads, sorted paths, traversal-safe unpack). Built with
  `vstg pack`, verified with `vstg verify`, extracted with `vstg unpack`.

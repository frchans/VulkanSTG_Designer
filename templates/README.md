# Project templates

Generated game projects are produced by the embedded build toolchain
(`toolchain/include/vstg/toolchains/project_generator.hpp`, CLI `vstg init`).
Templates select how much content the generator writes:

| Template  | What it generates                                                                                                                                                                                                                                                                            |
|-----------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `starter` | Default. A playable vertical slice: `splash → title → main menu → story prologue → stage (waves, boss, spell card) → stage clear → ending scene → ending screen`, plus the starter PNG art and WAV music/SFX.                                                                                 |
| `empty`   | A blank content tree: `project.vstg.json`, `Content/game.json`, `Content/config/default.json`, one gradient background (`bg_default`), splash/title boot screens and `fonts/main_font.json`. No stage, character, story, dialogue, danmaku, audio, extra screens or binary assets. Creators add their own content in the Designer and then set the config entry points (`startupStage`, `story`, `endingScreen`). |

Both templates also write the runnable `Source/` game, `CMakeLists.txt`,
CMake presets, build/run scripts and a README, so every generated folder is
self-building (`scripts/build.sh` / `scripts/build.bat`) and can be opened
directly in the Designer (`project.vstg.json` at its root).

A generated `starter` example is checked in at
[`../examples/StarterProject`](../examples/StarterProject).

The Designer offers the same choice in **File → New Project…**: *With example
content (starter project)* or *Empty project (start from scratch)*.

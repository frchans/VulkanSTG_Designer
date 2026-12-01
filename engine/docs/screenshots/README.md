# Screenshots

These images are captured with the engine's own readback API (no OS screenshot
permission needed):

* `title.png` -- `vstg_engine_demo --smoke 90 --show-title --screenshot docs/screenshots/title.png`
* `gameplay.png` -- `vstg_engine_demo --smoke 180 --screenshot docs/screenshots/gameplay.png`
* `tool_application.png` --
  `vstg_tool_smoke_example --content <engine>/assets/content --frames 90 --screenshot docs/screenshots/tool_application.png`
* `danmaku_editor.png` -- from the Danmaku Editor repo:
  `vstg_danmaku_editor --screenshot docs/screenshots/danmaku_editor.png --frames 240`
  (shows the `DanmakuPreview` inside the tool host; bullets must be moving/spread)

They are downscaled to 960 px wide from the 2560 px MoltenVK framebuffer for
repository size. Re-run the commands from the build directory after building
with `VSTG_BUILD_EXAMPLES=ON`.

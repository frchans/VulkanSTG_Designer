# Vendored third-party code

The engine vendors everything it needs at runtime so builds are offline and
reproducible. Each directory keeps its upstream licence text.

| Directory   | Contents                                                                                                | Version                                | Licence                                        |
|-------------|---------------------------------------------------------------------------------------------------------|----------------------------------------|------------------------------------------------|
| `stb/`      | `stb_image.h` (PNG decode), `stb_image_write.h` (PNG encode for screenshots)                            | stb_image v2.34, stb_image_write v1.16 | Public domain / MIT (dual) — see `stb/LICENSE` |
| `nlohmann/` | `json.hpp` single-header JSON                                                                           | v3.11.3                                | MIT — see `nlohmann/LICENSE.MIT`               |
| `imgui/`    | Dear ImGui + `backends/imgui_impl_glfw.*` + `backends/imgui_impl_vulkan.*`                              | v1.91.9b                               | MIT — see `imgui/LICENSE.txt`                  |
| `font/`     | `glcdfont.c` classic 5x7 bitmap font, converted by `tools/generate_font.py` into `src/gfx/FontData.hpp` | Adafruit GFX classic font              | BSD — see `font/LICENSE.txt`                   |

Notes:

* The PNGs under `assets/content/textures/` are generated procedurally by
  `tools/generate_assets.py` (Pillow) and are original work under this
  repository's MIT licence. No Touhou Project art is included.
* The SPIR-V in `src/gfx/EmbeddedShaders.cpp` is compiled from the GLSL in
  `shaders/` (written for this project) by `tools/embed_shaders.py`; provenance
  details are in `shaders/README.md`.
* `stb_image.h` and `stb_image_write.h` are compiled into `vstg_engine` only.
  nlohmann/json is compiled into `vstg_core` only. Neither header is installed.
* Vendored ImGui is compiled into the optional `vstg_engine_tools` target; its
  public headers are exposed transitively to editor targets.

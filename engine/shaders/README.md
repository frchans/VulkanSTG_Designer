# Shaders

The engine's 2D sprite pipeline is implemented by two GLSL 450 shaders:

| File          | Stage    | Purpose                                                                                        |
|---------------|----------|------------------------------------------------------------------------------------------------|
| `sprite.vert` | vertex   | Transforms logical-pixel vertices by the frame orthographic projection and forwards UV/colour. |
| `sprite.frag` | fragment | Samples the per-draw combined image sampler and multiplies by the vertex colour.               |

The SPIR-V is **embedded** in the library (`src/gfx/EmbeddedShaders.cpp`) and is
committed to the repository, so building and running the engine never requires a
shader compiler. Only changing the shaders requires one.

Regenerate the embedded arrays with:

```sh
python3 tools/embed_shaders.py            # uses glslc from PATH
python3 tools/embed_shaders.py --glslc /path/to/glslc
```

`glslc` comes from the Vulkan SDK (`shaderc`) or from Homebrew (`brew install
shaderc`). The generated arrays target SPIR-V for Vulkan 1.1 (`glslc
--target-env=vulkan1.1 -O`), which is what MoltenVK on macOS requires.

Provenance/licence: the GLSL in this directory was written for this project and
is covered by the repository's MIT licence. The generator script only wraps the
compiler output and adds no third-party code.

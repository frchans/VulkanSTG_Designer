// =============================================================================
// Vendored miniaudio implementation
// =============================================================================
//
// miniaudio is a single-header library: one translation unit in the program has
// to define MINIAUDIO_IMPLEMENTATION to emit the actual code. Keeping that here
// means:
//   * include/vstg/audio/AudioEngine.hpp (and every other public header) never
//     sees miniaudio, which keeps the public API dependency-free;
//   * only the audio backend pays the compile cost of the ~4 MB implementation;
//   * the whole file disappears from the build when VSTG_ENGINE_WITH_AUDIO is
//     undefined (VSTG_BUILD_AUDIO=OFF), so disabled builds stay lean.
//
// When VSTG_BUILD_AUDIO=OFF, engine/CMakeLists.txt excludes src/audio/**; this
// guard additionally keeps a manual compilation of the file harmless (it
// becomes an empty translation unit).
//
// NOTE: if this file ever defines feature-tuning macros such as MA_NO_* to trim
// the backend, AudioEngine.cpp must define exactly the same ones. miniaudio.h
// changes its declarations based on those macros, and a mismatch between the
// two translation units would be an ABI violation.
// =============================================================================

#if defined(VSTG_ENGINE_WITH_AUDIO)

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio/miniaudio.h>

#endif // defined(VSTG_ENGINE_WITH_AUDIO)

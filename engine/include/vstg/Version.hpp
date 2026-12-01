#pragma once

// VSTG Engine semantic version. Kept in sync by CMake.
#define VSTG_VERSION_MAJOR 1
#define VSTG_VERSION_MINOR 0
#define VSTG_VERSION_PATCH 0

namespace vstg
{
    inline constexpr int kVersionMajor = VSTG_VERSION_MAJOR;
    inline constexpr int kVersionMinor = VSTG_VERSION_MINOR;
    inline constexpr int kVersionPatch = VSTG_VERSION_PATCH;
} // namespace vstg

#!/usr/bin/env bash
# Run every automated check available in this checkout.
set -euo pipefail
cd "$(dirname "$0")/.."

engine_build="${ENGINE_BUILD_DIR:-/tmp/vstg_engine_build}"
echo "==> engine tests"
if [[ ! -f "$engine_build/CMakeCache.txt" ]]; then
    cmake -S engine -B "$engine_build" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
          -DVSTG_BUILD_GLFW_BACKEND=ON -DVSTG_BUILD_AUDIO=ON -DVSTG_BUILD_TESTS=ON
fi
cmake --build "$engine_build" -j "$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 8)"
ctest --test-dir "$engine_build" --output-on-failure

echo "==> toolchain tests"
toolchain_build="${TOOLCHAIN_BUILD_DIR:-/tmp/vstg_tc_build}"
if [[ ! -f "$toolchain_build/CMakeCache.txt" ]]; then
    cmake -S toolchain -B "$toolchain_build" -G Ninja -DCMAKE_BUILD_TYPE=Debug
fi
cmake --build "$toolchain_build" -j "$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 8)"
ctest --test-dir "$toolchain_build" --output-on-failure

echo "==> i18n catalogs"
python3 scripts/extract_i18n.py --check

echo "all checks passed"

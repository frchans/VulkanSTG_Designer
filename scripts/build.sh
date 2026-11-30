#!/usr/bin/env bash
# Build VulkanSTG_Designer (engine + toolchain + Qt editor).
#
#   ./scripts/build.sh [debug|release] [extra cmake args...]
#
# Environment overrides:
#   QT_PREFIX   Qt 6 installation prefix (default: Homebrew qt on macOS)
#   BUILD_DIR   build directory (default: build/<preset>)
set -euo pipefail

cd "$(dirname "$0")/.."
preset="${1:-debug}"
shift || true

case "$preset" in
    debug)   build_type="Debug" ;;
    release) build_type="RelWithDebInfo" ;;
    *)       echo "usage: $0 [debug|release] [extra cmake args...]" >&2; exit 2 ;;
esac

if [[ -z "${QT_PREFIX:-}" ]]; then
    for candidate in /opt/homebrew/opt/qt /usr/local/opt/qt /opt/qt6; do
        if [[ -d "$candidate" ]]; then QT_PREFIX="$candidate"; break; fi
    done
fi
if [[ -z "${QT_PREFIX:-}" ]]; then
    echo "error: Qt 6 not found; set QT_PREFIX=/path/to/Qt" >&2
    exit 1
fi

build_dir="${BUILD_DIR:-build/$preset}"
if [[ ! -f "$build_dir/CMakeCache.txt" ]]; then
    cmake -S . -B "$build_dir" -G Ninja \
          -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
          -DCMAKE_BUILD_TYPE="$build_type" "$@"
fi

cmake --build "$build_dir" -j "$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 8)"
echo "==> built: $build_dir/bin/vstg_designer"

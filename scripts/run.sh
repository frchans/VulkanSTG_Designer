#!/usr/bin/env bash
# Launch the Designer. On macOS points Qt at the Vulkan loader (MoltenVK).
set -euo pipefail
cd "$(dirname "$0")/.."
binary="${1:-build/debug/bin/vstg_designer}"
if [[ ! -x "$binary" ]]; then
    echo "error: $binary not found — run ./scripts/build.sh first" >&2
    exit 1
fi
if [[ -z "${QT_VULKAN_LIB:-}" ]]; then
    for candidate in /opt/homebrew/lib/libvulkan.1.dylib /usr/local/lib/libvulkan.1.dylib; do
        if [[ -f "$candidate" ]]; then export QT_VULKAN_LIB="$candidate"; break; fi
    done
fi
exec "$binary" "${@:2}"

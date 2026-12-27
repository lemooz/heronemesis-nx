#!/usr/bin/env bash
# Reproducible Switch NRO build script for Marvel Nemesis NX (runs in devkitPro MSYS2 bash).
# Usage:
#   ./scripts/build_switch.sh                 # Full deko3d NRO build
#   TARGET=host_check ./scripts/build_switch.sh   # Fast host/runtime compile check
#   CMAKE_EXTRA="-DPORT_LTO=ON" ./scripts/build_switch.sh
#   CMAKE_EXTRA="-DPORT_RENDERER=gl" ./scripts/build_switch.sh
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
GAME="$ROOT/port"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export PATH="$DEVKITPRO/tools/bin:$DEVKITPRO/devkitA64/bin:$PATH"
BUILD="${BUILD_DIR:-$ROOT/build/switch-dk}"
GEN="Unix Makefiles"
if command -v ninja >/dev/null 2>&1; then GEN=Ninja; fi

PY="${PYTHON_EXECUTABLE:-}"
[ -z "$PY" ] && PY="$(ls /c/Users/*/AppData/Local/Programs/Python/*/python.exe /c/Users/*/AppData/Local/Python/*/python.exe 2>/dev/null | head -1 || true)"

cmake -S "$ROOT/host-switch" -B "$BUILD" -G "$GEN" \
    -DPORT_GAME_DIR="$GAME" \
    -DPORT_RENDERER="${PORT_RENDERER:-dk}" \
    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    ${PY:+"-DPYTHON_EXECUTABLE=$PY"} \
    ${CMAKE_EXTRA:-}

if [ "$GEN" = "Unix Makefiles" ]; then
    find "$BUILD" -name build.make -path '*/CMakeFiles/*' | while read -r f; do
        d="$(dirname "$f")"
        [ -f "$d/compiler_depend.ts" ] || : > "$d/compiler_depend.ts"
        [ -f "$d/compiler_depend.make" ] || : > "$d/compiler_depend.make"
    done
fi

if [ -n "${TARGET:-}" ]; then
    cmake --build "$BUILD" -j "${JOBS:-6}" --target "$TARGET"
else
    cmake --build "$BUILD" -j "${JOBS:-6}"
    if [ -n "$PY" ]; then
        for f in "$BUILD"/*.elf "$BUILD"/*.nro; do
            [ -f "$f" ] && "$PY" "$ROOT/tools/patch_gcs.py" "$f"
        done
    fi
fi

ls -la "$BUILD"/*.nro 2>/dev/null || true

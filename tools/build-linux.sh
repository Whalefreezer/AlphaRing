#!/bin/sh
# Cross-builds WTSAPI32.dll on Linux with clang-cl, in the local podman image `alpharing-xwin:llvm19` (LLVM 19 and the
# Windows SDK at /xwin). SDL2 comes from a vcpkg_installed made for x64-windows-xwin: DEPS says where.
# Output: build/xwin/WTSAPI32.dll. Nothing is installed.
set -e
root=$(cd "$(dirname "$0")/.." && pwd)
DEPS=${DEPS:-$HOME/dev/alpharing-port/megabitt-1.3.5/vcpkg_installed/x64-windows-xwin}
exec podman run --rm --security-opt label=disable -v "$root":/workspace -v "$DEPS":/deps:ro -w /workspace \
    localhost/alpharing-xwin:llvm19 sh -ec '
cmake -S . -B build/xwin -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/workspace/cmake/toolchain-cross-win64.cmake \
  -DSDL2_DIR=/deps/share/sdl2 -DSDL2_mixer_DIR=/deps/share/SDL2_mixer > build/xwin-configure.log 2>&1 || { cat build/xwin-configure.log; exit 1; }
cmake --build build/xwin --target ${TARGET:-WTSAPI32} -- -k 0'

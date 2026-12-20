#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
"$root_dir/scripts/bootstrap.sh" windows
cmake_bin="$root_dir/.tools/install/cmake/bin/cmake"
"$cmake_bin" -S "$root_dir" -B "$root_dir/build/windows" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$root_dir/cmake/toolchains/mingw-w64.cmake" \
    -DVECTORDASH_BUILD_TESTS=OFF \
    -DVECTORDASH_RAYLIB_SOURCE_DIR="$root_dir/.tools/src/raylib-5.5"
"$cmake_bin" --build "$root_dir/build/windows" --parallel 2

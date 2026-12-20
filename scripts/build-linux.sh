#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
"$root_dir/scripts/bootstrap.sh" linux
cmake_bin="$root_dir/.tools/install/cmake/bin/cmake"
sysroot="$root_dir/.tools/sysroot/usr"
"$cmake_bin" -S "$root_dir" -B "$root_dir/build/linux" \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DVECTORDASH_BUILD_TESTS=ON \
    -DVECTORDASH_RAYLIB_SOURCE_DIR="$root_dir/.tools/src/raylib-5.5" \
    -DCMAKE_PREFIX_PATH="$sysroot" \
    -DCMAKE_INCLUDE_PATH="$sysroot/include" \
    -DCMAKE_LIBRARY_PATH="$sysroot/lib/x86_64-linux-gnu;$sysroot/lib" \
    -DCMAKE_EXE_LINKER_FLAGS="-L$sysroot/lib/x86_64-linux-gnu -L$sysroot/lib"
"$cmake_bin" --build "$root_dir/build/linux" --parallel 2
"$cmake_bin" --build "$root_dir/build/linux" --target test

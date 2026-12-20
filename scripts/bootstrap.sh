#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
download_dir="$root_dir/.tools/downloads"
install_dir="$root_dir/.tools/install"
source_dir="$root_dir/.tools/src"
target="${1:-windows}"

if [[ "$target" != "windows" && "$target" != "linux" ]]; then
    echo "Usage: $0 [windows|linux]" >&2
    exit 2
fi

mkdir -p "$download_dir" "$install_dir" "$source_dir"
command -v curl >/dev/null || { echo "curl is required" >&2; exit 1; }
command -v tar >/dev/null || { echo "tar is required" >&2; exit 1; }
command -v sha256sum >/dev/null || { echo "sha256sum is required" >&2; exit 1; }
command -v dpkg-deb >/dev/null || { echo "dpkg-deb is required" >&2; exit 1; }

cmake_archive="$download_dir/cmake-3.31.6-linux-x86_64.tar.gz"
cmake_sums="$download_dir/cmake-3.31.6-SHA-256.txt"
if [[ ! -x "$install_dir/cmake/bin/cmake" ]]; then
    curl -fL --retry 3 'https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-linux-x86_64.tar.gz' -o "$cmake_archive"
    curl -fL --retry 3 'https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-SHA-256.txt' -o "$cmake_sums"
    (cd "$download_dir" && grep 'cmake-3.31.6-linux-x86_64.tar.gz$' "$cmake_sums" | sha256sum --check -)
    mkdir -p "$install_dir/cmake"
    tar -xzf "$cmake_archive" -C "$install_dir/cmake" --strip-components=1
fi

raylib_archive="$download_dir/raylib-5.5.tar.gz"
raylib_sha="aea98ecf5bc5c5e0b789a76de0083a21a70457050ea4cc2aec7566935f5e258e"
if [[ ! -f "$source_dir/raylib-5.5/CMakeLists.txt" ]]; then
    curl -fL --retry 3 'https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz' -o "$raylib_archive"
    echo "$raylib_sha  $raylib_archive" | sha256sum --check -
    tar -xzf "$raylib_archive" -C "$source_dir"
fi

if [[ "$target" == "windows" ]]; then
    llvm_archive="$download_dir/llvm-mingw-20250114-ucrt-ubuntu-20.04-x86_64.tar.xz"
    llvm_sha="a16f52dee819797248e6c7d63b8b1e50a92119f45767ecd8e9633d1733b896e2"
    if [[ ! -x "$install_dir/llvm-mingw/bin/x86_64-w64-mingw32-clang++" ]]; then
        curl -fL --retry 3 'https://github.com/mstorsjo/llvm-mingw/releases/download/20250114/llvm-mingw-20250114-ucrt-ubuntu-20.04-x86_64.tar.xz' -o "$llvm_archive"
        echo "$llvm_sha  $llvm_archive" | sha256sum --check -
        mkdir -p "$install_dir/llvm-mingw"
        tar -xJf "$llvm_archive" -C "$install_dir/llvm-mingw" --strip-components=1
    fi
else
    # Debian development headers are unpacked into a workspace sysroot. Nothing
    # is installed into /usr and no administrator privileges are needed.
    sysroot="$root_dir/.tools/sysroot"
    deb_dir="$root_dir/.tools/deb-packages"
    mkdir -p "$sysroot" "$deb_dir"
    if [[ ! -f "$sysroot/usr/include/X11/Xlib.h" ]]; then
        . /etc/os-release
        if [[ "${ID:-}" != "debian" || "${VERSION_CODENAME:-}" != "trixie" ]]; then
            echo "The rootless native dependency bundle is pinned for Debian 13 (trixie)." >&2
            exit 1
        fi
        while IFS='|' read -r package relative_path sha256; do
            [[ -z "$package" ]] && continue
            archive="$deb_dir/${relative_path##*/}"
            if [[ ! -f "$archive" ]]; then
                curl -fL --retry 3 "https://deb.debian.org/debian/$relative_path" -o "$archive"
            fi
            echo "$sha256  $archive" | sha256sum --check -
            dpkg-deb -x "$archive" "$sysroot"
        done <<'PACKAGES'
libgl-dev|pool/main/libg/libglvnd/libgl-dev_1.7.0-1+b2_amd64.deb|2c5044a44bc7cd7a196d554ca6ff78ae0358fbb98b7d2cce49176bdc6a816fe4
libglx-dev|pool/main/libg/libglvnd/libglx-dev_1.7.0-1+b2_amd64.deb|93d456321c07009491b942783db8c57065b616db713ef5f6a0c629ca078c4ea0
libx11-dev|pool/main/libx/libx11/libx11-dev_1.8.12-1_amd64.deb|530de60c9c6dadd997ae7d74eca2a41b25e849373a5ad5dcdb619aa05713d6e0
libxau-dev|pool/main/libx/libxau/libxau-dev_1.0.11-1_amd64.deb|1e29410af794a3d3790aab9fa0c1b0ec9324697502e982fce4dcdd4610ce3e8a
libxcb1-dev|pool/main/libx/libxcb/libxcb1-dev_1.17.0-2+b1_amd64.deb|669949f8d5dff76616630d839b9047b76af553c62c376458094bd759f8fdb903
libxcursor-dev|pool/main/libx/libxcursor/libxcursor-dev_1.2.3-1_amd64.deb|57f2fc575496edc9f3dd286423494499d231a8b1cdb417bb8401f6b66b584a26
libxdmcp-dev|pool/main/libx/libxdmcp/libxdmcp-dev_1.1.5-1_amd64.deb|bc845297d20cf63388c6b248d9ee169a3890347cb1c29bcd9f771684bf17b528
libxext-dev|pool/main/libx/libxext/libxext-dev_1.3.4-1+b3_amd64.deb|e6bd898976d762a6955ec465870e7f12a3b149f4c5b231b0687e293ed5726532
libxfixes-dev|pool/main/libx/libxfixes/libxfixes-dev_6.0.0-2+b4_amd64.deb|1070e0721765992c5355a9585f6eae9e0d11437a7d2b4a2c28123e6e5b0c0b2f
libxi-dev|pool/main/libx/libxi/libxi-dev_1.8.2-1_amd64.deb|be3ca6202327858845aa0a8d70374b08dae5c89250ad8997256e02b2833501d3
libxinerama-dev|pool/main/libx/libxinerama/libxinerama-dev_1.1.4-3+b4_amd64.deb|711206b2a759461fe27b86099c4b593cb80c1f558fa64dd92239706f8c2a43b3
libxrandr-dev|pool/main/libx/libxrandr/libxrandr-dev_1.5.4-1+b3_amd64.deb|e408e4f8c77135725e9055d445635587225839a929d348c04b85adfa84bdefb1
libxrender-dev|pool/main/libx/libxrender/libxrender-dev_0.9.12-1_amd64.deb|55121741c44e03cbeb03dabb5721ded1341c987f055d7cae991de7431c9edfa6
x11proto-dev|pool/main/x/xorgproto/x11proto-dev_2024.1-1_all.deb|6a6764500eb8171d3cd6d793c09902974f8ea87bd20c68d9eac5f1eeaf3fc407
xtrans-dev|pool/main/x/xtrans/xtrans-dev_1.4.0-1_all.deb|9ce1af9464faee0c679348dd11cdf63934c12e734a64e0903692b0cb5af38e06
PACKAGES
    fi
    # The development package's libGL.so link points to a versioned SONAME.
    # Reuse the host's installed runtime through a workspace-local symlink.
    host_gl="/usr/lib/x86_64-linux-gnu/libGL.so.1"
    local_gl="$sysroot/usr/lib/x86_64-linux-gnu/libGL.so.1"
    if [[ -e "$host_gl" && ! -e "$local_gl" ]]; then
        ln -s "$host_gl" "$local_gl"
    fi
fi

"$install_dir/cmake/bin/cmake" --version
if [[ "$target" == "windows" ]]; then
    "$install_dir/llvm-mingw/bin/x86_64-w64-mingw32-clang++" --version
fi
echo "Pinned toolchain dependencies are ready under .tools/ (no system install)."

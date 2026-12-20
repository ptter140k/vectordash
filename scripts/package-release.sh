#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cmake_bin="$root_dir/.tools/install/cmake/bin/cmake"
release_dir="$root_dir/release"
stage_dir="$release_dir/VectorDash-Windows-x64"
archive="$root_dir/VectorDash-Windows-x64.zip"

if [[ ! -x "$root_dir/build/windows/bin/VectorDash.exe" ]]; then
    echo "Windows build not found. Run scripts/build-windows.sh first." >&2
    exit 1
fi
command -v zip >/dev/null || { echo "zip is required to package the release" >&2; exit 1; }

rm -rf "$stage_dir"
mkdir -p "$stage_dir/assets"
cp "$root_dir/build/windows/bin/VectorDash.exe" "$stage_dir/VectorDash.exe"
cp -R "$root_dir/assets/levels" "$stage_dir/assets/levels"
cp -R "$root_dir/assets/fonts" "$stage_dir/assets/fonts"
cp "$root_dir/README.md" "$stage_dir/README.txt"
cp "$root_dir/THIRD_PARTY_LICENSES.txt" "$stage_dir/THIRD_PARTY_LICENSES.txt"
cp "$root_dir/LICENSE" "$stage_dir/LICENSE.txt"
rm -f "$archive"
(cd "$release_dir" && zip -qr -9 "$archive" "VectorDash-Windows-x64")
(cd "$(dirname "$archive")" && sha256sum "$(basename "$archive")") | tee "$archive.sha256"
echo "Release package: $archive"

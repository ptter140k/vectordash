#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
release_dir="$root_dir/release"
stage_dir="$release_dir/VectorDash-Linux-x86_64"
binary="$root_dir/build/linux/bin/VectorDash"
archive="$root_dir/VectorDash-Linux-x86_64.tar.gz"

if [[ ! -x "$binary" ]]; then
    echo "Linux build not found. Run scripts/build-linux.sh first." >&2
    exit 1
fi
for tool in tar sha256sum; do
    command -v "$tool" >/dev/null || { echo "$tool is required" >&2; exit 1; }
done

rm -rf "$stage_dir"
mkdir -p "$stage_dir"
cp "$binary" "$stage_dir/VectorDash"
cp -R "$root_dir/build/linux/bin/assets" "$stage_dir/assets"
cp "$root_dir/README.md" "$stage_dir/README.txt"
cp "$root_dir/LICENSE" "$stage_dir/LICENSE.txt"
cp "$root_dir/THIRD_PARTY_LICENSES.txt" "$stage_dir/THIRD_PARTY_LICENSES.txt"

rm -f "$archive"
tar -czf "$archive" -C "$release_dir" "$(basename "$stage_dir")"
(cd "$(dirname "$archive")" && sha256sum "$(basename "$archive")") | tee "$archive.sha256"
echo "Linux release package: $archive"

#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
archive="${1:-$root_dir/VectorDash-Linux-x86_64.tar.gz}"

if [[ ! -s "$archive" ]]; then
    echo "Linux release archive not found: $archive" >&2
    exit 2
fi
for tool in tar file sha256sum awk; do
    command -v "$tool" >/dev/null || { echo "$tool is required" >&2; exit 2; }
done

tar -tzf "$archive" >/dev/null
temp_dir="$(mktemp -d)"
trap 'rm -rf "$temp_dir"' EXIT
tar -xzf "$archive" -C "$temp_dir"
root_name="$(tar -tzf "$archive" | sed -n '1{s#/.*##;p;}')"
package_dir="$temp_dir/$root_name"

for path in \
    VectorDash \
    README.txt \
    LICENSE.txt \
    THIRD_PARTY_LICENSES.txt \
    assets/levels/01-neon-awakening.vdl \
    assets/levels/02-circuit-breaker.vdl \
    assets/levels/03-event-horizon.vdl \
    assets/fonts/Silkscreen-Bold.ttf \
    assets/fonts/Silkscreen-OFL.txt; do
    if [[ ! -f "$package_dir/$path" ]]; then
        echo "Linux archive is missing $path" >&2
        exit 1
    fi
done

sidecar="${archive}.sha256"
if [[ ! -s "$sidecar" ]]; then
    echo "Linux release SHA-256 sidecar not found: $sidecar" >&2
    exit 1
fi
expected_hash="$(awk 'NR == 1 {print $1}' "$sidecar")"
expected_name="$(awk 'NR == 1 {print $2}' "$sidecar")"
actual_hash="$(sha256sum "$archive" | awk '{print $1}')"
if [[ -z "$expected_hash" || "$expected_hash" != "$actual_hash" ||
      "$expected_name" != "$(basename "$archive")" ]]; then
    echo "SHA-256 sidecar does not match the Linux release archive" >&2
    exit 1
fi

description="$(file "$package_dir/VectorDash")"
echo "$description"
if [[ "$description" != *"ELF 64-bit"* || "$description" != *"x86-64"* ]]; then
    echo "Linux executable is not x86-64 ELF" >&2
    exit 1
fi

sha256sum "$archive"
echo "Linux release archive verification passed."

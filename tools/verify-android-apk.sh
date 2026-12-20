#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
apk="${1:-$repo_root/dist/VectorDash-Android-arm64-v8a.apk}"

if [[ ! -s "$apk" ]]; then
    echo "Android APK not found: $apk" >&2
    exit 2
fi
for tool in unzip sha256sum; do
    command -v "$tool" >/dev/null || { echo "$tool is required" >&2; exit 2; }
done

echo "Checking APK archive: $apk"
unzip -t "$apk"
contents="$(unzip -Z1 "$apk")"
for required in \
    AndroidManifest.xml \
    lib/arm64-v8a/libVectorDash.so \
    assets/levels/01-neon-awakening.vdl \
    assets/levels/02-circuit-breaker.vdl \
    assets/levels/03-event-horizon.vdl \
    assets/fonts/Silkscreen-Bold.ttf \
    assets/fonts/Silkscreen-OFL.txt \
    assets/fonts/README.txt; do
    if ! grep -Fxq "$required" <<<"$contents"; then
        echo "APK is missing $required" >&2
        exit 1
    fi
done

sidecar="${apk}.sha256"
if [[ ! -s "$sidecar" ]]; then
    echo "Android APK SHA-256 sidecar not found: $sidecar" >&2
    exit 1
fi
expected_hash="$(awk 'NR == 1 {print $1}' "$sidecar")"
expected_name="$(awk 'NR == 1 {print $2}' "$sidecar")"
actual_hash="$(sha256sum "$apk" | awk '{print $1}')"
if [[ -z "$expected_hash" || "$expected_hash" != "$actual_hash" ||
      "$expected_name" != "$(basename "$apk")" ]]; then
    echo "SHA-256 sidecar does not match the Android APK" >&2
    exit 1
fi

if grep -Eq '^lib/(armeabi-v7a|x86|x86_64)/' <<<"$contents"; then
    echo "APK contains an ABI outside the requested arm64-v8a target" >&2
    exit 1
fi

aapt="$repo_root/.tools/android-sdk/build-tools/35.0.0/aapt"
if [[ -x "$aapt" ]]; then
    echo "\nPackage metadata:"
    badging="$("$aapt" dump badging "$apk")"
    grep -E "^(package:|sdkVersion:|targetSdkVersion:)" <<<"$badging"
    grep -q "name='com.vectordash.android'" <<<"$badging"
    grep -q "sdkVersion:'24'" <<<"$badging"
    grep -q "targetSdkVersion:'35'" <<<"$badging"
else
    echo "Android aapt is unavailable; package metadata checks were skipped." >&2
fi

apksigner="$repo_root/.tools/android-sdk/build-tools/35.0.0/apksigner"
if [[ ! -x "$apksigner" ]]; then
    echo "Android apksigner is unavailable; signed-APK verification cannot run." >&2
    exit 2
fi
echo "\nAPK signature verification:"
"$apksigner" verify --verbose "$apk"

echo "\nAPK contents:"
unzip -l "$apk"
echo "\nSHA-256:"
sha256sum "$apk"
echo "Android APK packaging verification passed."

#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
tools_root="$repo_root/.tools/android"
downloads="$tools_root/downloads"
sdk_root="$repo_root/.tools/android-sdk"
gradle_home="$repo_root/.tools/install/gradle-8.10.2"
jdk_home="$tools_root/jdk-21.0.13.1+2"
gradle_user_home="$repo_root/.tools/gradle-home"
gradle_tmp="$repo_root/.tools/gradle-tmp"
mode="${1:-build}"

if [[ "$mode" != "build" && "$mode" != "--prepare" ]]; then
    echo "Usage: $0 [--prepare]" >&2
    exit 2
fi

mkdir -p "$downloads" "$tools_root"
for tool in curl unzip tar sha256sum sha1sum readlink rg python3; do
    command -v "$tool" >/dev/null || { echo "$tool is required" >&2; exit 2; }
done

download_checked() {
    local url="$1" destination="$2" expected="$3" algorithm="$4"
    if [[ ! -f "$destination" ]]; then
        curl -fL --retry 3 "$url" -o "$destination"
    fi
    if [[ "$algorithm" == "sha256" ]]; then
        echo "$expected  $destination" | sha256sum --check -
    else
        echo "$expected  $destination" | sha1sum --check -
    fi
}

if [[ -n "${JAVA_HOME:-}" && -x "${JAVA_HOME}/bin/javac" ]]; then
    jdk_root="$JAVA_HOME"
elif command -v javac >/dev/null 2>&1; then
    jdk_root="$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")"
else
    jdk_archive="$downloads/OpenJDK21U-jdk_x64_linux_hotspot_21.0.13.1_2.tar.gz"
    download_checked \
        'https://github.com/adoptium/temurin21-binaries/releases/download/jdk-21.0.13.1%2B2/OpenJDK21U-jdk_x64_linux_hotspot_21.0.13.1_2.tar.gz' \
        "$jdk_archive" \
        'bb8a93f9ae6e7a693b2b721e85dbeff26ae1a77447985a8d7afcdd9c7cf6222e' sha256
    if [[ ! -x "$jdk_home/bin/javac" ]]; then
        rm -rf "$jdk_home"
        mkdir -p "$jdk_home"
        tar -xzf "$jdk_archive" -C "$jdk_home" --strip-components=1
    fi
    jdk_root="$jdk_home"
fi
export JAVA_HOME="$jdk_root"
export PATH="$JAVA_HOME/bin:$PATH"

# Java does not read the host's PEM CA bundle by default. In managed workspaces,
# HTTPS traffic is inspected by a local proxy whose CA is installed system-wide.
# Mirror that CA into a private copy of this pinned JDK's trust store so Gradle
# can resolve Maven artifacts through the same trusted proxy used by curl.
proxy_ca="/usr/local/share/ca-certificates/environment-proxy-ca.crt"
if [[ -f "$proxy_ca" ]] && { [[ -n "${HTTPS_PROXY:-}${https_proxy:-}" ]] || [[ -n "${HTTP_PROXY:-}${http_proxy:-}" ]]; }; then
    proxy_truststore="$tools_root/proxy-cacerts"
    if [[ ! -s "$proxy_truststore" ]]; then
        cp "$JAVA_HOME/lib/security/cacerts" "$proxy_truststore"
        "$JAVA_HOME/bin/keytool" -importcert -noprompt -trustcacerts \
            -alias workspace-https-proxy-ca -file "$proxy_ca" \
            -keystore "$proxy_truststore" -storepass changeit >/dev/null
    fi
    export JAVA_TOOL_OPTIONS="${JAVA_TOOL_OPTIONS:-} -Djavax.net.ssl.trustStore=$proxy_truststore -Djavax.net.ssl.trustStorePassword=changeit"
fi

sdkmanager="$sdk_root/cmdline-tools/latest/bin/sdkmanager"
if [[ ! -x "$sdkmanager" ]]; then
    cmdline_archive="$downloads/commandlinetools-linux-17093898_latest.zip"
    download_checked \
        'https://dl.google.com/android/repository/commandlinetools-linux-17093898_latest.zip' \
        "$cmdline_archive" \
        '004febf4fc1c08a429c3a8bb9811ce5b48c69652' sha1
    extraction="$downloads/cmdline-tools-extract"
    rm -rf "$extraction" "$sdk_root/cmdline-tools/latest"
    mkdir -p "$extraction" "$sdk_root/cmdline-tools"
    unzip -q "$cmdline_archive" -d "$extraction"
    mv "$extraction/cmdline-tools" "$sdk_root/cmdline-tools/latest"
    rm -rf "$extraction"
fi

export ANDROID_HOME="$sdk_root"
export ANDROID_SDK_ROOT="$sdk_root"
export ANDROID_USER_HOME="$tools_root/user-home"
export TMPDIR="$tools_root/tmp"
mkdir -p "$ANDROID_USER_HOME" "$TMPDIR" "$gradle_user_home" "$gradle_tmp"
license_input="$downloads/license-answers.txt"
printf 'y\n%.0s' {1..100} > "$license_input"
"$sdkmanager" --sdk_root="$sdk_root" --licenses < "$license_input"
rm -f "$license_input"
"$sdkmanager" --sdk_root="$sdk_root" \
    'platform-tools' \
    'platforms;android-35' \
    'build-tools;35.0.0' \
    'ndk;27.2.12479018' \
    'cmake;3.22.1'

platform_revision="$sdk_root/platforms/android-35/source.properties"
if [[ ! -f "$platform_revision" ]] || ! rg -q '^Pkg.Revision=2$' "$platform_revision"; then
    echo "Expected Android 35 platform revision 2 in $platform_revision" >&2
    exit 1
fi
if [[ ! -x "$sdk_root/ndk/27.2.12479018/ndk-build" ]]; then
    echo "Pinned NDK 27.2.12479018 was not installed" >&2
    exit 1
fi

gradle_archive="$downloads/gradle-8.10.2-bin.zip"
download_checked \
    'https://services.gradle.org/distributions/gradle-8.10.2-bin.zip' \
    "$gradle_archive" \
    '31c55713e40233a8303827ceb42ca48a47267a0ad4bab9177123121e71524c26' sha256
if [[ ! -x "$gradle_home/bin/gradle" ]]; then
    rm -rf "$gradle_home"
    mkdir -p "$tools_root/gradle-extract"
    unzip -q "$gradle_archive" -d "$tools_root/gradle-extract"
    mv "$tools_root/gradle-extract/gradle-8.10.2" "$gradle_home"
    rmdir "$tools_root/gradle-extract"
fi

export GRADLE_USER_HOME="$gradle_user_home"
export GRADLE_OPTS="${GRADLE_OPTS:-} -Djava.io.tmpdir=$gradle_tmp"
mkdir -p "$GRADLE_USER_HOME" "$gradle_tmp"
proxy_system_args="$(python3 - <<'PY'
import os
from urllib.parse import urlsplit

for scheme in ("https", "http"):
    raw = os.environ.get(scheme.upper() + "_PROXY") or os.environ.get(scheme + "_proxy")
    if not raw:
        continue
    parsed = urlsplit(raw if "://" in raw else "http://" + raw)
    if not parsed.hostname:
        continue
    port = parsed.port or (443 if scheme == "https" else 80)
    print(f"-D{scheme}.proxyHost={parsed.hostname} -D{scheme}.proxyPort={port}")
PY
)"
if [[ -n "$proxy_system_args" ]]; then
    export GRADLE_OPTS="$GRADLE_OPTS $proxy_system_args"
    proxy_init="$gradle_tmp/gradle-proxy.init.gradle"
    proxy_props="$GRADLE_USER_HOME/gradle.properties"
    proxy_props_backup="$gradle_tmp/gradle.properties.backup"
    if [[ -e "$proxy_props" ]]; then
        cp "$proxy_props" "$proxy_props_backup"
        proxy_props_had_original=1
    else
        proxy_props_had_original=0
    fi
    python3 - "$proxy_init" <<'PY'
import os
import sys
from urllib.parse import urlsplit

with open(sys.argv[1], "w", encoding="utf-8") as init:
    for scheme in ("https", "http"):
        raw = os.environ.get(scheme.upper() + "_PROXY") or os.environ.get(scheme + "_proxy")
        if not raw:
            continue
        parsed = urlsplit(raw if "://" in raw else "http://" + raw)
        if not parsed.hostname:
            continue
        port = parsed.port or (443 if scheme == "https" else 80)
        init.write(f"System.setProperty('{scheme}.proxyHost', '{parsed.hostname}')\n")
        init.write(f"System.setProperty('{scheme}.proxyPort', '{port}')\n")
PY
    python3 - "$proxy_props" <<'PY'
import os
import sys
from urllib.parse import urlsplit

with open(sys.argv[1], "a", encoding="utf-8") as props:
    for scheme in ("https", "http"):
        raw = os.environ.get(scheme.upper() + "_PROXY") or os.environ.get(scheme + "_proxy")
        if not raw:
            continue
        parsed = urlsplit(raw if "://" in raw else "http://" + raw)
        if not parsed.hostname:
            continue
        port = parsed.port or (443 if scheme == "https" else 80)
        props.write(f"systemProp.{scheme}.proxyHost={parsed.hostname}\n")
        props.write(f"systemProp.{scheme}.proxyPort={port}\n")
PY
fi
if [[ -n "${proxy_init:-}" ]]; then
    cleanup_proxy() {
        rm -f "$proxy_init"
        if [[ "${proxy_props_had_original:-0}" == 1 ]]; then
            mv "$proxy_props_backup" "$proxy_props"
        else
            rm -f "$proxy_props"
        fi
    }
    trap cleanup_proxy EXIT
fi
echo "JDK: $($JAVA_HOME/bin/java -version 2>&1 | head -n 1)"
echo "Android SDK: $sdk_root"
echo "Android NDK: $sdk_root/ndk/27.2.12479018"
echo "Gradle: $($gradle_home/bin/gradle --version | rg -m 1 '^Gradle ')"

if [[ "$mode" == "--prepare" ]]; then
    echo "Android toolchain prepared locally; APK build was not requested."
    exit 0
fi

if ! rg -q 'ANDROID|PLATFORM STREQUAL "Android"' "$repo_root/CMakeLists.txt"; then
    echo "Root CMakeLists.txt does not yet expose Android support; toolchain is ready but APK build is blocked." >&2
    exit 2
fi

keystore="$tools_root/keys/vectordash-debug.keystore"
if [[ ! -s "$keystore" ]]; then
    mkdir -p "$(dirname "$keystore")"
    "$JAVA_HOME/bin/keytool" -genkeypair -noprompt \
        -keystore "$keystore" -storetype JKS -storepass android \
        -alias vectordash-debug -keypass android \
        -dname 'CN=Vector Dash Local QA, OU=Android, O=Vector Dash, L=Cloud, ST=Cloud, C=US' \
        -keyalg RSA -keysize 2048 -validity 10000
fi

build_log="$repo_root/build/android-gradle.log"
mkdir -p "$(dirname "$build_log")"
set +e
gradle_args=(--no-daemon --info --stacktrace)
if [[ -s "${proxy_init:-}" ]]; then
    gradle_args+=(--init-script "$proxy_init")
fi
"$gradle_home/bin/gradle" "${gradle_args[@]}" \
    --project-dir "$repo_root/platform/android" \
    :app:assembleRelease 2>&1 | tee "$build_log"
gradle_status=${PIPESTATUS[0]}
set -e
if [[ "$gradle_status" -ne 0 ]]; then
    exit "$gradle_status"
fi

apk="$repo_root/platform/android/app/build/outputs/apk/release/app-release.apk"
if [[ ! -s "$apk" ]]; then
    echo "Gradle completed without producing $apk" >&2
    exit 1
fi
artifact_dir="$repo_root/dist"
mkdir -p "$artifact_dir"
artifact="$artifact_dir/VectorDash-Android-arm64-v8a.apk"
cp "$apk" "$artifact"
(cd "$artifact_dir" && sha256sum "$(basename "$artifact")") | tee "$artifact.sha256"
"$repo_root/tools/verify-android-apk.sh" "$artifact"

adb="$sdk_root/platform-tools/adb"
if [[ -x "$adb" ]]; then
    adb_user_dir="${HOME:-/nonexistent}/.android"
    adb_user_parent="$(dirname "$adb_user_dir")"
    if [[ -d "$adb_user_dir" ]]; then
        adb_user_writable=0
        [[ -w "$adb_user_dir" ]] && adb_user_writable=1
    else
        adb_user_writable=0
        [[ -w "$adb_user_parent" ]] && adb_user_writable=1
    fi
    if [[ "$adb_user_writable" == 1 ]]; then
        if connected_devices="$("$adb" devices 2>&1)"; then
            if awk 'NR > 1 && $2 == "device" { found = 1 } END { exit !found }' \
                <<<"$connected_devices"; then
                "$adb" install -r "$artifact"
            else
                echo "No authorized Android device or emulator detected; APK install was not attempted."
            fi
        else
            echo "adb could not access its local user data; APK install was not attempted."
        fi
    else
        echo "adb runtime check skipped: the standard Android user directory is not writable."
    fi
else
    echo "adb is unavailable; APK install was not attempted."
fi
echo "Android APK: $artifact"

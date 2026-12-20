#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="$repo_root/build/tests"
report="$build_dir/qa-report.txt"
cxx="${CXX:-g++}"
sanitize="${VECTORDASH_QA_SANITIZERS:-1}"

mkdir -p "$build_dir"
: > "$report"

run_logged() {
    local label="$1"
    shift
    printf '\n== %s ==\n' "$label" | tee -a "$report"
    set +e
    "$@" 2>&1 | tee -a "$report"
    local status=${PIPESTATUS[0]}
    set -e
    return "$status"
}

command -v "$cxx" >/dev/null || {
    echo "C++ compiler not found: $cxx" | tee -a "$report" >&2
    exit 2
}
if [[ ! -f "$repo_root/.tools/src/raylib-5.5/src/raylib.h" ]]; then
    echo "Pinned raylib headers missing; run scripts/bootstrap.sh linux first." | tee -a "$report" >&2
    exit 2
fi

sanitizer_flags=()
if [[ "$sanitize" == "1" ]]; then
    sanitizer_flags=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi

run_logged "Build deterministic gameplay tests" "$cxx" \
    -std=c++20 -Wall -Wextra -Wpedantic -O1 -g "${sanitizer_flags[@]}" \
    -I"$repo_root/include" \
    "$repo_root/tests/gameplay_tests.cpp" \
    "$repo_root/src/physics/physics.cpp" \
    "$repo_root/src/levels/levels.cpp" \
    -o "$build_dir/gameplay_tests"
run_logged "Run deterministic gameplay tests" bash -c "cd '$repo_root' && '$build_dir/gameplay_tests'"

run_logged "Build real profile persistence tests" "$cxx" \
    -std=c++20 -Wall -Wextra -Wpedantic -O1 -g "${sanitizer_flags[@]}" \
    -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -I"$repo_root/include" -I"$repo_root/.tools/src/raylib-5.5/src" \
    "$repo_root/tests/profile_recovery_tests.cpp" \
    "$repo_root/src/levels/levels.cpp" \
    -o "$build_dir/profile_recovery_tests"
run_logged "Run profile persistence tests" bash -c "cd '$repo_root' && '$build_dir/profile_recovery_tests'"

printf '\n== Android and packaging availability ==\n' | tee -a "$report"
for tool in java javac adb sdkmanager avdmanager ndk-build gradle zip unzip file objdump sha256sum; do
    if path="$(command -v "$tool" 2>/dev/null)"; then
        printf '%-14s available: %s\n' "$tool" "$path" | tee -a "$report"
    else
        printf '%-14s unavailable\n' "$tool" | tee -a "$report"
    fi
done
for variable in ANDROID_HOME ANDROID_SDK_ROOT ANDROID_NDK_HOME ANDROID_NDK_ROOT; do
    if [[ -n "${!variable:-}" ]]; then
        printf '%s is configured\n' "$variable" | tee -a "$report"
    else
        printf '%s is unset\n' "$variable" | tee -a "$report"
    fi
done
if [[ -x "$repo_root/.tools/android-sdk/ndk/27.2.12479018/ndk-build" ]]; then
    echo "Pinned local Android NDK 27.2.12479018 is installed." | tee -a "$report"
else
    echo "Pinned local Android NDK 27.2.12479018 is not installed; no Android build was attempted." | tee -a "$report"
fi

printf '\nQA report: %s\n' "$report" | tee -a "$report"

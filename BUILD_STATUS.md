# Build status

## Environment and toolchain

- Host: Debian GNU/Linux 13 (trixie), x86-64; no root or global package install used.
- CMake 3.31.6, raylib 5.5, and LLVM-MinGW 20250114 (Clang 19.1.7, UCRT, x86-64) are pinned under `.tools/`.
- Android uses workspace-local JDK 21, Gradle 8.10.2, Android SDK API 35 / build tools 35, and NDK 27.2.12479018.

## Builds and checks

- `./scripts/build-linux.sh` passed. It produced a native x86-64 ELF and CTest passed 1/1 test.
- `./scripts/build-windows.sh` passed. It produced a Windows GUI PE32+ x86-64 executable; the raylib Windows smoke-test executable compiled. Windows was not available to run it.
- `./scripts/build-android.sh` passed for arm64-v8a. APK signature verification passed, and the packaged native library is ELF64 AArch64 with `ANativeActivity_onCreate` exported.
- The sanitizer-enabled deterministic gameplay checks passed 658 assertions. Neon Awakening, Circuit Breaker, and Event Horizon each completed in deterministic replay; Event Horizon includes four gravity changes.
- Profile recovery/persistence checks passed 13 assertions.
- Windows imports are limited to Windows and Universal CRT system DLLs; there are no `libgcc`, `libstdc++`, or `libwinpthread` runtime DLL imports.

## Release packages

| Platform | Artifact | Size | SHA-256 |
| --- | --- | ---: | --- |
| Windows x64 | `VectorDash-Windows-x64.zip` | 1,157,405 bytes | `acbc425b23d233ddd69a3eeb463c2bc9795cf3b9994c064cf53a7b6a4a9ad56e` |
| Linux x86_64 | `VectorDash-Linux-x86_64.tar.gz` | 4,093,815 bytes | `a533943872389ed8d99204b56b5c3062fc1a7e3624656516d0cadc7a036af164` |
| Android arm64 | `dist/VectorDash-Android-arm64-v8a.apk` | 2,219,109 bytes | `d09debde14fd9d36e217ca73a1ba5d614fc132c7cec4c1504e25dec9a2485872` |

The Linux tarball, Windows ZIP, and Android APK all passed their package integrity checks. The APK is signed with a local debug key for sideload testing, not Play Store submission.

## Runtime limits

- The native Linux app was launched and reviewed in the desktop across the menu, level selector, settings, gameplay, and results.
- No Windows host or Wine installation was available. Windows was cross-compiled and inspected but not run natively.
- No Android device or emulator was connected. APK install and lifecycle behavior were therefore not exercised on-device.
- There is no native audio endpoint in this environment, so music and sound playback could not be listened to.
- The 240 Hz collision model and level timings are original and deterministic; they are not a claim of exact private Geometry Dash physics constants.

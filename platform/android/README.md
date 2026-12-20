# Vector Dash for Android

This project packages the shared C++20/raylib game as a landscape Android
NativeActivity for `arm64-v8a`. The root CMake project must provide a shared
`VectorDash` target with Android NativeActivity entry-point support. Gradle
uses that target name for the manifest's `android.app.lib_name` value.

`scripts/build-android.sh --prepare` installs version-pinned command-line
tools, SDK platform, build tools, CMake, NDK, JDK, and Gradle into `.tools/` in
the repository. It does not modify system packages. Running the script without
arguments prepares those tools and builds a release APK at
`dist/VectorDash-Android-arm64-v8a.apk`, then writes a `.sha256` sidecar.
The APK is signed with a local debug key generated under `.tools/android/keys`
so it can be sideloaded for QA. That key is not suitable for Play Store
publication; create and protect a production signing key for a public release.

Pinned components:

- Android command-line tools archive: build 17093898
- Android platform: API 35 (platform package revision 2 expected)
- Android build tools: 35.0.0
- Android NDK: 27.2.12479018
- Android CMake: 3.22.1
- Gradle: 8.10.2
- Android Gradle Plugin: 8.7.3
- JDK: Eclipse Temurin 21.0.13.1+2

The APK build has not been runtime-tested on a device or emulator unless
`adb` verification is separately reported. The NativeActivity target expects
the root CMake Android support to use the `VectorDash` shared-library target.

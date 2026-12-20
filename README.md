# VECTOR DASH

Vector Dash is an original C++20 rhythm platformer built with raylib 5.5. Time one-button jumps as the cube runs through electric geometric levels. The supplied screenshots guided the broad menu hierarchy and vivid color palette; the game uses its own title, characters, level layouts, and procedural music.

## Downloads

The [GitHub Releases page](https://github.com/ptter140k/vectordash/releases/latest) has builds for all three requested platforms:

- **Windows x64:** extract `VectorDash-Windows-x64.zip` and run `VectorDash.exe`.
- **Linux x86_64:** extract `VectorDash-Linux-x86_64.tar.gz` and run `VectorDash`.
- **Android arm64:** install `VectorDash-Android-arm64-v8a.apk` on Android 7.0 or later. This APK is signed for sideload testing with a local debug key; it is not a Play Store signing package.

Space, Up, W, or left mouse jumps on desktop. Tap anywhere during a run on Android. **R** restarts; **Escape**, **P**, or Android Back pauses. Use **Tab** to toggle practice mode. Click or press Enter to use menus. Settings include desktop display controls, frame limit, music/effects volume, particles, screen shake, and beat flash. The selected character, settings, attempts, best percentages, collectibles, and completed levels are saved locally.

## Levels and features

- **Neon Awakening** introduces timed jumps, a checkpoint, collectible items, and a jump pad.
- **Circuit Breaker** adds moving blocks, speed changes, and gravity gates.
- **Event Horizon** combines faster patterns, moving blocks, gravity changes, and collectible paths.
- A fixed 240 Hz simulation runs independently of rendering. Death, restart, pause, practice checkpoints, progress, and results are implemented.
- Menu and level music and six sound cues are generated procedurally. Playback is optional when no audio device is available.
- The bundled Silkscreen display font is under the SIL Open Font License; its license is in `assets/fonts/Silkscreen-OFL.txt`.

## Build and verify

Workspace-local pinned tools are bootstrapped without administrator privileges. The Linux target is native, Windows uses LLVM-MinGW, and Android uses the Android NDK.

```bash
./scripts/build-linux.sh
./scripts/build-windows.sh
./scripts/build-android.sh
./scripts/package-linux.sh
./scripts/package-release.sh
./tools/verify-linux-release.sh
./scripts/verify-release.sh
./tools/verify-android-apk.sh
```

The gameplay checks include fixed-step determinism and repeated completion replays for all three levels. See `BUILD_STATUS.md` for current build and package measurements, and `KNOWN_ISSUES.md` for runtime limits.

## Local data

Windows saves are written under `%APPDATA%\VectorDash`; Linux uses `$XDG_DATA_HOME/vectordash` or `~/.local/share/vectordash`. Android saves are kept in the app’s private data directory.

## Third-party code

raylib is included at build time from its pinned 5.5 source release and is covered by its zlib/libpng license. LLVM-MinGW, CMake, and the Android toolchain are local build tools and are not part of desktop release packages. See `THIRD_PARTY_LICENSES.txt`.

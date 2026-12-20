# Known issues and limits

- The Windows x64 executable is cross-compiled and inspected but has not been run on a Windows machine; Wine is unavailable here.
- The Android arm64 APK is signed with a local debug key for sideload testing. No device or emulator was connected, so install and on-device lifecycle behavior could not be exercised. The APK is not suitable for Play Store submission.
- The environment has no native audio endpoint, so procedural music and sound playback could not be listened to here. The app keeps running when audio initialization fails.
- Vector Dash uses an original, deterministic 240 Hz physics model with swept collision checks. Its jump tuning is genre-matched, not a claim of matching private Geometry Dash constants exactly.

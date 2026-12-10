# OpenEnroth for Android

OpenEnroth for Android is looking for a maintainer. If you want to build OpenEnroth for Android manually – you are on your own. The instructions in this file are not guaranteed to work.

Getting Started
---------------
1. You will require a GoG or any older retail version of Might and Magic VII.
2. Generate keystore file for signing the APK. Place keystore path, alias and passwords into env variables SIGNING_KEYSTORE, SIGNING_STORE_PASSWORD, SIGNING_KEY_ALIAS and SIGNING_KEY_PASSWORD.
3. Use Android Studio or invoke gradle manually from console to build the APK file.
4. Install it on your Android device.
5. Copy assets from Might and Magic VII to `/sdcard/Android/data/org.openenroth.game/files`.

Building in the devcontainer
----------------------------
The devcontainer has the JDK, the SDK and the NDK that the build needs. Run `./gradlew assembleDebug` in this folder, and the APK lands in `openenroth/build/outputs/apk/debug`. A debug build needs no keystore, so the "Keystore 'keystore.jks' not found" error is harmless.

On an arm64 host the NDK and the SDK build tools need x86-64 emulation, which Docker Desktop on Apple Silicon provides with Rosetta. Only the 64-bit targets build there, and a plain `./gradlew assembleDebug` fails because it builds all four. Pick one with `GITHUBARCH`, for example `GITHUBARCH=arm64-v8a ./gradlew assembleDebug`.

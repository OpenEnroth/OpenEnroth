# OpenEnroth for Android

OpenEnroth for Android is looking for a maintainer. If you want to build OpenEnroth for Android manually – you are on your own. The instructions in this file are not guaranteed to work.

Getting Started
---------------
1. You will require a GoG or any older retail version of Might and Magic VII.
2. To sign release builds, generate a keystore file. Place keystore path, alias and passwords into env variables SIGNING_KEYSTORE, SIGNING_STORE_PASSWORD, SIGNING_KEY_ALIAS and SIGNING_KEY_PASSWORD.
3. Use Android Studio or invoke gradle manually from console to build the APK file. Pass the ABI to Gradle as `-Pabi=<abi>`, one of `arm64-v8a`, `armeabi-v7a`, `x86_64` and `x86`, or `universal` for all four. For Android Studio, put a line like `abi=universal` into `~/.gradle/gradle.properties`.
4. Install it on your Android device.
5. Copy assets from Might and Magic VII to `/sdcard/Android/data/org.openenroth.game/files`.

Building in the devcontainer
----------------------------
The devcontainer has the JDK, the SDK and the NDK that the build needs. Run `./gradlew assembleDebug -Pabi=universal` in this folder, and the APK lands in `openenroth/build/outputs/apk/debug`.

On an arm64 host the NDK and the SDK build tools need x86-64 emulation, and the 32-bit targets need i386 emulation. Docker Desktop on Apple Silicon provides both.

Changing the Gradle version
---------------------------
The wrapper's jar and scripts come from whichever Gradle runs the `wrapper` task. Run it twice in this folder.
The first run points the wrapper at the new version but writes the current version's jar and scripts, and the second run, under the new version, writes its own.

```
./gradlew :wrapper --gradle-version <version> --distribution-type bin --gradle-distribution-sha256-sum <sha256>
./gradlew :wrapper --gradle-version <version> --distribution-type bin --gradle-distribution-sha256-sum <sha256>
```

`<sha256>` is the contents of `https://services.gradle.org/distributions/gradle-<version>-bin.zip.sha256`.
`:wrapper` names the root project's task, and with `org.gradle.configureondemand` on only the root project is configured, so the app's `-Pabi` check doesn't stop it.
Gradle 7.4 drops the checksum line without `--gradle-distribution-sha256-sum`, and the download is then no longer verified.

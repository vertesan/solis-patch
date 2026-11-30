# solis-patch

A Vector API 102 module and Android companion for **IDOLY PRIDE**, work along with or without [solis-server](https://github.com/vertesan/solis-server).

## Requirement

64-bit ARM devices running Android 11 or later

## Features

| Page | What you can do |
| --- | --- |
| **Camera** | Enable **Manual live camera** during a 3D concert. Fly freely, follow a performer in **Follow / orbit**, or see the stage in **First person**. Adjust framing and field of view. Under **Dressing room**, you can expand orbit elevation to −85° through +85° and turn off depth of field. |
| **Graphics** | Set a frame-rate limit, change render quality, or choose **Orientation → Portrait** for full-height concert and 360° Live previews. |
| **Motion** | Enable **Character physics** to tune damping, stiffness, spring strength and smoothing. You can also adjust bone scale and rotation limits. Use **Reset motion parameters** to restore the defaults. This feature only works with oppai for now. |
| **Tools** | Set an HTTPS **Custom Server**, check connection and hook status under **Logs**, or export logs and captured textures for troubleshooting. |

Certificate verification (gRPC and https) is automatically disabled.
Most settings apply while the game is running. If a motion change isn't visible, switch scenes to reload the character. Restart the game after changing **Resolve hooks as needed**.

## Installation

Go to **Actions → Build release APK** in this repository. Select a successful version-tag run and download its artifact.
Choose the setup that matches your phone.

### With root and Vector

1. In Vector (Xposed API 102), enable **solis-patch** and select **IDOLY PRIDE** as its scope.
2. Open the companion and tap **Tools → Open IDOLY PRIDE**. This gives the game access to the companion's settings and starts it with the module enabled.

### Without root

0. Uninstall the official game app.
1. In **Tools → Prepare game APKs**, leave **Embed module for standalone use** on. Tap **Select APKs or archive** and select the game's base APK together with its ARM64 split, or select one APKS, XAPK, or ZIP archive containing them.
2. Tap **Install prepared game** to install on this phone. For a standalone base APK or a base with native-library splits, **Export game APK** also saves a single `solis-patch-game.apk` for another compatible phone. If your archive includes resource or feature splits, use **Install prepared game** on the phone where you'll play.
3. Keep the companion installed on the phone where you play. Launch the patched game through **Tools → Open IDOLY PRIDE**. The embedded module loads without a separate manager, and the companion lets you change its settings.

The patched game uses a different signing key from the official game. If Android reports a conflict, make sure you can recover your game account and data before removing the official installation. Use **Tools → Back up signing key** to keep the signing identity for future patched-game updates.

With embedding on, prepare the game again after a game or module update. To use **LSPatch Manager** instead, turn embedding off. Install LSPatch Manager on the phone doing the patching and on the phone running the game, then enable the installed solis-patch module for IDOLY PRIDE in Manager.

## Build from source

Install **JDK 21**. In Android Studio's SDK Manager, install **Android SDK Platform 37.1**, **Build Tools 37.0.0**, **NDK 27.2.12479018**, and **CMake 3.31.5**. Set `ANDROID_HOME` to your SDK directory, or set `sdk.dir` in a local `local.properties` file.

From the repository root, run the Gradle wrapper for your operating system.

```powershell
# Windows
.\gradlew.bat :app:packageArtifacts
```

```sh
# macOS or Linux
bash gradlew :app:packageArtifacts
```

Open `build/distributions/` for the installable debug APK and the unsigned release APK. The app version name and code are set in `gradle.properties`.

For debug variant, run this:

```powershell
.\gradlew.bat :app:assembleDebug
```

The output file is located at `app/build/outputs/apk/debug/app-debug.apk`.

## Credits

- [Vector](https://github.com/JingMatrix/Vector)
- [shadowhook](https://github.com/bytedance/android-inline-hook/)
- [xDL](https://github.com/hexhacking/xDL)
- [UnityResolve.hpp](https://github.com/issuimo/UnityResolve.hpp)
- [gakuen-imas-localify](https://github.com/chinosk6/gakuen-imas-localify)

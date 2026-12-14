# Android packaging

The [release script](../../scripts/release_android.sh) packages the app using the files below. See [Android versioning and signing](../../../../docs/RELEASING.md#android).

| File | What it is |
| --- | --- |
| `AndroidManifest.xml` | The app: `io.github.teamgdb.yakumo`, Android 10 (API 29) and Vulkan 1.1 required, landscape, the libraries extracted so the overlay loader can list them, the backup rules |
| `java/…/YakumoActivity.java` | SDL's activity plus what the host needs from Android: the display cutout, the document picker for folders and files, restarting the app |
| `res/` | The name, the theme without a title bar, the launcher icons (made by `make_icons.sh` from `docs/images/emblem.svg`) and the backup rules (saves and settings only) |
| `build_apk.sh` | Packs and signs an APK without Gradle, with the SDK's own tools |
| `make_icons.sh` | Makes the launcher icons again after the emblem changes; needs `rsvg-convert` and ImageMagick |

For a local P3 + P2G build, set `P2G_BUILD_DIR` to the separate Android build directory containing `bin/libp2g.so` and matching FFmpeg libraries. Use the same SDL3, NDK and ABI for both profiles. The packer combines the two Java source trees with the P2G manifest, resources and launcher art. It includes no default save or cheat list. Set `VERSION_CODE` explicitly when updating an existing installation with the same signing key. See the [project guide](../../../../README.md).

SDL's own Java classes come from the SDL3 source the release pins (`packaging/linux/sources.sh`), not from this directory.

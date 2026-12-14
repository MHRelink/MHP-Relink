# Android packaging

The [release script](../../scripts/release_android.sh) packages the app using the files below. See [Android versioning and signing](../../../../docs/RELEASING.md#android).

| File | What it is |
| --- | --- |
| `AndroidManifest.xml` | The app: `io.github.teamgdb.yakumo`, Android 10 (API 29) and Vulkan 1.1 required, landscape, the libraries extracted so the overlay loader can list them, the backup rules |
| `java/…/YakumoActivity.java` | SDL's activity plus what the host needs from Android: the display cutout, the document picker for folders and files, restarting the app |
| `res/` | The name, the theme without a title bar, the launcher icons (made by `make_icons.sh` from `docs/images/emblem.svg`) and the backup rules (saves and settings only) |
| `build_apk.sh` | Packs and signs an APK without Gradle, with the SDK's own tools |
| `make_icons.sh` | Makes the launcher icons again after the emblem changes; needs `rsvg-convert` and ImageMagick |

Both profile builds enable the phone input method through SDL's Android text-input path. The P3 and P2G C++ profiles keep their text-input modules separate, so changing one profile does not change the other. Disable it per profile with `-DMHP3RD_PHONE_IME=OFF` or `-DMHP2G_PHONE_IME=OFF` when building a fallback-only variant.

For a local P3 + P2G build, set `P2G_BUILD_DIR` to the separate Android build directory containing `bin/libp2g.so` and matching FFmpeg libraries. Use the same SDL3, NDK and ABI for both profiles. The packer combines the two Java source trees with the P2G manifest, resources and launcher art. Set `VERSION_CODE` explicitly when updating an existing installation with the same signing key. See the [project guide](../../../../README.md).

Only local dual builds pick up optional data from each profile's Git-ignored `packaging/default-data/` directory. Each game installs its own save on launch only if the entire destination directory is absent. Leave these directories out of public builds.

- P3 uses `ms0/PSP/SAVEDATA/ULJM05800QST/` with `ICON0.PNG`, `MHP3RD.BIN`, `PARAM.SFO` and `PIC1.PNG`. Use the verified 100-quest set exported after in-app import. The packer checks the repaired file pair and skips the character directory `ULJM05800`.
- P2G uses `ms0/PSP/SAVEDATA/ULJM05500/` with `MHP2NDG.BIN` and the same three companion files, plus `cheats/ULJM05500.ini`. Its characters and quests share a save. An existing cheat file is kept independently.

SDL's own Java classes come from the SDL3 source the release pins (`packaging/linux/sources.sh`), not from this directory.

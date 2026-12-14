# Building and reviewing packages

Build locally from the game files supplied by the user. Follow [`BUILDING.md`](BUILDING.md) and the platform-specific packaging guides under `profiles/mhp3rd/packaging/`. The P2G Windows workflow is documented in [`profiles/mhp2g/README.md`](../profiles/mhp2g/README.md) and `build.ps1`.

Before sharing a source snapshot or release package:

- Review every file and archive member. Keep disc images, executables, extracted assets, generated game code, saves, cheat data, build directories and signing keys out of Git.
- Keep the MIT, ad-hoc networking, profile and third-party notices intact.
- Do not bundle commercial game files or claim that a successful build proves compatibility on every device.
- Have the owner of each release signing key publish the package; never put keys or passwords in the repository.

A source-only upload is separate from a playable release. Use a clean source snapshot and make a final local review before pushing it to a public repository.

## Android

Both Android scripts use `build_apk.sh` for the version code. The old local APK used 711. The default adds the new repository's commit count to 711, or uses 712 for a source archive. For an update, set `VERSION_CODE` explicitly above the installed version and use the same signing key. See [Android packaging](../profiles/mhp3rd/packaging/android/README.md).

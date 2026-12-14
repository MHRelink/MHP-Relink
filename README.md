# MHP Relink

[简体中文](README.zh-CN.md)

MHP Relink combines two profiles built on the PSPRecomp runtime: Monster Hunter Portable 3rd HD Ver. (`NPJB-40001`) and Monster Hunter Portable 2nd G (`ULJM-05500`). The profiles share C++ runtime and host code; the Android launcher can select either game in a separate process.

MHP Relink builds on [TeamGDB/Yakumo](https://github.com/TeamGDB/Yakumo), originally developed by **MHunterG**, **mojitosunrise** and the Yakumo contributors. P3 executable, Android package, Flatpak ID and user-data names retain their upstream identifiers for compatibility with existing installs. See [source provenance](docs/SOURCE_PROVENANCE.md) and preserve the profile-specific notices.

> This source repository does not include game images, executables, extracted assets, generated game code, personal saves, cheat archives or signing keys. Supply your own game files; game content and its redistribution rights are not covered by the software licenses here.

## Profiles

- [`mhp3rd`](profiles/mhp3rd/README.md): Portable 3rd HD Ver. (`NPJB-40001`).
- [`mhp2g`](profiles/mhp2g/README.md): Portable 2nd G (`ULJM-05500`), including a Windows x64 build.

## Build and test

For the P2G Windows build, see [`build.ps1`](build.ps1) and the profile guide. Local game inputs, generated code, builds and packages belong in ignored `game/`, `generated/`, `out/` and `dist/` paths. Do not commit them.

Framework and headless profile tests use synthetic inputs:

```powershell
cmake -S . -B out/tests -G Ninja -DPSPRECOMP_PROFILE=mhp2g -DMHP3RD_RENDERER=OFF -DMHP3RD_FFMPEG=OFF
cmake --build out/tests --target psprecomp_test_binaries
ctest --test-dir out/tests --output-on-failure
python -B -m unittest discover -s scripts/ci -p 'test_*.py'
```

For an Android dual-game build, use the same NDK, SDL3 and ABI for both profiles, then set `P2G_BUILD_DIR` when running the [Android packer](profiles/mhp3rd/packaging/android/README.md). The source package has no bundled save or cheat data. Local dual builds can seed P3 quests on launch when `ULJM05800QST` is absent, leaving existing quests and characters untouched.

## License

The main code is licensed under [MIT](LICENSE), subject to the separate third-party and ad hoc networking notices. Notices under each profile also apply. Software licenses do not grant rights to redistribute commercial game content.

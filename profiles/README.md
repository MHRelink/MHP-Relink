# Profiles

Profiles contain everything PSPRecomp needs for a particular title without putting game-specific addresses or behaviour into the reusable framework. A profile supplies the executable identity and memory map, the native host and HLE modules, build scripts, tests and player documentation.

A profile is selected at configure time:

```bash
cmake -S . -B out/<profile> -DPSPRECOMP_PROFILE=<profile>
```

The repository includes two title profiles:

- [`mhp3rd`](mhp3rd/README.md) builds Yakumo for **Monster Hunter Portable 3rd HD Ver.** (`NPJB-40001`), including Vulkan graphics, audio and movies, saves, input, the host interface and ad hoc multiplayer.
- [`mhp2g`](mhp2g/README.md) builds **Monster Hunter Portable 2nd G** (`ULJM-05500`) with P2G-specific camera, combat and HUD controls. Android shares the launcher with P3 and keeps each game's data separate.

See [`docs/PROFILE_GUIDE.md`](../docs/PROFILE_GUIDE.md) before adding another title.

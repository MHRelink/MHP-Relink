# Monster Hunter Portable 2nd G (ULJM-05500)

This profile adapts PSPRecomp's shared runtime and host services to the Japanese PSP release of *Monster Hunter Portable 2nd G*. It uses a 32 MiB guest memory map, the P2G executable identity and its own `ms0` save directory. P3-only addresses and data layouts do not belong in this profile unless they are independently verified against `ULJM-05500`. The Windows portable build validates the locally supplied Chinese v5 image identified by `build.ps1`.

The Android launcher starts P3 and P2G in separate processes. Each profile owns its Android text-input path and can be built or removed independently. During a text request, the phone input method supports Chinese/Unicode composition and candidate selection; the built-in gamepad keyboard remains the fallback. P2G uses `files/p2g` and the `ULJM05500` save directory. Downloadable quests and characters share one signed save. The public build has no bundled save or cheat list. A local build with optional defaults only installs a save when its directory is absent. Export the current save before importing a replacement ZIP. CWCheat entries start disabled and remember explicit choices.

The **QoL** page provides lock-on (R3), monster HP, damage numbers, HUD editing and hiding (F7), fast loading, single-player fast-forward and experimental free camera (F6). Lock-on prefers nearby large monsters in the current area. L, the D-pad or a horizontal swipe releases the target. Damage is net HP loss per monster per frame, including companion attacks. The game can cull objects outside its original view during free flight. P3 layered armor and weapon-specific flick gestures are not enabled for P2G.

Build `mhp2g_qol_tests` with `PSPRECOMP_BUILD_TESTS` and `PSPRECOMP_BUILD_PROFILE_TESTS` enabled. With no generated code, the desktop test configuration builds only tests and tools. The test uses synthetic guest memory and draw packets. The Windows snow training run covered save loading, touch controls, lock-on, the full map cheat, HUD visibility and free flight. Android launcher tests use Robolectric. Android device and multiplayer play remain unverified.

## Windows build

Use a Visual Studio 2022 x64 developer shell with PowerShell 7.3+, CMake, Ninja, Python 3 and `glslangValidator` on PATH. Put `SDL3-3.4.16/cmake/SDL3Config.cmake`, the SDL license, `include/vulkan`, `include/vk_video` and `vulkan-1.lib` under `out/deps` or pass `-Deps`. The script checks the Chinese v5 ISO by SHA-256. Run from the repository root with your own image.

```powershell
.\build.ps1 -Iso 'D:\Games\P2G.iso'
```

Keep the resulting `dist/MHP2G-Relink` folder local. The `generated/` corpus, game executable, disc image, save data and packaged default data are local inputs and are ignored by Git. Do not commit them.

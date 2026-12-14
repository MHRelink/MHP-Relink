# Testing

## Native tests

Use CMake, Ninja, a C++ compiler and Python 3. The headless configuration builds framework and profile tests with synthetic inputs; it needs no game image or generated game code.

```sh
cmake -S . -B out/tests -G Ninja -DPSPRECOMP_PROFILE=mhp2g -DMHP3RD_RENDERER=OFF -DMHP3RD_FFMPEG=OFF
cmake --build out/tests --target psprecomp_test_binaries
ctest --test-dir out/tests --output-on-failure
python3 -B -m unittest discover -s scripts/ci -p 'test_*.py'
```

A P3 headless run can select `-DPSPRECOMP_PROFILE=mhp3rd`; enable profile tests with the CMake defaults. To run Python checks, install the development requirements in `requirements/dev.txt` into a local virtual environment.

## Android Java tests

The launcher tests use JDK 17+, Maven, API 35 `android.jar`, and the matching SDL3 source tree:

```sh
mvn -B -f profiles/mhp3rd/tests/android/pom.xml -Dsdl.source=/path/to/SDL3 clean verify
```

Tests cover the two-app launcher, process/data-directory separation and behavior when bundled defaults are absent. Device gameplay and Vulkan rendering require a compatible Android device and the user's own game image.

## Manual checks

Synthetic tests do not verify all platforms, gameplay, saves, graphics, input devices or ad-hoc multiplayer. Record the exact build, platform, steps and remaining gaps when performing manual checks. Never place game content, generated title code, personal saves or device credentials in the repository.

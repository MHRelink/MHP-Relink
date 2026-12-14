#!/usr/bin/env bash
# Packs an APK of Yakumo for arm64-v8a without Gradle, from a build
# configured with the NDK toolchain and -DMHP3RD_ANDROID_APP=ON. The player
# installs the disc image on the device.
# scripts/release_android.sh uses it for releases; on its own it makes test
# builds.
#
#   build_apk.sh <build dir> <SDL3 source dir> <libSDL3.so> <output.apk> [overlay limit]
#
# P2G_BUILD_DIR selects the dual launcher and a matching local libp2g.so.
# FONT_DIR may name a directory holding NotoSansCJKjp-Regular.otf and
# NotoSansCJK-LICENSE.txt, the fallback font and licence a Linux release
# fetches (packaging/linux/sources.sh pins both); they go into the APK's
# assets, and the app unpacks the font on its first start. Without it the
# game's text is blank unless the device has a font stb_truetype reads.
#
# ANDROID_HOME must name the SDK (build-tools and a platform are needed).
# DEBUGGABLE=1 marks the app debuggable, so `adb shell run-as` reaches its
# files (its log, its data) on a test device; leave it out for players.
# DEVICE_TEST_PACKAGE=<unique.name.devicetest> generates an isolated test APK
# contract. Requires DEBUGGABLE=1 and MHP3RD_RELEASE=OFF in the native build.
# It repacks existing libraries; it does not rebuild AOT or overlays.
# DEVICE_TEST_PERFORMANCE=settings keeps the performance menu editable; the
# default log mode forces diagnostic logging. Match the runner's performance field.
# KEYSTORE (with KEYSTORE_PASS and KEY_ALIAS) signs with a key of your own, so
# that later builds install over earlier ones and keep the player's data;
# without it a throwaway key is made in the build directory.
# ANDROID_BUILD_TOOLS_VERSION and ANDROID_COMPILE_SDK_VERSION optionally select
# installed SDK versions explicitly instead of the newest installed versions.
#
# The app needs Android 10 (API 29), where every 64-bit device has Vulkan
# 1.1: build the native code for android-29 (ANDROID_PLATFORM), or it may
# import libc functions Android 10 lacks (libc++ waits with
# pthread_cond_clockwait from android-30 on). Newer Android features are
# looked up at run time.
# The overlay limit packs only the first N overlay libraries, to keep a test
# APK small; without it every one is packed.
set -euo pipefail

build_dir="$(cd "$1" && pwd)"
sdl_dir="$(cd "$2" && pwd)"
sdl_lib="$3"
output="$4"
overlay_limit="${5:-}"
here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../../../.." && pwd)"

sdk="${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
if [[ -n "${ANDROID_BUILD_TOOLS_VERSION:-}" ]]; then
    [[ "$ANDROID_BUILD_TOOLS_VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo 'invalid Android build-tools version' >&2; exit 1; }
    build_tools="$sdk/build-tools/$ANDROID_BUILD_TOOLS_VERSION"
else
    build_tools="$(ls -d "$sdk"/build-tools/* | sort -V | tail -1)"
fi
if [[ -n "${ANDROID_COMPILE_SDK_VERSION:-}" ]]; then
    [[ "$ANDROID_COMPILE_SDK_VERSION" =~ ^[0-9]+$ ]] || { echo 'invalid Android compile SDK version' >&2; exit 1; }
    platform="$sdk/platforms/android-$ANDROID_COMPILE_SDK_VERSION"
else
    platform="$(ls -d "$sdk"/platforms/android-* | sort -V | tail -1)"
fi
android_jar="$platform/android.jar"
[[ -d "$build_tools" && -f "$android_jar" ]] || { echo 'requested Android SDK components are not installed' >&2; exit 1; }
work="$build_dir/apk"
rm -rf "$work"
mkdir -p "$work/classes" "$work/dex" "$work/lib/arm64-v8a"

echo "compiling SDL's Java activity and the app's own"
java_dirs=("$sdl_dir/android-project/app/src/main/java" "$here/java")
res="$here/res"
manifest="$here/AndroidManifest.xml"
if [[ -n "${P2G_BUILD_DIR:-}" ]]; then
    [[ -z "${DEVICE_TEST_PACKAGE:-}" && -z "$overlay_limit" ]] || { echo 'Dual launcher requires a full local build' >&2; exit 1; }
    p2g="$repo/profiles/mhp2g/packaging/android"
    java_dirs+=("$p2g/java")
    manifest="$p2g/AndroidManifest.xml"
    res="$work/res"
    cp -R "$here/res" "$res"
    cp -R "$p2g/res/." "$res/"
    mkdir -p "$work/assets/launcher"
    cp "$p2g/assets/launcher/"{P3,P2G}.png "$work/assets/launcher/"
    cp "$P2G_BUILD_DIR/bin/libp2g.so" "$work/lib/arm64-v8a/"
    for dep in libavcodec.so libavutil.so; do
        cmp "$P2G_BUILD_DIR/bin/lib/$dep" "$build_dir/bin/lib/$dep"
    done
fi
java_sources=()
while IFS= read -r -d '' file; do java_sources+=("$file"); done < <(
    find "${java_dirs[@]}" -name '*.java' -print0)
javac -nowarn -encoding UTF-8 --release 11 -classpath "$android_jar" -d "$work/classes" \
    "${java_sources[@]}" 2> "$work/javac.log"
min_sdk=29
class_files=()
while IFS= read -r -d '' file; do class_files+=("$file"); done < <(find "$work/classes" -name '*.class' -print0)
"$build_tools/d8" --release --min-api "$min_sdk" --lib "$android_jar" --output "$work/dex" \
    "${class_files[@]}"

echo "linking resources"
# The licences of what the APK carries: Yakumo's own (the ad hoc networking
# has its own), the third-party notices, SDL's and FFmpeg's (with where its
# source is), and the font's when it is packed.
mkdir -p "$work/assets/licenses"
cp "$repo/LICENSE" "$work/assets/licenses/Yakumo-LICENSE.txt"
cp "$repo/profiles/mhp3rd/host/adhoc/COPYING" "$work/assets/licenses/Yakumo-adhoc-GPL-3.0.txt"
cp "$repo/profiles/mhp3rd/host/adhoc/EXCEPTION" "$work/assets/licenses/Yakumo-adhoc-EXCEPTION.txt"
cp "$here/../THIRD_PARTY_NOTICES.md" "$work/assets/licenses/"
cp "$repo/profiles/mhp3rd/third_party/imgui/LICENSE.txt" "$work/assets/licenses/DearImGui-LICENSE.txt"
cp "$repo/profiles/mhp3rd/third_party/tiny_aes/UNLICENSE" "$work/assets/licenses/tiny-AES-c-UNLICENSE.txt"
cp "$repo/profiles/mhp3rd/third_party/xxhash/LICENSE" "$work/assets/licenses/xxHash-LICENSE.txt"
cp "$sdl_dir/LICENSE.txt" "$work/assets/licenses/SDL3-LICENSE.txt"
cp "$build_dir"/bin/lib/FFmpeg-COPYING.LGPLv2.1.txt "$build_dir"/bin/lib/FFmpeg-SOURCE.txt "$work/assets/licenses/"
if [[ -n "${FONT_DIR:-}" ]]; then
    mkdir -p "$work/assets/fonts"
    cp "$FONT_DIR/NotoSansCJKjp-Regular.otf" "$work/assets/fonts/"
    cp "$FONT_DIR/NotoSansCJK-LICENSE.txt" "$work/assets/licenses/NotoSansCJK-OFL.txt"
fi
if [[ -n "${P2G_BUILD_DIR:-}" ]]; then
    cp "$p2g/../THIRD_PARTY_NOTICES.md" "$work/assets/licenses/P2G-THIRD_PARTY_NOTICES.md"

    # Local dual builds only. Never copy a whole save tree from a player's backup.
    p3_save=ms0/PSP/SAVEDATA/ULJM05800QST
    if [[ -d "$here/../default-data/$p3_save" ]]; then
        quests="$work/assets/p3-default/$p3_save"
        mkdir -p "$quests"
        cp "$here/../default-data/$p3_save/"{ICON0.PNG,MHP3RD.BIN,PARAM.SFO,PIC1.PNG} "$quests/"
        # Startup skips ZIP import repair. Require the verified 100-quest pair.
        checksum=(sha256sum)
        if ! command -v sha256sum >/dev/null; then checksum=(shasum -a 256); fi
        (cd "$quests" && "${checksum[@]}" -c -) <<'EOF'
605f2347fe45eb5f85c2069c82bcc8666c84d20529b346d3e76126160afaf30d  MHP3RD.BIN
b1c16e7be363583cf0ef6de586f368f4bb1d652b2f0a19033aac07ff970f33f9  PARAM.SFO
EOF
    fi
    p2g_save=ms0/PSP/SAVEDATA/ULJM05500
    if [[ -d "$p2g/../default-data/$p2g_save" ]]; then
        defaults="$work/assets/p2g-default"
        mkdir -p "$defaults/$p2g_save" "$defaults/cheats"
        cp "$p2g/../default-data/$p2g_save/"{ICON0.PNG,MHP2NDG.BIN,PARAM.SFO,PIC1.PNG} "$defaults/$p2g_save/"
        cp "$p2g/../default-data/cheats/ULJM05500.ini" "$defaults/cheats/"
    fi
fi
if [[ -n "${DEVICE_TEST_PACKAGE:-}" ]]; then
    [[ "${DEBUGGABLE:-}" == 1 ]] || { echo "device tests require DEBUGGABLE=1" >&2; exit 1; }
    grep -q '^MHP3RD_RELEASE:BOOL=OFF$' "$build_dir/CMakeCache.txt" || {
        echo "device-test APKs require a developer native build" >&2; exit 1;
    }
    manifest="$work/device-testing-manifest.xml"
    observation_args=()
    if [[ "${DEVICE_TEST_OBSERVATIONS:-0}" == 1 ]]; then observation_args=(--observations); fi
    if [[ -n "${DEVICE_TEST_RTC_US:-}" ]]; then observation_args+=(--rtc-epoch-us "$DEVICE_TEST_RTC_US"); fi
    python3 "$here/../../tools/device_testing.py" android-manifest \
        --package "$DEVICE_TEST_PACKAGE" --output "$manifest" \
        --performance "${DEVICE_TEST_PERFORMANCE:-log}" \
        "${observation_args[@]}" \
        --contract "$work/assets/device-testing.json"
fi
"$build_tools/aapt2" compile --no-crunch --dir "$res" -o "$work/res.zip"
# The last dual-game APK before this source import had versionCode 711.
version_name="${VERSION_NAME:-$(git -C "$repo" describe --tags --always --dirty 2>/dev/null || echo 0.0)}"
version_code="${VERSION_CODE:-}"
if [[ -z "$version_code" ]]; then
    commits="$(git -C "$repo" rev-list --count HEAD 2>/dev/null || echo 1)"
    version_code=$((711 + commits))
fi
if [[ ! "$version_code" =~ ^[1-9][0-9]{0,9}$ ]] || (( version_code > 2100000000 )); then
    echo 'error: VERSION_CODE must be an integer between 1 and 2100000000' >&2
    exit 2
fi
"$build_tools/aapt2" link -I "$android_jar" --manifest "$manifest" \
    --min-sdk-version "$min_sdk" --target-sdk-version 35 --version-name "$version_name" \
    --version-code "$version_code" ${DEBUGGABLE:+--debug-mode} -o "$work/unsigned.apk" \
    "$work/res.zip"

echo "adding native libraries"
lib="$work/lib/arm64-v8a"
cp "$sdl_lib" "$lib/libSDL3.so"
cp "$build_dir/bin/libmain.so" "$lib/"
cp "$build_dir"/bin/lib/libavcodec.so "$build_dir"/bin/lib/libavutil.so "$lib/"
overlays=("$build_dir"/bin/overlays/libovl*.so)
if [[ -n "${P2G_BUILD_DIR:-}" && ${#overlays[@]} -ne 355 ]]; then
    echo 'Expected all 355 P3 overlays for the dual launcher' >&2
    exit 1
fi
if [[ -n "$overlay_limit" ]]; then overlays=("${overlays[@]:0:$overlay_limit}"); fi
cp "${overlays[@]}" "$lib/"
strip="$(ls -d "$ANDROID_NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip | head -1)"
# All 355 overlay paths together can exceed the Windows command-line limit.
printf '%s\0' "$lib"/*.so | xargs -0 -n 64 "$strip" --strip-unneeded
# extractNativeLibs is on, so the libraries may be compressed: the package
# manager unpacks them at install time.
# zip keeps asset paths slash-separated even when Windows aapt2 would write backslashes.
(cd "$work" && cp dex/classes.dex . && zip -q -D -r unsigned.apk classes.dex assets && zip -q -D -r -9 unsigned.apk lib)

echo "aligning"
"$build_tools/zipalign" -f -P 16 4 "$work/unsigned.apk" "$work/aligned.apk"
echo "signing"
keystore="${KEYSTORE:-$build_dir/apk-research.keystore}"
password="${KEYSTORE_PASS:-research}"
alias="${KEY_ALIAS:-research}"
if [[ ! -f "$keystore" ]]; then
    [[ -n "${KEYSTORE:-}" ]] && { echo "error: $keystore not found" >&2; exit 1; }
    keytool -genkeypair -keystore "$keystore" -storepass research -keypass research -alias research \
        -keyalg RSA -keysize 2048 -validity 3650 -dname "CN=Yakumo research build" > /dev/null 2>&1
fi
export YAKUMO_APK_KEY_PASSWORD="$password"
"$build_tools/apksigner" sign --ks "$keystore" --ks-pass env:YAKUMO_APK_KEY_PASSWORD --key-pass env:YAKUMO_APK_KEY_PASSWORD \
    --ks-key-alias "$alias" --out "$output" "$work/aligned.apk"
unset YAKUMO_APK_KEY_PASSWORD password
echo "wrote $output ($(du -h "$output" | cut -f1), ${#overlays[@]} overlay libraries, version $version_name ($version_code))"

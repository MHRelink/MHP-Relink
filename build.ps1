#Requires -Version 7.3
param(
    [Parameter(Mandatory)][string]$Iso,
    [string]$Deps = (Join-Path $PSScriptRoot 'out/deps'),
    [string]$Glslang = 'glslangValidator.exe'
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$Iso = (Resolve-Path -LiteralPath $Iso).Path
$Deps = (Resolve-Path -LiteralPath $Deps).Path
$Glslang = (Get-Command -Name $Glslang -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
if ((Get-FileHash -LiteralPath $Iso -Algorithm SHA256).Hash -ne '04184F4078A2F6B88AB9769362814F9236B3C404D8DE2BC79FC48BBDF03ACBA9') {
    throw 'Expected Monster Hunter Portable 2nd G, Chinese v5 (ULJM-05500).'
}
$sdl = "$Deps/SDL3-3.4.16"
$vc = (Get-Item (Get-Command cl.exe).Source).Directory.Parent.Parent.Parent.Parent.Parent.Parent
$crt = Get-ChildItem -Path "$vc/Redist/MSVC/*/x64/Microsoft.VC143.CRT" -Directory |
    Sort-Object FullName -Descending | Select-Object -First 1
if (!$crt) { throw 'Missing the Visual C++ x64 redistributable in the MSVC toolchain.' }
foreach ($file in "$sdl/cmake/SDL3Config.cmake", "$sdl/LICENSE.txt", "$Deps/include/vulkan/vulkan.h", "$Deps/vulkan-1.lib", $Glslang) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file" }
}
$oldTemp, $oldTmp, $oldLang = $env:TEMP, $env:TMP, $env:VSLANG
Push-Location -LiteralPath $PSScriptRoot
try {
    $env:TEMP = $env:TMP = (New-Item -ItemType Directory -Force -Path out/tmp).FullName
    $env:VSLANG = '1033' # Ninja parses MSVC's include trace to track header changes.
    $profileDir = 'profiles/mhp2g'
    $elf = "$profileDir/game/PSP_GAME/SYSDIR/EBOOT.BIN"
    python -B "$profileDir/tools/extract_iso.py" $Iso "$profileDir/game" /PSP_GAME/SYSDIR/EBOOT.BIN
    $common = @('-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release', '-DPSPRECOMP_CCACHE=OFF', '-DPSPRECOMP_MSVC_MP_JOBS=1')
    cmake -S . -B out/tools @common
    cmake --build out/tools --target psprecomp_test_binaries -j 8
    ctest --test-dir out/tools --output-on-failure
    & out/tools/psp_analyze.exe $elf out/report.json
    & out/tools/psp_recomp.exe $elf --auto "$profileDir/generated"
    cmake -S . -B out/release @common -DPSPRECOMP_PROFILE=mhp2g -DPSPRECOMP_BUILD_TESTS=OFF `
        -DPSPRECOMP_GENERATED_JOBS=7 "-DSDL3_DIR=$sdl/cmake" "-DVulkan_INCLUDE_DIR=$Deps/include" `
        "-DVulkan_LIBRARY=$Deps/vulkan-1.lib" "-DMHP3RD_GLSLANG=$Glslang"
    cmake --build out/release --target Yakumo -j 8
    python -B tests/p2g_smoke.py out/release/bin/MHP2G-Relink.exe $Iso

    $dest = 'dist/MHP2G-Relink'
    $licenses = "$dest/licenses"
    New-Item -ItemType Directory -Force -Path $licenses | Out-Null
    Get-ChildItem -LiteralPath out/release/bin -File | Copy-Item -Destination $dest -Force
    foreach ($dll in 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') {
        Copy-Item -LiteralPath "$crt/$dll" -Destination $dest -Force
    }
    Copy-Item "$profileDir/packaging/windows/README-portable.txt.in" "$dest/README.txt" -Force
    Copy-Item LICENSE "$licenses/Yakumo-LICENSE.txt" -Force
    Copy-Item "$profileDir/packaging/THIRD_PARTY_NOTICES.md" $licenses -Force
    Copy-Item "$profileDir/host/adhoc/COPYING" "$licenses/Yakumo-adhoc-GPL-3.0.txt" -Force
    Copy-Item "$profileDir/host/adhoc/EXCEPTION" "$licenses/Yakumo-adhoc-EXCEPTION.txt" -Force
    Copy-Item "$profileDir/third_party/imgui/LICENSE.txt" "$licenses/DearImGui-LICENSE.txt" -Force
    Copy-Item "$profileDir/third_party/tiny_aes/UNLICENSE" "$licenses/tiny-AES-c-UNLICENSE.txt" -Force
    Copy-Item "$profileDir/third_party/xxhash/LICENSE" "$licenses/xxHash-LICENSE.txt" -Force
    Copy-Item "$sdl/LICENSE.txt" "$licenses/SDL3-LICENSE.txt" -Force
    & "$dest/MHP2G-Relink.exe" --data-dir "$dest/data" --install $Iso --in-place
    $seed = "$profileDir/packaging/default-data"
    # Quests and characters share one signed save. Do not fill gaps in a player's save.
    foreach ($relative in 'cheats/ULJM05500.ini', 'ms0/PSP/SAVEDATA/ULJM05500') {
        $target = Join-Path "$dest/data" $relative
        if ((Test-Path -LiteralPath $target) -or !(Test-Path -LiteralPath "$seed/$relative")) { continue }
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
        Copy-Item -LiteralPath "$seed/$relative" -Destination $target -Recurse
    }
} finally {
    Pop-Location
    $env:TEMP, $env:TMP, $env:VSLANG = $oldTemp, $oldTmp, $oldLang
}

# MHP2G-Relink for Windows x64

This local adaptation uses Yakumo and PSPRecomp (MIT, see `Yakumo-LICENSE.txt`). The ad hoc networking code is licensed under GPL-3.0-or-later with the Classpath exception 2.0. See `Yakumo-adhoc-GPL-3.0.txt`, `Yakumo-adhoc-EXCEPTION.txt` and the corresponding source in `profiles/mhp2g/host/adhoc`. This adaptation uses the P2G product ID. The original sources are in TeamGDB/Yakumo, `profiles/mhp3rd/host/adhoc`.

The game program and content come from the user's local disc image. These notices cover the host software only.

## Compiled into the program

### Dear ImGui 1.92.9b

Yakumo's menu and setup screens. Yakumo adds local 64-bit debug texture-ID formatting, checked texture allocation with explicit fatal failure handling, glyph rectangle validation, and font bitmap validation patches. Copyright (c) 2014-2026 Omar Cornut. MIT License: `DearImGui-LICENSE.txt`. <https://github.com/ocornut/imgui>

### tiny-AES-c

AES for save data. Commit `23856752fbd139da0b8ca6e471a13d5bcc99a08d`, released into the public domain under the Unlicense: `tiny-AES-c-UNLICENSE.txt`. <https://github.com/kokke/tiny-AES-c>

### stb_truetype 1.26

Yakumo adds independently written bitmap dimension, stride and coordinate checks, SDF padding and SDF/rasterizer allocation-failure handling, and baked-glyph bounds checks to this header and Dear ImGui's `imstb_truetype.h` copy. The original licenses and the distinct upstream ImGui changes are preserved.

Rasterizes the game's text. Copyright (c) 2017 Sean Barrett. Used under the public-domain dedication it offers as an alternative to the MIT License:

> This is free and unencumbered software released into the public domain. Anyone is free to copy, modify, publish, use, compile, sell, or distribute this software, either in source code form or as a compiled binary, for any purpose, commercial or non-commercial, and by any means.

<https://github.com/nothings/stb>

### stb_image 2.30 and stb_image_write 1.16

Read and write the PNG images of HD texture packs. Yakumo adds a checked-allocation guard to stb_image's 16-bit channel conversion. Copyright (c) 2017 Sean Barrett. Used under the same public-domain dedication as stb_truetype above. <https://github.com/nothings/stb>

### xxHash 0.8.3

Hashes textures for HD texture packs. Copyright (c) 2012-2021 Yann Collet. BSD 2-Clause License: `xxHash-LICENSE.txt`. <https://github.com/Cyan4973/xxHash>

## Windows libraries

SDL3 3.4.16 provides windowing, input and audio output. Copyright (C) 1997-2026 Sam Lantinga. See `SDL3-LICENSE.txt` for the zlib license.

FFmpeg 7.1.5 decodes audio and H.264 movies. This build dynamically links the unmodified BtbN Windows LGPL shared build. See `FFmpeg-LICENSE.txt` and `FFmpeg-SOURCE.txt` beside the executable for the GNU LGPL v3 license and source details.

The app-local Microsoft Visual C++ x64 runtime DLLs are from the Visual Studio 2022 redistributable directory. The Vulkan loader comes from the system graphics driver.

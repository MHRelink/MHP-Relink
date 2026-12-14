# MHP Relink

[English](README.md)

MHP Relink 将两个游戏配置整合到 PSPRecomp 运行时：怪物猎人 携带版 3rd HD Ver.（`NPJB-40001`）和怪物猎人 携带版 2nd G（`ULJM-05500`）。两者共享 C++ 运行时和主机层代码；安卓启动器可分别启动任一游戏。

本项目基于 [TeamGDB/Yakumo](https://github.com/TeamGDB/Yakumo)，原作者为 **MHunterG**、**mojitosunrise** 和 Yakumo 的其他贡献者。为兼容已有安装，P3 可执行文件、安卓包名、Flatpak ID 和用户数据目录保留上游标识。来源说明见[来源与许可边界](docs/SOURCE_PROVENANCE.md)；请保留各配置目录中的第三方声明。

> 本源码仓库不包含游戏镜像、可执行文件、提取资源、游戏代码生成结果、个人存档、金手指归档或签名密钥。构建需要你自行提供游戏文件；软件许可不包含商业游戏内容的再分发权利。

## 游戏配置

- [`mhp3rd`](profiles/mhp3rd/README.md)：携带版 3rd HD Ver.（`NPJB-40001`）。
- [`mhp2g`](profiles/mhp2g/README.md)：携带版 2nd G（`ULJM-05500`），含 Windows x64 版本。

## 构建与测试

P2G Windows 构建请参见 [`build.ps1`](build.ps1) 和配置说明。本机游戏输入、生成代码、构建产物和安装包应放在 Git 已忽略的 `game/`、`generated/`、`out/` 与 `dist/` 目录中，不要提交。

框架和无图形测试使用合成输入：

```powershell
cmake -S . -B out/tests -G Ninja -DPSPRECOMP_PROFILE=mhp2g -DMHP3RD_RENDERER=OFF -DMHP3RD_FFMPEG=OFF
cmake --build out/tests --target psprecomp_test_binaries
ctest --test-dir out/tests --output-on-failure
python -B -m unittest discover -s scripts/ci -p 'test_*.py'
```

安卓双游戏版本需使用相同的 NDK、SDL3 和 ABI 分别构建两个配置，再设置 `P2G_BUILD_DIR`，按[安卓打包说明](profiles/mhp3rd/packaging/android/README.md)操作。源码包不含预置存档或金手指。本地双游戏包可内置 P3 配信，启动 P3 时仅在 `ULJM05800QST` 目录不存在时写入，保留已有配信和 `ULJM05800` 角色存档。两款 Android 游戏的文本输入都会调用手机输入法，原有手柄键盘仍可回退使用。P3 和 P2G 的输入法开关分别是 `MHP3RD_PHONE_IME` 与 `MHP2G_PHONE_IME`，修改或关闭其中一项不会改变另一款游戏。

## 许可

主代码采用 [MIT 许可](LICENSE)，但需遵守单独的第三方及联机模块声明；各游戏配置目录中的声明同样适用。软件许可不包含再分发商业游戏内容的权利。

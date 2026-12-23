# AlGUI 第三方组件与许可

项目根目录的 MIT 许可证适用于 AlGUI 自有代码。下表列出源码及推荐 SDK 中的第三方组件。安装包在 `share/AlGUI/licenses` 保留这份索引和相同的目录结构，包含所有可选配置的许可。实际使用的组件取决于构建选项。

## 源码依赖

| 组件 | 用途 | 许可与署名 |
| --- | --- | --- |
| [PlutoSVG 0.0.8](https://github.com/sammycage/plutosvg) | SVG 解析与绘制 | [MIT](plutosvg/LICENSE) |
| [PlutoVG 1.3.3](https://github.com/sammycage/plutovg) | 矢量图形 | [MIT](plutovg/LICENSE) |
| [FreeType](https://freetype.org/) | PlutoVG 中的栅格化、数学与描边代码 | [FreeType Project License](plutovg/source/FTL.TXT) |
| [stb](https://github.com/nothings/stb) | PlutoVG 中的 stb_image 2.30、stb_image_write 1.16 和 stb_truetype 1.26 | [MIT 或 Public Domain 原文](plutovg/LICENSE-stb) |
| [yyjson 0.10.0](https://github.com/ibireme/yyjson) | 声明式界面的 JSON 解析 | [MIT](yyjson/LICENSE) |
| [Lexbor 3.0.1](https://github.com/lexbor/lexbor) | 声明式界面的 CSS 解析 | [Apache-2.0](lexbor/LICENSE) |
| [NGINX njs](https://github.com/nginx/njs) | Lexbor 的 diyfp、dtoa 和 strtod 中的数值转换代码 | [BSD-2-Clause](lexbor/LICENSE-njs) |

This software is based in part on the work of the FreeType Team.

关闭 `ALGUI_BUILD_DECL` 时不链接 yyjson 和 Lexbor。PlutoVG 中的 FreeType 代码使用 `plutovg-ft-` 文件前缀。stb 和 njs 的原始声明也保留在相关源文件中。

## Skia 后端

Windows 的 Direct2D 构建不链接 Skia。下表对应 [rust-skia 0.153.3](https://github.com/rust-skia/skia-binaries/releases/tag/0.153.3) 的 Windows MSVC、Linux GNU x64、Android 和 iOS 预编译包，特性为 `jpegd-jpege-pdf-textlayout`。依赖版本以 [Skia m153 的 DEPS](https://github.com/rust-skia/skia/blob/61e7ca4e99062cdd0ab69445d5963fb3365778f6/DEPS) 为准。更换 SDK 或增减编解码器时，请重新核对实际使用的组件。

| 组件及上游版本 | 许可与署名 |
| --- | --- |
| [Skia m153，含 skcms](https://github.com/rust-skia/skia/tree/61e7ca4e99062cdd0ab69445d5963fb3365778f6) | [BSD-3-Clause](skia/LICENSE) |
| [ICU 78.2](https://chromium.googlesource.com/chromium/deps/icu/+/d578f2e8b7bd5938e21cfb6bf15c079e0aa5b738/)，含 Windows 使用的 `icudtl.dat` | [Unicode License v3 及第三方声明](skia/licenses/icu/LICENSE) |
| [HarfBuzz](https://chromium.googlesource.com/external/github.com/harfbuzz/harfbuzz/+/9cb1fee51069b206effb4736e443b038d230789d/) | [COPYING](skia/licenses/harfbuzz/COPYING) |
| [Expat](https://chromium.googlesource.com/external/github.com/libexpat/libexpat/+/6154446fccefbf3ca644894f598969113b0c7bcd/) | [MIT](skia/licenses/expat/COPYING) |
| [libjpeg-turbo](https://chromium.googlesource.com/chromium/deps/libjpeg_turbo/+/e14cbfaa85529d47f9f55b0f104a579c1061f9ad/) | [许可说明与 BSD 条款](skia/licenses/libjpeg-turbo/LICENSE.md) · [IJG 原文](skia/licenses/libjpeg-turbo/README.ijg) |
| [libpng](https://skia.googlesource.com/third_party/libpng/+/d5515b5b8be3901aac04e5bd8bd5c89f287bcd33/) | [PNG 许可](skia/licenses/libpng/LICENSE) |
| [Wuffs](https://skia.googlesource.com/external/github.com/google/wuffs-mirror-release-c/+/e3f919ccfe3ef542cfc983a82146070258fb57f8/) | [Apache-2.0](skia/licenses/wuffs/LICENSE) |
| [zlib](https://chromium.googlesource.com/chromium/src/third_party/zlib/+/646b7f569718921d7d4b5b8e22572ff6c76f2596/) | [zlib 许可](skia/licenses/zlib/LICENSE) · [文件署名](skia/licenses/zlib/NOTICE) · [Chromium BSD 条款](skia/licenses/zlib/CHROMIUM-LICENSE) |
| [FreeType，Android 字体扫描器](https://chromium.googlesource.com/chromium/src/third_party/freetype2/+/264b5fbf5b912b39f98d038bf75d39be0a73f21b/) | [FreeType Project License](plutovg/source/FTL.TXT) |

Portions of this software are copyright © 2026 The FreeType Project (https://freetype.org). All rights reserved.

This software is based in part on the work of the Independent JPEG Group.

Skia 源码目录内的 Vulkan 头文件保留 [Google 声明](skia/include/third_party/vulkan/LICENSE) 和各文件的 SPDX 标识。Khronos 头文件标注 Apache-2.0 或 Apache-2.0 OR MIT，可查阅 [Apache-2.0 全文](skia/licenses/wuffs/LICENSE)。

## 系统库与示例素材

Android 示例使用 Android NDK r29 的静态 C++ 运行库，参见 [LLVM 许可和例外](llvm/LICENSE.TXT)。iOS 示例使用系统的 UIKit、Core Graphics 和 Core Text。

Windows 的 Direct2D、DirectWrite 等由系统提供。Linux 使用系统的 X11、xcb、Fontconfig 和 FreeType。自行打包系统库或字库时，请一并检查所用版本的授权。文档中的截图与动图用于展示控件，安装包不附带系统字体或图库素材。

# 在 iPhone 和 iPad 上运行 AlGUI 示例

示例使用 UIKit 管理窗口、安全区和触摸，AlGUI 与 Android 示例共用[界面代码](../scene.cpp)。Skia 按屏幕像素绘制，触摸坐标使用 UIKit 的点。每次画面变化时，示例把预乘 BGRA 像素复制到 Core Graphics 图像，供系统异步显示。

以下命令均在 AlGUI 仓库根目录执行。准备一台 Apple Silicon Mac、Xcode 16 或更新版本、CMake 3.25 或更新版本和 Python 3。默认部署目标为 iOS 16。

## 模拟器

先在 Xcode 中安装 iOS 模拟器运行时，再生成工程。

```sh
python3 tools/dev/fetch_skia_mobile.py aarch64-apple-ios-sim build/skia-ios-sim
cmake -S examples/mobile/ios -B build/ios-sim -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator \
  -DALGUI_SKIA_LIB_DIR="$PWD/build/skia-ios-sim"
cmake --build build/ios-sim --config Debug --target AlGUIExample -- -sdk iphonesimulator
open build/ios-sim/AlGUIExample.xcodeproj
```

在 Xcode 选择 `AlGUIExample` 和一台模拟器，按 ⌘R 启动。

## 真机

真机和模拟器虽然都使用 arm64，但静态库的平台标记不同。切换时请使用各自的 Skia 和构建目录。

```sh
python3 tools/dev/fetch_skia_mobile.py aarch64-apple-ios build/skia-ios
cmake -S examples/mobile/ios -B build/ios -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DALGUI_SKIA_LIB_DIR="$PWD/build/skia-ios"
open build/ios/AlGUIExample.xcodeproj
```

在 `AlGUIExample` 目标的 **Signing & Capabilities** 中选择开发团队，使用自己的 Bundle Identifier。选中已连接的设备，按 ⌘R。

## 运行 180 项动效

在上面的 CMake 配置命令中追加 `-DALGUI_MOBILE_MOTION=ON`。使用单独的构建目录，例如 `build/ios-motion`，再打开其中的 `AlGUIExample.xcodeproj`。这个配置会使用独立的应用标识 `org.alongscode.algui.motion`。签名时请相应修改标识。界面和操作方法见[动效画廊](../../../docs/mobile.md#动效画廊)。

## 交互检查

- 旋转屏幕或调整 iPad 窗口大小，检查控件是否留在安全区内，点击位置是否与画面一致。
- 用两指先后按下、移动并交错抬起，检查一个触点结束后另一个触点仍能移动。支持 Apple Pencil 的 iPad 还可检查笔输入。
- 按住控件时切到后台再返回，检查按下状态是否清除，后续触摸能否继续响应。

示例只接入触摸、笔、定时器和主线程唤醒。软键盘、文本输入和辅助功能需要额外的 UIKit 适配。

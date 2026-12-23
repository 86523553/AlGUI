# AlGUI Android 示例

系统 Activity 和 View 通过[场景接口](../scene.h)显示色彩手册或动效画廊。目标为 arm64-v8a 或 x86_64，最低 Android 9（API 28）。示例使用 Skia 软件绘制和 JNI，不依赖 Gradle、AndroidX 或 WebView。

## 构建

在 AlGUI 仓库根目录打开 PowerShell，准备 CMake、Ninja、Python 3.9+、JDK 17 和 Android SDK。打包脚本使用本地的 Android 平台、Build Tools（含 D8、AAPT2、支持 16 KB 对齐的 zipalign）。可用 ANDROID_HOME 或 --sdk 指定 SDK 目录。

先单独验证 Java、DEX 和清单，此命令不会生成安装包。

~~~powershell
python examples/mobile/android/package_apk.py --check-java
~~~

完整构建还需要 Android NDK 和匹配仓库头文件的 Skia 静态库。将 ANDROID_NDK_HOME 指向 NDK 根目录。下面以 arm64-v8a 为例，第一条命令下载预编译的 Skia。已有静态库时可跳过下载，直接指定库目录。

~~~powershell
python tools/dev/fetch_skia_mobile.py aarch64-linux-android build/skia-arm64
cmake -S examples/mobile/android -B build/android-arm64 -G Ninja `
  "-DCMAKE_TOOLCHAIN_FILE=$env:ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" `
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static `
  -DCMAKE_BUILD_TYPE=Release "-DALGUI_SKIA_LIB_DIR=$PWD/build/skia-arm64"
cmake --build build/android-arm64 --target algui_demo --parallel 4
python examples/mobile/android/package_apk.py --lib build/android-arm64/libalgui_demo.so `
  --output build/algui-arm64-unsigned.apk
~~~

面向 x86_64 模拟器时，改用 `python tools/dev/fetch_skia_mobile.py x86_64-linux-android build/skia-x64`。将其余命令的 `ANDROID_ABI` 改为 `x86_64`，目录名和输出文件名中的 `arm64` 改成 `x64`，两种架构各用一个构建目录。

打包脚本将共享库以未压缩形式放入 APK，附上项目及第三方许可文本，并检查对齐和启动入口。输出的 APK 未签名。要在设备上运行，需先用自己的测试密钥签名。脚本不会访问密钥或安装应用。

用 Android SDK 的 apksigner 签名并安装。将环境变量 ANDROID_HOME、ANDROID_DEBUG_KEYSTORE 分别设为 SDK 目录和本地测试密钥库路径。下面的 Build Tools 版本可按本机调整，签名时按提示输入密码。

~~~powershell
& "$env:ANDROID_HOME\build-tools\36.0.0\apksigner.bat" sign `
  --ks "$env:ANDROID_DEBUG_KEYSTORE" --out build/AlGUI.apk build/algui-arm64-unsigned.apk
& "$env:ANDROID_HOME\platform-tools\adb.exe" install build/AlGUI.apk
& "$env:ANDROID_HOME\platform-tools\adb.exe" shell am start -n org.alongscode.algui.demo/.MainActivity
~~~

示例的 ARM64 链接选项保留普通重定位表，兼容 Android 9 模拟器的旧版 ARM 转译程序。评估交互性能时请优先使用原生架构的包。

## 180 项动效示例

动效和色卡可以同时安装。CMake 的 `ALGUI_MOBILE_MOTION` 选项选择动效场景，打包脚本的 `--motion` 选项将应用名设为「AlGUI 动效」，包名设为 `org.alongscode.algui.motion`。两项要配合使用。下面复用上文的 ARM64 Skia 目录和测试密钥。

~~~powershell
cmake -S examples/mobile/android -B build/motion-arm64 -G Ninja `
  "-DCMAKE_TOOLCHAIN_FILE=$env:ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" `
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static `
  -DCMAKE_BUILD_TYPE=Release "-DALGUI_SKIA_LIB_DIR=$PWD/build/skia-arm64" -DALGUI_MOBILE_MOTION=ON
cmake --build build/motion-arm64 --target algui_demo --parallel 4
python examples/mobile/android/package_apk.py --motion --lib build/motion-arm64/libalgui_demo.so `
  --output build/motion-arm64-unsigned.apk
& "$env:ANDROID_HOME\build-tools\36.0.0\apksigner.bat" sign `
  --ks "$env:ANDROID_DEBUG_KEYSTORE" --out build/AlGUI-Motion.apk build/motion-arm64-unsigned.apk
& "$env:ANDROID_HOME\platform-tools\adb.exe" install build/AlGUI-Motion.apk
& "$env:ANDROID_HOME\platform-tools\adb.exe" shell am start -n org.alongscode.algui.motion/org.alongscode.algui.demo.MainActivity
~~~

两个应用共用同一个 Java 类，启动动效时需要写出完整的 Activity 类名。只想检查 Java、DEX 和动效入口时，可运行 `python examples/mobile/android/package_apk.py --motion --check-java`。

## 运行时

- MainActivity.java 在界面线程创建和销毁场景。触点按系统指针编号区分，坐标按屏幕密度换算。系统取消手势或窗口失焦时清除触点。
- android_host.cpp 借用场景的预乘 BGRA 像素，按行跨度复制到 Android 的 RGBA 位图。连续帧只更新与重绘区域相交且内容变化的图块。跳过帧号或尺寸改变时复制整帧。
- 有定时时间时，View 按场景返回的毫秒数预约下帧。后台任务通过可读文件描述符唤醒 Android 消息队列。界面只监听副本，唤醒后由场景排空数据。失焦和卸载时释放副本。

## 编辑框输入

在场景中注册扩展控件并创建 `ALGUI_CLASS_EDIT_BOX` 即可使用系统键盘。焦点转到可编辑的输入框时，View 按多行、数字和密码样式设置 Android 的 `EditorInfo`。只读框不会唤起键盘，密码框不会把已有正文传给输入法。

输入法自行决定在键盘上显示拼音，或通过 `setComposingText` 在编辑框里预览。预览期间 `alg_widget_get_text` 仍返回已提交的正文。选词或结束组字后，文字经 `alg_window_inject_text` 进入编辑框，沿用桌面端的过滤、撤销和内容变更回调。

自定义宿主可以复用 [SceneEditor](../scene_editor.hpp)。单窗场景直接使用自己的窗口。注册了 `alg_host_set_present` 的合成宿主使用 `SceneEditor{true}`，通过 `alg_host_input_window` 定位当前窗口。编辑操作应在引擎线程处理，每次都核对焦点。跨线程时只向 Android 传递快照，选区用 UTF-8 字节偏移传输，在 Java 端转换到 UTF-16。

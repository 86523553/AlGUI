# 在 Android 和 iOS 视图里显示 AlGUI

[首页](../README.md) · [Android 构建与安装](../examples/mobile/android/README.md) · [iOS 构建与运行](../examples/mobile/ios/README.md) · [宿主事件循环](hosting.md)

两个示例使用相同的[视图和事件循环](../examples/mobile/scene.cpp)。默认构建色彩手册，配置工程时加上 `-DALGUI_MOBILE_MOTION=ON` 可以改为动效画廊。

## 动效画廊

<img src="images/mobile-motion.gif" alt="动效画廊中的开关、矢量路径、液态滤镜、3D 翻转和星级评分" width="300">

[手机版画廊](../examples/mobile/motion.cpp)按屏幕宽度排列卡片。点击分类切换分组，上下滑动浏览。桌面和手机共用[卡片定义与动画](../examples/micro_demo/gallery.hpp)，编号与桌面版一致。

| 分组 | 编号 | 试一试 |
| --- | --- | --- |
| 开关 | 000–029 | 轻触 #002 触发点赞，按住 #018 直至进度填满。 |
| 导航 | 030–059 | 在 #032 的图标间横向滑动，点选 #040 的步骤，横向拖动 #045 的分割条。 |
| 路径 | 060–089 | 点击 #060 切换流光速度，点击 #062 重写签名。 |
| 滤镜 | 090–119 | 点击 #093 调整毛玻璃，横向拖动 #109 的进度条或 #115 的磨砂滑块。 |
| 3D | 120–149 | 点击 #120 翻面，按住 #123 左右移动改变倾角。 |
| 反馈 | 150–179 | 横向拖动 #151 调节百分比，点击 #153 的星星评分，轻触 #170 的色块查看色值。 |

滑块支持点按定位和横向拖动，在滑块上纵向滑动仍能滚动列表。调色板、评分、表情和投票都支持直接点选。重复点同一项会保持选择。

顶部的暂停键可以停住卡片动效，日夜开关切换配色。画廊只推进可见卡片的动画。上图以小尺寸宿主视图逐帧导出，仅用于预览，设备上的显示帧率取决于分辨率与所选效果。

Android 打包时还要给 `package_apk.py` 加 `--motion`。动效应用与色卡应用使用不同包名，可以同时安装。完整命令见 [Android 示例](../examples/mobile/android/README.md)。iOS 的工程配置见 [UIKit 示例](../examples/mobile/ios/README.md)。

## 色彩手册

[色彩手册](../examples/mobile/palette.cpp)用同一份 C++ 代码创建 18 个色块、按钮、滚动区和文字。点击「换一色」或列表中的颜色可以更新预览，向上滑动列表可以浏览其余色卡。

<img src="images/mobile-android.png" alt="Android 模拟器上的 AlGUI 色彩手册，当前选中松石" width="300">

## 适用范围

这是一条实验性的原生接入路径。Activity 或 UIKit 管理窗口和应用生命周期，AlGUI 负责控件树、布局、命中、手势和绘制。Skia 在 CPU 上光栅化，整个示例不依赖浏览器或 WebView。Android 窗口的硬件加速只参与视图合成，示例仍通过像素缓冲区交付画面。

| 目标 | 图像和文字 | 验证范围 |
| --- | --- | --- |
| Android 9 起，x86_64、arm64-v8a | Android View 显示位图，Skia 从系统字体配置加载字形 | 雷电 9 上测试过 x86_64 原生执行和 ARM64 转译，包括中文、换色和列表滑动。仍需 Android 真机验证。 |
| iOS 16 起，ARM64 真机和 Apple Silicon 模拟器 | UIKit 显示 Core Graphics 图像，使用 Core Text 字体 | 已核对两种静态库的目标平台和场景接口。完整应用尚待 Xcode 构建及设备运行。 |
| Linux x86_64，无窗口 | Fontconfig、FreeType 和 Skia | 可在没有 X11 显示服务时验证宿主驱动和像素输出。 |

Android 的[软键盘与组字](../examples/mobile/android/README.md#编辑框输入)已接入普通编辑框。iOS 尚需接入 UIKit 文本输入。系统剪贴板、无障碍、原生弹窗、跨应用拖放和 GPU 呈现仍需移动端适配。

## 复用到自己的应用

1. 用项目的工具链通过 `add_subdirectory` 引入 AlGUI，链接 `AlGUI::algui`。Android 和 iOS 自动选择 `ALGUI_HOSTED`，关闭桌面服务与桌面示例。Linux 测试时显式传入 `-DALGUI_HOSTED=ON`。
2. 用[下载脚本](../tools/dev/fetch_skia_mobile.py)准备与目标匹配的五个 Skia 静态库。将所在目录传给 `ALGUI_SKIA_LIB_DIR`，保留仓库里的 m153 头文件。iOS 模拟器和真机即使都是 ARM64 也要分目录。
3. 在 UI 线程创建引擎和窗口。将系统安全区内视图的物理宽高和密度交给 `alg_host_resize`。控件布局以逻辑单位计，保留小数。创建控件后调用 `alg_window_show`。
4. 宿主收到系统触摸时调用 `alg_window_inject_pointer`。Android 的像素坐标要除以密度，UIKit 的点坐标可以直接传递。触摸中断、视图失焦或销毁前调用 `alg_window_cancel_contacts`。
5. 输入、尺寸变化、唤醒源可读或定时截止时，调用一次 `alg_engine_pump`。按需显示新帧，空闲时等待。退出时先撤销外部监听和帧回调，再销毁引擎。

```c
#include <algui/algui.h>

/* 由应用在返回前复制或消费像素。 */
void display_frame(const alg_host_frame* frame);

int update_view(alg_engine engine, alg_window window, uint64_t* last, int32_t* wait_ms) {
    int rc = alg_engine_pump(engine, wait_ms);
    if (rc != 1) return rc;
    alg_host_frame frame = {0};
    if (alg_host_get_frame(window, &frame) && frame.serial != *last) {
        display_frame(&frame);
        *last = frame.serial;
    }
    return 1;
}
```

每个窗口的 `last` 从 0 开始。下一次等待时长由 `wait_ms` 给出，0 表示尽快继续，-1 表示没有定时截止。即使没有定时任务，也要监听 `alg_engine_wait_sources` 返回的文件描述符，让后台的 `alg_engine_post` 能唤醒界面。等待源归引擎所有，宿主只监听可读状态。

## 在一个视图中显示模态子窗

在显示主窗前调用 `alg_host_set_present(main_window, present, user)`，然后照常创建带 `ALG_WINDOW_MODAL` 和 `owner` 的窗口。每层使用独立的控件树。子窗按视图的可用尺寸居中，放不下时等比缩小。系统返回键调用 `alg_host_back(main_window)`，由最上层窗口的关闭确认回调决定是否放行。

触摸位置按设备密度换算成主窗逻辑坐标，交给 `alg_window_inject_pointer`。宿主后端负责命中子窗、换算标题栏偏移并拦截背景输入。旋转屏幕只需取消现有触点并更新主窗的 `alg_host_resize`。

需要同步等待子窗关闭时，可让独立线程创建引擎、注册展示回调并进入 `alg_run`。系统视图线程通过 `alg_engine_post_ex` 投递输入和尺寸变化。展示回调在引擎线程接收已经合成的帧，像素仅在回调期间有效。系统线程用自己的像素副本刷新视图，避免在 Android 主线程上等待子窗退出。

## 像素与生命周期

- 先查询 `alg_engine_backend_info` 的 `ALG_CAP_HOSTED`。桌面后端的宿主视图接口返回 0。没有注册展示回调时，用 `alg_engine_pump` 驱动宿主视图。
- `alg_host_resize` 接受每边 1 到 16384 像素、总计最多 16777216 像素、缩放比例 0.5 到 4 的视图。尺寸变化后须等待下一次绘制完成，不能继续使用原帧指针。
- `alg_host_get_frame` 返回顶行优先、预乘 Alpha 的 BGRA 数据。用 `stride_bytes` 定位下一行。借用指针在下一次驱动、调整大小或销毁时失效。异步显示必须保留自己的副本。
- `serial` 连续时，`dirty_px` 表示这次更新的物理像素范围。首次读取、重建显示缓存或跳帧后需要检查整帧。[iOS 示例](../examples/mobile/ios/main.mm)将完整帧复制给 Core Animation。
- [Android 示例](../examples/mobile/android/android_host.cpp)把画面分成小块。多个动效同时播放时，更新矩形可能横跨大半个屏幕。示例在锁定位图前先逐行比较像素，只改写有变化的块。比较缓存占用一帧 BGRA 像素的内存，分配失败时会改为更新范围内的全部块。

# 宿主事件循环与多点输入

[首页](../README.md) · [应用开发](usage.md) · [C 接口索引](API.md)

桌面独立程序调用 `alg_run` 即可。已有消息循环的应用可以自己决定何时处理 AlGUI 事件。两种方式使用同一套定时器、跨线程任务和窗口事件。

## 由宿主驱动

有固定帧回调的宿主可以在 UI 线程每帧调用一次 `alg_engine_pump(engine, NULL)`。每次调用处理一批已就绪的工作，不等待新事件。返回 1 时继续，0 表示已经退出，-1 表示调用失败。回调内不能递归调用 `alg_run` 或 `alg_engine_pump`。

按需唤醒的应用可以把 AlGUI 的等待源并入自己的等待集合。下面的 C 代码在宿主进入等待前运行，`host_wait` 由应用实现。

```c
#include <algui/algui.h>

/* 等到宿主事件、任一 AlGUI 等待源或截止时间，以最早到达的为准。 */
void host_wait(const alg_wait_source* sources, int count, int timeout_ms);

int service_ui(alg_engine engine) {
    int32_t wait_ms = -1;
    int rc = alg_engine_pump(engine, &wait_ms);
    if (rc != 1 || wait_ms == 0) return rc;

    alg_wait_source sources[8];
    int n = alg_engine_wait_sources(engine, sources, 8);
    if (n < 0 || n > 8) return -1;
    host_wait(sources, n, wait_ms);
    return 1;
}
```

每轮先处理宿主自己的事件，再调用 `service_ui`。等待时间为 0 时立即进入下一轮，-1 表示没有定时截止时间，正数是允许等待的最长毫秒数。宿主有自己的截止时间时，取两者中较早的一个。若宿主更新了计时器或窗口状态，在休眠前重新处理一轮。

- Windows 的 `value` 是借用的事件句柄。使用 `MsgWaitForMultipleObjectsEx` 同时等候这些句柄与 `QS_ALLINPUT`，设置 `MWMO_INPUTAVAILABLE`。宿主负责线程消息、其他窗口和 `WM_QUIT`。AlGUI 遇到队首的宿主消息会把它留给宿主处理。
- Linux 和移动宿主的 `value` 是文件描述符，`events` 是传给 `poll` 的事件掩码。等待源可能随窗口或桌面服务变化，每轮重新查询。收到通知后再次调用 `alg_engine_pump`，不要直接读写或关闭这些描述符。

`alg_engine_wait_sources(engine, NULL, 0)` 可查询当前数量。等待源归引擎所有。跨线程更新仍使用 [alg_engine_post](usage.md#tasks)。在宿主直接派发的输入回调里需要退出时，可先调用 `alg_quit`，等回调返回后再销毁引擎。

## 接入触摸屏与笔

Windows 应用创建窗口时可以设置 `desc.flags |= ALG_WINDOW_TOUCH_INPUT`，直接接收系统的触摸和笔消息。不设置时保留系统的鼠标兼容行为。走原生输入的窗口无需再次转发同一批触点。

其他宿主可以把输入转换成 `alg_pointer_event`，再从 UI 线程提交。下例模拟一次向上滑动。

```c
#include <algui/algui.h>

int swipe_up(alg_window window) {
    alg_pointer_event e = {0};
    e.struct_size = sizeof e;
    e.device = ALG_POINTER_TOUCH;
    e.pointer_id = 7;
    e.x = 80;
    e.y = 140;
    e.phase = ALG_POINTER_DOWN;
    e.timestamp_ms = 1000;
    if (!alg_window_inject_pointer(window, &e)) return 0;

    e.phase = ALG_POINTER_MOVE;
    e.y = 108;
    e.timestamp_ms += 16;
    if (!alg_window_inject_pointer(window, &e)) {
        alg_window_cancel_contacts(window);
        return 0;
    }
    e.phase = ALG_POINTER_UP;
    e.timestamp_ms += 8;
    return alg_window_inject_pointer(window, &e);
}
```

坐标以内容区左上角为原点，使用逻辑单位，不含内置标题栏。时间戳是同一触点单调递增的毫秒数，也可以全程填 0 使用本机时钟。压力范围为 0 到 1。返回 1 表示输入已接收。窗口同时保留最多 16 个触摸或笔触点，以设备类型和编号区分。

宿主丢失单个触点时发送 `ALG_POINTER_CANCEL`。整个输入流中断时调用 `alg_window_cancel_contacts`。窗口失焦同样会取消触点。旧的 `alg_window_inject_mouse` 入口仍可继续使用。

## 控件如何响应

触点在按下时确定目标。即使手指移到控件外，移动和释放仍发给原控件及其祖先。控件回调里的 `x`、`y` 是当前控件的局部坐标。

| 交互 | 控件收到的事件 |
| --- | --- |
| 自绘笔迹 | 在 `ALG_WE_CONTACT_DOWN` 返回非零，接管这个触点。使用 `pointer_id`、`pressure` 和后续 `CONTACT_MOVE` 采样，在 `CONTACT_UP` 或 `CONTACT_CANCEL` 收尾。 |
| 轻触和双击 | 在同一目标内释放时发送现有的按下、抬起事件。300 毫秒内在附近再轻触一次可收到 `ALG_WE_DOUBLE_CLICK`。 |
| 长按 | 未进入拖动且按住 500 毫秒时发送一次 `ALG_WE_LONG_PRESS`，释放时不再激活。 |
| 拖动 | 移动达到 8 个逻辑单位后发送 `ALG_WE_PAN_BEGIN`，接着发送 `ALG_WE_PAN_UPDATE`，最后是 `ALG_WE_PAN_END` 或 `ALG_WE_PAN_CANCEL`。 |
| 双指缩放 | 两个同类触点转入缩放时取消原拖动。最近公共祖先收到 `ALG_WE_PINCH_BEGIN`、`ALG_WE_PINCH_UPDATE` 与结束或取消事件。坐标为双指中心，`scale` 为相对初始距离的倍数。 |

列表和滚动容器支持拖动、松手惯性及按下停止。自定义滚动控件可按同样规则处理 `ALG_WE_PAN_UPDATE`。位移 `dx`、`dy` 随手指向右、向下为正。全部消耗时返回 1。到达边界时，将没有消耗的部分写回 `*remaining_dx`、`*remaining_dy` 并返回 0，父控件可在同一帧继续滚动。这两个指针只在本次回调内有效。

## 裁剪桌面服务

给 CMake 传入 `-DALGUI_DESKTOP_SERVICES=OFF` 可去掉托盘、显示器枚举、窗口位置恢复、系统主题与桌面事件实现。默认开启。关闭后保留 C 接口，相关调用返回 0 或 `ALG_THEME_UNKNOWN`。可通过 `alg_engine_backend_info` 返回的 `flags & ALG_CAP_DESKTOP` 检查是否编入这组服务。平台窗口、剪贴板、拖放和绘制后端独立于这个选项。

桌面后端是 Win32 和 X11。[Android 和 iOS 示例](mobile.md)通过宿主视图后端显示像素，应用负责把平台触摸事件交给窗口。新增平台时，窗口与消息循环由 [Platform](../src/backend/backend.h) 实现，系统字体、光栅呈现和可选 GPU 上下文通过 [Skia 适配接口](../src/backend/skia/skia_port.h) 接入。平台传给 `WindowCallbacks::on_pointer` 的是原生客户区的逻辑坐标，内核负责扣除标题栏高度。

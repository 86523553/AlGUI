
//  跨平台原生客户区宿主控件（NativeHost）
//
//  在任意容器（MDI 子窗、Tab、Dock、Splitter、Flex 布局）内承载一块平台原生子视口：
//    * Windows : WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS 视口 HWND
//    * Linux   : X11 子 Window（可直接供 Qt winId / wxWidgets / GTK XID 挂载）
//    * macOS   : 预留 NSView*（由 Platform 接缝透明落地）
//  内核统一负责：祖先裁剪交集、上层自绘遮挡区（MDI/弹层）计算、Z-order、DPI 像素换算、
//  点击激活回调及跨平台自定义 Adapter 桥接。

#pragma once

#include "backend/backend.h"
#include "core/widget.h"

#include <cstdint>
#include <vector>

namespace alg {

class NativeHost;

/// 宿主最近一次同步的完整几何与遮挡快照（供外部 Adapter 与无头测试读取）
struct NativeHostSnapshot {
    NativeHandle       host{};
    RectF              logical_rect{};
    RectF              clip_rect{};
    RectF              pixel_rect{};
    RectF              pixel_clip{};
    float              dpi_scale = 1.0f;
    bool               visible = false;
    int32_t            z_order = 0;
    std::vector<RectF> occluders;
};

/// 跨平台外部框架自定义适配器（Qt / wxWidgets / WebView2 / macOS / Wayland 钩子）
struct NativeHostAdapter {
    void (*on_sync)(NativeHost& host, const NativeHostSnapshot& state, void* user) = nullptr;
    void (*on_focus)(NativeHost& host, bool focused, void* user) = nullptr;
    void (*on_activate)(NativeHost& host, void* user) = nullptr;
    void (*on_attached_destroyed)(NativeHost& host, void* user) = nullptr;
    void (*on_destroy)(NativeHost& host, void* user) = nullptr;
    void* user = nullptr;
};

class NativeHost final : public Widget {
public:
    explicit NativeHost(Engine& engine);
    ~NativeHost() override;

    bool interactive() const noexcept override { return true; }
    void paint(Canvas& c) override;
    bool on_widget_event(const WidgetEventInfo& info) override;

    NativeHandle host_handle() const noexcept { return host_handle_; }
    void* platform_host() const noexcept { return platform_host_; }

    bool attach(const NativeHandle& child, uint32_t flags);
    void detach(bool restore_original);
    NativeHandle attached_handle() const;

    void set_adapter(const NativeHostAdapter& adapter);
    const NativeHostSnapshot& snapshot() const noexcept { return snapshot_; }

    /// 由 Window::sync_native_hosts() 统一调用：同步快照、平台原生视口与外部适配器
    void apply_sync(const NativeHostSnapshot& snap, Color bg, void* higher_platform_host);
    /// 窗口即将关闭时提前释放外部挂接（避免顶层窗销毁顺手杀掉带 RestoreOnDetach 的外部应用）
    void detach_for_window_close();

protected:
    void on_window_changed(Window* prev, Window* next) override;

private:
    void create_platform_host(Window* w);
    void destroy_platform_host();
    void handle_native_activate();
    void handle_attached_destroyed();

    static void on_platform_activate(void* user);
    static void on_platform_attached_destroyed(void* user);

    void*              platform_host_ = nullptr;
    NativeHandle       host_handle_{};
    uint32_t           attach_flags_ = 0;
    NativeHostAdapter  adapter_{};
    NativeHostSnapshot snapshot_{};
    bool               in_native_activate_ = false;
    bool               tearing_down_ = false;
};

} // namespace alg

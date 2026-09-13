// ============================================================================
//  可注册的控件类（第三方扩展点）
//
//  目标：**不改内核就能加控件**。对照 ExDUIR 的 Ex_ObjRegister：
//
//    ExDUIR                          AlGUI
//    ------------------------------  --------------------------------------
//    lptszClassName                  WidgetClassDef::name
//    cbObjextra（每实例私有字节）     WidgetClassDef::user_data_size
//    dwStyle / dwStyleEx             interactive / focusable / cursor
//    ClsPROC（一个回调收全部消息）     WidgetClassDef::proc
//    超类化 Ex_ObjCallProc           继承内置类或直接继承 Widget
//
//  与 ExDUIR 的差别（有意为之）：
//    * 事件负载是**带类型的结构体**，不是 wParam/lParam 再取高低位
//    * 绘制走公共 Canvas 接口（Canvas 本身就是 C ABI 的不透明句柄），
//      不需要把 ID2D1DeviceContext 这类后端类型漏给调用方
//    * 注册表挂在 Engine 实例上，不是全局单例
// ============================================================================
#pragma once

#include "core/event.h"
#include "core/widget.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace alg {

/// 一个可注册的控件类
struct WidgetClassDef {
    std::string name;                 ///< 类名（UTF-8）
    uint32_t    user_data_size = 0;   ///< 每实例私有数据字节数（对应 cbObjextra）
    bool        interactive = false;  ///< 是否参与鼠标命中
    bool        focusable = false;    ///< 是否可聚焦（Tab 导航）
    Cursor      cursor = Cursor::Arrow;

    WidgetProc  proc = nullptr;       ///< 控件过程：一个函数收全部事件
    void*       user = nullptr;       ///< 回调透传的用户指针

    /// ABI 层桥接对象的生命周期挂在这里，保证活得比类定义久
    std::shared_ptr<void> keepalive{};
};

/// 由"注册的控件类"实例化出来的控件：把所有事件转发给类的 proc
class CustomWidget final : public Widget {
public:
    CustomWidget(Engine& engine, const WidgetClassDef& def);
    ~CustomWidget() override;

    void paint(Canvas& c) override;
    bool tick(float dt_ms) override;
    bool interactive() const noexcept override { return def_.interactive; }
    bool on_widget_event(const WidgetEventInfo& info) override;
    bool activate() override;

    /// 每实例私有数据（大小 = 类定义里的 user_data_size）
    void* user_data() noexcept { return user_data_.empty() ? nullptr : user_data_.data(); }
    const std::string& class_name() const noexcept { return def_.name; }

    /// 实例化完成后投递一次 Init（此时 bounds 已设置好）
    void deliver_init();

private:
    WidgetClassDef       def_;          ///< 拷贝一份：实例不依赖注册表后续变化
    std::vector<uint8_t> user_data_;    ///< 每实例私有数据
};

} // namespace alg

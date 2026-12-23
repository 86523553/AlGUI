// 注册控件类通过 WidgetClassDef 声明交互属性、实例状态大小及事件回调。
// 实例数据由引擎分配，控件负责初始化与清理。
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
    bool        explicit_cursor = false;  ///< 光标查询返回 0 时，明确指定箭头
    bool        press_preview = false;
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
    /// 按位置问光标：把 proc 的返回值原样交出去（那是个 alg_cursor，不是布尔）
    int query_cursor(float lx, float ly) override;
    /// 问插入符矩形（`ALG_WE_CARET_RECT`）：proc 返回非 0 才算"填了"
    bool query_caret_rect(RectF& out) override;
    bool activate() override;

    /// 每实例私有数据（大小 = 类定义里的 user_data_size）
    void* user_data() noexcept { return user_data_.empty() ? nullptr : user_data_.data(); }
    /// 返回当前实例按 user_data_size 分配的私有状态块。
    void* native_user_data() noexcept override { return user_data(); }
    // Only the adapter that installed a procedure may interpret its context.
    void* procedure_context(WidgetProc proc) const noexcept {
        return def_.proc == proc ? def_.user : nullptr;
    }
    const std::string& class_name() const noexcept { return def_.name; }

    /// 实例化完成后投递一次 Init（此时 bounds 已设置好）
    void deliver_init();

private:
    WidgetClassDef       def_;          ///< 拷贝一份：实例不依赖注册表后续变化
    std::vector<uint8_t> user_data_;    ///< 每实例私有数据
    bool init_started_ = false;
};

} // namespace alg

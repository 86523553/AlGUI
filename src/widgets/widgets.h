// ============================================================================
//  内置控件
//
//  扩展方式（吸收 ExDUIR 的"注册表 + 回调"思路，但用 C++ 类型系统表达）：
//    1) 继承 Widget，重写 paint()/interactive()
//    2) 在 algui_abi.cpp 里加一个 alX_xxx_create 包装
//  将来做"第三方可注册控件类"时，把这里的继承换成注册表 + 工厂函数即可。
// ============================================================================
#pragma once

#include "core/engine.h"
#include "core/types.h"
#include "core/widget.h"

namespace alg {

/// 纯容器：不画自己，只承载子控件与鼠标事件穿透（鼠标命中它自身不算命中）
class Container final : public Widget {
public:
    explicit Container(Engine& e) : Widget(e, WidgetKind::Container) {
        set_bg(rgba(0, 0, 0, 0));
    }
};

/// 标签：只读文本，不参与鼠标命中
class Label final : public Widget {
public:
    explicit Label(Engine& e);
    void paint(Canvas& c) override;
};

/// 按钮按状态调色板。
/// 对照 ExDUIR 的 BUTTONEX_PROP_* / XCGUI 的五态图：
/// 这里用"颜色 + 几何"表达同样的能力，不依赖图片素材。
struct ButtonTheme {
    Color bg[state_index(WidgetState::Count)]{};      ///< 背景，按状态索引
    Color border[state_index(WidgetState::Count)]{};  ///< 边框
    Color text[state_index(WidgetState::Count)]{};    ///< 文本

    float radius = 6.0f;
    float border_width = 0.0f;

    /// alpha 均 > 0 时启用渐变背景（覆盖 bg[state]，再按状态叠半透明反馈色）
    Color gradient_begin{0, 0, 0, 0};
    Color gradient_end{0, 0, 0, 0};
    bool  gradient_horizontal = false;

    float press_offset_x = 0.0f;   ///< 按下时内容偏移（按下手感）
    float press_offset_y = 1.0f;
    float text_padding_x = 10.0f;  ///< 文本左右内边距

    /// 涟漪颜色（含自身 alpha）。对应 易语言 Md按钮 里的"按下颜色"
    Color ripple{255, 255, 255, 110};
    float ripple_duration_ms = 380.0f;
};

/// 默认按钮主题（深色系）。alg_button_get_default_theme 会把它导出给调用方改
ButtonTheme default_button_theme();

/// 按钮：状态调色板 + 圆角/边框/渐变 + 选中态 + 焦点环 + 按下涟漪
class Button final : public Widget {
public:
    explicit Button(Engine& e);

    void paint(Canvas& c) override;
    bool interactive() const noexcept override { return true; }

    /// 动画帧：推进涟漪；返回 true 表示还要下一帧
    bool tick(float dt_ms) override;
    /// 指针按下 → 从点击点开始涟漪（与自定义控件走同一条事件路径）
    bool on_widget_event(const WidgetEventInfo& info) override;
    bool activate() override;      ///< 键盘激活也从中心起一个涟漪

    ButtonTheme&       theme() noexcept { return theme_; }
    const ButtonTheme& theme() const noexcept { return theme_; }
    void set_theme(const ButtonTheme& t) { theme_ = t; }

private:
    /// 涟漪状态：起点为控件内局部坐标，progress 0..1
    struct Ripple {
        float x = 0.0f;
        float y = 0.0f;
        float progress = 0.0f;
        bool  active = false;
    };

    void start_ripple(float lx, float ly);
    void paint_ripple(Canvas& c);

    ButtonTheme theme_{};
    Ripple      ripple_{};
};

} // namespace alg

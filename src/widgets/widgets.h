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
#include "core/style_names.h"
#include "core/style_values.h"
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
/// 注意：它是**语法糖**，真正被绘制读取的是控件里的命名样式属性
/// （alg_widget_set_style_* / ALG_STYLE_*）—— theme 只是批量写进去的一层壳。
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
};

/// 默认按钮主题（深色系）。alg_button_get_default_theme 会把它导出给调用方改
ButtonTheme default_button_theme();

/// 把主题批量写进控件的命名样式属性（这就是 alg_button_set_theme 的实现）
void apply_button_theme(StyleValues& values, const ButtonTheme& theme);
/// 反过来把命名样式属性读成主题（alg_button_get_theme 用；没设过的项回落到默认值）
ButtonTheme read_button_theme(const StyleValues& values);

/// 按钮：状态调色板 + 圆角/边框/渐变 + 选中态 + 焦点环 + 点击回调。
/// 刻意**不含**特效（涟漪/缩放/发光）—— 效果属于"样式/扩展层"，
/// 内置控件只负责绘制与状态，不该把某种动效焊死在核心里。
class Button final : public Widget {
public:
    explicit Button(Engine& e);

    void paint(Canvas& c) override;
    bool interactive() const noexcept override { return true; }

    /// 兼容入口：读/写整套主题（写 = 批量写样式属性）
    void set_theme(const ButtonTheme& t) { apply_button_theme(style_values_, t); }
    ButtonTheme theme() const { return read_button_theme(style_values_); }
};

} // namespace alg

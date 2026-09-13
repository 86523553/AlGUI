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

/// 按钮：圆角背景 + 居中文本 + hover/pressed 状态 + 点击回调
class Button final : public Widget {
public:
    explicit Button(Engine& e);
    void paint(Canvas& c) override;
    bool interactive() const noexcept override { return true; }

private:
    float radius_ = 6.0f;
};

} // namespace alg

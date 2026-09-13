// ============================================================================
//  把样式表求值结果写到控件上
//
//  这一层是"声明"与"控件"之间唯一的接触点，规矩只有三条：
//    1. **只走公共 ABI**（alg_widget_set_style_*）：跟扩展控件一样，不给内核加后门
//    2. 基态用"所有状态同色"，伪类规则写它自己那一格 ——
//       于是控件在 hover/按下时自然取到对应值，不需要在状态变化时重跑层叠
//    3. 内核自己做差异判断：值没变就不动 revision、不重绘。
//       所以"重新套一遍样式"是安全且便宜的，换肤就是"重新求值 + 让它自己算差异"
//
//  为什么不在控件状态变化时重算：状态数量少（6 个槽）且互相独立，
//  预先写满 6 格比每次状态变化都跑一遍选择器匹配便宜得多。
//  （XCGUI 是"状态变化 → 控件自己 switch 硬编码颜色"，改个禁用色得改 C++ 源码。）
// ============================================================================
#pragma once

#include "decl/diagnostic.h"
#include "decl/stylesheet.h"

#include <algui/algui.h>

#include <functional>
#include <string>
#include <vector>

namespace alg::decl {

/// 图像属性：值是 `@素材名` 或 `url(...)`，由声明式层解析成图像句柄后写进去。
/// 解析失败（名字没登记 / 文件读不出来）会写进 diagnostics，并且**不写任何值** ——
/// 宁可保留上一张图，也不要悄悄把控件变成空白（XCGUI 的缺失资源就是这个后果）
struct ImageResolver {
    /// 取图像；未登记或读不出来返回 nullptr（并负责把原因写进 diagnostics）
    std::function<alg_image*(const std::string& name)> resolve;
};

/// 应用结果：真正发生变化的属性条数（0 = 完全没变，连重绘都不会发生）
struct ApplyReport {
    int    changed_properties = 0;   ///< 值真的变了的属性个数
    int    written_properties = 0;   ///< 求值出来的属性条数（含"算了但值没变"）
    int    unknown_properties = 0;   ///< 既不是已知属性、也不是 -- 自定义变量的属性名
    /// 变了的属性名（便于排查"为什么这个控件重绘了"，测试也会打印它）
    std::vector<std::string> changed_names;
};

/// 把 element 命中的样式写到 widget 上。
/// inline_overrides 是元素自己的内联声明（可为空）：按 CSS 语义，内联**胜过任何选择器**，
/// 而且对**所有状态**都胜过伪类规则。所以它不是"样式表之后再写一遍"，
/// 而是直接参与"算"的那一步 —— 否则每次重套样式都会先写样式表值再写回来，
/// 白白产生一轮变化（自检抓到：期望 0 处变化，实得 4 处）。
///
/// unknown_properties 不是错误：内核接受任意属性名（自定义属性就是这么用的），
/// 但**计数并报出来**，否则属性名拼错会变成"样式没生效但看不出为什么"（XCGUI 的老问题）。
ApplyReport apply_style(alg_widget* widget, const StyleSheet& sheet,
                        const StyleSheet::Match& element,
                        const std::vector<Declaration>* inline_overrides = nullptr,
                        ImageResolver* images = nullptr);

/// 直接写一组声明（内联样式用：它不属于任何样式表，而是"最后写的一小段覆盖"）。
/// 因为内核的存储是"同名同状态后写覆盖先写"，内联放在样式表之后写就天然优先 ——
/// 与 CSS 里内联胜过样式表的直觉一致，不需要靠特异性去凑。
ApplyReport apply_declarations(alg_widget* widget, const std::vector<Declaration>& declarations,
                              int32_t state, ImageResolver* images = nullptr);

/// 常见属性名表（用于 unknown_properties 统计与文档提示）
bool is_known_property(std::string_view name);
/// 该属性是不是图像属性（值时 `@名字` / `url(...)`）
bool is_image_property(std::string_view name);

} // namespace alg::decl

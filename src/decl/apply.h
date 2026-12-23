// 将层叠结果写入各控件的状态槽。控件在绘制时按状态直接读取，状态变化无需重跑选择器。
// 仅在属性值变化时更新修订号并请求重绘。
#pragma once

#include "decl/diagnostic.h"
#include "decl/stylesheet.h"

#include <algui/algui.h>

#include <functional>
#include <string>
#include <vector>

namespace alg::decl {

/// 图像属性支持 @素材名 和 url(...)。解析失败时记录诊断并保留原图。
struct ImageResolver {
    /// 取图像；未登记或读不出来返回 nullptr（并负责把原因写进 diagnostics）
    std::function<alg_image(const std::string& name)> resolve;
};

/// 应用结果：真正发生变化的属性条数（0 = 完全没变，连重绘都不会发生）
struct ApplyReport {
    int    changed_properties = 0;   ///< 值真的变了的属性个数
    int    written_properties = 0;   ///< 求值出来的属性条数（含"算了但值没变"）
    int    unknown_properties = 0;   ///< 既不是已知属性、也不是 -- 自定义变量的属性名
    /// 发生变化的属性名。
    std::vector<std::string> changed_names;
};

/// 将匹配的样式应用到控件。内联声明参与层叠计算，优先于所有状态的选择器规则。
/// 未知属性仍允许写入，并通过 unknown_properties 计数。
ApplyReport apply_style(alg_widget widget, const StyleSheet& sheet,
                        const StyleSheet::Match& element,
                        const std::vector<Declaration>* inline_overrides = nullptr,
                        ImageResolver* images = nullptr,
                        std::vector<std::string>* applied_properties = nullptr);

/// 直接写一组声明（内联样式用：它不属于任何样式表，而是"最后写的一小段覆盖"）。
/// 因为内核的存储是"同名同状态后写覆盖先写"，内联放在样式表之后写就天然优先 ——
/// 与 CSS 里内联胜过样式表的直觉一致，不需要靠特异性去凑。
ApplyReport apply_declarations(alg_widget widget, const std::vector<Declaration>& declarations,
                              int32_t state, ImageResolver* images = nullptr);

/// 常见属性名表（用于 unknown_properties 统计与文档提示）
bool is_known_property(std::string_view name);
/// 该属性是不是图像属性（值时 `@名字` / `url(...)`）
bool is_image_property(std::string_view name);

} // namespace alg::decl

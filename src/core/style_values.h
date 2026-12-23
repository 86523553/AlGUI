// 样式按属性名和状态保存。内置控件与扩展控件都在绘制时按名取值。
// 单个控件通常只有少量属性，使用顺序存储和线性查找。
#pragma once

#include "core/handles.h"
#include "core/types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace alg {

/// 状态的"任意"维度：该值对所有状态生效（更具体的状态项优先）
inline constexpr int32_t kAnyState = -1;

class StyleValues {
public:
    enum class Kind : uint8_t { Number, Color, String, Image };

    struct Entry {
        std::string name;
        int32_t     state = kAnyState;
        Kind        kind = Kind::Number;
        float       number = 0.0f;
        Color       color{};
        std::string text;
        /// 图像属性保存带世代号的句柄，图像销毁后查表返回空。
        Handle      image = kInvalidHandle;
    };

    // 写入操作返回值是否变化，供调用方按需重绘。
    bool set_number(std::string_view name, float value, int32_t state = kAnyState);
    bool set_color(std::string_view name, Color color, int32_t state = kAnyState);
    bool set_string(std::string_view name, std::string_view value, int32_t state = kAnyState);
    /// 写图像值（句柄）。声明式层把 `background-image: @gear` 解析成图像后写进来
    bool set_image(std::string_view name, Handle image, int32_t state = kAnyState);

    // 读取：先找状态精确项，再退回任意状态项，最后用 fallback
    //  注意：内核不做层叠。"哪个规则赢"是声明式层的事，这里只有确定的查找顺序：
    //  状态精确项 > 任意状态项 > fallback。所以写了 ANY 值却仍被状态项盖住是正常行为 ——
    //  内置按钮的默认主题就会把 6 个状态都显式填上。
    //  想让"所有状态都变成这个值"，用 set_color_all()（名字就是这个意思：清掉状态项）。
    bool has(std::string_view name, int32_t state = kAnyState) const;
    float            number(std::string_view name, float fallback, int32_t state = kAnyState) const;
    Color            color(std::string_view name, Color fallback, int32_t state = kAnyState) const;
    std::string_view string(std::string_view name, std::string_view fallback,
                            int32_t state = kAnyState) const;
    /// 取图像句柄；没设过或用的是别的类型就返回 fallback
    Handle           image(std::string_view name, Handle fallback, int32_t state = kAnyState) const;

    /// 把所有状态设成同一个颜色：写 ANY 项并清掉该属性的按状态项。
    /// 这不是层叠，而是"这个属性不再分状态"的显式表达 —— 声明式层用得上，手写代码也用得上。
    bool set_color_all(std::string_view name, Color color);

    /// 清空（返回是否有东西被清掉）
    bool clear();

    /// 移除属性的全部状态项，返回是否发生删除。切换主题时据此清除旧规则。
    bool reset(std::string_view name);

    size_t     size() const noexcept { return entries_.size(); }
    uint32_t   revision() const noexcept { return revision_; }
    const std::vector<Entry>& entries() const noexcept { return entries_; }

private:
    Entry*       find(std::string_view name, int32_t state);
    const Entry* find(std::string_view name, int32_t state) const;
    /// 写入前先比对，值相同就不改也不动 revision
    Entry& prepare(std::string_view name, Kind kind, int32_t state, bool& changed);

    std::vector<Entry> entries_;
    /// 版本号：每次真实变化 +1。样式层可以据此判断"要不要重新求值/重绘"
    uint32_t revision_ = 1;
};

} // namespace alg

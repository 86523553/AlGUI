// ============================================================================
//  通用命名样式属性（声明式样式的落点）
//
//  为什么内核里要有这么个东西：
//    ExDUIR 的颜色/几何是 obj_s 的固定字段，XCGUI 是每个控件一套 setter ——
//    两者都导致"想让某个属性随状态变化，必须改那个控件的绘制代码"，
//    样式层因此永远只能是个硬编码映射表（XCGUI 为此写了 80 个函数）。
//
//  这里换一种做法：控件持有一小袋**命名值**（数/色/串，色可带状态维度），
//  绘制时按名字读。于是：
//    * 样式层不需要认识任何控件的 setter —— 写名字即可
//    * 第三方扩展控件同样能被样式化（它的自定义属性就是它自己认的名字）
//    * 值是纯数据，不带结构体偏移、不带裸指针（ExDUIR 用偏移直写改色，无法回滚）
//
//  取舍：属性个数是个位数到几十，线性查找比哈希更快且更省内存，所以用 vector 存。
//  真到性能瓶颈时把 name 换成 interning id 即可，接口不用动。
// ============================================================================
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
        /// 图像值存的是**句柄**（索引+世代+类型标签），不是指针：
        /// 这样"值"依然是纯数据，句柄表负责失效校验 —— 图像被销毁后旧值取出来是空，
        /// 不会变成野指针（ExDUIR 把素材指针塞进组件的 extra 槽，还出现过双重 delete）
        Handle      image = kInvalidHandle;
    };

    // ---- 写入：返回值表示"值真的变了" ----
    // 样式层靠这个返回值做差异判断：值没变就不重绘。
    // 这一条是直接针对 ExDUIR"改色就得手工 InvalidateRect、忘了就画面不同步"的坑。
    bool set_number(std::string_view name, float value, int32_t state = kAnyState);
    bool set_color(std::string_view name, Color color, int32_t state = kAnyState);
    bool set_string(std::string_view name, std::string_view value, int32_t state = kAnyState);
    /// 写图像值（句柄）。声明式层把 `background-image: @gear` 解析成图像后写进来
    bool set_image(std::string_view name, Handle image, int32_t state = kAnyState);

    // ---- 读取：先找状态精确项，再退回任意状态项，最后用 fallback ----
    //  注意：**内核不做层叠**。"哪个规则赢"是声明式层的事，这里只有确定的查找顺序：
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

    /// 把所有状态设成同一个颜色：写 ANY 项**并清掉该属性的按状态项**。
    /// 这不是层叠，而是"这个属性不再分状态"的显式表达 —— 声明式层用得上，手写代码也用得上。
    bool set_color_all(std::string_view name, Color color);

    /// 清空（返回是否有东西被清掉）
    bool clear();

    /// 删除某个属性的**所有**状态项（返回是否删掉了东西）。
    /// 换肤时要用：新样式表里没有的规则，必须让旧值消失 ——
    /// 否则"上一套主题的 hover 色"会残留在控件上（ExDUIR 用"改主题就重建控件"绕开这个问题）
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

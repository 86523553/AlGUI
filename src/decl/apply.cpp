#include "decl/apply.h"

#include <algui/algui_extras.h>   // 扩展控件的样式属性名（只为了"已知名字表"，不是依赖它）

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace alg::decl {

namespace {

// 已知属性表只用于**统计与提示**，不用于拦截：内核接受任意名字（自定义属性就是这么用的）。
// 但属性名拼错必须能被发现 —— XCGUI 的 "image_leav" 会静默不生效，最后没人知道为什么。
// 扩展控件把自己认领的属性名也登记进来（编辑框的 placeholder/readonly/...、第二批控件的
// slider-*/progress/...）：否则样式表里写对的名字会被报成"不在已知表里"，警告变噪音就没人看了。
// 数组长度交给编译器推（C++17 CTAD）—— 加属性时不用再手工改那个数字。
constexpr std::array kKnownProperties = {
    ALG_STYLE_BACKGROUND,     ALG_STYLE_TEXT_COLOR,     ALG_STYLE_BORDER_COLOR,
    ALG_STYLE_BORDER_RADIUS,  ALG_STYLE_BORDER_WIDTH,  ALG_STYLE_PADDING_X,
    ALG_STYLE_PADDING_Y,      ALG_STYLE_GRADIENT_START, ALG_STYLE_GRADIENT_END,
    ALG_STYLE_GRADIENT_AXIS,  ALG_STYLE_PRESS_OFFSET_X, ALG_STYLE_PRESS_OFFSET_Y,
    ALG_STYLE_FONT_SIZE,      ALG_STYLE_BACKGROUND_IMAGE,
    // 排版分级（v0.9 ②）
    ALG_STYLE_FONT_FAMILY,    ALG_STYLE_FONT_WEIGHT,   ALG_STYLE_FONT_ITALIC,
    ALG_STYLE_TEXT_ELLIPSIS,
    // 编辑框（extras/algui_extras.h）
    ALGUI_STYLE_READONLY,     ALGUI_STYLE_PASSWORD,     ALGUI_STYLE_MAX_LENGTH,
    ALGUI_STYLE_PLACEHOLDER,  ALGUI_STYLE_PLACEHOLDER_COLOR,
    ALGUI_STYLE_CARET_COLOR,  ALGUI_STYLE_CARET_BLINK,
    // 第二批扩展控件（复选 / 开关 / 进度条 / 滑块）
    ALGUI_STYLE_CHECK_SIDE,   ALGUI_STYLE_CHECK_COLOR,  ALGUI_STYLE_INDICATOR_SIZE,
    ALGUI_STYLE_THUMB_COLOR,  ALGUI_STYLE_THUMB_SIZE,   ALGUI_STYLE_SWITCH_DURATION,
    ALGUI_STYLE_PROGRESS,     ALGUI_STYLE_PROGRESS_COLOR, ALGUI_STYLE_PROGRESS_TEXT,
    ALGUI_STYLE_SLIDER_MIN,   ALGUI_STYLE_SLIDER_MAX,   ALGUI_STYLE_SLIDER_VALUE,
    ALGUI_STYLE_SLIDER_STEP,  ALGUI_STYLE_TRACK_THICKNESS, ALGUI_STYLE_ORIENTATION,
    ALGUI_STYLE_FOCUS_RING,
    // 第三批扩展控件（滚动区 / 滚动与布局容器）
    ALGUI_STYLE_GAP,               ALGUI_STYLE_FILL_PARENT,      ALGUI_STYLE_FILL_MARGIN,
    ALGUI_STYLE_SCROLL_STEP,       ALGUI_STYLE_SCROLLBAR_WIDTH,  ALGUI_STYLE_SCROLLBAR_COLOR,
    ALGUI_STYLE_GRID_COLUMNS,      ALGUI_STYLE_GRID_COL,         ALGUI_STYLE_GRID_ROW,
    ALGUI_STYLE_GRID_COL_SPAN,     ALGUI_STYLE_GRID_ROW_SPAN,    ALGUI_STYLE_GRID_ROW_HEIGHT,
    ALGUI_STYLE_GRID_PADDING,      ALGUI_STYLE_CONTENT_HEIGHT,
    // 第四批扩展控件（列表视图）
    ALGUI_STYLE_LIST_ROW_HEIGHT,   ALGUI_STYLE_LIST_HEADER_HEIGHT,
    ALGUI_STYLE_LIST_HEADER_COLOR, ALGUI_STYLE_LIST_HEADER_TEXT_COLOR,
    ALGUI_STYLE_LIST_TEXT_COLOR,   ALGUI_STYLE_LIST_STRIPE,
    ALGUI_STYLE_LIST_HOVER_COLOR,  ALGUI_STYLE_LIST_SELECT_COLOR,
    ALGUI_STYLE_LIST_LINE_COLOR,   ALGUI_STYLE_LIST_CELL_PAD,
    // 第五批扩展控件（转圈 / 浮动提示 / 遮罩 / 分段控件）
    ALGUI_STYLE_SPINNER_COLOR,     ALGUI_STYLE_SPINNER_SPEED,
    ALGUI_STYLE_SPINNER_DOTS,      ALGUI_STYLE_SPINNER_RUNNING,
    ALGUI_STYLE_TOAST_DURATION,    ALGUI_STYLE_TOAST_ANIM,
    ALGUI_STYLE_OVERLAY_MASK,      ALGUI_STYLE_SEGMENT_PILL,
    ALGUI_STYLE_SEGMENT_TEXT,      ALGUI_STYLE_SEGMENT_TEXT_ACTIVE,
    ALGUI_STYLE_SEGMENT_PAD,
};

alg_color to_abi(Color c) noexcept { return alg_color{c.r, c.g, c.b, c.a}; }

/// 一个属性"算完之后应该长什么样"：基态值 + 各状态覆盖值
struct Computed {
    const Declaration* base = nullptr;                        ///< 基态（不带伪类）的赢家
    std::array<const Declaration*, ALG_STATE_COUNT> per_state{};  ///< 各伪类的赢家

    /// 该状态最终用的声明：状态覆盖优先，其次基态
    const Declaration* effective(int32_t state) const {
        if (state >= 0 && state < ALG_STATE_COUNT && per_state[static_cast<size_t>(state)] != nullptr) {
            return per_state[static_cast<size_t>(state)];
        }
        return base;
    }
    bool uniform() const {
        for (const Declaration* decl : per_state) {
            if (decl != nullptr) return false;
        }
        return base != nullptr;
    }
};

bool same_value(const Value& a, const Value& b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
        case Value::Kind::Color:
            return a.color.r == b.color.r && a.color.g == b.color.g &&
                   a.color.b == b.color.b && a.color.a == b.color.a;
        case Value::Kind::Number:
            return a.number == b.number;
        case Value::Kind::String:
            return a.text == b.text;
        default:
            return true;
    }
}

/// 内核里该属性在该状态下的现值
Value current_value(alg_widget* widget, const std::string& name, int32_t state) {
    Value out;
    const char* key = name.c_str();
    if (alg_widget_style_has(widget, key, state) == 0) return out;      // kind = None = 没设过

    // 逐个类型试：内核里同名的项只有一种类型（写入时会覆盖类型），所以这样问最省事
    const alg_color color = alg_widget_style_color(widget, key, alg_color{0, 0, 0, 0}, state);
    const char* text = alg_widget_style_string(widget, key, "", state);
    const float number = alg_widget_style_number(widget, key, 0.0f, state);
    // 判断顺序：非空字符串 → 字符串；否则若"颜色不与全零相同"→ 颜色；否则数字。
    // 这个推断不完美（黑色全零的合法颜色会被当成数字），所以下面还有 revision 兜底：
    // 类型判错时最坏结果是"多写一次"，不会写出错误的值。
    if (text != nullptr && text[0] != '\0') {
        out.kind = Value::Kind::String;
        out.text = text;
        return out;
    }
    if (color.a != 0 || color.r != 0 || color.g != 0 || color.b != 0) {
        out.kind = Value::Kind::Color;
        out.color = Color{color.r, color.g, color.b, color.a};
        return out;
    }
    out.kind = Value::Kind::Number;
    out.number = number;
    return out;
}



/// 该属性在控件上的现状是否已经等于算出来的结果
bool already_matches(alg_widget* widget, const std::string& name, const Computed& computed) {
    const bool want_any = computed.base != nullptr;
    const bool has_any = alg_widget_style_has(widget, name.c_str(), ALG_STYLE_ANY_STATE) != 0;
    if (computed.uniform()) {
        // 期望：只有"任意状态"一项，且值相同，且没有残留的状态项
        if (!has_any || !want_any) return false;
        if (!same_value(current_value(widget, name, ALG_STYLE_ANY_STATE), computed.base->value)) {
            return false;
        }
        for (int32_t state = 0; state < ALG_STATE_COUNT; ++state) {
            if (alg_widget_style_has(widget, name.c_str(), state) != 0) return false;
        }
        return true;
    }
    // 期望：逐状态写；基态项有则必须相同
    if (want_any != has_any) return false;
    if (want_any && !same_value(current_value(widget, name, ALG_STYLE_ANY_STATE), computed.base->value)) {
        return false;
    }
    for (int32_t state = 0; state < ALG_STATE_COUNT; ++state) {
        const Declaration* want = computed.effective(state);
        const bool has = alg_widget_style_has(widget, name.c_str(), state) != 0;
        if ((want != nullptr) != has) return false;
        if (want != nullptr && !same_value(current_value(widget, name, state), want->value)) {
            return false;
        }
    }
    return true;
}

} // namespace

bool is_known_property(std::string_view name) {
    return std::any_of(kKnownProperties.begin(), kKnownProperties.end(),
                       [name](const char* known) { return name == known; });
}

bool is_image_property(std::string_view name) {
    return name == ALG_STYLE_BACKGROUND_IMAGE;
}

namespace {

/// 从 `@gear` / `url(gear)` / `url("gear")` 里取出素材名字。取不到返回空串
std::string asset_name_of(std::string_view text) {
    std::string value(text);
    if (!value.empty() && value[0] == '@') return value.substr(1);
    if (value.rfind("url(", 0) == 0 && value.back() == ')') {
        std::string inner = value.substr(4, value.size() - 5);
        while (!inner.empty() && (inner.front() == ' ' || inner.front() == '"' || inner.front() == '\'')) {
            inner.erase(inner.begin());
        }
        while (!inner.empty() && (inner.back() == ' ' || inner.back() == '"' || inner.back() == '\'')) {
            inner.pop_back();
        }
        return inner;
    }
    return {};
}

/// 把一条声明写进控件；返回"值真的变了"。
/// 图像属性走专门的通道：值先解析成图像句柄 —— 解析不出来就**什么都不写**，
/// 让控件保留上一张图（悄悄变空白是最难查的那种"样式没生效"）。
bool write_value(alg_widget* widget, const std::string& name, int32_t state, const Value& value,
                 ImageResolver* images) {
    if (is_image_property(name)) {
        std::string asset = asset_name_of(value.text);
        if (asset.empty()) return false;                 // 不是 @名字/url() → 交给上层报"写法不对"
        if (images == nullptr || !images->resolve) return false;
        alg_image* image = images->resolve(asset);       // 失败时 resolver 已把原因写进 diagnostics
        if (image == nullptr) return false;
        const uint32_t before = alg_widget_style_revision(widget);
        alg_widget_set_style_image(widget, name.c_str(), image, state);
        return alg_widget_style_revision(widget) != before;
    }

    switch (value.kind) {
        case Value::Kind::Color:
            if (state == StyleSheet::kAnyStateSlot) {
                alg_widget_set_style_color_all(widget, name.c_str(), to_abi(value.color));
            } else {
                alg_widget_set_style_color(widget, name.c_str(), to_abi(value.color), state);
            }
            return true;
        case Value::Kind::Number:
            alg_widget_set_style_number(widget, name.c_str(), value.number, state);
            return true;
        case Value::Kind::String:
            alg_widget_set_style_string(widget, name.c_str(), value.text.c_str(), state);
            return true;
        default:
            return false;
    }
}

} // namespace

ApplyReport apply_declarations(alg_widget* widget, const std::vector<Declaration>& declarations,
                               int32_t state, ImageResolver* images) {
    ApplyReport report;
    if (widget == nullptr) return report;
    for (const Declaration& decl : declarations) {
        if (decl.value.kind == Value::Kind::None) continue;   // 值没解析成功：不写，也不冒充"已应用"
        ++report.written_properties;
        if (!is_known_property(decl.name) && decl.name.rfind("--", 0) != 0) {
            ++report.unknown_properties;
        }
        const uint32_t before = alg_widget_style_revision(widget);
        write_value(widget, decl.name, state, decl.value, images);
        if (alg_widget_style_revision(widget) != before) ++report.changed_properties;
    }
    return report;
}

ApplyReport apply_style(alg_widget* widget, const StyleSheet& sheet,
                        const StyleSheet::Match& element,
                        const std::vector<Declaration>* inline_overrides,
                        ImageResolver* images) {
    ApplyReport report;
    if (widget == nullptr) return report;

    // ---- 第一步：先**算完**，算出每个属性在"基态 + 6 个状态"下最终该是什么值 ----
    // 这是子 agent 报告里最值得照做的一条建议（ExDUIR/XCGUI 都是"边算边写"）：
    // 先把样式求值成一份完整结果，再一次性写下去，避免"中间态"。
    // 之前的写法是基态一遍、状态各一遍，于是"基态那遍清掉状态项"会造成
    // 反复套同一份样式也在不停改动 —— 而且换肤时会短暂丢掉 hover 值。
    std::map<std::string, Computed> computed;
    for (const Declaration* decl : sheet.resolve(element, StyleSheet::kAnyStateSlot)) {
        if (decl->value.kind == Value::Kind::None) continue;
        computed[decl->name].base = decl;
    }
    for (int32_t state = 0; state < ALG_STATE_COUNT; ++state) {
        for (const Declaration* decl : sheet.resolve(element, state)) {
            if (decl->value.kind == Value::Kind::None) continue;
            computed[decl->name].per_state[static_cast<size_t>(state)] = decl;
        }
    }

    // 内联声明**直接进计算结果**：按 CSS 语义它胜过任何选择器，而且对所有状态都胜过
    // 伪类规则。所以这里既覆盖基态、也清掉该属性的状态项。
    // 不能改成"样式表写一遍、内联再写一遍"——那样每次重套样式都会先写表值再写回内联值，
    // 白白产生一轮变化（自检抓到：期望 0 处变化，实得 4 处）。
    if (inline_overrides != nullptr) {
        for (const Declaration& decl : *inline_overrides) {
            if (decl.value.kind == Value::Kind::None) continue;
            Computed& slot = computed[decl.name];
            slot.base = &decl;
            slot.per_state = {};
        }
    }

    // ---- 第二步：与现状比差异，只写真的需要改的属性 ----
    // 好处：原样重套一遍 = 0 次写入（换肤时不会白重绘一大片）；
    // 新样式表里删掉的规则也必须让旧值消失，所以"要改"时先 reset 掉该属性的全部状态项。
    for (const auto& [name, values] : computed) {
        if (!is_known_property(name) && name.rfind("--", 0) != 0) ++report.unknown_properties;
        ++report.written_properties;
        if (already_matches(widget, name, values)) continue;

        alg_widget_reset_style(widget, name.c_str());
        if (values.uniform()) {
            write_value(widget, name, StyleSheet::kAnyStateSlot, values.base->value, images);
        } else {
            // 基态项照写（不写 ANY 清空语义：逐状态写更精确）
            if (values.base != nullptr) {
                write_value(widget, name, StyleSheet::kAnyStateSlot, values.base->value, images);
            }
            for (int32_t state = 0; state < ALG_STATE_COUNT; ++state) {
                const Declaration* decl = values.effective(state);
                if (decl != nullptr) write_value(widget, name, state, decl->value, images);
            }
        }
        ++report.changed_properties;
        report.changed_names.push_back(name);
    }
    return report;
}

} // namespace alg::decl

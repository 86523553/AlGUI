#pragma once

#include <algui/algui_extras.h>

#include <cstddef>
#include <cstring>
#include <string_view>

#include "utf8.h"   // copy_fit 用 clamp_caret（按字符簇截断）
#include "viewport.h"

namespace {

void* state_of(alg_widget widget, uint32_t magic) {
    void* data = alg_widget_user_data(widget);
    if (data == nullptr) return nullptr;                       // 内置控件没有私有数据
    if (*static_cast<uint32_t*>(data) != magic) return nullptr; // 不是这个类
    return data;
}

int32_t edit_slot(alg_widget widget) {
    const int32_t state = alg_widget_get_state(widget);
    return (state >= 0 && state < ALG_STATE_COUNT) ? state : ALG_STATE_NORMAL;
}

// 这一批共用的小工具

float style_num(alg_widget widget, const char* name, float fallback) {
    return alg_widget_style_number(widget, name, fallback, ALG_STYLE_ANY_STATE);
}

bool style_on(alg_widget widget, const char* name, bool fallback) {
    return alg_widget_style_number(widget, name, fallback ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE) != 0.0f;
}

/// 将样式中的滚动条宽度、间距和显示策略应用到视口。
/// 布局使用基准宽度 bar_w，悬停放大后的 thickness() 仅用于绘制。
/// 这样悬停时不会改变列宽和换行位置。
void vp_style(alg_widget widget, algui::extras::Viewport& vp) {
    vp.bar_w = style_num(widget, ALGUI_STYLE_SCROLLBAR_WIDTH, 4.0f);
    vp.pad = 3.0f;
    vp.bar_mode = static_cast<int32_t>(
        style_num(widget, ALGUI_STYLE_SCROLLBAR_MODE, ALGUI_SCROLLBAR_ALWAYS));
}

float clamp_float(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// 按 t 线性混合两个颜色。

// 分隔板手柄的默认颜色。
constexpr alg_color kSplitterHandle = {226, 230, 236, 255};
constexpr alg_color kSplitterHover = {206, 213, 224, 255};
constexpr alg_color kSplitterPressed = {150, 170, 210, 255};
constexpr alg_color kSplitterGrip = {150, 158, 172, 255};

/// 色板的两个缺省色：选中环用主色系，悬停描边用次级文字色（都可被样式属性覆盖）。
constexpr alg_color kPaletteRing = {64, 112, 200, 255};
constexpr alg_color kPaletteHover = {140, 148, 162, 255};

alg_color blend_color(alg_color a, alg_color b, float t) {
    const float k = clamp_float(t, 0.0f, 1.0f);
    auto mix = [k](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * k + 0.5f);
    };
    return alg_color{mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a)};
}

/// 圆角矩形"内缩"（滑块轨道 / 开关轨道的几何都靠它）
alg_rect shrink_rect(const alg_rect& r, float dx, float dy) {
    return alg_rect{r.x + dx, r.y + dy, r.w - dx * 2.0f, r.h - dy * 2.0f};
}

constexpr alg_color kCheckBgOn      = {46, 134, 96, 255};
constexpr alg_color kCheckBorderOff = {110, 116, 130, 255};
constexpr alg_color kCheckBorderOn  = {46, 134, 96, 255};
constexpr alg_color kCheckTick      = {255, 255, 255, 255};

// 选中状态决定指示器的底色，悬停和按下仅改变明暗，不提前切换选中值。
alg_color indicator_color(alg_widget self, const char* name, int32_t slot, bool checked,
                          alg_color off, alg_color on) {
    if (slot == ALG_STATE_HOVER || slot == ALG_STATE_PRESSED) {
        if (alg_widget_style_has(self, name, slot) || alg_widget_style_has(self, name, ALG_STYLE_ANY_STATE))
            return alg_widget_style_color(self, name, {}, slot);
        const alg_color base = alg_widget_style_color(
            self, name, checked ? on : off, checked ? ALG_STATE_CHECKED : ALG_STATE_NORMAL);
        if (!checked && !base.a) return {64, 112, 200, static_cast<uint8_t>(slot == ALG_STATE_PRESSED ? 54 : 24)};
        const alg_color tint = checked ? alg_color{0, 0, 0, base.a} : alg_color{64, 112, 200, base.a};
        return blend_color(base, tint, slot == ALG_STATE_PRESSED ? 0.25f : 0.12f);
    }
    if (checked && slot != ALG_STATE_DISABLED) slot = ALG_STATE_CHECKED;
    return alg_widget_style_color(self, name, checked ? on : off, slot);
}

/// 动画控件的默认颜色可由样式属性覆盖。
constexpr alg_color kAccent       {79, 70, 229, 255};
constexpr alg_color kMask         {15, 18, 25, 120};
constexpr alg_color kSegTrack     {238, 240, 244, 255};
constexpr alg_color kSegPill      {255, 255, 255, 255};
constexpr alg_color kSegText      {110, 118, 133, 255};
constexpr alg_color kSegTextActive{23, 26, 33, 255};

constexpr uint32_t kOverlayMagic = 0x4F564C59u;   // 'OVLY'

/// 把孩子摆到正中间（保持孩子自己声明的尺寸）—— 遮罩同时兼任"居中容器"
void overlay_center_children(alg_widget self) {
    const alg_rect body = alg_widget_get_bounds(self);
    const int32_t count = alg_widget_child_count(self);
    for (int32_t i = 0; i < count; ++i) {
        alg_widget child = alg_widget_child_at(self, i);
        if (child == 0) continue;
        alg_rect r = alg_widget_get_bounds(child);
        const alg_rect want{body.x + (body.w - r.w) * 0.5f, body.y + (body.h - r.h) * 0.5f, r.w, r.h};
        if (r.x == want.x && r.y == want.y) continue;
        alg_widget_set_bounds(child, &want);
    }
}

/// 选项卡的 magic：布局落定分发器（在 extras 主文件里）要按它路由。
constexpr uint32_t kTabMagic = 0x54414221u;   // 'TAB!'

/// 顶到最上层的那个祖先 = 窗口的根控件（弹层挂在它上面）
alg_widget top_ancestor(alg_widget w) {
    if (w == 0) return 0;
    while (alg_widget p = alg_widget_parent(w)) w = p;
    return w;
}

/// 弹层的两个默认色（可被 popup-bg / popup-border-color 样式属性覆盖）。
constexpr alg_color kPopupBg     {255, 255, 255, 255};
constexpr alg_color kPopupBorder {216, 222, 230, 255};

constexpr uint32_t kListMagic = 0x4C495354u;   // 'LIST'

/// 按字符簇边界截断后复制到定长缓冲区。
/// 名字里的 hyperlink 是历史：它其实是通用件（超链接各处、气泡提示都在用）。
void copy_fit(std::string_view src, char* dst, size_t cap) {
    const size_t room = cap > 1 ? cap - 1 : 0;
    size_t take = src.size() < room ? src.size() : room;
    take = clamp_caret(src, take);
    if (take > 0) std::memcpy(dst, src.data(), take);
    dst[take] = '\0';
}

} // namespace

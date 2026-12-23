#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"
#include "shared/utf8.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr alg_color kTabTrack      {238, 240, 245, 255};
constexpr alg_color kTabPill       {255, 255, 255, 255};
constexpr alg_color kTabHover      {228, 231, 238, 255};
constexpr alg_color kTabText       {110, 118, 133, 255};
constexpr alg_color kTabTextOn     {23, 26, 33, 255};
constexpr alg_color kTabPageBg     {255, 255, 255, 255};
constexpr alg_color kTabLine       {216, 222, 230, 255};
constexpr alg_color kTabAccent     {154, 114, 255, 255};  // 活动标签强调色
constexpr alg_color kTabUnfocused  {96, 102, 116, 255};
constexpr alg_color kTabDisabled   {154, 160, 172, 255};

struct TabState {
    uint32_t magic = 0;
    std::vector<std::string> titles;
    std::vector<alg_widget> pages;
    std::vector<alg_image>  icons;
    std::vector<uint32_t>    item_flags;
    std::vector<void*>       item_data;
    int32_t  selected = -1;
    int32_t  hover = -1;
    int32_t  hover_close = -1;
    int32_t  hover_arrow = -1;     ///< 0 = prev 箭头，1 = next 箭头，-1 = 无
    int32_t  changes = 0;
    algui_tab_change_fn   on_change = nullptr;
    void*                 change_user = nullptr;
    algui_tab_changing_fn on_changing = nullptr;
    void*                 changing_user = nullptr;
    algui_tab_closing_fn  on_closing = nullptr;
    void*                 closing_user = nullptr;
    algui_tab_context_fn  on_context = nullptr;
    void*                 context_user = nullptr;
    algui_tab_reorder_fn  on_reorder = nullptr;
    void*                 reorder_user = nullptr;
    int32_t  drag_index = -1;         ///< 拖拽重排按下时的源索引（-1 = 未拖）
    bool     dragging = false;        ///< 超过 6px 阈值后进入真拖拽态
    float    drag_start_x = 0.0f;
    float    drag_start_y = 0.0f;
    // 布局结算的产物（tab_layout 写；绘制/命中/查询读）
    std::vector<alg_rect> rects;      ///< 每个标签的矩形（窗口坐标；隐藏或滚出视野为 0）
    std::vector<int32_t>  item_rows;  ///< 标签所在行号，从 0 开始
    alg_rect strip{};                 ///< 标签条矩形（窗口坐标）
    alg_rect content{};               ///< 页区矩形（窗口坐标；所有页共用这一块）
    alg_rect tab_clip_rect{};         ///< 标签可见裁剪区（窗口坐标；单行滚动时扣掉箭头宽度）
    alg_rect scroll_prev_rect{};      ///< 上一项滚动箭头矩形（窗口坐标）
    alg_rect scroll_next_rect{};      ///< 下一项滚动箭头矩形（窗口坐标）
    bool     has_scroll_arrows = false;
    int32_t  first_visible = 0;
    int32_t  max_first_visible = 0;
    int32_t  rows = 0;                ///< 换行后排了几行
    int32_t  last_placement = ALGUI_TAB_TOP;
    int32_t  last_overflow = ALGUI_TAB_OVERFLOW_COMPRESS_WRAP;
    // 平板滑动（像素插值 + 缓动）
    float    pill_x = 0.0f, pill_y = 0.0f, pill_w = 0.0f, pill_h = 0.0f;
    float    from_x = 0.0f, from_y = 0.0f, from_w = 0.0f, from_h = 0.0f;
    float    to_x = 0.0f, to_y = 0.0f, to_w = 0.0f, to_h = 0.0f;
    float    anim = 1.0f;
    int32_t  animating = 0;
    float    anim_ms = 180.0f;
};

int32_t tab_placement_of(alg_widget self) {
    const int32_t v = static_cast<int32_t>(std::lround(style_num(self, ALGUI_STYLE_TAB_PLACEMENT, 0.0f)));
    if (v < ALGUI_TAB_TOP || v > ALGUI_TAB_RIGHT) return ALGUI_TAB_TOP;
    return v;
}

int32_t tab_overflow_of(alg_widget self) {
    const int32_t v = static_cast<int32_t>(std::lround(style_num(self, ALGUI_STYLE_TAB_OVERFLOW, 0.0f)));
    if (v < ALGUI_TAB_OVERFLOW_COMPRESS_WRAP || v > ALGUI_TAB_OVERFLOW_MULTILINE_JUSTIFY) {
        return ALGUI_TAB_OVERFLOW_COMPRESS_WRAP;
    }
    return v;
}

int32_t tab_variant_of(alg_widget self) {
    const int32_t v = static_cast<int32_t>(std::lround(style_num(self, ALGUI_STYLE_TAB_VARIANT, 0.0f)));
    if (v < ALGUI_TAB_VARIANT_PILL || v > ALGUI_TAB_VARIANT_FLAT_BUTTONS) {
        return ALGUI_TAB_VARIANT_PILL;
    }
    return v;
}

int32_t tab_close_mode_of(alg_widget self) {
    const int32_t v = static_cast<int32_t>(std::lround(style_num(self, ALGUI_STYLE_TAB_CLOSE_MODE, 0.0f)));
    if (v < 0) return 0;
    if (v > 2) return 2;
    return v;
}

float tab_frame_border_of(alg_widget self, int32_t variant) {
    const float raw = style_num(self, ALGUI_STYLE_TAB_FRAME_BORDER, -1.0f);
    if (raw >= 0.0f) return raw;
    return variant == ALGUI_TAB_VARIANT_CARD ? 1.0f : 0.0f;
}

bool tab_is_vertical_placement(int32_t placement) {
    return placement == ALGUI_TAB_LEFT || placement == ALGUI_TAB_RIGHT;
}

bool tab_item_hidden(const TabState& s, int32_t i) {
    if (i < 0 || i >= static_cast<int32_t>(s.item_flags.size())) return true;
    return (s.item_flags[static_cast<size_t>(i)] & ALGUI_TAB_ITEM_HIDDEN) != 0u;
}

bool tab_item_disabled(const TabState& s, int32_t i) {
    if (i < 0 || i >= static_cast<int32_t>(s.item_flags.size())) return true;
    return (s.item_flags[static_cast<size_t>(i)] & ALGUI_TAB_ITEM_DISABLED) != 0u;
}

bool tab_item_modified(const TabState& s, int32_t i) {
    if (i < 0 || i >= static_cast<int32_t>(s.item_flags.size())) return false;
    return (s.item_flags[static_cast<size_t>(i)] & ALGUI_TAB_ITEM_MODIFIED) != 0u;
}

bool tab_is_selectable(const TabState& s, int32_t i) {
    const int32_t n = static_cast<int32_t>(s.titles.size());
    if (i < 0 || i >= n) return false;
    return !tab_item_hidden(s, i) && !tab_item_disabled(s, i);
}

int32_t tab_first_selectable(const TabState& s) {
    const int32_t n = static_cast<int32_t>(s.titles.size());
    for (int32_t i = 0; i < n; ++i) {
        if (tab_is_selectable(s, i)) return i;
    }
    return -1;
}

int32_t tab_last_selectable(const TabState& s) {
    const int32_t n = static_cast<int32_t>(s.titles.size());
    for (int32_t i = n - 1; i >= 0; --i) {
        if (tab_is_selectable(s, i)) return i;
    }
    return -1;
}

int32_t tab_step_selectable(const TabState& s, int32_t start, int32_t delta) {
    const int32_t n = static_cast<int32_t>(s.titles.size());
    if (n <= 0) return -1;
    int32_t cur = (start >= 0 && start < n) ? start : 0;
    for (int32_t step = 0; step < n; ++step) {
        cur = (cur + delta + n) % n;
        if (tab_is_selectable(s, cur)) return cur;
    }
    return -1;
}

/// 焦点是否落在本选择夹或其任意子控件（如当前页里的代码编辑框）上。
/// 焦点位于页内编辑器时，外层标签保留焦点边框。
bool tab_subtree_focused(alg_widget self) {
    alg_window win = alg_widget_window(self);
    if (win == 0 || !alg_window_is_active(win)) return false;
    if (alg_widget_get_state(self) == ALG_STATE_FOCUSED) return true;
    alg_widget cur = alg_window_focused_widget(win);
    while (cur != 0) {
        if (cur == self) return true;
        cur = alg_widget_parent(cur);
    }
    return false;
}

void tab_vflip_rect(const alg_rect& body, alg_rect& r) {
    if (r.w <= 0.0f && r.h <= 0.0f) return;
    r.y = body.y + body.h - ((r.y - body.y) + r.h);
}

/// 绘制关闭按钮的细叉。
void tab_draw_close_x(alg_canvas* canvas, float wx, float wy, float size, alg_color color) {
    if (canvas == nullptr || color.a == 0 || size < 6.0f) return;
    const float half_arm = std::clamp(size * 0.24f, 3.0f, 4.5f);
    draw_fluent_cross(canvas, wx + size * 0.5f, wy + size * 0.5f, half_arm, 1.15f, color);
}

/// 画滚动箭头 Fluent 细折线（dir: 0 左 ‹, 1 右 ›, 2 上 ∧, 3 下 ∨）。
void tab_draw_arrow_tri(alg_canvas* canvas, const alg_rect& r, int32_t dir, alg_color color) {
    if (canvas == nullptr || color.a == 0 || r.w <= 0.0f || r.h <= 0.0f) return;
    const float cx = r.x + r.w * 0.5f;
    const float cy = r.y + r.h * 0.5f;
    const float arm = std::clamp(std::min(r.w, r.h) * 0.20f, 3.2f, 4.5f);
    draw_fluent_chevron(canvas, cx, cy, dir, arm, 1.3f, color);
}

/// 矩形包含判定（两边都含）。
bool tab_hit(float x, float y, const alg_rect& r) {
    return r.w > 0.0f && r.h > 0.0f && x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

/// 计算单标签的自然宽（不含隐藏项）。
float tab_natural_width(alg_widget self, const TabState& s, int32_t i, alg_window win,
                        float pad_x, float min_w, float fixed_w, float icon_sz,
                        bool reserve_close, float close_sz) {
    if (tab_item_hidden(s, i)) return 0.0f;
    if (fixed_w > 0.0f) return fixed_w;
    float text_w = 0.0f;
    if (win != 0 && !s.titles[static_cast<size_t>(i)].empty()) {
        text_w = alg_window_measure_text(win, self,
                                         s.titles[static_cast<size_t>(i)].c_str(), 0.0f).w;
    }
    float extra = 0.0f;
    if (i < static_cast<int32_t>(s.icons.size()) && s.icons[static_cast<size_t>(i)] != 0) {
        extra += icon_sz + 6.0f;
    }
    if (reserve_close || tab_item_modified(s, i)) {
        extra += close_sz + 4.0f;
    }
    float wi = text_w + pad_x * 2.0f + extra;
    if (wi < min_w) wi = min_w;
    return std::ceil(wi);
}

/// 判断某标签是否应当给出关闭叉命中区（由 tab-closeable + tab-close-mode 共同决定）。
bool tab_should_show_close(alg_widget self, const TabState& s, int32_t index) {
    if (style_num(self, ALGUI_STYLE_TAB_CLOSEABLE, 0.0f) == 0.0f) return false;
    if (tab_item_hidden(s, index)) return false;
    const int32_t mode = tab_close_mode_of(self);
    if (mode == 2) return true;
    if (mode == 1) return index == s.selected || index == s.hover;
    return index == s.selected;
}

/// 返回标签图标的窗口矩形。没有图标时返回 0。
bool tab_icon_rect_win(alg_widget self, const TabState& s, int32_t index, alg_rect* out) {
    if (out == nullptr || index < 0 || index >= static_cast<int32_t>(s.rects.size())) return false;
    if (index >= static_cast<int32_t>(s.icons.size()) || s.icons[static_cast<size_t>(index)] == 0) {
        return false;
    }
    const alg_rect& r = s.rects[static_cast<size_t>(index)];
    if (r.w <= 0.0f || r.h <= 0.0f) return false;
    const float icon_sz = std::max(8.0f, style_num(self, ALGUI_STYLE_TAB_ICON_SIZE, 14.0f));
    const float pad_x = std::min(style_num(self, ALGUI_STYLE_TAB_PAD_X, 14.0f), r.w * 0.25f);
    if (r.w < icon_sz + pad_x + 4.0f) return false;
    out->x = r.x + std::max(6.0f, pad_x * 0.7f);
    out->y = r.y + (r.h - icon_sz) * 0.5f;
    out->w = icon_sz;
    out->h = icon_sz;
    return true;
}

/// 关闭叉的命中区（控件局部；绘制时再加 body 原点）。index 越界 ⇒ 返回 0。
static int32_t tab_close_rect_local(alg_widget self, const TabState& s, int32_t index,
                                    alg_rect* out) {
    if (out == nullptr || index < 0 || index >= static_cast<int32_t>(s.titles.size())) return 0;
    if (!tab_should_show_close(self, s, index)) return 0;
    if (index >= static_cast<int32_t>(s.rects.size())) return 0;
    const alg_rect& r = s.rects[static_cast<size_t>(index)];
    float size = style_num(self, ALGUI_STYLE_TAB_CLOSE_SIZE, 16.0f);
    if (size < 8.0f) size = 8.0f;
    const alg_rect body = alg_widget_get_bounds(self);
    const float wl = r.x - body.x;
    const float wt = r.y - body.y;
    if (r.w < size + 12.0f || r.h <= 0.0f) return 0;
    out->x = wl + r.w - size - 4.0f;
    // 关闭按钮右侧内缩 2px。
    if (tab_close_mode_of(self) == 0 && tab_variant_of(self) == ALGUI_TAB_VARIANT_PILL) {
        out->x = wl + r.w - size - 2.0f;
    }
    out->y = wt + (r.h - size) * 0.5f;
    out->w = size;
    out->h = size;
    // 单行滚动时若关闭叉滚出了裁剪边界，则不可命中
    if (s.has_scroll_arrows) {
        const float wx = body.x + out->x;
        const float wy = body.y + out->y;
        if (wx < s.tab_clip_rect.x - 0.5f ||
            wx + out->w > s.tab_clip_rect.x + s.tab_clip_rect.w + 0.5f ||
            wy < s.tab_clip_rect.y - 0.5f ||
            wy + out->h > s.tab_clip_rect.y + s.tab_clip_rect.h + 0.5f) {
            return 0;
        }
    }
    return 1;
}

/// 关闭槽矩形（即使未开 closeable，有 ALGUI_TAB_ITEM_MODIFIED 时也用同一槽位画圆点）。
bool tab_close_slot_win(alg_widget self, const TabState& s, int32_t index, alg_rect* out) {
    if (out == nullptr || index < 0 || index >= static_cast<int32_t>(s.rects.size())) return false;
    const alg_rect& r = s.rects[static_cast<size_t>(index)];
    float size = style_num(self, ALGUI_STYLE_TAB_CLOSE_SIZE, 16.0f);
    if (size < 8.0f) size = 8.0f;
    if (r.w < size + 12.0f || r.h <= 0.0f) return false;
    const float margin = (tab_close_mode_of(self) == 0 && tab_variant_of(self) == ALGUI_TAB_VARIANT_PILL)
                             ? 2.0f : 4.0f;
    out->x = r.x + r.w - size - margin;
    out->y = r.y + (r.h - size) * 0.5f;
    out->w = size;
    out->h = size;
    return true;
}

/// 结算标签条 / 页区 / 每个标签的矩形。几何只有这一处（绘制、命中、对外查询共用）。
void tab_layout(alg_widget self, TabState& s) {
    const alg_rect body = alg_widget_get_bounds(self);
    const int32_t n = static_cast<int32_t>(s.titles.size());
    const int32_t placement = tab_placement_of(self);
    const int32_t overflow = tab_overflow_of(self);
    if (placement != s.last_placement || overflow != s.last_overflow) {
        s.last_placement = placement;
        s.last_overflow = overflow;
        s.pill_w = 0.0f;
        s.animating = 0;
        s.anim = 1.0f;
    }
    s.rects.assign(n > 0 ? static_cast<size_t>(n) : 0u, alg_rect{});
    s.item_rows.assign(n > 0 ? static_cast<size_t>(n) : 0u, -1);
    s.strip = alg_rect{body.x, body.y, body.w, 0.0f};
    s.content = alg_rect{body.x, body.y, body.w, body.h};
    s.tab_clip_rect = alg_rect{};
    s.scroll_prev_rect = alg_rect{};
    s.scroll_next_rect = alg_rect{};
    s.has_scroll_arrows = false;
    s.max_first_visible = 0;
    s.rows = 0;
    if (n <= 0) {
        s.first_visible = 0;
        return;
    }

    const float tab_h = style_num(self, ALGUI_STYLE_TAB_HEIGHT, 30.0f);
    const float pad_x = style_num(self, ALGUI_STYLE_TAB_PAD_X, 14.0f);
    const float gap = style_num(self, ALGUI_STYLE_TAB_GAP, 2.0f);
    const float min_w = style_num(self, ALGUI_STYLE_TAB_MIN_WIDTH, 56.0f);
    const float fixed_w = style_num(self, ALGUI_STYLE_TAB_FIXED_WIDTH, 0.0f);
    const float icon_sz = std::max(8.0f, style_num(self, ALGUI_STYLE_TAB_ICON_SIZE, 14.0f));
    const bool closeable = style_num(self, ALGUI_STYLE_TAB_CLOSEABLE, 0.0f) != 0.0f;
    const float close_sz = std::max(8.0f, style_num(self, ALGUI_STYLE_TAB_CLOSE_SIZE, 16.0f));
    const bool reserve_close = closeable && (tab_close_mode_of(self) > 0 || tab_variant_of(self) == ALGUI_TAB_VARIANT_CARD);
    alg_window win = alg_widget_window(self);

    // 分支 A：LEFT / RIGHT 竖排侧栏（文字水平可读，溢出时底部提供 ▲/▼ 滚动箭头）
    if (tab_is_vertical_placement(placement)) {
        float side_w = style_num(self, ALGUI_STYLE_TAB_SIDE_WIDTH, 148.0f);
        if (side_w < 40.0f) side_w = 40.0f;
        if (body.w > 0.0f && side_w > body.w) side_w = body.w;
        const float strip_x = (placement == ALGUI_TAB_LEFT) ? body.x : (body.x + body.w - side_w);
        const float content_x = (placement == ALGUI_TAB_LEFT) ? (body.x + side_w) : body.x;
        const float content_w = body.w - side_w;

        std::vector<int32_t> visible_items;
        visible_items.reserve(static_cast<size_t>(n));
        for (int32_t i = 0; i < n; ++i) {
            if (!tab_item_hidden(s, i)) visible_items.push_back(i);
        }
        const int32_t vn = static_cast<int32_t>(visible_items.size());
        const float total_h = vn > 0 ? static_cast<float>(vn) * tab_h + static_cast<float>(vn - 1) * gap : 0.0f;
        float avail_h = body.h;
        if (body.h > 0.0f && total_h > body.h && vn > 1) {
            const float arrow_h = 24.0f;
            const float arrow_area = arrow_h + 4.0f;
            avail_h = std::max(tab_h, body.h - arrow_area);
            s.has_scroll_arrows = true;
            // 确定使最后一个标签完全可见所需的最小滚动量。
            int32_t max_pos = 0;
            float removed_h = 0.0f;
            for (int32_t k = 0; k < vn - 1 && (total_h - removed_h) > avail_h; ++k) {
                removed_h += tab_h + gap;
                max_pos = k + 1;
            }
            s.max_first_visible = visible_items[static_cast<size_t>(max_pos)];
            if (s.first_visible < visible_items.front()) s.first_visible = visible_items.front();
            if (s.first_visible > s.max_first_visible) s.first_visible = s.max_first_visible;
            const float bw = (side_w - 6.0f) * 0.5f;
            const float by = body.y + body.h - arrow_h - 2.0f;
            s.scroll_prev_rect = alg_rect{strip_x + 2.0f, by, bw, arrow_h};
            s.scroll_next_rect = alg_rect{strip_x + 4.0f + bw, by, bw, arrow_h};
        } else {
            s.first_visible = 0;
            s.max_first_visible = 0;
        }
        s.tab_clip_rect = alg_rect{strip_x, body.y, side_w, avail_h};

        float y = body.y;
        int32_t row_idx = 0;
        for (int32_t i : visible_items) {
            if (s.has_scroll_arrows && i < s.first_visible) continue;
            if (s.has_scroll_arrows && y >= body.y + avail_h) break;
            s.rects[static_cast<size_t>(i)] = alg_rect{strip_x, y, side_w, tab_h};
            s.item_rows[static_cast<size_t>(i)] = row_idx++;
            y += tab_h + gap;
        }
        s.rows = vn;
        s.strip = alg_rect{strip_x, body.y, side_w, body.h};
        s.content = alg_rect{content_x, body.y, content_w > 0.0f ? content_w : 0.0f, body.h};
        return;
    }

    std::vector<float> w(static_cast<size_t>(n), 0.0f);
    std::vector<int32_t> vis;
    vis.reserve(static_cast<size_t>(n));
    float natural = 0.0f;
    for (int32_t i = 0; i < n; ++i) {
        if (tab_item_hidden(s, i)) continue;
        const float wi = tab_natural_width(self, s, i, win, pad_x, min_w, fixed_w, icon_sz,
                                           reserve_close, close_sz);
        w[static_cast<size_t>(i)] = wi;
        natural += wi;
        vis.push_back(i);
    }
    const int32_t vn = static_cast<int32_t>(vis.size());
    if (vn <= 0) {
        s.first_visible = 0;
        return;
    }
    const float gaps = gap * static_cast<float>(vn - 1);

    if (overflow == ALGUI_TAB_OVERFLOW_SCROLL) {
        const float total_w = natural + gaps;
        float cx_tabs = body.w > 0.0f ? body.w : total_w;
        if (body.w > 0.0f && total_w > body.w && vn > 1) {
            const float arrow_w = std::max(22.0f, tab_h * 0.78f);
            const float arrows_total = arrow_w * 2.0f + 5.0f;
            if (body.w > arrows_total + 16.0f) {
                cx_tabs = body.w - arrows_total;
                int32_t max_pos = 0;
                float removed = 0.0f;
                for (int32_t k = 0; k < vn - 1 && (total_w - removed) > cx_tabs; ++k) {
                    removed += w[static_cast<size_t>(vis[static_cast<size_t>(k)])] + gap;
                    max_pos = k + 1;
                }
                s.has_scroll_arrows = true;
                s.max_first_visible = vis[static_cast<size_t>(max_pos)];
                if (s.first_visible < vis.front()) s.first_visible = vis.front();
                if (s.first_visible > s.max_first_visible) s.first_visible = s.max_first_visible;
                s.scroll_prev_rect = alg_rect{body.x + cx_tabs + 2.0f, body.y + 2.0f,
                                              arrow_w, std::max(10.0f, tab_h - 4.0f)};
                s.scroll_next_rect = alg_rect{body.x + cx_tabs + 3.0f + arrow_w, body.y + 2.0f,
                                              arrow_w, std::max(10.0f, tab_h - 4.0f)};
            }
        }
        if (!s.has_scroll_arrows) {
            s.first_visible = 0;
            s.max_first_visible = 0;
        }
        s.tab_clip_rect = alg_rect{body.x, body.y, cx_tabs, tab_h};

        float x = body.x;
        for (int32_t i : vis) {
            if (s.has_scroll_arrows && i < s.first_visible) continue;
            if (s.has_scroll_arrows && x >= body.x + cx_tabs) break;
            const float wi = w[static_cast<size_t>(i)];
            s.rects[static_cast<size_t>(i)] = alg_rect{x, body.y, wi, tab_h};
            s.item_rows[static_cast<size_t>(i)] = 0;
            x += wi + gap;
        }
        s.rows = 1;
    } else if (overflow == ALGUI_TAB_OVERFLOW_MULTILINE_JUSTIFY) {
        // 多行模式按自然宽度换行，将活动行移到内容区一侧。
        const float limit = body.w > 0.0f ? body.w : 0.0f;
        float x = body.x;
        float y = body.y;
        int32_t rows = 1;
        for (int32_t i : vis) {
            float wi = w[static_cast<size_t>(i)];
            if (limit > 0.0f && wi > limit) wi = limit;
            if (x > body.x && limit > 0.0f && x + wi > body.x + limit) {
                x = body.x;
                y += tab_h;
                ++rows;
            }
            s.rects[static_cast<size_t>(i)] = alg_rect{x, y, wi, tab_h};
            s.item_rows[static_cast<size_t>(i)] = rows - 1;
            x += wi + gap;
        }
        s.rows = rows;
        s.first_visible = 0;

        // 多行时将每行标签拉伸至可用宽度。
        if (rows > 1 && limit > 0.0f) {
            for (int32_t r = 0; r < rows; ++r) {
                std::vector<int32_t> row_items;
                for (int32_t i : vis) {
                    if (s.item_rows[static_cast<size_t>(i)] == r) row_items.push_back(i);
                }
                if (row_items.empty()) continue;
                const int32_t last_idx = row_items.back();
                const float used_right = s.rects[static_cast<size_t>(last_idx)].x +
                                         s.rects[static_cast<size_t>(last_idx)].w;
                const float hspace = (body.x + limit) - used_right;
                if (hspace > 0.5f) {
                    const float add = hspace / static_cast<float>(row_items.size());
                    float moved = 0.0f;
                    for (int32_t idx : row_items) {
                        s.rects[static_cast<size_t>(idx)].x += moved;
                        s.rects[static_cast<size_t>(idx)].w += add;
                        moved += add;
                    }
                }
            }
            // 将选中标签所在行移到紧邻页面的位置。
            if (s.selected >= 0 && s.selected < n && !tab_item_hidden(s, s.selected)) {
                const int32_t sel_row = s.item_rows[static_cast<size_t>(s.selected)];
                const int32_t last_row = rows - 1;
                if (sel_row >= 0 && sel_row != last_row) {
                    for (int32_t i : vis) {
                        int32_t& ri = s.item_rows[static_cast<size_t>(i)];
                        if (ri > sel_row) {
                            ri -= 1;
                            s.rects[static_cast<size_t>(i)].y -= tab_h;
                        } else if (ri == sel_row) {
                            s.rects[static_cast<size_t>(i)].y += tab_h * static_cast<float>(last_row - sel_row);
                            ri = last_row;
                        }
                    }
                }
            }
        }
    } else {
        // 默认先按比例压缩，再在达到最小宽度后换行。
        if (fixed_w <= 0.0f && body.w > 0.0f && natural + gaps > body.w) {
            const float overflow_px = natural + gaps - body.w;
            float total_excess = 0.0f;
            for (int32_t i : vis) {
                const float ex = w[static_cast<size_t>(i)] - min_w;
                if (ex > 0.0f) total_excess += ex;
            }
            if (total_excess > 0.0f) {
                const float keep = total_excess > overflow_px
                                       ? (total_excess - overflow_px) / total_excess
                                       : 0.0f;
                for (int32_t i : vis) {
                    const float ex = w[static_cast<size_t>(i)] - min_w;
                    w[static_cast<size_t>(i)] = min_w + (ex > 0.0f ? ex * keep : 0.0f);
                }
            }
        }
        const float limit = body.w > 0.0f ? body.w : 0.0f;
        float x = body.x;
        float y = body.y;
        int32_t rows = 1;
        for (int32_t i : vis) {
            float wi = w[static_cast<size_t>(i)];
            if (limit > 0.0f && wi > limit) wi = limit;
            if (x > body.x && limit > 0.0f && x + wi > body.x + limit) {
                x = body.x;
                y += tab_h;
                ++rows;
            }
            s.rects[static_cast<size_t>(i)] = alg_rect{x, y, wi, tab_h};
            s.item_rows[static_cast<size_t>(i)] = rows - 1;
            x += wi + gap;
        }
        s.rows = rows;
        s.first_visible = 0;
    }

    const float strip_h = static_cast<float>(s.rows) * tab_h;
    const float content_h = body.h - strip_h;
    if (placement == ALGUI_TAB_BOTTOM) {
        for (int32_t i = 0; i < n; ++i) {
            tab_vflip_rect(body, s.rects[static_cast<size_t>(i)]);
        }
        if (s.has_scroll_arrows) {
            tab_vflip_rect(body, s.scroll_prev_rect);
            tab_vflip_rect(body, s.scroll_next_rect);
            tab_vflip_rect(body, s.tab_clip_rect);
        }
        s.strip = alg_rect{body.x, body.y + body.h - strip_h, body.w, strip_h};
        s.content = alg_rect{body.x, body.y, body.w, content_h > 0.0f ? content_h : 0.0f};
    } else {
        s.strip = alg_rect{body.x, body.y, body.w, strip_h};
        s.content = alg_rect{body.x, body.y + strip_h, body.w, content_h > 0.0f ? content_h : 0.0f};
    }
    if (!s.has_scroll_arrows) {
        s.tab_clip_rect = s.strip;
    }
}

// 单行或垂直排列时将目标标签滚动到可见区域。
void tab_ensure_visible(alg_widget self, TabState& s, int32_t index) {
    const int32_t n = static_cast<int32_t>(s.titles.size());
    if (index < 0 || index >= n || tab_item_hidden(s, index)) return;
    tab_layout(self, s);
    if (!s.has_scroll_arrows) return;

    const int32_t placement = tab_placement_of(self);
    if (index < s.first_visible) {
        s.first_visible = index;
        tab_layout(self, s);
        return;
    }
    // 若当前在右侧/下侧被裁掉，就逐项右推 first_visible 直到 index 完整落入 tab_clip_rect
    for (int32_t guard = 0; guard < n; ++guard) {
        const alg_rect& r = s.rects[static_cast<size_t>(index)];
        const bool visible = tab_is_vertical_placement(placement)
                                 ? (r.h > 0.0f && r.y >= s.tab_clip_rect.y - 0.5f &&
                                    r.y + r.h <= s.tab_clip_rect.y + s.tab_clip_rect.h + 0.5f)
                                 : (r.w > 0.0f && r.x >= s.tab_clip_rect.x - 0.5f &&
                                    r.x + r.w <= s.tab_clip_rect.x + s.tab_clip_rect.w + 0.5f);
        if (visible || s.first_visible >= index) break;
        int32_t next_fv = s.first_visible + 1;
        while (next_fv < n && tab_item_hidden(s, next_fv)) ++next_fv;
        if (next_fv > index) next_fv = index;
        if (next_fv == s.first_visible) break;
        s.first_visible = next_fv;
        tab_layout(self, s);
    }
}

/// 滚动箭头翻一格（delta: -1 往前, +1 往后）。
void tab_step_scroll(alg_widget self, TabState& s, int32_t delta) {
    tab_layout(self, s);
    if (!s.has_scroll_arrows) return;
    const int32_t n = static_cast<int32_t>(s.titles.size());
    int32_t target = s.first_visible + delta;
    while (target >= 0 && target < n && tab_item_hidden(s, target)) target += delta;
    if (target < 0) target = 0;
    if (target > s.max_first_visible) target = s.max_first_visible;
    if (target != s.first_visible) {
        s.first_visible = target;
        s.pill_w = 0.0f;
        s.animating = 0;
        s.anim = 1.0f;
        tab_layout(self, s);
        alg_widget_invalidate(self);
    }
}

int32_t tab_find_adjacent_row(const TabState& s, int32_t cur, int32_t dir) {
    const int32_t n = static_cast<int32_t>(s.rects.size());
    if (cur < 0 || cur >= n) return cur;
    const alg_rect& cr = s.rects[static_cast<size_t>(cur)];
    const float cur_y = cr.y;
    const float cur_cx = cr.x + cr.w * 0.5f;

    bool found_row = false;
    float best_row_y = 0.0f;
    for (int32_t i = 0; i < n; ++i) {
        if (!tab_is_selectable(s, i)) continue;
        const alg_rect& r = s.rects[static_cast<size_t>(i)];
        if (r.w <= 0.0f || r.h <= 0.0f) continue;
        if (dir < 0 && r.y < cur_y - 0.5f) {
            if (!found_row || r.y > best_row_y) {
                found_row = true;
                best_row_y = r.y;
            }
        } else if (dir > 0 && r.y > cur_y + 0.5f) {
            if (!found_row || r.y < best_row_y) {
                found_row = true;
                best_row_y = r.y;
            }
        }
    }
    if (!found_row) return cur;

    int32_t best = cur;
    float best_dist = 1e30f;
    for (int32_t i = 0; i < n; ++i) {
        if (!tab_is_selectable(s, i)) continue;
        const alg_rect& r = s.rects[static_cast<size_t>(i)];
        if (r.w <= 0.0f || r.h <= 0.0f) continue;
        if (std::fabs(r.y - best_row_y) > 0.5f) continue;
        if (cur_cx >= r.x && cur_cx <= r.x + r.w) return i;
        const float dist = std::fabs((r.x + r.w * 0.5f) - cur_cx);
        if (dist < best_dist) {
            best_dist = dist;
            best = i;
        }
    }
    return best;
}

/// 平板在第 index 个标签上的目标几何（窗口坐标）。
void tab_pill_goal(TabState& s, int32_t index, float& x, float& y, float& w, float& h) {
    if (index < 0 || index >= static_cast<int32_t>(s.rects.size())) {
        x = y = w = h = 0.0f;
        return;
    }
    const alg_rect& r = s.rects[static_cast<size_t>(index)];
    x = r.x;
    y = r.y;
    w = r.w;
    h = r.h;
}

/// 把当前页摆进页区、其余页隐藏。当启用文档边框（如 CARD 风格紫色边框）时，
/// 子页容器内缩 ceil(frame_w)，防止不透明子控件（如代码编辑框）把父边框盖住。
void tab_apply_pages(alg_widget self, TabState& s) {
    const int32_t variant = tab_variant_of(self);
    const float frame_w = tab_frame_border_of(self, variant);
    const float inset = frame_w > 0.0f ? std::ceil(frame_w) : 0.0f;
    alg_rect inner = s.content;
    if (inset > 0.0f && inner.w > inset * 2.0f && inner.h > inset * 2.0f) {
        inner.x += inset;
        inner.y += inset;
        inner.w -= inset * 2.0f;
        inner.h -= inset * 2.0f;
    }
    for (size_t i = 0; i < s.pages.size(); ++i) {
        alg_widget page = s.pages[i];
        if (page == 0) continue;
        const bool on = (static_cast<int32_t>(i) == s.selected);
        const bool was_on = alg_widget_is_visible(page) != 0;
        if (on) {
            const alg_rect now = alg_widget_get_bounds(page);
            const bool moved = (now.x != inner.x || now.y != inner.y ||
                                now.w != inner.w || now.h != inner.h);
            if (moved) alg_widget_set_bounds(page, &inner);
            alg_widget_set_visible(page, 1);
            if (moved || !was_on) {
                algui_layout_apply(page);
                if (alg_window win = alg_widget_window(self)) {
                    alg_window_sync_native_hosts(win);
                }
            }
        } else {
            alg_widget_set_visible(page, 0);
        }
    }
}

void tab_settle(alg_widget self, TabState& s) {
    tab_layout(self, s);
    tab_apply_pages(self, s);
}

/// 切换当前页。fire_callback = 用户点的（先过 on_changing，再发 on_change）；程序化传 false。
void tab_select(alg_widget self, TabState& s, int32_t index, bool fire_callback = true) {
    if (!tab_is_selectable(s, index)) return;
    if (index == s.selected) return;
    if (fire_callback && s.on_changing != nullptr) {
        if (s.on_changing(self, s.selected, index, s.changing_user) != 0) {
            return;   // 取消切换
        }
    }
    tab_layout(self, s);
    if (s.pill_w <= 0.0f) {
        tab_pill_goal(s, s.selected, s.pill_x, s.pill_y, s.pill_w, s.pill_h);
    }
    s.from_x = s.pill_x;
    s.from_y = s.pill_y;
    s.from_w = s.pill_w;
    s.from_h = s.pill_h;

    s.selected = index;
    ++s.changes;
    // 单行滚动自动滚入可视区；多行落底模式选中后需立刻重算行顺序
    tab_ensure_visible(self, s, index);
    tab_layout(self, s);
    tab_pill_goal(s, index, s.to_x, s.to_y, s.to_w, s.to_h);

    if (s.anim_ms > 0.0f && s.pill_w > 0.0f && s.to_w > 0.0f) {
        s.anim = 0.0f;
        s.animating = 1;
        alg_widget_request_frame(self, 8.0f);
    } else {
        s.anim = 1.0f;
        s.animating = 0;
        s.pill_x = s.to_x;
        s.pill_y = s.to_y;
        s.pill_w = s.to_w;
        s.pill_h = s.to_h;
    }
    tab_apply_pages(self, s);
    alg_widget_invalidate(self);
    if (fire_callback && s.on_change != nullptr) s.on_change(self, index, s.change_user);
}

/// 移动第 from_index 项到 to_index（selected 跟随原页移动，不销毁页控件）。
int32_t tab_move_page_internal(alg_widget self, TabState& s, int32_t from_index,
                               int32_t to_index, bool fire_cb) {
    const int32_t n = static_cast<int32_t>(s.titles.size());
    if (from_index < 0 || from_index >= n || to_index < 0 || to_index >= n) return 0;
    if (from_index == to_index) return 0;

    auto move_vec = [from_index, to_index](auto& vec) {
        auto val = std::move(vec[static_cast<size_t>(from_index)]);
        vec.erase(vec.begin() + from_index);
        vec.insert(vec.begin() + to_index, std::move(val));
    };
    move_vec(s.titles);
    move_vec(s.pages);
    move_vec(s.icons);
    move_vec(s.item_flags);
    move_vec(s.item_data);

    if (s.selected == from_index) {
        s.selected = to_index;
    } else if (from_index < s.selected && s.selected <= to_index) {
        s.selected -= 1;
    } else if (to_index <= s.selected && s.selected < from_index) {
        s.selected += 1;
    }
    s.pill_w = 0.0f;
    s.anim = 1.0f;
    s.animating = 0;
    tab_settle(self, s);
    alg_widget_invalidate(self);
    if (fire_cb && s.on_reorder != nullptr) {
        s.on_reorder(self, from_index, to_index, s.reorder_user);
    }
    return 1;
}

/// 指针控件内局部坐标 → 命中的滚动箭头（0 prev / 1 next / -1 无）。
int32_t tab_arrow_at(alg_widget self, const TabState& s, float x, float y) {
    if (!s.has_scroll_arrows) return -1;
    const alg_rect body = alg_widget_get_bounds(self);
    const float wx = x + body.x;
    const float wy = y + body.y;
    if (tab_hit(wx, wy, s.scroll_prev_rect)) return 0;
    if (tab_hit(wx, wy, s.scroll_next_rect)) return 1;
    return -1;
}

/// 指针控件内局部坐标 → 第几个标签（不在任何标签或被滚动裁剪返回 -1）。
int32_t tab_index_at(alg_widget self, const TabState& s, float x, float y) {
    const alg_rect body = alg_widget_get_bounds(self);
    const float wx = x + body.x;
    const float wy = y + body.y;
    if (s.has_scroll_arrows && !tab_hit(wx, wy, s.tab_clip_rect)) return -1;
    for (int32_t i = 0; i < static_cast<int32_t>(s.rects.size()); ++i) {
        if (tab_item_hidden(s, i)) continue;
        if (tab_hit(wx, wy, s.rects[static_cast<size_t>(i)])) return i;
    }
    return -1;
}

/// 画单个标签的内部内容（图标 + 标题 + 未保存圆点 / 关闭叉）。
void tab_draw_item_content(alg_canvas* canvas, alg_widget self, const TabState& s,
                           int32_t i, int32_t placement, alg_color text_c, alg_color text_on,
                           alg_color disabled_c, alg_color accent, alg_color close_c,
                           alg_color hover_c) {
    const alg_rect& r = s.rects[static_cast<size_t>(i)];
    if (r.w <= 0.0f || r.h <= 0.0f) return;

    const bool active = (i == s.selected);
    const bool disabled = tab_item_disabled(s, i);
    const alg_color fg = disabled ? disabled_c : (active ? text_on : text_c);

    alg_rect icon_r{};
    const bool has_icon = tab_icon_rect_win(self, s, i, &icon_r);
    if (has_icon) {
        alg_canvas_draw_image(canvas, s.icons[static_cast<size_t>(i)], &icon_r,
                              disabled ? 110u : 255u);
    }

    alg_rect close_local{};
    const bool show_close = tab_close_rect_local(self, s, i, &close_local) != 0;
    const bool modified = tab_item_modified(s, i);
    alg_rect slot_w{};
    const bool has_slot = (show_close || modified) && tab_close_slot_win(self, s, i, &slot_w);

    // 横排标签在没有图标和关闭按钮时居中显示文字。
    alg_rect tr = r;
    alg_halign halign = ALG_ALIGN_CENTER;
    if (tab_is_vertical_placement(placement) || has_icon || has_slot) {
        const float pad = std::min(style_num(self, ALGUI_STYLE_TAB_PAD_X, 14.0f), r.w * 0.2f);
        float left = has_icon ? (icon_r.x + icon_r.w + 6.0f)
                              : (tab_is_vertical_placement(placement) ? (r.x + pad) : (r.x + std::max(6.0f, pad * 0.6f)));
        float right = has_slot ? (slot_w.x - 4.0f) : (r.x + r.w - pad * 0.5f);
        if (right < left) right = left;
        tr = alg_rect{left, r.y, right - left, r.h};
        halign = (tab_is_vertical_placement(placement) || has_icon) ? ALG_ALIGN_LEFT : ALG_ALIGN_CENTER;
    }
    if (tr.w > 1.0f) {
        alg_canvas_push_clip_rect(canvas, &tr);
        if (active && tab_variant_of(self) == ALGUI_TAB_VARIANT_CARD) {
            // 活动标签使用半粗字重。
            alg_canvas_draw_text_weighted(canvas, self, s.titles[static_cast<size_t>(i)].c_str(),
                                          &tr, fg, halign, ALG_VALIGN_MIDDLE, 600);
        } else {
            alg_canvas_draw_text(canvas, self, s.titles[static_cast<size_t>(i)].c_str(), &tr,
                                 fg, halign, ALG_VALIGN_MIDDLE);
        }
        alg_canvas_pop_clip(canvas);
    }

    if (has_slot) {
        const bool close_hovered = show_close && (s.hover_close == i);
        if (close_hovered) {
            // 独立提亮关闭叉悬停胶囊，避免复用 tab-hover 在悬停非活动标签上隐身
            const alg_color cbg = hover_c.a > 0
                ? alg_color{
                      static_cast<uint8_t>(hover_c.r + (static_cast<int>(text_on.r) - hover_c.r) * 26 / 100),
                      static_cast<uint8_t>(hover_c.g + (static_cast<int>(text_on.g) - hover_c.g) * 26 / 100),
                      static_cast<uint8_t>(hover_c.b + (static_cast<int>(text_on.b) - hover_c.b) * 26 / 100),
                      hover_c.a}
                : alg_color{text_on.r, text_on.g, text_on.b, 36};
            alg_canvas_fill_round_rect(canvas, &slot_w, 4.0f, cbg);
        }
        if (modified && !close_hovered) {
            const float dot_d = std::clamp(slot_w.w * 0.42f, 5.0f, 7.0f);
            const alg_rect dot{slot_w.x + (slot_w.w - dot_d) * 0.5f,
                               slot_w.y + (slot_w.h - dot_d) * 0.5f, dot_d, dot_d};
            alg_canvas_fill_ellipse(canvas, &dot, active ? accent : fg);
        } else if (show_close && close_c.a > 0) {
            tab_draw_close_x(canvas, slot_w.x, slot_w.y, slot_w.w, close_hovered ? text_on : close_c);
        }
    }
}

/// 绘制文档页签的外轮廓、焦点边框及其与内容区的接缝。
void tab_draw_card_active(alg_canvas* canvas, const TabState& s, const alg_rect& r,
                          int32_t placement, float radius, float frame_w,
                          alg_color pill, alg_color page_bg, alg_color track,
                          alg_color border_c,
                          alg_color drag_wash = alg_color{0, 0, 0, 0}) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    // 整像素对齐标签边，避免 1px 竖向/横向细描边因小数坐标被抗锯齿糊成 2px 虚边
    const float rx = std::round(r.x);
    const float ry = std::round(r.y);
    const float rx2 = std::round(r.x + r.w);
    const float ry2 = std::round(r.y + r.h);
    const alg_rect sr_rect{rx, ry, std::max(0.0f, rx2 - rx), std::max(0.0f, ry2 - ry)};
    if (sr_rect.w <= 0.0f || sr_rect.h <= 0.0f) return;

    float rad = radius;
    if (rad > sr_rect.w * 0.45f) rad = sr_rect.w * 0.45f;
    if (rad > sr_rect.h * 0.45f) rad = sr_rect.h * 0.45f;
    const alg_color fill = pill.a > 0 ? pill : page_bg;
    const float fw = frame_w > 0.0f ? frame_w : 1.0f;
    const float half = fw * 0.5f;

    const bool touches_seam =
        (placement == ALGUI_TAB_TOP    && std::fabs(ry2 - s.content.y) <= 1.5f) ||
        (placement == ALGUI_TAB_BOTTOM && std::fabs(ry - (s.content.y + s.content.h)) <= 1.5f) ||
        (placement == ALGUI_TAB_LEFT   && std::fabs(rx2 - s.content.x) <= 1.5f) ||
        (placement == ALGUI_TAB_RIGHT  && std::fabs(rx - (s.content.x + s.content.w)) <= 1.5f);

    if (!touches_seam) {
        // 多行未贴缝（COMPRESS_WRAP 非末行）：画完整四边圆角卡片
        if (fill.a > 0) alg_canvas_fill_round_rect(canvas, &sr_rect, rad, fill);
        if (drag_wash.a > 0) alg_canvas_fill_round_rect(canvas, &sr_rect, rad, drag_wash);
        if (border_c.a > 0 && frame_w > 0.0f) {
            const alg_rect sr{sr_rect.x + half, sr_rect.y + half,
                              std::max(0.0f, sr_rect.w - fw), std::max(0.0f, sr_rect.h - fw)};
            alg_canvas_stroke_round_rect(canvas, &sr, rad, border_c, fw);
        }
        return;
    }

    // 贴缝卡片：把圆角矩形向接缝外延 rad + fw，再用裁剪框在接缝处齐平切掉内侧底边，
    // 外侧保留抗锯齿圆角，内侧与文档框衔接。
    alg_rect clip{};
    alg_rect ext{};
    alg_rect bridge{};
    const float extend = rad + fw + 4.0f;
    const float seam_y_top = std::round(s.content.y);
    const float seam_y_bot = std::round(s.content.y + s.content.h);
    const float seam_x_left = std::round(s.content.x);
    const float seam_x_right = std::round(s.content.x + s.content.w);
    if (placement == ALGUI_TAB_TOP) {
        clip = alg_rect{rx - 1.0f, ry - 1.0f, sr_rect.w + 2.0f, (seam_y_top - ry) + fw + 1.0f};
        ext  = alg_rect{rx + half, ry + half, std::max(0.0f, sr_rect.w - fw), sr_rect.h + extend};
        bridge = alg_rect{rx + fw, seam_y_top - 1.0f, std::max(0.0f, sr_rect.w - fw * 2.0f), fw + 2.0f};
    } else if (placement == ALGUI_TAB_BOTTOM) {
        clip = alg_rect{rx - 1.0f, seam_y_bot - fw, sr_rect.w + 2.0f, (ry2 - seam_y_bot) + fw + 1.0f};
        ext  = alg_rect{rx + half, ry - extend, std::max(0.0f, sr_rect.w - fw), sr_rect.h + extend - half};
        bridge = alg_rect{rx + fw, seam_y_bot - fw - 1.0f,
                          std::max(0.0f, sr_rect.w - fw * 2.0f), fw + 2.0f};
    } else if (placement == ALGUI_TAB_LEFT) {
        clip = alg_rect{rx - 1.0f, ry - 1.0f, (seam_x_left - rx) + fw + 1.0f, sr_rect.h + 2.0f};
        ext  = alg_rect{rx + half, ry + half, sr_rect.w + extend, std::max(0.0f, sr_rect.h - fw)};
        bridge = alg_rect{seam_x_left - 1.0f, ry + fw, fw + 2.0f, std::max(0.0f, sr_rect.h - fw * 2.0f)};
    } else {
        clip = alg_rect{seam_x_right - fw, ry - 1.0f, (rx2 - seam_x_right) + fw + 1.0f, sr_rect.h + 2.0f};
        ext  = alg_rect{rx - extend, ry + half, sr_rect.w + extend - half, std::max(0.0f, sr_rect.h - fw)};
        bridge = alg_rect{seam_x_right - fw - 1.0f, ry + fw,
                          fw + 2.0f, std::max(0.0f, sr_rect.h - fw * 2.0f)};
    }

    alg_canvas_push_clip_rect(canvas, &clip);
    if (fill.a > 0) alg_canvas_fill_round_rect(canvas, &ext, rad, fill);
    if (drag_wash.a > 0) alg_canvas_fill_round_rect(canvas, &ext, rad, drag_wash);
    if (border_c.a > 0 && frame_w > 0.0f) {
        alg_canvas_stroke_round_rect(canvas, &ext, rad, border_c, fw);
    }
    alg_canvas_pop_clip(canvas);

    // 用活动标签覆盖下方内容框的顶边。
    if (fill.a > 0 && bridge.w > 0.0f && bridge.h > 0.0f) {
        alg_canvas_fill_rect(canvas, &bridge, fill);
    }

    // 未贴近边缘的一侧使用 3px 内凹圆角衔接内容区。
    const float fillet = std::min(rad, 3.0f);
    if (frame_w > 0.0f && fillet >= 1.5f && border_c.a > 0 && fill.a > 0 && track.a > 0) {
        auto draw_concave = [&](const alg_rect& quad, float cx, float cy) {
            if (quad.w <= 0.0f || quad.h <= 0.0f) return;
            const alg_rect circle{cx - fillet, cy - fillet, fillet * 2.0f, fillet * 2.0f};
            alg_canvas_push_clip_rect(canvas, &quad);
            alg_canvas_fill_rect(canvas, &quad, fill);
            alg_canvas_fill_round_rect(canvas, &circle, fillet, track);
            alg_canvas_stroke_round_rect(canvas, &circle, fillet, border_c, fw);
            alg_canvas_pop_clip(canvas);
        };
        if (placement == ALGUI_TAB_TOP || placement == ALGUI_TAB_BOTTOM) {
            const float lim_l = s.has_scroll_arrows ? s.tab_clip_rect.x : s.content.x;
            const float lim_r = s.has_scroll_arrows ? (s.tab_clip_rect.x + s.tab_clip_rect.w)
                                                    : (s.content.x + s.content.w);
            const bool do_l = (rx - lim_l) > fillet + 0.5f;
            const bool do_r = (lim_r - rx2) > fillet + 0.5f;
            if (placement == ALGUI_TAB_TOP) {
                if (do_l) {
                    const float cx = (rx + half) - fillet;
                    const float cy = (seam_y_top + half) - fillet;
                    draw_concave(alg_rect{cx, cy, fillet + half, fillet + half}, cx, cy);
                }
                if (do_r) {
                    const float cx = (rx2 - half) + fillet;
                    const float cy = (seam_y_top + half) - fillet;
                    draw_concave(alg_rect{rx2 - fw, cy, fillet + half, fillet + half}, cx, cy);
                }
            } else {
                if (do_l) {
                    const float cx = (rx + half) - fillet;
                    const float cy = (seam_y_bot - half) + fillet;
                    draw_concave(alg_rect{cx, seam_y_bot - fw, fillet + half, fillet + half}, cx, cy);
                }
                if (do_r) {
                    const float cx = (rx2 - half) + fillet;
                    const float cy = (seam_y_bot - half) + fillet;
                    draw_concave(alg_rect{rx2 - fw, seam_y_bot - fw, fillet + half, fillet + half}, cx, cy);
                }
            }
        } else {
            const float lim_t = s.has_scroll_arrows ? s.tab_clip_rect.y : s.content.y;
            const float lim_b = s.has_scroll_arrows ? (s.tab_clip_rect.y + s.tab_clip_rect.h)
                                                    : (s.content.y + s.content.h);
            const bool do_t = (ry - lim_t) > fillet + 0.5f;
            const bool do_b = (lim_b - ry2) > fillet + 0.5f;
            if (placement == ALGUI_TAB_LEFT) {
                if (do_t) {
                    const float cx = (seam_x_left + half) - fillet;
                    const float cy = (ry + half) - fillet;
                    draw_concave(alg_rect{cx, cy, fillet + half, fillet + half}, cx, cy);
                }
                if (do_b) {
                    const float cx = (seam_x_left + half) - fillet;
                    const float cy = (ry2 - half) + fillet;
                    draw_concave(alg_rect{cx, ry2 - fw, fillet + half, fillet + half}, cx, cy);
                }
            } else {
                if (do_t) {
                    const float cx = (seam_x_right - half) + fillet;
                    const float cy = (ry + half) - fillet;
                    draw_concave(alg_rect{seam_x_right - fw, cy, fillet + half, fillet + half}, cx, cy);
                }
                if (do_b) {
                    const float cx = (seam_x_right - half) + fillet;
                    const float cy = (ry2 - half) + fillet;
                    draw_concave(alg_rect{seam_x_right - fw, ry2 - fw, fillet + half, fillet + half}, cx, cy);
                }
            }
        }
    }
}

int32_t ALG_CALL tab_proc(alg_widget self, int32_t event,
                          const alg_widget_event_info* info, void* /*user*/) {
    auto raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* fresh = new (raw) TabState();
        fresh->magic = kTabMagic;
        alg_widget_set_clip_children(self, 1);
        return 1;
    }
    auto* s = static_cast<TabState*>(raw);
    if (event == ALG_WE_DESTROY) {
        if (s->magic == kTabMagic) s->~TabState();
        return 0;
    }
    if (s->magic != kTabMagic) return 0;

    switch (event) {
        case ALG_WE_RESIZE:
            tab_settle(self, *s);
            return 1;
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            tab_settle(self, *s);

            const int32_t placement = tab_placement_of(self);
            const int32_t variant = tab_variant_of(self);
            const float frame_w = tab_frame_border_of(self, variant);
            const bool focused_well = tab_subtree_focused(self);

            const alg_color track = alg_widget_style_color(self, ALGUI_STYLE_TAB_TRACK, kTabTrack,
                                                           ALG_STYLE_ANY_STATE);
            const alg_color pill = alg_widget_style_color(self, ALGUI_STYLE_TAB_PILL, kTabPill,
                                                          ALG_STYLE_ANY_STATE);
            const alg_color hover_c = alg_widget_style_color(self, ALGUI_STYLE_TAB_HOVER, kTabHover,
                                                             ALG_STYLE_ANY_STATE);
            const alg_color text_c = alg_widget_style_color(self, ALGUI_STYLE_TAB_TEXT, kTabText,
                                                            ALG_STYLE_ANY_STATE);
            const alg_color text_on = alg_widget_style_color(self, ALGUI_STYLE_TAB_TEXT_ACTIVE,
                                                             kTabTextOn, ALG_STYLE_ANY_STATE);
            const alg_color page_bg = alg_widget_style_color(self, ALGUI_STYLE_TAB_PAGE_BG,
                                                             kTabPageBg, ALG_STYLE_ANY_STATE);
            const alg_color line_c = alg_widget_style_color(self, ALGUI_STYLE_TAB_LINE, kTabLine,
                                                            ALG_STYLE_ANY_STATE);
            const alg_color accent = alg_widget_style_color(self, ALGUI_STYLE_TAB_ACCENT,
                                                            kTabAccent, ALG_STYLE_ANY_STATE);
            const alg_color unfocused_accent = alg_widget_style_color(
                self, ALGUI_STYLE_TAB_UNFOCUSED_ACCENT,
                variant == ALGUI_TAB_VARIANT_CARD ? kTabUnfocused : line_c, ALG_STYLE_ANY_STATE);
            const alg_color disabled_c = alg_widget_style_color(
                self, ALGUI_STYLE_TAB_DISABLED_TEXT, kTabDisabled, ALG_STYLE_ANY_STATE);
            const alg_color close_c = alg_widget_style_color(self, ALGUI_STYLE_TAB_CLOSE_COLOR,
                                                             text_c, ALG_STYLE_ANY_STATE);
            const alg_color active_border = focused_well ? accent : unfocused_accent;
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS,
                                           variant == ALGUI_TAB_VARIANT_CARD ? 5.0f : 8.0f);

            // 1) 铺页区底色与标签条底色
            if (page_bg.a > 0 && s->content.w > 0.0f && s->content.h > 0.0f) {
                alg_canvas_fill_rect(canvas, &s->content, page_bg);
            }
            if (track.a > 0 && s->strip.w > 0.0f && s->strip.h > 0.0f) {
                alg_canvas_fill_rect(canvas, &s->strip, track);
            }

            const alg_color custom_frame = alg_widget_style_color(
                self, "tab-frame-color", alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE);
            const alg_color frame_c = custom_frame.a > 0 ? custom_frame : active_border;
            if (frame_w > 0.0f && frame_c.a > 0 &&
                s->content.w > frame_w * 2.0f && s->content.h > frame_w * 2.0f) {
                const float half = frame_w * 0.5f;
                const alg_rect fr{s->content.x + half, s->content.y + half,
                                  s->content.w - frame_w, s->content.h - frame_w};
                alg_canvas_stroke_rect(canvas, &fr, frame_c, frame_w);
            }

            // 同步静态平板位置
            if (s->selected >= 0 && s->selected < static_cast<int32_t>(s->rects.size())) {
                if (!s->animating || s->pill_w <= 0.0f) {
                    tab_pill_goal(*s, s->selected, s->pill_x, s->pill_y, s->pill_w, s->pill_h);
                }
            }

            // 裁剪标签条，防止标签绘制到箭头按钮下方。
            const bool clipped = s->has_scroll_arrows && s->tab_clip_rect.w > 0.0f && s->tab_clip_rect.h > 0.0f;
            if (clipped) alg_canvas_push_clip_rect(canvas, &s->tab_clip_rect);

            const int32_t n = static_cast<int32_t>(s->rects.size());
            if (variant == ALGUI_TAB_VARIANT_PILL) {
                if (s->selected >= 0 && s->selected < n && s->pill_w > 0.0f && pill.a > 0) {
                    alg_rect pr{s->pill_x, s->pill_y, s->pill_w, s->pill_h};
                    float r = std::min(radius, std::min(pr.w * 0.5f, pr.h * 0.5f));
                    alg_canvas_fill_round_rect(canvas, &pr, r, pill);
                }
                if (s->hover >= 0 && s->hover != s->selected && s->hover < n &&
                    !tab_item_disabled(*s, s->hover) && hover_c.a > 0) {
                    const alg_rect& hr = s->rects[static_cast<size_t>(s->hover)];
                    if (hr.w > 0.0f && hr.h > 0.0f) {
                        float r = std::min(radius, std::min(hr.w * 0.5f, hr.h * 0.5f));
                        alg_canvas_fill_round_rect(canvas, &hr, r, hover_c);
                    }
                }
                for (int32_t i = 0; i < n; ++i) {
                    if (tab_item_hidden(*s, i)) continue;
                    tab_draw_item_content(canvas, self, *s, i, placement, text_c, text_on,
                                          disabled_c, accent, close_c, hover_c);
                }
            } else if (variant == ALGUI_TAB_VARIANT_CARD) {
                // 最后绘制选中页签，覆盖接缝。
                for (int32_t i = 0; i < n; ++i) {
                    if (i == s->selected || tab_item_hidden(*s, i)) continue;
                    const alg_rect& r = s->rects[static_cast<size_t>(i)];
                    if (r.w <= 0.0f || r.h <= 0.0f) continue;
                    if (i == s->hover && !tab_item_disabled(*s, i) && hover_c.a > 0) {
                        const alg_rect hr{r.x + 1.0f, r.y + 2.0f, std::max(0.0f, r.w - 2.0f),
                                          std::max(0.0f, r.h - 4.0f)};
                        const float rr = std::min(radius, std::min(hr.w * 0.5f, hr.h * 0.5f));
                        alg_canvas_fill_round_rect(canvas, &hr, rr, hover_c);
                    }
                    // 非选中标签间的淡分隔线（横排）
                    if (!tab_is_vertical_placement(placement) && line_c.a > 0 && i + 1 < n &&
                        i + 1 != s->selected && i != s->hover && i + 1 != s->hover &&
                        s->item_rows[static_cast<size_t>(i)] == s->item_rows[static_cast<size_t>(i + 1)]) {
                        const alg_rect dv{std::floor(r.x + r.w), std::floor(r.y + r.h * 0.24f), 1.0f,
                                          std::floor(r.h * 0.52f)};
                        alg_canvas_fill_rect(canvas, &dv, alg_color{line_c.r, line_c.g, line_c.b,
                                                                    static_cast<uint8_t>(line_c.a / 2)});
                    }
                    tab_draw_item_content(canvas, self, *s, i, placement, text_c, text_on,
                                          disabled_c, accent, close_c, hover_c);
                }
                if (clipped) alg_canvas_pop_clip(canvas);
                // 选中卡片绘制在页区边框之上（滚动模式下仍受水平范围约束，但不裁接缝桥）
                if (s->selected >= 0 && s->selected < n && !tab_item_hidden(*s, s->selected)) {
                    const alg_rect& sr = s->rects[static_cast<size_t>(s->selected)];
                    if (sr.w > 0.0f && sr.h > 0.0f) {
                        if (clipped) {
                            alg_rect active_clip = s->tab_clip_rect;
                            if (placement == ALGUI_TAB_TOP) active_clip.h += frame_w + 3.0f;
                            else if (placement == ALGUI_TAB_BOTTOM) { active_clip.y -= frame_w + 3.0f; active_clip.h += frame_w + 3.0f; }
                            else if (placement == ALGUI_TAB_LEFT) active_clip.w += frame_w + 3.0f;
                            else { active_clip.x -= frame_w + 3.0f; active_clip.w += frame_w + 3.0f; }
                            alg_canvas_push_clip_rect(canvas, &active_clip);
                        }
                        const bool dragging_selected =
                            s->dragging && s->drag_index == s->selected && accent.a > 0;
                        const alg_color drag_wash =
                            dragging_selected ? alg_color{accent.r, accent.g, accent.b, 38}
                                              : alg_color{0, 0, 0, 0};
                        tab_draw_card_active(canvas, *s, sr, placement, radius, frame_w,
                                             pill, page_bg, track,
                                             dragging_selected ? accent : active_border,
                                             drag_wash);
                        tab_draw_item_content(canvas, self, *s, s->selected, placement, text_c,
                                              text_on, disabled_c, accent, close_c, hover_c);
                        if (clipped) alg_canvas_pop_clip(canvas);
                    }
                }
            } else if (variant == ALGUI_TAB_VARIANT_UNDERLINE) {
                // 现代扁平下划线 + 滑动强调条
                if (s->hover >= 0 && s->hover < n && !tab_item_disabled(*s, s->hover) && hover_c.a > 0) {
                    const alg_rect& hr = s->rects[static_cast<size_t>(s->hover)];
                    if (hr.w > 0.0f && hr.h > 0.0f) {
                        const float rr = std::min(radius, std::min(hr.w * 0.5f, hr.h * 0.5f));
                        alg_canvas_fill_round_rect(canvas, &hr, rr, hover_c);
                    }
                }
                for (int32_t i = 0; i < n; ++i) {
                    if (tab_item_hidden(*s, i)) continue;
                    tab_draw_item_content(canvas, self, *s, i, placement, text_c, text_on,
                                          disabled_c, accent, close_c, hover_c);
                }
                if (s->selected >= 0 && s->selected < n && s->pill_w > 0.0f && active_border.a > 0) {
                    const float bar_t = 3.0f;
                    alg_rect ind{};
                    if (placement == ALGUI_TAB_TOP) {
                        ind = alg_rect{s->pill_x + 4.0f, s->pill_y + s->pill_h - bar_t,
                                       std::max(4.0f, s->pill_w - 8.0f), bar_t};
                    } else if (placement == ALGUI_TAB_BOTTOM) {
                        ind = alg_rect{s->pill_x + 4.0f, s->pill_y,
                                       std::max(4.0f, s->pill_w - 8.0f), bar_t};
                    } else if (placement == ALGUI_TAB_LEFT) {
                        ind = alg_rect{s->pill_x + s->pill_w - bar_t, s->pill_y + 4.0f,
                                       bar_t, std::max(4.0f, s->pill_h - 8.0f)};
                    } else {
                        ind = alg_rect{s->pill_x, s->pill_y + 4.0f,
                                       bar_t, std::max(4.0f, s->pill_h - 8.0f)};
                    }
                    alg_canvas_fill_round_rect(canvas, &ind, 1.5f, active_border);
                }
            } else {
                // 普通按钮与扁平按钮。
                const bool flat = (variant == ALGUI_TAB_VARIANT_FLAT_BUTTONS);
                for (int32_t i = 0; i < n; ++i) {
                    if (tab_item_hidden(*s, i)) continue;
                    const alg_rect& r = s->rects[static_cast<size_t>(i)];
                    if (r.w <= 0.0f || r.h <= 0.0f) continue;
                    const alg_rect br{r.x + 1.0f, r.y + 2.0f, std::max(0.0f, r.w - 2.0f),
                                      std::max(0.0f, r.h - 4.0f)};
                    const float rr = std::min(radius, std::min(br.w * 0.5f, br.h * 0.5f));
                    const bool active = (i == s->selected);
                    const bool hovered = (i == s->hover && !tab_item_disabled(*s, i));
                    if (active) {
                        if (pill.a > 0) alg_canvas_fill_round_rect(canvas, &br, rr, pill);
                        if (active_border.a > 0) {
                            alg_canvas_stroke_round_rect(canvas, &br, rr, active_border, 1.5f);
                        }
                    } else if (hovered && hover_c.a > 0) {
                        alg_canvas_fill_round_rect(canvas, &br, rr, hover_c);
                        if (!flat && line_c.a > 0) {
                            alg_canvas_stroke_round_rect(canvas, &br, rr, line_c, 1.0f);
                        }
                    } else if (!flat && line_c.a > 0) {
                        alg_canvas_stroke_round_rect(canvas, &br, rr, line_c, 1.0f);
                    }
                    if (flat && !tab_is_vertical_placement(placement) && line_c.a > 0 &&
                        i + 1 < n && s->item_rows[static_cast<size_t>(i)] == s->item_rows[static_cast<size_t>(i + 1)]) {
                        const alg_rect sep{r.x + r.w + 0.5f, r.y + 6.0f, 1.0f, std::max(2.0f, r.h - 12.0f)};
                        alg_canvas_fill_rect(canvas, &sep, line_c);
                    }
                    tab_draw_item_content(canvas, self, *s, i, placement, text_c, text_on,
                                          disabled_c, accent, close_c, hover_c);
                }
            }

            if (clipped && variant != ALGUI_TAB_VARIANT_CARD) {
                alg_canvas_pop_clip(canvas);
            }

            if (s->has_scroll_arrows) {
                const bool vert = tab_is_vertical_placement(placement);
                const bool can_prev = s->first_visible > 0;
                const bool can_next = s->first_visible < s->max_first_visible;
                auto draw_btn = [&](const alg_rect& br, int32_t which, int32_t tri_dir, bool enabled) {
                    if (br.w <= 0.0f || br.h <= 0.0f) return;
                    if (enabled && s->hover_arrow == which && hover_c.a > 0) {
                        alg_canvas_fill_round_rect(canvas, &br, 4.0f, hover_c);
                    }
                    tab_draw_arrow_tri(canvas, br, tri_dir, enabled ? text_on : disabled_c);
                };
                draw_btn(s->scroll_prev_rect, 0, vert ? 2 : 0, can_prev);
                draw_btn(s->scroll_next_rect, 1, vert ? 3 : 1, can_next);
            }

            // 5) 键盘焦点环（CARD 已有整圈聚焦强调边；非 CARD 保持原有外描边焦点环）
            if (variant != ALGUI_TAB_VARIANT_CARD && style_on(self, ALGUI_STYLE_FOCUS_RING, true) &&
                alg_widget_get_state(self) == ALG_STATE_FOCUSED && s->selected >= 0 && s->selected < n) {
                alg_rect ring = s->rects[static_cast<size_t>(s->selected)];
                if (ring.w > 0.0f && ring.h > 0.0f) {
                    ring.x -= 1.5f;
                    ring.y -= 1.5f;
                    ring.w += 3.0f;
                    ring.h += 3.0f;
                    float rr = std::min(radius + 1.5f, std::min(ring.w * 0.5f, ring.h * 0.5f));
                    alg_canvas_stroke_round_rect(canvas, &ring, rr, alg_color{96, 150, 220, 200}, 2.0f);
                }
            }

            // 6) 标签条与页区之间的 1px 分隔线（CARD 且已画文档框时由框本身承担接缝）
            if (!(variant == ALGUI_TAB_VARIANT_CARD && frame_w > 0.0f) &&
                line_c.a > 0 && s->strip.w > 0.0f && s->strip.h > 0.0f &&
                s->content.w > 0.0f && s->content.h > 0.0f) {
                alg_rect sep{};
                if (placement == ALGUI_TAB_TOP) {
                    sep = alg_rect{s->strip.x, s->strip.y + s->strip.h, s->strip.w, 1.0f};
                } else if (placement == ALGUI_TAB_BOTTOM) {
                    sep = alg_rect{s->strip.x, s->strip.y - 1.0f, s->strip.w, 1.0f};
                } else if (placement == ALGUI_TAB_LEFT) {
                    sep = alg_rect{s->strip.x + s->strip.w, s->strip.y, 1.0f, s->strip.h};
                } else {
                    sep = alg_rect{s->strip.x - 1.0f, s->strip.y, 1.0f, s->strip.h};
                }
                alg_canvas_fill_rect(canvas, &sep, line_c);
            }

            // 圆角卡片已单独绘制高亮，避免在圆角外重复绘制提示条。
            // 其余样式沿外边缘绘制，避开圆角和滚动箭头。
            if (variant != ALGUI_TAB_VARIANT_CARD &&
                s->dragging && s->drag_index >= 0 && s->drag_index < n && accent.a > 0) {
                const alg_rect& dr = s->rects[static_cast<size_t>(s->drag_index)];
                if (dr.w > 0.0f && dr.h > 0.0f) {
                    if (clipped) alg_canvas_push_clip_rect(canvas, &s->tab_clip_rect);
                    const bool vert = tab_is_vertical_placement(placement);
                    const float span = vert ? dr.h : dr.w;
                    const float inset = std::min(span * 0.25f, std::max(4.0f, radius));
                    const float thick = 2.5f;
                    alg_rect ind{};
                    if (placement == ALGUI_TAB_TOP) {
                        ind = alg_rect{dr.x + inset, dr.y, std::max(2.0f, dr.w - inset * 2.0f), thick};
                    } else if (placement == ALGUI_TAB_BOTTOM) {
                        ind = alg_rect{dr.x + inset, dr.y + dr.h - thick,
                                       std::max(2.0f, dr.w - inset * 2.0f), thick};
                    } else if (placement == ALGUI_TAB_LEFT) {
                        ind = alg_rect{dr.x, dr.y + inset, thick, std::max(2.0f, dr.h - inset * 2.0f)};
                    } else {
                        ind = alg_rect{dr.x + dr.w - thick, dr.y + inset,
                                       thick, std::max(2.0f, dr.h - inset * 2.0f)};
                    }
                    alg_canvas_fill_round_rect(canvas, &ind, 1.2f, accent);
                    if (clipped) alg_canvas_pop_clip(canvas);
                }
            }
            return 1;
        }

        case ALG_WE_TICK: {
            tab_settle(self, *s);
            if (!s->animating) return 0;
            const float dur = s->anim_ms > 0.0f ? s->anim_ms : 1.0f;
            s->anim += info->delta / dur;
            if (s->anim >= 1.0f) {
                s->anim = 1.0f;
                s->animating = 0;
                s->pill_x = s->to_x;
                s->pill_y = s->to_y;
                s->pill_w = s->to_w;
                s->pill_h = s->to_h;
                return 0;
            }
            const float t = alg_easing_in_out_quad(s->anim);
            s->pill_x = s->from_x + (s->to_x - s->from_x) * t;
            s->pill_y = s->from_y + (s->to_y - s->from_y) * t;
            s->pill_w = s->from_w + (s->to_w - s->from_w) * t;
            s->pill_h = s->from_h + (s->to_h - s->from_h) * t;
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            tab_settle(self, *s);
            if (s->drag_index >= 0) {
                if (!s->dragging) {
                    const float dx = info->x - s->drag_start_x;
                    const float dy = info->y - s->drag_start_y;
                    if (dx * dx + dy * dy >= 36.0f) {
                        s->dragging = true;
                        alg_widget_invalidate(self);
                    }
                }
                if (s->dragging) {
                    const int32_t over = tab_index_at(self, *s, info->x, info->y);
                    if (over >= 0 && over != s->drag_index && !tab_item_hidden(*s, over)) {
                        const alg_rect body = alg_widget_get_bounds(self);
                        const alg_rect& r_over = s->rects[static_cast<size_t>(over)];
                        const bool vert = tab_is_vertical_placement(tab_placement_of(self));
                        const float coord = vert ? (info->y + body.y) : (info->x + body.x);
                        const float mid = vert ? (r_over.y + r_over.h * 0.5f)
                                               : (r_over.x + r_over.w * 0.5f);
                        const bool crossed = (over > s->drag_index) ? (coord >= mid) : (coord <= mid);
                        if (crossed) {
                            const int32_t from = s->drag_index;
                            if (tab_move_page_internal(self, *s, from, over, /*fire_cb=*/true) != 0) {
                                s->drag_index = over;
                                s->hover = over;
                            }
                        }
                    }
                    return 1;
                }
            }
            const int32_t arrow = tab_arrow_at(self, *s, info->x, info->y);
            const int32_t hover = arrow >= 0 ? -1 : tab_index_at(self, *s, info->x, info->y);
            const int32_t hover_close = arrow >= 0 ? -1 : algui_tab_close_hit(self, info->x, info->y);
            if (hover != s->hover || arrow != s->hover_arrow || hover_close != s->hover_close) {
                s->hover = hover;
                s->hover_arrow = arrow;
                s->hover_close = hover_close;
                alg_widget_invalidate(self);
            }
            return 1;
        }

        case ALG_WE_POINTER_UP:
            if (s->drag_index >= 0 || s->dragging) {
                s->drag_index = -1;
                s->dragging = false;
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;

        case ALG_WE_POINTER_LEAVE:
            if (!s->dragging && (s->hover != -1 || s->hover_arrow != -1 || s->hover_close != -1)) {
                s->hover = -1;
                s->hover_arrow = -1;
                s->hover_close = -1;
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_CURSOR_QUERY:
            return static_cast<int32_t>(ALG_CURSOR_ARROW);

        case ALG_WE_WHEEL: {
            tab_settle(self, *s);
            if (!s->has_scroll_arrows) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            if (!tab_hit(info->x + body.x, info->y + body.y, s->strip)) return 0;
            tab_step_scroll(self, *s, info->delta > 0.0f ? -1 : +1);
            return 1;
        }

        case ALG_WE_POINTER_DOWN: {
            tab_settle(self, *s);
            s->drag_index = -1;
            s->dragging = false;
            const int32_t arrow = tab_arrow_at(self, *s, info->x, info->y);
            if (arrow >= 0) {
                tab_step_scroll(self, *s, arrow == 0 ? -1 : +1);
                return 1;
            }
            {
                const int32_t cx = algui_tab_close_hit(self, info->x, info->y);
                if (cx >= 0) {
                    if (s->on_closing != nullptr &&
                        s->on_closing(self, cx, s->closing_user) != 0) {
                        return 1;
                    }
                    (void)algui_tab_close_page(self, cx);
                    return 1;
                }
            }
            const int32_t hit = tab_index_at(self, *s, info->x, info->y);
            if (hit < 0) return 0;
            if (!tab_is_selectable(*s, hit)) return 1;  // 点中禁用标签：吃掉但不切换
            tab_select(self, *s, hit);
            if (style_on(self, ALGUI_STYLE_TAB_REORDERABLE, false)) {
                s->drag_index = hit;
                s->dragging = false;
                s->drag_start_x = info->x;
                s->drag_start_y = info->y;
            }
            return 1;
        }

        case ALG_WE_POINTER_DOWN_RIGHT: {
            tab_settle(self, *s);
            const int32_t hit = tab_index_at(self, *s, info->x, info->y);
            if (hit < 0) return 0;
            if (s->on_context != nullptr) {
                s->on_context(self, hit, info->x, info->y, s->context_user);
                return 1;
            }
            return 0;
        }

        case ALG_WE_KEY_DOWN: {
            const int32_t n = static_cast<int32_t>(s->titles.size());
            if (n <= 0) return 0;
            tab_settle(self, *s);
            const int32_t placement = tab_placement_of(self);
            const int32_t cur = (s->selected >= 0 && s->selected < n) ? s->selected : tab_first_selectable(*s);
            if (cur < 0) return 0;
            int32_t want = -1;
            if (tab_is_vertical_placement(placement)) {
                if (info->key == ALG_KEY_DOWN || info->key == ALG_KEY_RIGHT) want = tab_step_selectable(*s, cur, +1);
                else if (info->key == ALG_KEY_UP || info->key == ALG_KEY_LEFT) want = tab_step_selectable(*s, cur, -1);
                else if (info->key == ALG_KEY_HOME) want = tab_first_selectable(*s);
                else if (info->key == ALG_KEY_END) want = tab_last_selectable(*s);
            } else {
                if (info->key == ALG_KEY_RIGHT) want = tab_step_selectable(*s, cur, +1);
                else if (info->key == ALG_KEY_LEFT) want = tab_step_selectable(*s, cur, -1);
                else if (info->key == ALG_KEY_UP) want = tab_find_adjacent_row(*s, cur, -1);
                else if (info->key == ALG_KEY_DOWN) want = tab_find_adjacent_row(*s, cur, +1);
                else if (info->key == ALG_KEY_HOME) want = tab_first_selectable(*s);
                else if (info->key == ALG_KEY_END) want = tab_last_selectable(*s);
            }
            if (want < 0) return 0;
            tab_select(self, *s, want);
            return 1;
        }

        case ALG_WE_FOCUS_IN:
        case ALG_WE_FOCUS_OUT:
            alg_widget_invalidate(self);
            return 0;

        default:
            return 0;
    }
}

} // namespace

// 选项卡公共接口。
static alg_widget tab_make_page(alg_widget self, TabState& s) {
    tab_layout(self, s);
    const alg_rect rect = s.content.h > 0.0f ? s.content : alg_rect{0.0f, 0.0f, 0.0f, 0.0f};
    return alg_widget_create_ex(self, ALGUI_CLASS_COLUMN, &rect);
}

static void tab_fix_selected_after_remove(TabState& s, int32_t removed) {
    const int32_t n = static_cast<int32_t>(s.titles.size());
    if (n <= 0) {
        s.selected = -1;
        return;
    }
    if (removed < 0) return;
    if (removed < s.selected) {
        s.selected -= 1;
    } else if (removed == s.selected) {
        int32_t pick = -1;
        // 接位者优先：向后找第一个可选页，否则向前找
        for (int32_t i = removed; i < n; ++i) {
            if (tab_is_selectable(s, i)) { pick = i; break; }
        }
        if (pick < 0) {
            for (int32_t i = std::min(removed - 1, n - 1); i >= 0; --i) {
                if (tab_is_selectable(s, i)) { pick = i; break; }
            }
        }
        s.selected = pick >= 0 ? pick : (removed < n ? removed : n - 1);
    }
    if (s.selected >= n) s.selected = n - 1;
    if (s.selected < 0) s.selected = 0;
}

static alg_widget tab_detach_page(alg_widget self, TabState& s, int32_t index) {
    const int32_t n = static_cast<int32_t>(s.titles.size());
    if (index < 0 || index >= n) return 0;
    alg_widget page = s.pages[static_cast<size_t>(index)];
    s.titles.erase(s.titles.begin() + index);
    s.pages.erase(s.pages.begin() + index);
    s.icons.erase(s.icons.begin() + index);
    s.item_flags.erase(s.item_flags.begin() + index);
    s.item_data.erase(s.item_data.begin() + index);
    if (index < static_cast<int32_t>(s.rects.size())) {
        s.rects.erase(s.rects.begin() + index);
    }
    if (index < static_cast<int32_t>(s.item_rows.size())) {
        s.item_rows.erase(s.item_rows.begin() + index);
    }
    if (s.first_visible > index) --s.first_visible;
    tab_fix_selected_after_remove(s, index);
    s.hover = -1;
    s.hover_close = -1;
    s.drag_index = -1;
    s.dragging = false;
    s.pill_w = 0.0f;
    s.anim = 1.0f;
    s.animating = 0;
    tab_settle(self, s);
    alg_widget_invalidate(self);
    ++s.changes;
    if (s.on_change != nullptr) s.on_change(self, s.selected, s.change_user);
    return page;
}

alg_widget ALG_CALL algui_tab_add_page(alg_widget widget, const char* title_utf8) {
    return algui_tab_insert_page(widget, -1, title_utf8);
}

alg_widget ALG_CALL algui_tab_insert_page(alg_widget widget, int32_t index,
                                           const char* title_utf8) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == 0) return 0;
    const int32_t n = static_cast<int32_t>(s->titles.size());
    if (index < 0 || index > n) index = n;
    alg_widget page = tab_make_page(widget, *s);
    if (page == 0) return 0;
    s->titles.insert(s->titles.begin() + index, title_utf8 != nullptr ? title_utf8 : "");
    s->pages.insert(s->pages.begin() + index, page);
    s->icons.insert(s->icons.begin() + index, 0);
    s->item_flags.insert(s->item_flags.begin() + index, 0u);
    s->item_data.insert(s->item_data.begin() + index, nullptr);
    if (index < static_cast<int32_t>(s->rects.size())) {
        s->rects.insert(s->rects.begin() + index, alg_rect{});
    }
    if (index < static_cast<int32_t>(s->item_rows.size())) {
        s->item_rows.insert(s->item_rows.begin() + index, 0);
    }
    if (s->selected < 0) {
        s->selected = 0;
        s->pill_w = 0.0f;
    } else if (index <= s->selected) {
        s->selected += 1;
    }
    if (s->first_visible > index) s->first_visible += 1;
    tab_settle(widget, *s);
    alg_widget_invalidate(widget);
    return page;
}

int32_t ALG_CALL algui_tab_remove_page(alg_widget widget, int32_t index) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return 0;
    return tab_detach_page(widget, *s, index) != 0 ? 1 : 0;
}

int32_t ALG_CALL algui_tab_close_page(alg_widget widget, int32_t index) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return 0;
    alg_widget page = tab_detach_page(widget, *s, index);
    if (page == 0) return 0;
    alg_widget_destroy(page);
    return 1;
}

int32_t ALG_CALL algui_tab_close_rect(alg_widget widget, int32_t index, alg_rect* out_rect) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || out_rect == nullptr) return 0;
    tab_layout(widget, *s);
    return tab_close_rect_local(widget, *s, index, out_rect);
}

int32_t ALG_CALL algui_tab_close_hit(alg_widget widget, float x, float y) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return -1;
    tab_layout(widget, *s);
    const int32_t n = static_cast<int32_t>(s->titles.size());
    for (int32_t i = 0; i < n; ++i) {
        alg_rect c{};
        if (tab_close_rect_local(widget, *s, i, &c) == 0) continue;
        if (x >= c.x && x <= c.x + c.w && y >= c.y && y <= c.y + c.h) return i;
    }
    return -1;
}

int32_t ALG_CALL algui_tab_count(alg_widget widget) {
    const auto* s = static_cast<const TabState*>(state_of(widget, kTabMagic));
    return s != nullptr ? static_cast<int32_t>(s->titles.size()) : 0;
}

int32_t ALG_CALL algui_tab_selected(alg_widget widget) {
    const auto* s = static_cast<const TabState*>(state_of(widget, kTabMagic));
    return s != nullptr ? s->selected : -1;
}

alg_widget ALG_CALL algui_tab_page(alg_widget widget, int32_t index) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == 0 || index < 0 || index >= static_cast<int32_t>(s->pages.size())) return 0;
    return s->pages[static_cast<size_t>(index)];
}

void ALG_CALL algui_tab_set_selected(alg_widget widget, int32_t index) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return;
    if (index < 0 || index >= static_cast<int32_t>(s->titles.size())) return;
    tab_select(widget, *s, index, /*fire_callback=*/false);
}

void ALG_CALL algui_tab_on_change(alg_widget widget, algui_tab_change_fn fn, void* user) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return;
    s->on_change = fn;
    s->change_user = user;
}

void ALG_CALL algui_tab_on_changing(alg_widget widget, algui_tab_changing_fn fn, void* user) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return;
    s->on_changing = fn;
    s->changing_user = user;
}

void ALG_CALL algui_tab_on_closing(alg_widget widget, algui_tab_closing_fn fn, void* user) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return;
    s->on_closing = fn;
    s->closing_user = user;
}

void ALG_CALL algui_tab_on_context(alg_widget widget, algui_tab_context_fn fn, void* user) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return;
    s->on_context = fn;
    s->context_user = user;
}

int32_t ALG_CALL algui_tab_move_page(alg_widget widget, int32_t from_index, int32_t to_index) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return 0;
    return tab_move_page_internal(widget, *s, from_index, to_index, /*fire_cb=*/false);
}

void ALG_CALL algui_tab_on_reorder(alg_widget widget, algui_tab_reorder_fn fn, void* user) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return;
    s->on_reorder = fn;
    s->reorder_user = user;
}

void ALG_CALL algui_tab_set_page_icon(alg_widget widget, int32_t index, alg_image image) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->icons.size())) return;
    s->icons[static_cast<size_t>(index)] = image;
    tab_layout(widget, *s);
    alg_widget_invalidate(widget);
}

alg_image ALG_CALL algui_tab_page_icon(alg_widget widget, int32_t index) {
    const auto* s = static_cast<const TabState*>(state_of(widget, kTabMagic));
    if (s == 0 || index < 0 || index >= static_cast<int32_t>(s->icons.size())) return 0;
    return s->icons[static_cast<size_t>(index)];
}

void ALG_CALL algui_tab_set_page_flags(alg_widget widget, int32_t index, uint32_t flags) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->item_flags.size())) return;
    s->item_flags[static_cast<size_t>(index)] = flags;
    if (index == s->selected && !tab_is_selectable(*s, index)) {
        const int32_t fallback = tab_step_selectable(*s, index, +1);
        s->selected = fallback;
        s->pill_w = 0.0f;
        s->animating = 0;
        s->anim = 1.0f;
    }
    tab_settle(widget, *s);
    alg_widget_invalidate(widget);
}

uint32_t ALG_CALL algui_tab_page_flags(alg_widget widget, int32_t index) {
    const auto* s = static_cast<const TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->item_flags.size())) return 0u;
    return s->item_flags[static_cast<size_t>(index)];
}

void ALG_CALL algui_tab_set_page_data(alg_widget widget, int32_t index, void* data) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->item_data.size())) return;
    s->item_data[static_cast<size_t>(index)] = data;
}

void* ALG_CALL algui_tab_page_data(alg_widget widget, int32_t index) {
    const auto* s = static_cast<const TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->item_data.size())) return nullptr;
    return s->item_data[static_cast<size_t>(index)];
}

void ALG_CALL algui_tab_scroll_to(alg_widget widget, int32_t index) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return;
    tab_ensure_visible(widget, *s, index);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_tab_first_visible(alg_widget widget) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return 0;
    tab_layout(widget, *s);
    return s->first_visible;
}

int32_t ALG_CALL algui_tab_scroll_button_rect(alg_widget widget, int32_t which, alg_rect* out_rect) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || out_rect == nullptr) return 0;
    tab_layout(widget, *s);
    if (!s->has_scroll_arrows) return 0;
    if (which == 0) {
        *out_rect = s->scroll_prev_rect;
        return 1;
    }
    if (which == 1) {
        *out_rect = s->scroll_next_rect;
        return 1;
    }
    return 0;
}

int32_t ALG_CALL algui_tab_row_count(alg_widget widget) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return 0;
    tab_layout(widget, *s);
    return s->rows;
}

int32_t ALG_CALL algui_tab_strip_rect(alg_widget widget, alg_rect* out_rect) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || out_rect == nullptr) return 0;
    tab_layout(widget, *s);
    *out_rect = s->strip;
    return s->strip.w > 0.0f && s->strip.h > 0.0f ? 1 : 0;
}

int32_t ALG_CALL algui_tab_hit_test(alg_widget widget, float x, float y, uint32_t* out_flags) {
    if (out_flags != nullptr) *out_flags = ALGUI_TCHT_NOWHERE;
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return -1;
    tab_layout(widget, *s);
    const int32_t arrow = tab_arrow_at(widget, *s, x, y);
    if (arrow == 0) {
        if (out_flags != nullptr) *out_flags = ALGUI_TCHT_ONSCROLLPREV;
        return -1;
    }
    if (arrow == 1) {
        if (out_flags != nullptr) *out_flags = ALGUI_TCHT_ONSCROLLNEXT;
        return -1;
    }
    const int32_t cx = algui_tab_close_hit(widget, x, y);
    if (cx >= 0) {
        if (out_flags != nullptr) *out_flags = ALGUI_TCHT_ONITEMCLOSE;
        return cx;
    }
    const int32_t hit = tab_index_at(widget, *s, x, y);
    if (hit >= 0) {
        const alg_rect body = alg_widget_get_bounds(widget);
        alg_rect icon_r{};
        if (tab_icon_rect_win(widget, *s, hit, &icon_r) &&
            tab_hit(x + body.x, y + body.y, icon_r)) {
            if (out_flags != nullptr) *out_flags = ALGUI_TCHT_ONITEMICON;
        } else if (out_flags != nullptr) {
            *out_flags = ALGUI_TCHT_ONITEMLABEL;
        }
        return hit;
    }
    return -1;
}

const char* ALG_CALL algui_tab_page_title(alg_widget widget, int32_t index) {
    const auto* s = static_cast<const TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->titles.size())) return "";
    return s->titles[static_cast<size_t>(index)].c_str();
}

void ALG_CALL algui_tab_set_page_title(alg_widget widget, int32_t index, const char* title_utf8) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->titles.size())) return;
    s->titles[static_cast<size_t>(index)] = title_utf8 != nullptr ? title_utf8 : "";
    tab_layout(widget, *s);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_tab_tab_rect(alg_widget widget, int32_t index, alg_rect* out_rect) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || out_rect == nullptr) return 0;
    tab_layout(widget, *s);
    if (index < 0 || index >= static_cast<int32_t>(s->rects.size())) return 0;
    *out_rect = s->rects[static_cast<size_t>(index)];
    return 1;
}

int32_t ALG_CALL algui_tab_page_rect(alg_widget widget, int32_t index, alg_rect* out_rect) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr || out_rect == nullptr) return 0;
    if (index < 0 || index >= static_cast<int32_t>(s->pages.size())) return 0;
    tab_layout(widget, *s);
    *out_rect = s->content;
    return s->content.w > 0.0f && s->content.h > 0.0f ? 1 : 0;
}

float ALG_CALL algui_tab_strip_height(alg_widget widget) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return 0.0f;
    tab_layout(widget, *s);
    return s->strip.h;
}

void ALG_CALL algui_tab_set_anim_ms(alg_widget widget, float ms) {
    auto* s = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (s == nullptr) return;
    s->anim_ms = ms;
    if (ms <= 0.0f && s->animating) {
        s->animating = 0;
        s->anim = 1.0f;
        s->pill_x = s->to_x;
        s->pill_y = s->to_y;
        s->pill_w = s->to_w;
        s->pill_h = s->to_h;
        alg_widget_invalidate(widget);
    }
}

float ALG_CALL algui_tab_anim(alg_widget widget) {
    const auto* s = static_cast<const TabState*>(state_of(widget, kTabMagic));
    return s != nullptr ? s->anim : 1.0f;
}

int32_t algui_tab_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_TAB;
    cls.user_data_size = static_cast<uint32_t>(sizeof(TabState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &tab_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

int32_t algui_tab_settle_self(alg_widget widget) {
    auto* state = static_cast<TabState*>(state_of(widget, kTabMagic));
    if (state == nullptr) return 0;
    tab_settle(widget, *state);
    return 1;
}

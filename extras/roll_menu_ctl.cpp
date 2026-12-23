#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"
#include "shared/viewport.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <new>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kRollMenuMagic = 0x524F4C4Du; // 'ROLM'

constexpr alg_color kRollBg           {248, 250, 252, 255};
constexpr alg_color kRollBorder       {216, 224, 236, 255};
constexpr alg_color kRollHeaderBg     {241, 245, 250, 255};
constexpr alg_color kRollHeaderHover  {230, 238, 248, 255};
constexpr alg_color kRollHeaderPress  {219, 231, 246, 255};
constexpr alg_color kRollHeaderText   {30,  41,  59,  255};
constexpr alg_color kRollItemBg       {255, 255, 255, 255};
constexpr alg_color kRollItemHover    {238, 244, 252, 255};
constexpr alg_color kRollItemSelected {222, 236, 255, 255};
constexpr alg_color kRollItemText     {51,  65,  85,  255};
constexpr alg_color kRollItemSelText  {29,  78,  216, 255};
constexpr alg_color kRollAccent       {37,  99,  235, 255};
constexpr alg_color kRollIndicator    {100, 116, 139, 255};
constexpr alg_color kRollLine         {226, 232, 240, 255};
constexpr alg_color kRollBadgeBg      {226, 232, 240, 255};
constexpr alg_color kRollBadgeText    {71,  85,  105, 255};
constexpr alg_color kRollBadgeSelBg   {191, 219, 254, 255};
constexpr alg_color kRollBadgeSelText {29,  78,  216, 255};
constexpr alg_color kRollScrollColor  {148, 163, 184, 195};

enum RollHitKind : int32_t {
    kRollHitNone  = 0,
    kRollHitGroup = 1,
    kRollHitItem  = 2,
};

struct RollItem {
    int32_t     id = 0;
    std::string title;
    std::string badge;
    alg_image   icon = 0;
};

struct RollGroup {
    int32_t               id = 0;
    std::string           title;
    int32_t               expanded = 0;
    float                 progress = 0.0f;      // 0..1 动画进度
    float                 header_y = 0.0f;      // 内容/视口空间 Y（按模式定义）
    float                 header_h = 36.0f;
    float                 body_y = 0.0f;        // 展开体起点 Y
    float                 body_full_h = 0.0f;   // 完整内容高 = items.size() * item_h
    float                 body_shown_h = 0.0f;  // 动画后当前显示高度
    float                 inner_scroll = 0.0f;  // Outlook 模式下组内滚动偏移
    std::vector<RollItem> items;
};

struct RollHit {
    int32_t kind = kRollHitNone;
    int32_t group_id = 0;
    int32_t item_id = 0;
    int32_t group_idx = -1;
    int32_t item_idx = -1;
};

struct FocusRow {
    bool    is_group = true;
    int32_t group_id = 0;
    int32_t item_id = 0;
    int32_t group_idx = -1;
    int32_t item_idx = -1;
};

struct RollMenuState {
    uint32_t                 magic = kRollMenuMagic;
    std::vector<RollGroup>   groups;
    int32_t                  next_group_id = 1;
    int32_t                  next_item_id = 1;

    // 选中项（稳定 ID；0 = 未选中）
    int32_t                  selected_group_id = 0;
    int32_t                  selected_item_id = 0;

    // 键盘焦点游标（稳定 ID，插删其他项不跑偏）
    int32_t                  focus_is_group = 1;
    int32_t                  focus_group_id = 0;
    int32_t                  focus_item_id = 0;
    int32_t                  focused = 0;

    // 悬停 / 按下跟踪
    RollHit                  hover{};
    RollHit                  pressed{};

    // 滚动与动画状态
    algui::extras::Viewport  vp{};
    alg_rect                 vp_bar_local{0.0f, 0.0f, 0.0f, 0.0f};
    float                    total_content_h = 0.0f;
    int32_t                  outlook_scroll_group_idx = -1;
    int32_t                  dragging_group_idx = -1;
    int32_t                  animating = 0;

    // 三类独立回调
    algui_roll_group_fn      on_group_change = nullptr;
    void*                    group_user = nullptr;
    algui_roll_item_fn       on_item_select = nullptr;
    void*                    select_user = nullptr;
    algui_roll_item_fn       on_item_click = nullptr;
    void*                    click_user = nullptr;
};

RollMenuState* roll_of(alg_widget widget) {
    return static_cast<RollMenuState*>(state_of(widget, kRollMenuMagic));
}

float roll_header_h(alg_widget self) {
    const float h = style_num(self, ALGUI_STYLE_ROLL_HEADER_H, 36.0f);
    return h >= 18.0f ? h : 18.0f;
}

float roll_item_h(alg_widget self) {
    const float h = style_num(self, ALGUI_STYLE_ROLL_ITEM_H, 32.0f);
    return h >= 18.0f ? h : 18.0f;
}

float roll_anim_ms(alg_widget self) {
    return style_num(self, ALGUI_STYLE_ROLL_ANIM_MS, 220.0f);
}

bool roll_is_single_expand(alg_widget self) {
    return style_num(self, ALGUI_STYLE_ROLL_SINGLE_EXPAND, 0.0f) > 0.5f;
}

int32_t roll_get_layout_mode(alg_widget self) {
    const int32_t m = static_cast<int32_t>(
        style_num(self, ALGUI_STYLE_ROLL_LAYOUT_MODE, static_cast<float>(ALGUI_ROLL_LAYOUT_NORMAL)) + 0.5f);
    return m == ALGUI_ROLL_LAYOUT_OUTLOOK ? ALGUI_ROLL_LAYOUT_OUTLOOK : ALGUI_ROLL_LAYOUT_NORMAL;
}

int32_t roll_find_group_index(const RollMenuState& s, int32_t group_id) {
    if (group_id <= 0) return -1;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        if (s.groups[i].id == group_id) return static_cast<int32_t>(i);
    }
    return -1;
}

bool roll_find_item(const RollMenuState& s, int32_t group_id_hint, int32_t item_id,
                    int32_t* out_gidx, int32_t* out_iidx) {
    if (item_id <= 0) return false;
    if (group_id_hint > 0) {
        const int32_t gi = roll_find_group_index(s, group_id_hint);
        if (gi < 0) return false;
        const auto& items = s.groups[static_cast<size_t>(gi)].items;
        for (size_t j = 0; j < items.size(); ++j) {
            if (items[j].id == item_id) {
                if (out_gidx) *out_gidx = gi;
                if (out_iidx) *out_iidx = static_cast<int32_t>(j);
                return true;
            }
        }
        return false;
    }
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const auto& items = s.groups[i].items;
        for (size_t j = 0; j < items.size(); ++j) {
            if (items[j].id == item_id) {
                if (out_gidx) *out_gidx = static_cast<int32_t>(i);
                if (out_iidx) *out_iidx = static_cast<int32_t>(j);
                return true;
            }
        }
    }
    return false;
}

/// 统一几何与视口结算：绘制、命中、滚轮、键盘自动滚动和外部矩形查询全部读这一份真相。
void roll_layout(alg_widget self, RollMenuState& s) {
    const alg_rect body = alg_widget_get_bounds(self);
    const float hh = roll_header_h(self);
    const float ih = roll_item_h(self);
    const int32_t mode = roll_get_layout_mode(self);

    vp_style(self, s.vp);
    s.vp.step = ih;

    if (mode == ALGUI_ROLL_LAYOUT_NORMAL) {
        float y = 0.0f;
        for (auto& g : s.groups) {
            g.header_y = y;
            g.header_h = hh;
            y += hh;
            g.body_y = y;
            g.body_full_h = static_cast<float>(g.items.size()) * ih;
            const float e = clamp_float(alg_easing_eval(ALG_EASE_IN_OUT_CUBIC, g.progress),
                                        0.0f, 1.0f);
            g.body_shown_h = g.body_full_h * e;
            y += g.body_shown_h;
        }
        s.total_content_h = y;
        s.outlook_scroll_group_idx = -1;
        s.vp_bar_local = alg_rect{0.0f, 0.0f, body.w, body.h};
        s.vp.set_view(body.w, body.h);
        s.vp.set_content(body.w, s.total_content_h);
        s.vp.clamp();
        return;
    }

    // 展开面板占满剩余空间。
    const float headers_total = static_cast<float>(s.groups.size()) * hh;
    const float room = std::max(0.0f, body.h - headers_total);
    float sum_e = 0.0f;
    std::vector<float> eased(s.groups.size(), 0.0f);
    for (size_t i = 0; i < s.groups.size(); ++i) {
        eased[i] = clamp_float(alg_easing_eval(ALG_EASE_IN_OUT_CUBIC, s.groups[i].progress),
                               0.0f, 1.0f);
        sum_e += eased[i];
    }
    const float denom = std::max(1.0f, sum_e);

    float y = 0.0f;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        auto& g = s.groups[i];
        g.header_y = y;
        g.header_h = hh;
        y += hh;
        g.body_y = y;
        g.body_full_h = static_cast<float>(g.items.size()) * ih;
        g.body_shown_h = room * (eased[i] / denom);
        const float max_in = std::max(0.0f, g.body_full_h - g.body_shown_h);
        g.inner_scroll = clamp_float(g.inner_scroll, 0.0f, max_in);
        y += g.body_shown_h;
    }
    s.total_content_h = y;

    // 选定当前挂接 Viewport 滚动条的展开组
    int32_t active_idx = -1;
    auto usable = [&](int32_t idx) -> bool {
        return idx >= 0 && idx < static_cast<int32_t>(s.groups.size()) &&
               s.groups[static_cast<size_t>(idx)].body_shown_h > 0.5f;
    };
    if (s.vp.dragging && usable(s.dragging_group_idx)) {
        active_idx = s.dragging_group_idx;
    } else if (usable(s.outlook_scroll_group_idx) &&
               s.groups[static_cast<size_t>(s.outlook_scroll_group_idx)].expanded != 0) {
        active_idx = s.outlook_scroll_group_idx;
    }
    if (active_idx < 0 && s.selected_group_id > 0) {
        const int32_t sg = roll_find_group_index(s, s.selected_group_id);
        if (usable(sg) && s.groups[static_cast<size_t>(sg)].expanded != 0) active_idx = sg;
    }
    if (active_idx < 0) {
        for (size_t i = 0; i < s.groups.size(); ++i) {
            if (s.groups[i].expanded != 0 && s.groups[i].body_shown_h > 0.5f) {
                active_idx = static_cast<int32_t>(i);
                break;
            }
        }
    }
    if (active_idx < 0) {
        for (size_t i = 0; i < s.groups.size(); ++i) {
            if (s.groups[i].body_shown_h > 0.5f) {
                active_idx = static_cast<int32_t>(i);
                break;
            }
        }
    }

    s.outlook_scroll_group_idx = active_idx;
    if (active_idx >= 0) {
        auto& ag = s.groups[static_cast<size_t>(active_idx)];
        s.vp_bar_local = alg_rect{0.0f, ag.body_y, body.w, ag.body_shown_h};
        s.vp.set_view(body.w, ag.body_shown_h);
        s.vp.set_content(body.w, ag.body_full_h);
        s.vp.y = ag.inner_scroll;
        s.vp.clamp();
        ag.inner_scroll = s.vp.y;
    } else {
        s.vp_bar_local = alg_rect{0.0f, 0.0f, body.w, body.h};
        s.vp.set_view(body.w, body.h);
        s.vp.set_content(body.w, headers_total);
        s.vp.y = 0.0f;
        s.vp.clamp();
    }
}

void roll_sync_outlook_scroll_from_vp(RollMenuState& s) {
    if (s.outlook_scroll_group_idx >= 0 &&
        s.outlook_scroll_group_idx < static_cast<int32_t>(s.groups.size())) {
        s.groups[static_cast<size_t>(s.outlook_scroll_group_idx)].inner_scroll = s.vp.y;
    }
}

/// 命中测试（控件局部坐标）。调用前需已 roll_layout。
RollHit roll_hit_test(alg_widget self, const RollMenuState& s, float lx, float ly) {
    RollHit hit{};
    const alg_rect body = alg_widget_get_bounds(self);
    if (lx < 0.0f || lx > body.w || ly < 0.0f || ly > body.h) return hit;

    const float ih = roll_item_h(self);
    const int32_t mode = roll_get_layout_mode(self);

    if (mode == ALGUI_ROLL_LAYOUT_NORMAL) {
        const float cy = ly + s.vp.y;
        for (size_t i = 0; i < s.groups.size(); ++i) {
            const auto& g = s.groups[i];
            if (cy >= g.header_y && cy < g.header_y + g.header_h) {
                hit.kind = kRollHitGroup;
                hit.group_id = g.id;
                hit.group_idx = static_cast<int32_t>(i);
                return hit;
            }
            if (g.body_shown_h > 0.5f && cy >= g.body_y && cy < g.body_y + g.body_shown_h) {
                const float rel = cy - g.body_y;
                const int32_t j = static_cast<int32_t>(std::floor(rel / ih));
                if (j >= 0 && j < static_cast<int32_t>(g.items.size())) {
                    hit.kind = kRollHitItem;
                    hit.group_id = g.id;
                    hit.item_id = g.items[static_cast<size_t>(j)].id;
                    hit.group_idx = static_cast<int32_t>(i);
                    hit.item_idx = j;
                }
                return hit;
            }
        }
        return hit;
    }

    // Outlook 模式
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const auto& g = s.groups[i];
        if (ly >= g.header_y && ly < g.header_y + g.header_h) {
            hit.kind = kRollHitGroup;
            hit.group_id = g.id;
            hit.group_idx = static_cast<int32_t>(i);
            return hit;
        }
        if (g.body_shown_h > 0.5f && ly >= g.body_y && ly < g.body_y + g.body_shown_h) {
            const float rel = (ly - g.body_y) + g.inner_scroll;
            const int32_t j = static_cast<int32_t>(std::floor(rel / ih));
            if (j >= 0 && j < static_cast<int32_t>(g.items.size())) {
                hit.kind = kRollHitItem;
                hit.group_id = g.id;
                hit.item_id = g.items[static_cast<size_t>(j)].id;
                hit.group_idx = static_cast<int32_t>(i);
                hit.item_idx = j;
            }
            return hit;
        }
    }
    return hit;
}

bool roll_hits_equal(const RollHit& a, const RollHit& b) {
    return a.kind == b.kind && a.group_id == b.group_id && a.item_id == b.item_id;
}

/// 构建当前可见可聚焦行列表（全部组头 + 所有展开组的菜单项）
void roll_build_focus_rows(const RollMenuState& s, std::vector<FocusRow>& out) {
    out.clear();
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const auto& g = s.groups[i];
        out.push_back(FocusRow{true, g.id, 0, static_cast<int32_t>(i), -1});
        if (g.expanded != 0) {
            for (size_t j = 0; j < g.items.size(); ++j) {
                out.push_back(FocusRow{false, g.id, g.items[j].id,
                                       static_cast<int32_t>(i), static_cast<int32_t>(j)});
            }
        }
    }
}

int32_t roll_find_focus_row(const RollMenuState& s, const std::vector<FocusRow>& rows) {
    for (size_t i = 0; i < rows.size(); ++i) {
        if (s.focus_is_group != 0) {
            if (rows[i].is_group && rows[i].group_id == s.focus_group_id) {
                return static_cast<int32_t>(i);
            }
        } else {
            if (!rows[i].is_group && rows[i].item_id == s.focus_item_id) {
                return static_cast<int32_t>(i);
            }
        }
    }
    // 若原焦点项被折叠或删除，优先退回当前选中项，否则退回原分组头
    if (s.selected_item_id > 0) {
        for (size_t i = 0; i < rows.size(); ++i) {
            if (!rows[i].is_group && rows[i].item_id == s.selected_item_id) {
                return static_cast<int32_t>(i);
            }
        }
    }
    if (s.focus_group_id > 0) {
        for (size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].is_group && rows[i].group_id == s.focus_group_id) {
                return static_cast<int32_t>(i);
            }
        }
    }
    return rows.empty() ? -1 : 0;
}

void roll_set_focus_row(RollMenuState& s, const FocusRow& r) {
    s.focus_is_group = r.is_group ? 1 : 0;
    s.focus_group_id = r.group_id;
    s.focus_item_id = r.is_group ? 0 : r.item_id;
}

/// 将指定行自动滚动进可见视口
void roll_ensure_row_visible(alg_widget self, RollMenuState& s, const FocusRow& r) {
    roll_layout(self, s);
    const alg_rect body = alg_widget_get_bounds(self);
    if (body.h <= 0.0f) return;
    if (r.group_idx < 0 || r.group_idx >= static_cast<int32_t>(s.groups.size())) return;

    const float ih = roll_item_h(self);
    const int32_t mode = roll_get_layout_mode(self);
    auto& g = s.groups[static_cast<size_t>(r.group_idx)];

    if (mode == ALGUI_ROLL_LAYOUT_NORMAL) {
        float top = g.header_y;
        float bottom = g.header_y + g.header_h;
        if (!r.is_group && r.item_idx >= 0) {
            top = g.body_y + static_cast<float>(r.item_idx) * ih;
            bottom = top + ih;
        }
        float want = s.vp.y;
        if (top < want) want = top;
        else if (bottom > want + body.h) want = bottom - body.h;
        s.vp.y = want;
        s.vp.clamp();
        s.vp.poke();
        return;
    }

    // Outlook 模式：组头恒在视口内；组内项滚动 g.inner_scroll
    if (!r.is_group && r.item_idx >= 0 && g.body_shown_h > 0.5f) {
        const float top = static_cast<float>(r.item_idx) * ih;
        const float bottom = top + ih;
        float want = g.inner_scroll;
        if (top < want) want = top;
        else if (bottom > want + g.body_shown_h) want = bottom - g.body_shown_h;
        const float max_in = std::max(0.0f, g.body_full_h - g.body_shown_h);
        g.inner_scroll = clamp_float(want, 0.0f, max_in);
        s.outlook_scroll_group_idx = r.group_idx;
        s.vp.y = g.inner_scroll;
        s.vp.clamp();
        s.vp.poke();
    }
}

void roll_arm_animation(alg_widget self, RollMenuState& s) {
    bool needs = false;
    for (const auto& g : s.groups) {
        if (g.progress != static_cast<float>(g.expanded)) {
            needs = true;
            break;
        }
    }
    if (needs) {
        s.animating = 1;
        alg_widget_request_frame(self, 8.0f);
    }
}

/// 切换单个分组的展开/收起状态（支持 single-expand 自动收起其它组，并逐个触发 on_group_change）
bool roll_set_group_expanded_impl(alg_widget self, RollMenuState& s, int32_t group_id,
                                  int32_t want_expanded, bool animate) {
    const int32_t idx = roll_find_group_index(s, group_id);
    if (idx < 0) return false;
    const int32_t target = want_expanded != 0 ? 1 : 0;
    const float anim_ms = animate ? roll_anim_ms(self) : 0.0f;

    std::vector<std::pair<int32_t, int32_t>> changes;
    if (target != 0 && roll_is_single_expand(self)) {
        for (size_t i = 0; i < s.groups.size(); ++i) {
            if (static_cast<int32_t>(i) == idx) continue;
            if (s.groups[i].expanded != 0) {
                s.groups[i].expanded = 0;
                if (anim_ms <= 1.0f) s.groups[i].progress = 0.0f;
                changes.emplace_back(s.groups[i].id, 0);
            }
        }
    }

    auto& g = s.groups[static_cast<size_t>(idx)];
    if (g.expanded != target) {
        g.expanded = target;
        if (anim_ms <= 1.0f) g.progress = static_cast<float>(target);
        changes.emplace_back(g.id, target);
    } else if (anim_ms <= 1.0f && g.progress != static_cast<float>(target)) {
        g.progress = static_cast<float>(target);
    }

    if (target != 0 && roll_get_layout_mode(self) == ALGUI_ROLL_LAYOUT_OUTLOOK) {
        s.outlook_scroll_group_idx = idx;
    }

    roll_layout(self, s);
    if (anim_ms > 1.0f) {
        roll_arm_animation(self, s);
    }
    alg_widget_invalidate(self);

    for (const auto& ch : changes) {
        auto* cur = roll_of(self);
        if (cur == nullptr) break;
        if (cur->on_group_change != nullptr) {
            cur->on_group_change(self, ch.first, ch.second, cur->group_user);
        }
    }
    return true;
}

/// 选中/点击菜单项的唯一真相入口：
/// - fire_click == false（程序设置）：仅状态变化时发 on_item_select，绝不发 on_item_click。
/// - fire_click == true （用户点击/回车）：状态变化时发 on_item_select，之后必定发 on_item_click
/// （重复点击已选中项也会触发 on_item_click，但不重复发 on_item_select）。
void roll_activate_item(alg_widget self, RollMenuState& s, int32_t group_id, int32_t item_id,
                        bool fire_click) {
    const bool changed = (s.selected_group_id != group_id || s.selected_item_id != item_id);
    s.selected_group_id = group_id;
    s.selected_item_id = item_id;
    if (item_id > 0) {
        s.focus_is_group = 0;
        s.focus_group_id = group_id;
        s.focus_item_id = item_id;
    }
    alg_widget_invalidate(self);

    if (changed) {
        auto* cur = roll_of(self);
        if (cur != nullptr && cur->on_item_select != nullptr) {
            cur->on_item_select(self, group_id, item_id, cur->select_user);
        }
    }
    if (fire_click && item_id > 0) {
        auto* cur = roll_of(self);
        if (cur != nullptr && cur->on_item_click != nullptr) {
            cur->on_item_click(self, group_id, item_id, cur->click_user);
        }
    }
}

void roll_paint(alg_widget self, RollMenuState& s, alg_canvas* canvas) {
    if (canvas == nullptr) return;

    // 若进度尚未落定且未启动动画定时，补起跳一次
    if (s.animating == 0) {
        roll_arm_animation(self, s);
    }
    roll_layout(self, s);

    const alg_rect body = alg_widget_get_bounds(self);
    if (body.w <= 0.0f || body.h <= 0.0f) return;

    const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 6.0f);
    const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kRollBg,
                                                ALG_STYLE_ANY_STATE);
    const alg_color border = alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR, kRollBorder,
                                                    ALG_STYLE_ANY_STATE);
    const float border_w = style_num(self, ALG_STYLE_BORDER_WIDTH, 1.0f);

    if (bg.a > 0) {
        if (radius > 0.5f) alg_canvas_fill_round_rect(canvas, &body, radius, bg);
        else alg_canvas_fill_rect(canvas, &body, bg);
    }

    const alg_color hdr_bg = alg_widget_style_color(self, ALGUI_STYLE_ROLL_HEADER_BG,
                                                    kRollHeaderBg, ALG_STYLE_ANY_STATE);
    const alg_color hdr_hover = alg_widget_style_color(self, ALGUI_STYLE_ROLL_HEADER_HOVER,
                                                       kRollHeaderHover, ALG_STYLE_ANY_STATE);
    const alg_color hdr_text = alg_widget_style_color(self, ALGUI_STYLE_ROLL_HEADER_TEXT,
                                                      kRollHeaderText, ALG_STYLE_ANY_STATE);
    const alg_color item_bg = alg_widget_style_color(self, ALGUI_STYLE_ROLL_ITEM_BG,
                                                     kRollItemBg, ALG_STYLE_ANY_STATE);
    const alg_color item_hover = alg_widget_style_color(self, ALGUI_STYLE_ROLL_ITEM_HOVER,
                                                        kRollItemHover, ALG_STYLE_ANY_STATE);
    const alg_color item_sel = alg_widget_style_color(self, ALGUI_STYLE_ROLL_ITEM_SELECTED,
                                                      kRollItemSelected, ALG_STYLE_ANY_STATE);
    const alg_color item_text = alg_widget_style_color(self, ALGUI_STYLE_ROLL_ITEM_TEXT,
                                                       kRollItemText, ALG_STYLE_ANY_STATE);
    const alg_color item_sel_text = alg_widget_style_color(self, ALGUI_STYLE_ROLL_ITEM_SEL_TEXT,
                                                           kRollItemSelText, ALG_STYLE_ANY_STATE);
    const alg_color accent = alg_widget_style_color(self, ALGUI_STYLE_ROLL_ACCENT,
                                                    kRollAccent, ALG_STYLE_ANY_STATE);
    const alg_color ind_c = alg_widget_style_color(self, ALGUI_STYLE_ROLL_INDICATOR,
                                                   kRollIndicator, ALG_STYLE_ANY_STATE);
    const alg_color line_c = alg_widget_style_color(self, ALGUI_STYLE_ROLL_LINE_COLOR,
                                                    kRollLine, ALG_STYLE_ANY_STATE);
    const alg_color badge_bg = alg_widget_style_color(self, ALGUI_STYLE_ROLL_BADGE_BG,
                                                      kRollBadgeBg, ALG_STYLE_ANY_STATE);
    const alg_color badge_text = alg_widget_style_color(self, ALGUI_STYLE_ROLL_BADGE_TEXT,
                                                        kRollBadgeText, ALG_STYLE_ANY_STATE);

    const float ih = roll_item_h(self);
    const float indent = style_num(self, ALGUI_STYLE_ROLL_INDENT, 26.0f);
    const float pad_x = style_num(self, ALG_STYLE_PADDING_X, 12.0f);
    const int32_t mode = roll_get_layout_mode(self);
    const float v_scroll = (mode == ALGUI_ROLL_LAYOUT_NORMAL) ? s.vp.y : 0.0f;
    const float gutter = s.vp.needs_v() ? (s.vp.bar_w + s.vp.pad * 2.0f + 4.0f) : 0.0f;

    alg_canvas_push_clip_rect(canvas, &body);

    for (size_t i = 0; i < s.groups.size(); ++i) {
        const auto& g = s.groups[i];
        const float hy_local = g.header_y - v_scroll;
        const float by_local = g.body_y - v_scroll;

        // 1. 绘制分组头
        if (hy_local + g.header_h >= 0.0f && hy_local <= body.h) {
            const alg_rect head_win{body.x, body.y + hy_local, body.w, g.header_h};
            const bool is_hot = (s.hover.kind == kRollHitGroup && s.hover.group_id == g.id);
            const bool is_press = (s.pressed.kind == kRollHitGroup && s.pressed.group_id == g.id);
            alg_color hbg = hdr_bg;
            if (is_press) hbg = kRollHeaderPress;
            else if (is_hot) hbg = hdr_hover;
            if (hbg.a > 0) alg_canvas_fill_rect(canvas, &head_win, hbg);

            // 左侧展开/收起折线箭头（展开朝下 ∨，收起朝右 ›）
            const float chev_cx = body.x + pad_x + 5.0f;
            const float chev_cy = head_win.y + g.header_h * 0.5f;
            const int32_t chev_dir = (g.progress >= 0.5f) ? 3 : 1;
            const alg_color chev_col = (g.expanded != 0) ? accent : ind_c;
            draw_fluent_chevron(canvas, chev_cx, chev_cy, chev_dir, 4.2f, 1.4f, chev_col);

            // 右侧分组项数小徽章
            char count_buf[16];
            std::snprintf(count_buf, sizeof(count_buf), "%d", static_cast<int>(g.items.size()));
            const float pill_w = g.items.size() >= 10 ? 24.0f : 20.0f;
            const float pill_h = 16.0f;
            const float right_pad = pad_x + (mode == ALGUI_ROLL_LAYOUT_NORMAL ? gutter : 0.0f);
            const alg_rect pill_rc{
                body.x + body.w - right_pad - pill_w,
                head_win.y + (g.header_h - pill_h) * 0.5f,
                pill_w, pill_h
            };
            if (pill_rc.x > body.x + pad_x + 24.0f) {
                const alg_color pbg = g.expanded != 0 ? kRollBadgeSelBg : badge_bg;
                const alg_color ptx = g.expanded != 0 ? kRollBadgeSelText : badge_text;
                alg_canvas_fill_round_rect(canvas, &pill_rc, pill_h * 0.5f, pbg);
                alg_canvas_draw_text_sized(canvas, self, count_buf, &pill_rc, ptx,
                                           ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 10.0f);
            }

            // 分组标题（半粗 600，与菜单项正文形成清晰层级）
            const float title_x = body.x + pad_x + 17.0f;
            const float title_r = pill_rc.x - 6.0f;
            if (title_r > title_x && !g.title.empty()) {
                const alg_rect title_rc{title_x, head_win.y, title_r - title_x, g.header_h};
                alg_canvas_draw_text_weighted(canvas, self, g.title.c_str(), &title_rc, hdr_text,
                                              ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 600);
            }

            // 分组头底部细分隔线
            if (line_c.a > 0) {
                const alg_rect ln{body.x, head_win.y + g.header_h - 1.0f, body.w, 1.0f};
                alg_canvas_fill_rect(canvas, &ln, line_c);
            }

            // 键盘焦点框（焦点停在组头上时）
            if (s.focused != 0 && s.focus_is_group != 0 && s.focus_group_id == g.id) {
                const alg_rect ring{body.x + 2.0f, head_win.y + 2.0f,
                                    std::max(0.0f, body.w - 4.0f - (mode == ALGUI_ROLL_LAYOUT_NORMAL ? gutter : 0.0f)),
                                    std::max(0.0f, g.header_h - 4.0f)};
                const alg_color fc{accent.r, accent.g, accent.b, 210};
                alg_canvas_stroke_round_rect(canvas, &ring, 4.0f, fc, 1.5f);
            }
        }

        // 2. 绘制展开的菜单项体（严格裁剪在 body_shown_h 内，形成卷帘滑展视觉）
        if (g.body_shown_h > 0.5f && by_local + g.body_shown_h >= 0.0f && by_local <= body.h) {
            const alg_rect body_win{body.x, body.y + by_local, body.w, g.body_shown_h};
            if (item_bg.a > 0) {
                alg_canvas_fill_rect(canvas, &body_win, item_bg);
            }

            alg_canvas_push_clip_rect(canvas, &body_win);
            const float inner_off = (mode == ALGUI_ROLL_LAYOUT_OUTLOOK) ? g.inner_scroll : 0.0f;
            const bool group_has_bar = (mode == ALGUI_ROLL_LAYOUT_OUTLOOK)
                ? (static_cast<int32_t>(i) == s.outlook_scroll_group_idx && s.vp.needs_v())
                : s.vp.needs_v();
            const float row_gutter = group_has_bar ? gutter : 0.0f;

            for (size_t j = 0; j < g.items.size(); ++j) {
                const auto& it = g.items[j];
                const float iy_win = body_win.y + static_cast<float>(j) * ih - inner_off;
                if (iy_win + ih < body_win.y || iy_win > body_win.y + body_win.h) continue;
                if (iy_win + ih < body.y || iy_win > body.y + body.h) continue;

                const bool is_sel = (s.selected_group_id == g.id && s.selected_item_id == it.id);
                const bool is_hot = (s.hover.kind == kRollHitItem && s.hover.item_id == it.id);
                const bool is_press = (s.pressed.kind == kRollHitItem && s.pressed.item_id == it.id);

                const alg_rect pill{body.x + 5.0f, iy_win + 2.0f,
                                    std::max(0.0f, body.w - 10.0f - row_gutter),
                                    std::max(0.0f, ih - 4.0f)};

                if (is_sel) {
                    alg_canvas_fill_round_rect(canvas, &pill, 5.0f, item_sel);
                    // 左侧 3px 主题指示条
                    const alg_rect bar{body.x + 5.0f, iy_win + 6.0f, 3.0f, std::max(4.0f, ih - 12.0f)};
                    alg_canvas_fill_round_rect(canvas, &bar, 1.5f, accent);
                } else if (is_press || is_hot) {
                    alg_canvas_fill_round_rect(canvas, &pill, 5.0f, item_hover);
                }

                float text_x = body.x + indent;
                if (it.icon != 0) {
                    const float side = std::min(16.0f, ih - 8.0f);
                    const alg_rect irc{text_x, iy_win + (ih - side) * 0.5f, side, side};
                    alg_canvas_draw_image(canvas, it.icon, &irc, 255);
                    text_x += side + 6.0f;
                }

                float text_right = body.x + body.w - pad_x - row_gutter;
                if (!it.badge.empty()) {
                    const alg_size bsz = alg_canvas_measure_text(canvas, self, it.badge.c_str(), 120.0f);
                    const float bw = std::max(20.0f, bsz.w + 10.0f);
                    const float bh = 16.0f;
                    const alg_rect brc{text_right - bw, iy_win + (ih - bh) * 0.5f, bw, bh};
                    if (brc.x > text_x + 24.0f) {
                        alg_canvas_fill_round_rect(canvas, &brc, bh * 0.5f,
                                                   is_sel ? kRollBadgeSelBg : badge_bg);
                        alg_canvas_draw_text_sized(canvas, self, it.badge.c_str(), &brc,
                                                   is_sel ? kRollBadgeSelText : badge_text,
                                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 10.0f);
                        text_right = brc.x - 6.0f;
                    }
                }

                if (!it.title.empty() && text_right > text_x) {
                    const alg_rect trc{text_x, iy_win, text_right - text_x, ih};
                    if (is_sel) {
                        alg_canvas_draw_text_weighted(canvas, self, it.title.c_str(), &trc,
                                                      item_sel_text, ALG_ALIGN_LEFT,
                                                      ALG_VALIGN_MIDDLE, 600);
                    } else {
                        alg_canvas_draw_text(canvas, self, it.title.c_str(), &trc, item_text,
                                             ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                    }
                }

                // 键盘焦点框（焦点停在菜单项上时）
                if (s.focused != 0 && s.focus_is_group == 0 && s.focus_item_id == it.id) {
                    const alg_color fc{accent.r, accent.g, accent.b, 210};
                    alg_canvas_stroke_round_rect(canvas, &pill, 5.0f, fc, 1.5f);
                }
            }

            alg_canvas_pop_clip(canvas);

            // 展开体底部分隔线
            if (line_c.a > 0 && i + 1 < s.groups.size()) {
                const alg_rect ln{body.x, body_win.y + body_win.h - 1.0f, body.w, 1.0f};
                alg_canvas_fill_rect(canvas, &ln, line_c);
            }
        }
    }

    // 3. 复用共享 Viewport 绘制滚动条
    if (s.vp.needs_v()) {
        const alg_rect bar_win{body.x + s.vp_bar_local.x, body.y + s.vp_bar_local.y,
                               s.vp_bar_local.w, s.vp_bar_local.h};
        const alg_color sb_col = alg_widget_style_color(self, ALGUI_STYLE_SCROLLBAR_COLOR,
                                                        kRollScrollColor, ALG_STYLE_ANY_STATE);
        s.vp.paint_bar(canvas, true, bar_win, sb_col);
    }

    alg_canvas_pop_clip(canvas);

    if (border_w > 0.0f && border.a > 0 && body.w > border_w && body.h > border_w) {
        const float half = border_w * 0.5f;
        const alg_rect sr{body.x + half, body.y + half, body.w - border_w, body.h - border_w};
        if (radius > 0.5f) alg_canvas_stroke_round_rect(canvas, &sr, radius, border, border_w);
        else alg_canvas_stroke_rect(canvas, &sr, border, border_w);
    }
}

int32_t ALG_CALL roll_menu_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    if (event == ALG_WE_INIT) {
        void* raw = alg_widget_user_data(self);
        if (raw == nullptr) return 0;
        auto* s = new (raw) RollMenuState();
        s->magic = kRollMenuMagic;
        s->vp.step = 32.0f;
        alg_widget_set_clip_children(self, 1);
        return 1;
    }

    auto* s = roll_of(self);
    if (s == nullptr) return 0;

    switch (event) {
        case ALG_WE_DESTROY:
            s->magic = 0;
            s->~RollMenuState();
            return 1;

        case ALG_WE_RESIZE:
            roll_layout(self, *s);
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_FOCUS_IN: {
            s->focused = 1;
            std::vector<FocusRow> rows;
            roll_build_focus_rows(*s, rows);
            if (!rows.empty()) {
                const int32_t fi = roll_find_focus_row(*s, rows);
                if (fi >= 0) roll_set_focus_row(*s, rows[static_cast<size_t>(fi)]);
            }
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_FOCUS_OUT:
            s->focused = 0;
            alg_widget_invalidate(self);
            return 0;

        case ALG_WE_WHEEL: {
            roll_layout(self, *s);
            const int32_t mode = roll_get_layout_mode(self);
            const float step = style_num(self, ALGUI_STYLE_SCROLL_STEP, roll_item_h(self) * 1.5f);

            if (mode == ALGUI_ROLL_LAYOUT_OUTLOOK) {
                // 优先滚指针所在的展开分组；否则滚当前活动分组
                int32_t target_idx = -1;
                for (size_t i = 0; i < s->groups.size(); ++i) {
                    const auto& g = s->groups[i];
                    if (g.body_shown_h > 0.5f &&
                        info->y >= g.body_y && info->y < g.body_y + g.body_shown_h) {
                        target_idx = static_cast<int32_t>(i);
                        break;
                    }
                }
                if (target_idx < 0) target_idx = s->outlook_scroll_group_idx;
                if (target_idx < 0 || target_idx >= static_cast<int32_t>(s->groups.size())) return 0;
                auto& g = s->groups[static_cast<size_t>(target_idx)];
                const float max_in = std::max(0.0f, g.body_full_h - g.body_shown_h);
                if (max_in <= 0.0f) return 0;
                const float clamped = clamp_float(g.inner_scroll - info->delta * step, 0.0f, max_in);
                if (clamped == g.inner_scroll) return 0;
                g.inner_scroll = clamped;
                s->outlook_scroll_group_idx = target_idx;
                roll_layout(self, *s);
                s->vp.poke();
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
                return 1;
            }

            const float max_y = s->vp.max_y();
            if (max_y <= 0.0f) return 0;
            const float clamped = clamp_float(s->vp.y - info->delta * step, 0.0f, max_y);
            if (clamped == s->vp.y) return 0;
            s->vp.y = clamped;
            s->vp.poke();
            alg_widget_request_frame(self, 8.0f);
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_DOWN: {
            roll_layout(self, *s);
            alg_widget_set_focus(self);

            // 1. 优先拦截滚动条（滑块拖动 / 轨道翻页 / 箭头步进）
            if (s->vp.needs_v()) {
                alg_rect thumb{};
                const int32_t hit = s->vp.hit_bar(true, s->vp_bar_local, info->x, info->y, &thumb);
                if (hit == algui::extras::kVpHitThumb) {
                    s->vp.begin_drag(1, info->y);
                    s->dragging_group_idx = s->outlook_scroll_group_idx;
                    return 1;
                }
                if (hit == algui::extras::kVpHitTrack) {
                    s->vp.press_track(true, info->y > thumb.y ? 1 : -1);
                    roll_sync_outlook_scroll_from_vp(*s);
                    alg_widget_invalidate(self);
                    return 1;
                }
                if (hit == algui::extras::kVpHitArrowBack || hit == algui::extras::kVpHitArrowFwd) {
                    s->vp.press_arrow(true, hit == algui::extras::kVpHitArrowFwd ? 1 : -1);
                    s->vp.set_hot(true);
                    roll_sync_outlook_scroll_from_vp(*s);
                    alg_widget_request_frame(self, 8.0f);
                    alg_widget_invalidate(self);
                    return 1;
                }
            }

            // 2. 命中分组头或菜单项
            const RollHit hit = roll_hit_test(self, *s, info->x, info->y);
            s->pressed = hit;
            if (hit.kind == kRollHitGroup) {
                s->focus_is_group = 1;
                s->focus_group_id = hit.group_id;
                s->focus_item_id = 0;
                alg_widget_invalidate(self);
                return 1;
            }
            if (hit.kind == kRollHitItem) {
                s->focus_is_group = 0;
                s->focus_group_id = hit.group_id;
                s->focus_item_id = hit.item_id;
                alg_widget_invalidate(self);
                return 1;
            }
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            roll_layout(self, *s);
            if (s->vp.dragging) {
                s->vp.drag_to(true, s->vp_bar_local, info->y);
                roll_sync_outlook_scroll_from_vp(*s);
                alg_widget_invalidate(self);
                return 1;
            }

            const bool on_bar = s->vp.needs_v() &&
                                s->vp.in_bar_zone(true, s->vp_bar_local, info->x, info->y);
            if (s->vp.set_hot(on_bar)) {
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
            }

            const RollHit next_hover = on_bar ? RollHit{} : roll_hit_test(self, *s, info->x, info->y);
            if (!roll_hits_equal(next_hover, s->hover)) {
                s->hover = next_hover;
                alg_widget_invalidate(self);
            }
            return 0;
        }

        case ALG_WE_POINTER_LEAVE: {
            s->vp.release_bar_press();
            bool dirty = false;
            if (s->vp.set_hot(false)) {
                alg_widget_request_frame(self, 8.0f);
                dirty = true;
            }
            if (s->hover.kind != kRollHitNone) {
                s->hover = RollHit{};
                dirty = true;
            }
            if (dirty) alg_widget_invalidate(self);
            return 0;
        }

        case ALG_WE_POINTER_UP: {
            s->vp.release_bar_press();
            if (s->vp.dragging) {
                s->vp.dragging = 0;
                s->dragging_group_idx = -1;
                return 1;
            }

            const RollHit was = s->pressed;
            s->pressed = RollHit{};
            if (was.kind == kRollHitNone) return 0;

            roll_layout(self, *s);
            const RollHit now = roll_hit_test(self, *s, info->x, info->y);
            if (!roll_hits_equal(was, now)) {
                alg_widget_invalidate(self);
                return 1;
            }

            if (now.kind == kRollHitGroup) {
                const int32_t gi = roll_find_group_index(*s, now.group_id);
                if (gi >= 0) {
                    const int32_t next_exp = s->groups[static_cast<size_t>(gi)].expanded == 0 ? 1 : 0;
                    roll_set_group_expanded_impl(self, *s, now.group_id, next_exp, true);
                }
                return 1;
            }
            if (now.kind == kRollHitItem) {
                // 激活菜单项时不改变分组状态。
                roll_activate_item(self, *s, now.group_id, now.item_id, /*fire_click=*/true);
                return 1;
            }
            return 1;
        }

        case ALG_WE_CURSOR_QUERY: {
            roll_layout(self, *s);
            if (s->vp.needs_v() && s->vp.in_bar_zone(true, s->vp_bar_local, info->x, info->y)) {
                return ALG_CURSOR_HAND;
            }
            const RollHit h = roll_hit_test(self, *s, info->x, info->y);
            return h.kind != kRollHitNone ? ALG_CURSOR_HAND : ALG_CURSOR_ARROW;
        }

        case ALG_WE_KEY_DOWN: {
            std::vector<FocusRow> rows;
            roll_build_focus_rows(*s, rows);
            if (rows.empty()) return 0;
            int32_t cur = roll_find_focus_row(*s, rows);
            if (cur < 0) cur = 0;
            const FocusRow& r = rows[static_cast<size_t>(cur)];

            switch (info->key) {
                case ALG_KEY_UP: {
                    const int32_t next = cur > 0 ? cur - 1 : 0;
                    roll_set_focus_row(*s, rows[static_cast<size_t>(next)]);
                    roll_ensure_row_visible(self, *s, rows[static_cast<size_t>(next)]);
                    alg_widget_invalidate(self);
                    return 1;
                }
                case ALG_KEY_DOWN: {
                    const int32_t last = static_cast<int32_t>(rows.size()) - 1;
                    const int32_t next = cur < last ? cur + 1 : last;
                    roll_set_focus_row(*s, rows[static_cast<size_t>(next)]);
                    roll_ensure_row_visible(self, *s, rows[static_cast<size_t>(next)]);
                    alg_widget_invalidate(self);
                    return 1;
                }
                case ALG_KEY_HOME: {
                    roll_set_focus_row(*s, rows.front());
                    roll_ensure_row_visible(self, *s, rows.front());
                    alg_widget_invalidate(self);
                    return 1;
                }
                case ALG_KEY_END: {
                    roll_set_focus_row(*s, rows.back());
                    roll_ensure_row_visible(self, *s, rows.back());
                    alg_widget_invalidate(self);
                    return 1;
                }
                case ALG_KEY_PAGE_UP:
                case ALG_KEY_PAGE_DOWN: {
                    const alg_rect body = alg_widget_get_bounds(self);
                    const int32_t page = std::max(1, static_cast<int32_t>(body.h / roll_item_h(self)) - 1);
                    const int32_t last = static_cast<int32_t>(rows.size()) - 1;
                    int32_t next = info->key == ALG_KEY_PAGE_DOWN ? cur + page : cur - page;
                    if (next < 0) next = 0;
                    if (next > last) next = last;
                    roll_set_focus_row(*s, rows[static_cast<size_t>(next)]);
                    roll_ensure_row_visible(self, *s, rows[static_cast<size_t>(next)]);
                    alg_widget_invalidate(self);
                    return 1;
                }
                case ALG_KEY_LEFT: {
                    if (r.is_group) {
                        roll_set_group_expanded_impl(self, *s, r.group_id, 0, true);
                    } else {
                        // 在菜单项上按左键：焦点回到所属分组头并滚入视口
                        for (const auto& row : rows) {
                            if (row.is_group && row.group_id == r.group_id) {
                                roll_set_focus_row(*s, row);
                                roll_ensure_row_visible(self, *s, row);
                                alg_widget_invalidate(self);
                                break;
                            }
                        }
                    }
                    return 1;
                }
                case ALG_KEY_RIGHT: {
                    if (r.is_group && r.group_idx >= 0) {
                        const auto& g = s->groups[static_cast<size_t>(r.group_idx)];
                        if (g.expanded == 0) {
                            roll_set_group_expanded_impl(self, *s, r.group_id, 1, true);
                        } else if (!g.items.empty()) {
                            FocusRow first_item{false, g.id, g.items.front().id, r.group_idx, 0};
                            roll_set_focus_row(*s, first_item);
                            roll_ensure_row_visible(self, *s, first_item);
                            alg_widget_invalidate(self);
                        }
                    }
                    return 1;
                }
                case ALG_KEY_SPACE:
                case ALG_KEY_ENTER: {
                    if (r.is_group && r.group_idx >= 0) {
                        const int32_t next_exp =
                            s->groups[static_cast<size_t>(r.group_idx)].expanded == 0 ? 1 : 0;
                        roll_set_group_expanded_impl(self, *s, r.group_id, next_exp, true);
                    } else if (!r.is_group) {
                        roll_ensure_row_visible(self, *s, r);
                        roll_activate_item(self, *s, r.group_id, r.item_id, /*fire_click=*/true);
                    }
                    return 1;
                }
                default:
                    return 0;
            }
        }

        case ALG_WE_TICK: {
            const float ms = roll_anim_ms(self);
            const float step = (ms > 1.0f) ? (info->delta / ms) : 1.0f;
            int32_t moving = 0;
            bool any_progress_changed = false;
            for (auto& g : s->groups) {
                const float target = static_cast<float>(g.expanded);
                if (g.progress == target) continue;
                const float prev = g.progress;
                g.progress = (g.progress < target)
                    ? clamp_float(g.progress + step, 0.0f, target)
                    : clamp_float(g.progress - step, target, 1.0f);
                if (g.progress != prev) any_progress_changed = true;
                if (g.progress != target) moving = 1;
            }

            // 动画每一帧同步重算布局并夹取滚动范围（保证展开/收起途中 max_scroll 与 scroll 实时准确）
            if (any_progress_changed) {
                roll_layout(self, *s);
            }

            const bool vp_moving = s->vp.tick(info->delta);
            if (vp_moving) {
                roll_sync_outlook_scroll_from_vp(*s);
            }

            s->animating = moving;
            return (moving != 0 || vp_moving) ? 1 : 0;
        }

        case ALG_WE_PAINT:
            roll_paint(self, *s, info->canvas);
            return 1;

        default:
            return 0;
    }
}

} // namespace

// 公共 C ABI 导出（必须在匿名命名空间之外）

alg_widget ALG_CALL algui_roll_menu_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_ROLL_MENU, rect);
}

void ALG_CALL algui_roll_menu_set_single_expand(alg_widget widget, int32_t single) {
    auto* s = roll_of(widget);
    if (s == nullptr) return;
    alg_widget_set_style_number(widget, ALGUI_STYLE_ROLL_SINGLE_EXPAND,
                                single != 0 ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
    if (single != 0) {
        // 优先保留包含当前选中项的展开组，否则保留第一个展开组
        int32_t keep = -1;
        if (s->selected_group_id > 0) {
            const int32_t sg = roll_find_group_index(*s, s->selected_group_id);
            if (sg >= 0 && s->groups[static_cast<size_t>(sg)].expanded != 0) keep = sg;
        }
        if (keep < 0) {
            for (size_t i = 0; i < s->groups.size(); ++i) {
                if (s->groups[i].expanded != 0) {
                    keep = static_cast<int32_t>(i);
                    break;
                }
            }
        }
        std::vector<int32_t> collapsed_ids;
        for (size_t i = 0; i < s->groups.size(); ++i) {
            if (static_cast<int32_t>(i) == keep) continue;
            if (s->groups[i].expanded != 0) {
                s->groups[i].expanded = 0;
                if (roll_anim_ms(widget) <= 1.0f) s->groups[i].progress = 0.0f;
                collapsed_ids.push_back(s->groups[i].id);
            }
        }
        roll_layout(widget, *s);
        if (roll_anim_ms(widget) > 1.0f) roll_arm_animation(widget, *s);
        alg_widget_invalidate(widget);
        for (int32_t gid : collapsed_ids) {
            auto* cur = roll_of(widget);
            if (cur == nullptr) break;
            if (cur->on_group_change != nullptr) {
                cur->on_group_change(widget, gid, 0, cur->group_user);
            }
        }
    }
}

int32_t ALG_CALL algui_roll_menu_single_expand(alg_widget widget) {
    if (roll_of(widget) == nullptr) return 0;
    return roll_is_single_expand(widget) ? 1 : 0;
}

void ALG_CALL algui_roll_menu_set_layout_mode(alg_widget widget, int32_t mode) {
    auto* s = roll_of(widget);
    if (s == nullptr) return;
    const int32_t clamped = (mode == ALGUI_ROLL_LAYOUT_OUTLOOK)
        ? ALGUI_ROLL_LAYOUT_OUTLOOK : ALGUI_ROLL_LAYOUT_NORMAL;
    alg_widget_set_style_number(widget, ALGUI_STYLE_ROLL_LAYOUT_MODE,
                                static_cast<float>(clamped), ALG_STYLE_ANY_STATE);
    roll_layout(widget, *s);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_roll_menu_layout_mode(alg_widget widget) {
    if (roll_of(widget) == nullptr) return ALGUI_ROLL_LAYOUT_NORMAL;
    return roll_get_layout_mode(widget);
}

int32_t ALG_CALL algui_roll_menu_insert_group(alg_widget widget, int32_t index,
                                              const char* title_utf8, int32_t expanded) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;

    const int32_t exp = expanded != 0 ? 1 : 0;
    std::vector<int32_t> collapsed_ids;
    if (exp != 0 && roll_is_single_expand(widget)) {
        for (auto& g : s->groups) {
            if (g.expanded != 0) {
                g.expanded = 0;
                g.progress = 0.0f;
                collapsed_ids.push_back(g.id);
            }
        }
    }

    RollGroup g{};
    g.id = s->next_group_id++;
    if (title_utf8 != nullptr) g.title = title_utf8;
    g.expanded = exp;
    g.progress = exp != 0 ? 1.0f : 0.0f;

    size_t pos = s->groups.size();
    if (index <= 0) pos = 0;
    else if (static_cast<size_t>(index) < s->groups.size()) pos = static_cast<size_t>(index);
    s->groups.insert(s->groups.begin() + static_cast<std::ptrdiff_t>(pos), std::move(g));

    const int32_t new_id = s->groups[pos].id;
    if (s->focus_group_id == 0) {
        s->focus_is_group = 1;
        s->focus_group_id = new_id;
        s->focus_item_id = 0;
    }
    if (exp != 0 && roll_get_layout_mode(widget) == ALGUI_ROLL_LAYOUT_OUTLOOK) {
        s->outlook_scroll_group_idx = static_cast<int32_t>(pos);
    }

    roll_layout(widget, *s);
    alg_widget_invalidate(widget);

    for (int32_t cid : collapsed_ids) {
        auto* cur = roll_of(widget);
        if (cur == nullptr) break;
        if (cur->on_group_change != nullptr) {
            cur->on_group_change(widget, cid, 0, cur->group_user);
        }
    }
    return new_id;
}

int32_t ALG_CALL algui_roll_menu_add_group(alg_widget widget, const char* title_utf8,
                                           int32_t expanded) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    return algui_roll_menu_insert_group(widget, static_cast<int32_t>(s->groups.size()),
                                        title_utf8, expanded);
}

int32_t ALG_CALL algui_roll_menu_remove_group(alg_widget widget, int32_t group_id) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    const int32_t idx = roll_find_group_index(*s, group_id);
    if (idx < 0) return 0;

    const bool sel_cleared = (s->selected_group_id == group_id);
    if (sel_cleared) {
        s->selected_group_id = 0;
        s->selected_item_id = 0;
    }
    if (s->focus_group_id == group_id) {
        s->focus_is_group = 1;
        s->focus_group_id = 0;
        s->focus_item_id = 0;
    }
    if (s->hover.group_id == group_id) s->hover = RollHit{};
    if (s->pressed.group_id == group_id) s->pressed = RollHit{};

    s->groups.erase(s->groups.begin() + idx);
    if (s->outlook_scroll_group_idx == idx) s->outlook_scroll_group_idx = -1;
    else if (s->outlook_scroll_group_idx > idx) --s->outlook_scroll_group_idx;

    roll_layout(widget, *s);
    alg_widget_invalidate(widget);

    if (sel_cleared) {
        auto* cur = roll_of(widget);
        if (cur != nullptr && cur->on_item_select != nullptr) {
            cur->on_item_select(widget, 0, 0, cur->select_user);
        }
    }
    return 1;
}

void ALG_CALL algui_roll_menu_clear(alg_widget widget) {
    auto* s = roll_of(widget);
    if (s == nullptr) return;
    const bool had_sel = (s->selected_item_id != 0);
    s->groups.clear();
    s->selected_group_id = 0;
    s->selected_item_id = 0;
    s->focus_is_group = 1;
    s->focus_group_id = 0;
    s->focus_item_id = 0;
    s->hover = RollHit{};
    s->pressed = RollHit{};
    s->outlook_scroll_group_idx = -1;
    s->dragging_group_idx = -1;
    s->vp.y = 0.0f;
    s->animating = 0;
    roll_layout(widget, *s);
    alg_widget_invalidate(widget);
    if (had_sel) {
        auto* cur = roll_of(widget);
        if (cur != nullptr && cur->on_item_select != nullptr) {
            cur->on_item_select(widget, 0, 0, cur->select_user);
        }
    }
}

int32_t ALG_CALL algui_roll_menu_group_count(alg_widget widget) {
    const auto* s = roll_of(widget);
    return s != nullptr ? static_cast<int32_t>(s->groups.size()) : 0;
}

int32_t ALG_CALL algui_roll_menu_group_id_at(alg_widget widget, int32_t index) {
    const auto* s = roll_of(widget);
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->groups.size())) return 0;
    return s->groups[static_cast<size_t>(index)].id;
}

int32_t ALG_CALL algui_roll_menu_group_index_of(alg_widget widget, int32_t group_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr) return -1;
    return roll_find_group_index(*s, group_id);
}

int32_t ALG_CALL algui_roll_menu_set_group_title(alg_widget widget, int32_t group_id,
                                                 const char* title_utf8) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    const int32_t idx = roll_find_group_index(*s, group_id);
    if (idx < 0) return 0;
    s->groups[static_cast<size_t>(idx)].title = (title_utf8 != nullptr) ? title_utf8 : "";
    alg_widget_invalidate(widget);
    return 1;
}

const char* ALG_CALL algui_roll_menu_group_title(alg_widget widget, int32_t group_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr) return nullptr;
    const int32_t idx = roll_find_group_index(*s, group_id);
    if (idx < 0) return nullptr;
    return s->groups[static_cast<size_t>(idx)].title.c_str();
}

int32_t ALG_CALL algui_roll_menu_set_group_expanded(alg_widget widget, int32_t group_id,
                                                    int32_t expanded) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    return roll_set_group_expanded_impl(widget, *s, group_id, expanded, true) ? 1 : 0;
}

int32_t ALG_CALL algui_roll_menu_is_group_expanded(alg_widget widget, int32_t group_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    const int32_t idx = roll_find_group_index(*s, group_id);
    if (idx < 0) return 0;
    return s->groups[static_cast<size_t>(idx)].expanded;
}

void ALG_CALL algui_roll_menu_expand_all(alg_widget widget) {
    auto* s = roll_of(widget);
    if (s == nullptr || s->groups.empty()) return;
    if (roll_is_single_expand(widget)) {
        roll_set_group_expanded_impl(widget, *s, s->groups.front().id, 1, true);
        return;
    }
    const float anim_ms = roll_anim_ms(widget);
    std::vector<int32_t> changed;
    for (auto& g : s->groups) {
        if (g.expanded == 0) {
            g.expanded = 1;
            if (anim_ms <= 1.0f) g.progress = 1.0f;
            changed.push_back(g.id);
        }
    }
    roll_layout(widget, *s);
    if (anim_ms > 1.0f) roll_arm_animation(widget, *s);
    alg_widget_invalidate(widget);
    for (int32_t gid : changed) {
        auto* cur = roll_of(widget);
        if (cur == nullptr) break;
        if (cur->on_group_change != nullptr) cur->on_group_change(widget, gid, 1, cur->group_user);
    }
}

void ALG_CALL algui_roll_menu_collapse_all(alg_widget widget) {
    auto* s = roll_of(widget);
    if (s == nullptr || s->groups.empty()) return;
    const float anim_ms = roll_anim_ms(widget);
    std::vector<int32_t> changed;
    for (auto& g : s->groups) {
        if (g.expanded != 0) {
            g.expanded = 0;
            if (anim_ms <= 1.0f) g.progress = 0.0f;
            changed.push_back(g.id);
        }
    }
    roll_layout(widget, *s);
    if (anim_ms > 1.0f) roll_arm_animation(widget, *s);
    alg_widget_invalidate(widget);
    for (int32_t gid : changed) {
        auto* cur = roll_of(widget);
        if (cur == nullptr) break;
        if (cur->on_group_change != nullptr) cur->on_group_change(widget, gid, 0, cur->group_user);
    }
}

int32_t ALG_CALL algui_roll_menu_insert_item(alg_widget widget, int32_t group_id,
                                             int32_t index, const char* title_utf8) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    const int32_t gi = roll_find_group_index(*s, group_id);
    if (gi < 0) return 0;

    auto& items = s->groups[static_cast<size_t>(gi)].items;
    RollItem it{};
    it.id = s->next_item_id++;
    if (title_utf8 != nullptr) it.title = title_utf8;

    size_t pos = items.size();
    if (index <= 0) pos = 0;
    else if (static_cast<size_t>(index) < items.size()) pos = static_cast<size_t>(index);
    items.insert(items.begin() + static_cast<std::ptrdiff_t>(pos), std::move(it));

    const int32_t new_id = items[pos].id;
    roll_layout(widget, *s);
    alg_widget_invalidate(widget);
    return new_id;
}

int32_t ALG_CALL algui_roll_menu_add_item(alg_widget widget, int32_t group_id,
                                          const char* title_utf8) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    const int32_t gi = roll_find_group_index(*s, group_id);
    if (gi < 0) return 0;
    return algui_roll_menu_insert_item(
        widget, group_id, static_cast<int32_t>(s->groups[static_cast<size_t>(gi)].items.size()),
        title_utf8);
}

int32_t ALG_CALL algui_roll_menu_remove_item(alg_widget widget, int32_t group_id,
                                             int32_t item_id) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, group_id, item_id, &gi, &ii)) return 0;

    const bool sel_cleared = (s->selected_item_id == item_id);
    if (sel_cleared) {
        s->selected_group_id = 0;
        s->selected_item_id = 0;
    }
    if (s->focus_is_group == 0 && s->focus_item_id == item_id) {
        s->focus_is_group = 1;
        s->focus_group_id = s->groups[static_cast<size_t>(gi)].id;
        s->focus_item_id = 0;
    }
    if (s->hover.kind == kRollHitItem && s->hover.item_id == item_id) s->hover = RollHit{};
    if (s->pressed.kind == kRollHitItem && s->pressed.item_id == item_id) s->pressed = RollHit{};

    auto& items = s->groups[static_cast<size_t>(gi)].items;
    items.erase(items.begin() + ii);

    roll_layout(widget, *s);
    alg_widget_invalidate(widget);

    if (sel_cleared) {
        auto* cur = roll_of(widget);
        if (cur != nullptr && cur->on_item_select != nullptr) {
            cur->on_item_select(widget, 0, 0, cur->select_user);
        }
    }
    return 1;
}

int32_t ALG_CALL algui_roll_menu_item_count(alg_widget widget, int32_t group_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    const int32_t gi = roll_find_group_index(*s, group_id);
    if (gi < 0) return 0;
    return static_cast<int32_t>(s->groups[static_cast<size_t>(gi)].items.size());
}

int32_t ALG_CALL algui_roll_menu_item_id_at(alg_widget widget, int32_t group_id, int32_t index) {
    const auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    const int32_t gi = roll_find_group_index(*s, group_id);
    if (gi < 0) return 0;
    const auto& items = s->groups[static_cast<size_t>(gi)].items;
    if (index < 0 || index >= static_cast<int32_t>(items.size())) return 0;
    return items[static_cast<size_t>(index)].id;
}

int32_t ALG_CALL algui_roll_menu_item_index_of(alg_widget widget, int32_t group_id,
                                               int32_t item_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr) return -1;
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, group_id, item_id, &gi, &ii)) return -1;
    return ii;
}

int32_t ALG_CALL algui_roll_menu_item_group(alg_widget widget, int32_t item_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, 0, item_id, &gi, &ii)) return 0;
    return s->groups[static_cast<size_t>(gi)].id;
}

int32_t ALG_CALL algui_roll_menu_set_item_title(alg_widget widget, int32_t item_id,
                                                const char* title_utf8) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, 0, item_id, &gi, &ii)) return 0;
    s->groups[static_cast<size_t>(gi)].items[static_cast<size_t>(ii)].title =
        (title_utf8 != nullptr) ? title_utf8 : "";
    alg_widget_invalidate(widget);
    return 1;
}

const char* ALG_CALL algui_roll_menu_item_title(alg_widget widget, int32_t item_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr) return nullptr;
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, 0, item_id, &gi, &ii)) return nullptr;
    return s->groups[static_cast<size_t>(gi)].items[static_cast<size_t>(ii)].title.c_str();
}

int32_t ALG_CALL algui_roll_menu_set_item_badge(alg_widget widget, int32_t item_id,
                                                const char* badge_utf8) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, 0, item_id, &gi, &ii)) return 0;
    s->groups[static_cast<size_t>(gi)].items[static_cast<size_t>(ii)].badge =
        (badge_utf8 != nullptr) ? badge_utf8 : "";
    alg_widget_invalidate(widget);
    return 1;
}

const char* ALG_CALL algui_roll_menu_item_badge(alg_widget widget, int32_t item_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr) return nullptr;
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, 0, item_id, &gi, &ii)) return nullptr;
    return s->groups[static_cast<size_t>(gi)].items[static_cast<size_t>(ii)].badge.c_str();
}

int32_t ALG_CALL algui_roll_menu_set_item_icon(alg_widget widget, int32_t item_id, alg_image icon) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, 0, item_id, &gi, &ii)) return 0;
    s->groups[static_cast<size_t>(gi)].items[static_cast<size_t>(ii)].icon = icon;
    alg_widget_invalidate(widget);
    return 1;
}

int32_t ALG_CALL algui_roll_menu_selected_group(alg_widget widget) {
    const auto* s = roll_of(widget);
    return s != nullptr ? s->selected_group_id : 0;
}

int32_t ALG_CALL algui_roll_menu_selected_item(alg_widget widget) {
    const auto* s = roll_of(widget);
    return s != nullptr ? s->selected_item_id : 0;
}

int32_t ALG_CALL algui_roll_menu_get_selection(alg_widget widget, int32_t* out_group_id,
                                               int32_t* out_item_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr || s->selected_item_id <= 0) {
        if (out_group_id) *out_group_id = 0;
        if (out_item_id) *out_item_id = 0;
        return 0;
    }
    if (out_group_id) *out_group_id = s->selected_group_id;
    if (out_item_id) *out_item_id = s->selected_item_id;
    return 1;
}

int32_t ALG_CALL algui_roll_menu_select_item(alg_widget widget, int32_t group_id, int32_t item_id) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    if (item_id == 0) {
        roll_activate_item(widget, *s, 0, 0, /*fire_click=*/false);
        return 1;
    }
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, group_id, item_id, &gi, &ii)) return 0;
    const int32_t real_gid = s->groups[static_cast<size_t>(gi)].id;
    roll_activate_item(widget, *s, real_gid, item_id, /*fire_click=*/false);
    return 1;
}

void ALG_CALL algui_roll_menu_clear_selection(alg_widget widget) {
    (void)algui_roll_menu_select_item(widget, 0, 0);
}

void ALG_CALL algui_roll_menu_on_group_change(alg_widget widget, algui_roll_group_fn fn,
                                              void* user) {
    auto* s = roll_of(widget);
    if (s == nullptr) return;
    s->on_group_change = fn;
    s->group_user = user;
}

void ALG_CALL algui_roll_menu_on_item_select(alg_widget widget, algui_roll_item_fn fn, void* user) {
    auto* s = roll_of(widget);
    if (s == nullptr) return;
    s->on_item_select = fn;
    s->select_user = user;
}

void ALG_CALL algui_roll_menu_on_item_click(alg_widget widget, algui_roll_item_fn fn, void* user) {
    auto* s = roll_of(widget);
    if (s == nullptr) return;
    s->on_item_click = fn;
    s->click_user = user;
}

float ALG_CALL algui_roll_menu_scroll(alg_widget widget) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0.0f;
    roll_layout(widget, *s);
    return s->vp.y;
}

void ALG_CALL algui_roll_menu_set_scroll(alg_widget widget, float offset) {
    auto* s = roll_of(widget);
    if (s == nullptr) return;
    roll_layout(widget, *s);
    s->vp.y = offset;
    s->vp.clamp();
    roll_sync_outlook_scroll_from_vp(*s);
    alg_widget_invalidate(widget);
}

float ALG_CALL algui_roll_menu_max_scroll(alg_widget widget) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0.0f;
    roll_layout(widget, *s);
    return s->vp.max_y();
}

float ALG_CALL algui_roll_menu_content_height(alg_widget widget) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0.0f;
    roll_layout(widget, *s);
    return s->vp.content_h;
}

int32_t ALG_CALL algui_roll_menu_scroll_to_item(alg_widget widget, int32_t item_id) {
    auto* s = roll_of(widget);
    if (s == nullptr) return 0;
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, 0, item_id, &gi, &ii)) return 0;
    FocusRow row{false, s->groups[static_cast<size_t>(gi)].id, item_id, gi, ii};
    roll_ensure_row_visible(widget, *s, row);
    alg_widget_invalidate(widget);
    return 1;
}

int32_t ALG_CALL algui_roll_menu_group_header_rect(alg_widget widget, int32_t group_id,
                                                   alg_rect* out_rect) {
    auto* s = roll_of(widget);
    if (s == nullptr || out_rect == nullptr) return 0;
    roll_layout(widget, *s);
    const int32_t gi = roll_find_group_index(*s, group_id);
    if (gi < 0) return 0;
    const alg_rect body = alg_widget_get_bounds(widget);
    const auto& g = s->groups[static_cast<size_t>(gi)];
    const float v_scroll = (roll_get_layout_mode(widget) == ALGUI_ROLL_LAYOUT_NORMAL) ? s->vp.y : 0.0f;
    *out_rect = alg_rect{0.0f, g.header_y - v_scroll, body.w, g.header_h};
    return 1;
}

int32_t ALG_CALL algui_roll_menu_group_body_rect(alg_widget widget, int32_t group_id,
                                                 alg_rect* out_rect) {
    auto* s = roll_of(widget);
    if (s == nullptr || out_rect == nullptr) return 0;
    roll_layout(widget, *s);
    const int32_t gi = roll_find_group_index(*s, group_id);
    if (gi < 0) return 0;
    const alg_rect body = alg_widget_get_bounds(widget);
    const auto& g = s->groups[static_cast<size_t>(gi)];
    const float v_scroll = (roll_get_layout_mode(widget) == ALGUI_ROLL_LAYOUT_NORMAL) ? s->vp.y : 0.0f;
    *out_rect = alg_rect{0.0f, g.body_y - v_scroll, body.w, g.body_shown_h};
    return 1;
}

int32_t ALG_CALL algui_roll_menu_item_rect(alg_widget widget, int32_t item_id,
                                           alg_rect* out_rect) {
    auto* s = roll_of(widget);
    if (s == nullptr || out_rect == nullptr) return 0;
    roll_layout(widget, *s);
    int32_t gi = -1, ii = -1;
    if (!roll_find_item(*s, 0, item_id, &gi, &ii)) return 0;
    const auto& g = s->groups[static_cast<size_t>(gi)];
    if (g.body_shown_h <= 0.5f) return 0;
    const alg_rect body = alg_widget_get_bounds(widget);
    const float ih = roll_item_h(widget);
    const int32_t mode = roll_get_layout_mode(widget);
    const float y = (mode == ALGUI_ROLL_LAYOUT_NORMAL)
        ? (g.body_y + static_cast<float>(ii) * ih - s->vp.y)
        : (g.body_y + static_cast<float>(ii) * ih - g.inner_scroll);
    *out_rect = alg_rect{0.0f, y, body.w, ih};
    return 1;
}

int32_t ALG_CALL algui_roll_menu_focus_row(alg_widget widget, int32_t* out_is_group,
                                           int32_t* out_group_id, int32_t* out_item_id) {
    const auto* s = roll_of(widget);
    if (s == nullptr || s->groups.empty()) {
        if (out_is_group) *out_is_group = 0;
        if (out_group_id) *out_group_id = 0;
        if (out_item_id) *out_item_id = 0;
        return 0;
    }
    if (out_is_group) *out_is_group = s->focus_is_group;
    if (out_group_id) *out_group_id = s->focus_group_id;
    if (out_item_id) *out_item_id = s->focus_item_id;
    return 1;
}

// 内部注册与滚动条查询接口（不带 ALG_API）

bool algui_roll_menu_viewport_info(alg_widget widget, algui::extras::Viewport* out_vp,
                                   alg_rect* out_bar_body, bool* out_needs_v) {
    auto* s = roll_of(widget);
    if (s == nullptr) return false;
    roll_layout(widget, *s);
    const alg_rect body = alg_widget_get_bounds(widget);
    if (out_vp) *out_vp = s->vp;
    if (out_bar_body) {
        *out_bar_body = alg_rect{body.x + s->vp_bar_local.x, body.y + s->vp_bar_local.y,
                                 s->vp_bar_local.w, s->vp_bar_local.h};
    }
    if (out_needs_v) *out_needs_v = s->vp.needs_v();
    return true;
}

int32_t algui_roll_menu_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_ROLL_MENU;
    cls.user_data_size = static_cast<uint32_t>(sizeof(RollMenuState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &roll_menu_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

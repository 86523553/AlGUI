// ============================================================================
//  AlGUI · DawnUI 风格微交互实验室（180 项原生可交互演示）
//
//  全面展示 AlGUI 五项微交互底层能力：
//    1. 可打断阻尼弹簧（alg_spring）
//    2. 2D 变换（平移 / 缩放 / 旋转 / 斜切）与图层透明度（push_opacity）
//    3. 矢量路径 + Trim 路径生长 + Dash 虚线流动 + 外辉光（algui::PathBuilder）
//    4. 图层滤镜：高斯模糊 / 动态投影 / Gooey 液态融合 / Backdrop 毛玻璃
//    5. 3D 透视矩阵（翻页时钟 / 硬币 / 3D 翻转卡片 / 随鼠倾角 / 立体折纸）
//
//  用法：
//    algui_micro_demo.exe
//    algui_micro_demo.exe --frames existing_folder --rows 2 --set 3 --light
//    algui_micro_demo.exe --shot out.png [--set 0..6] [--light] [--scroll px] [--click-visible N]
// ============================================================================
#include "micro_demo/gallery.hpp"

#include <cstdlib>
#include <cstring>
#include <string>

namespace {

using micro::Card;
using micro::Theme;
using micro::clampf;
using micro::lerp_color;
using micro::rgba;
using micro::with_alpha;

constexpr int32_t kWinW = 1240;
constexpr int32_t kWinH = 800;
constexpr float kHeaderH = 64.0f;
constexpr float kCardH = 174.0f;
constexpr float kGap = 14.0f;
constexpr float kPadX = 20.0f;
constexpr float kPadTop = 16.0f;
constexpr float kFooterH = 44.0f;
constexpr int32_t kCatCount = 7;

constexpr const char* kCatNames[kCatCount] = {
    "全部 (180)",
    "开关按钮 (30)",
    "导航标签 (30)",
    "矢量路径 (30)",
    "滤镜融合 (30)",
    "3D 透视 (30)",
    "输入反馈 (30)",
};

constexpr float kCatBaseWidths[kCatCount] = {
    92.0f, 102.0f, 102.0f, 102.0f, 102.0f, 98.0f, 102.0f,
};

constexpr alg_color kSetAccents[6] = {
    rgba(0x63, 0x66, 0xF1),  // Set 1: Indigo
    rgba(0x0E, 0xA5, 0xE9),  // Set 2: Sky
    rgba(0x10, 0xB9, 0x81),  // Set 3: Emerald
    rgba(0xEC, 0x48, 0x99),  // Set 4: Pink
    rgba(0x8B, 0x5C, 0xF6),  // Set 5: Violet
    rgba(0xF5, 0x9E, 0x0B),  // Set 6: Amber
};

inline bool pt_in_rect(float x, float y, const alg_rect& r) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

using micro::make_theme;

struct GalleryState {
    std::vector<Card>    cards;
    std::vector<int32_t> visible_indices;
    int32_t              active_set = 0;  // 0 = all, 1..6 = set_1..set_6

    alg_spring scroll_y{};
    float      max_scroll = 0.0f;
    alg_spring night_t{};
    alg_spring cat_pill_x{};
    alg_spring cat_pill_w{};

    float      time_s = 0.0f;
    int32_t    hover_card = -1;
    int32_t    pressed_card = -1;
    alg_rect   pressed_stage{};
    int32_t    hover_cat = -1;
    bool       dragging_scrollbar = false;
    float      drag_grab_offset = 0.0f;

    alg_rect   rail_rect{};
    alg_rect   cat_rects[kCatCount]{};
    alg_widget theme_switch = 0;
};

void rebuild_visible(GalleryState& g, bool snap_scroll) {
    g.visible_indices.clear();
    g.visible_indices.reserve(g.cards.size());
    for (int32_t i = 0; i < static_cast<int32_t>(g.cards.size()); ++i) {
        if (g.active_set == 0 || g.cards[static_cast<size_t>(i)].set_id == g.active_set) {
            g.visible_indices.push_back(i);
        }
    }
    if (snap_scroll) {
        alg_spring_snap(&g.scroll_y, 0.0f);
    } else {
        alg_spring_set_target(&g.scroll_y, 0.0f);
    }
}

void compute_grid(const alg_rect& bounds, int32_t count, int32_t& out_cols,
                  float& out_card_w, float& out_content_h) {
    const float usable_w = std::max(210.0f, bounds.w - kPadX * 2.0f);
    out_cols = std::clamp(static_cast<int32_t>((usable_w + kGap) / 222.0f), 1, 6);
    out_card_w = (usable_w - kGap * static_cast<float>(out_cols - 1)) / static_cast<float>(out_cols);
    const int32_t rows = count > 0 ? (count + out_cols - 1) / out_cols : 0;
    out_content_h = kPadTop * 2.0f + static_cast<float>(rows) * kCardH +
                    static_cast<float>(std::max(0, rows - 1)) * kGap;
}

inline alg_rect card_rect_at(int32_t vis_idx, int32_t cols, float card_w, float scroll_y) {
    const int32_t row = vis_idx / cols;
    const int32_t col = vis_idx % cols;
    return alg_rect{
        kPadX + static_cast<float>(col) * (card_w + kGap),
        kHeaderH + kPadTop + static_cast<float>(row) * (kCardH + kGap) - scroll_y,
        card_w,
        kCardH
    };
}

inline alg_rect stage_rect_for(const alg_rect& card_r) {
    return alg_rect{
        card_r.x + 8.0f,
        card_r.y + 8.0f,
        std::max(1.0f, card_r.w - 16.0f),
        std::max(1.0f, card_r.h - kFooterH - 12.0f)
    };
}

alg_rect scrollbar_thumb_rect(const alg_rect& bounds, float scroll_y, float max_scroll) {
    const float body_h = std::max(1.0f, bounds.h - kHeaderH);
    const float track_y = kHeaderH + 8.0f;
    const float track_h = std::max(16.0f, body_h - 16.0f);
    const float thumb_h = std::max(36.0f, track_h * (body_h / (body_h + std::max(1.0f, max_scroll))));
    const float ratio = max_scroll > 1.0f ? clampf(scroll_y / max_scroll, 0.0f, 1.0f) : 0.0f;
    return alg_rect{
        bounds.w - 9.0f,
        track_y + (track_h - thumb_h) * ratio,
        5.0f,
        thumb_h
    };
}

void layout_header_widgets(GalleryState& g, const alg_rect& b) {
    const float sw_w = 60.0f;
    const float sw_x = std::max(kPadX + 260.0f, b.w - kPadX - sw_w);
    const float max_rail_w = std::max(240.0f, sw_x - kPadX - 16.0f);
    constexpr float kPillGap = 4.0f;
    constexpr float kRailPad = 3.0f;

    float natural_pills_w = 0.0f;
    for (int32_t i = 0; i < kCatCount; ++i) natural_pills_w += kCatBaseWidths[i];
    const float natural_total = natural_pills_w + kPillGap * static_cast<float>(kCatCount - 1) + kRailPad * 2.0f;
    const float scale = natural_total > max_rail_w ? (max_rail_w / natural_total) : 1.0f;

    float x = kPadX + kRailPad;
    for (int32_t i = 0; i < kCatCount; ++i) {
        const float w = kCatBaseWidths[i] * scale;
        g.cat_rects[i] = alg_rect{x, 16.0f, w, 32.0f};
        x += w + kPillGap * scale;
    }
    const float rail_w = (x - kPillGap * scale) - kPadX + kRailPad;
    g.rail_rect = alg_rect{kPadX, 13.0f, rail_w, 38.0f};

    if (g.theme_switch != 0) {
        const alg_rect sw_r{sw_x, 18.0f, sw_w, 28.0f};
        alg_widget_set_bounds(g.theme_switch, &sw_r);
    }
}

void clear_hover_card(GalleryState& g) {
    if (g.hover_card < 0 || g.hover_card >= static_cast<int32_t>(g.cards.size())) {
        g.hover_card = -1;
        return;
    }
    Card& old = g.cards[static_cast<size_t>(g.hover_card)];
    old.hovered = false;
    alg_spring_set_target(&old.hover_lift, 0.0f);
    if (old.on_hover != nullptr) {
        old.on_hover(old, false, old.mx, old.my);
    }
    g.hover_card = -1;
}

void select_category(GalleryState& g, int32_t set_idx, bool snap) {
    set_idx = std::clamp(set_idx, 0, kCatCount - 1);
    if (g.hover_card >= 0) {
        clear_hover_card(g);
    }
    g.active_set = set_idx;
    if (snap) {
        alg_spring_snap(&g.cat_pill_x, g.cat_rects[set_idx].x);
        alg_spring_snap(&g.cat_pill_w, g.cat_rects[set_idx].w);
    } else {
        alg_spring_set_target(&g.cat_pill_x, g.cat_rects[set_idx].x);
        alg_spring_set_target(&g.cat_pill_w, g.cat_rects[set_idx].w);
    }
    rebuild_visible(g, snap);
}

void update_scroll_from_pointer(GalleryState& g, const alg_rect& bounds, float py) {
    if (g.max_scroll <= 1.0f) return;
    const alg_rect thumb = scrollbar_thumb_rect(bounds, g.scroll_y.value, g.max_scroll);
    const float track_y = kHeaderH + 8.0f;
    const float track_h = std::max(16.0f, bounds.h - kHeaderH - 16.0f);
    const float travel = std::max(1.0f, track_h - thumb.h);
    const float ratio = clampf((py - g.drag_grab_offset - track_y) / travel, 0.0f, 1.0f);
    alg_spring_snap(&g.scroll_y, ratio * g.max_scroll);
}

int32_t ALG_CALL gallery_proc(alg_widget self, int32_t event,
                              const alg_widget_event_info* info, void* /*user*/) {
    auto** slot = static_cast<GalleryState**>(alg_widget_user_data(self));
    if (event == ALG_WE_INIT) {
        auto* g = new GalleryState();
        micro::init_cards(g->cards);
        alg_spring_init(&g->scroll_y, 0.0f, 0.22f, 0.94f);
        alg_spring_init(&g->night_t, 1.0f, 0.36f, 0.86f);
        alg_spring_init(&g->cat_pill_x, kPadX + 3.0f, 0.26f, 0.80f);
        alg_spring_init(&g->cat_pill_w, kCatBaseWidths[0], 0.26f, 0.80f);
        const alg_rect init_b = alg_widget_get_bounds(self);
        layout_header_widgets(*g, init_b);
        select_category(*g, 0, true);
        *slot = g;
        alg_widget_request_frame(self, 16.0f);
        return 1;
    }

    GalleryState* g = slot != nullptr ? *slot : nullptr;
    if (g == nullptr) return 0;

    if (event == ALG_WE_DESTROY) {
        delete g;
        *slot = nullptr;
        return 1;
    }

    const alg_rect bounds = alg_widget_get_bounds(self);
    layout_header_widgets(*g, bounds);

    int32_t cols = 5;
    float card_w = 228.0f;
    float content_h = 800.0f;
    compute_grid(bounds, static_cast<int32_t>(g->visible_indices.size()), cols, card_w, content_h);
    g->max_scroll = std::max(0.0f, content_h - std::max(1.0f, bounds.h - kHeaderH));
    if (g->scroll_y.target > g->max_scroll) {
        alg_spring_set_target(&g->scroll_y, g->max_scroll);
    }
    if (g->scroll_y.value > g->max_scroll + 1.0f && !alg_spring_is_active(&g->scroll_y)) {
        alg_spring_snap(&g->scroll_y, g->max_scroll);
    }

    switch (event) {
        case ALG_WE_RESIZE:
            alg_spring_snap(&g->cat_pill_x, g->cat_rects[g->active_set].x);
            alg_spring_snap(&g->cat_pill_w, g->cat_rects[g->active_set].w);
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_TICK: {
            const float dt = clampf(info != nullptr ? info->delta : 16.0f, 1.0f, 50.0f);
            g->time_s += dt * 0.001f;
            (void)alg_spring_step(&g->scroll_y, dt);
            (void)alg_spring_step(&g->night_t, dt);
            (void)alg_spring_step(&g->cat_pill_x, dt);
            (void)alg_spring_step(&g->cat_pill_w, dt);

            const float sy = g->scroll_y.value;
            const float view_top = kHeaderH - kCardH;
            const float view_bot = bounds.h + kCardH;

            for (int32_t vi = 0; vi < static_cast<int32_t>(g->visible_indices.size()); ++vi) {
                const int32_t idx = g->visible_indices[static_cast<size_t>(vi)];
                Card& c = g->cards[static_cast<size_t>(idx)];
                const alg_rect r = card_rect_at(vi, cols, card_w, sy);
                const bool on_screen = (r.y + r.h >= view_top) && (r.y <= view_bot);
                const bool spring_busy =
                    alg_spring_is_active(&c.s1) != 0 ||
                    alg_spring_is_active(&c.s2) != 0 ||
                    alg_spring_is_active(&c.s3) != 0 ||
                    alg_spring_is_active(&c.s4) != 0 ||
                    alg_spring_is_active(&c.hover_lift) != 0;

                if (on_screen || spring_busy) {
                    micro::advance(c, dt, g->time_s);
                }
            }
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_WHEEL: {
            const float delta = info != nullptr ? info->delta : 0.0f;
            const float next = clampf(g->scroll_y.target - delta * 76.0f, 0.0f, g->max_scroll);
            alg_spring_set_target(&g->scroll_y, next);
            alg_widget_request_frame(self, 0.0f);
            return 1;
        }

        case ALG_WE_KEY_DOWN: {
            if (info == nullptr) return 0;
            const float page = std::max(180.0f, bounds.h - kHeaderH - 60.0f);
            float target = g->scroll_y.target;
            switch (info->key) {
                case ALG_KEY_DOWN:      target += 96.0f; break;
                case ALG_KEY_UP:        target -= 96.0f; break;
                case ALG_KEY_PAGE_DOWN: target += page; break;
                case ALG_KEY_PAGE_UP:   target -= page; break;
                case ALG_KEY_HOME:      target = 0.0f; break;
                case ALG_KEY_END:       target = g->max_scroll; break;
                default: return 0;
            }
            alg_spring_set_target(&g->scroll_y, clampf(target, 0.0f, g->max_scroll));
            alg_widget_request_frame(self, 0.0f);
            return 1;
        }

        case ALG_WE_CURSOR_QUERY: {
            if (info == nullptr) return -1;
            const float px = info->x;
            const float py = info->y;
            if (g->dragging_scrollbar) return ALG_CURSOR_HAND;
            if (py <= kHeaderH) {
                for (int32_t i = 0; i < kCatCount; ++i) {
                    if (pt_in_rect(px, py, g->cat_rects[i])) return ALG_CURSOR_HAND;
                }
                return ALG_CURSOR_ARROW;
            }
            if (g->max_scroll > 1.0f && px >= bounds.w - 16.0f) {
                return ALG_CURSOR_HAND;
            }
            for (int32_t vi = 0; vi < static_cast<int32_t>(g->visible_indices.size()); ++vi) {
                const alg_rect r = card_rect_at(vi, cols, card_w, g->scroll_y.value);
                if (r.y + r.h < kHeaderH || r.y > bounds.h) continue;
                if (pt_in_rect(px, py, r)) return ALG_CURSOR_HAND;
            }
            return ALG_CURSOR_ARROW;
        }

        case ALG_WE_POINTER_MOVE: {
            const float px = info != nullptr ? info->x : -1000.0f;
            const float py = info != nullptr ? info->y : -1000.0f;

            if (g->dragging_scrollbar) {
                update_scroll_from_pointer(*g, bounds, py);
                alg_widget_invalidate(self);
                return 1;
            }

            if (g->pressed_card >= 0) {
                auto& c = g->cards[static_cast<size_t>(g->pressed_card)];
                if (c.on_drag) {
                    c.mx = c.normalized_x(px, g->pressed_stage);
                    c.on_drag(c, c.mx);
                    alg_widget_invalidate(self);
                    return 1;
                }
            }

            int32_t new_hover_cat = -1;
            int32_t new_hover_card = -1;
            float hit_nx = 0.5f;
            float hit_ny = 0.5f;

            if (py <= kHeaderH) {
                for (int32_t i = 0; i < kCatCount; ++i) {
                    if (pt_in_rect(px, py, g->cat_rects[i])) {
                        new_hover_cat = i;
                        break;
                    }
                }
            } else if (!(g->max_scroll > 1.0f && px >= bounds.w - 16.0f)) {
                for (int32_t vi = 0; vi < static_cast<int32_t>(g->visible_indices.size()); ++vi) {
                    const alg_rect r = card_rect_at(vi, cols, card_w, g->scroll_y.value);
                    if (r.y + r.h < kHeaderH || r.y > bounds.h) continue;
                    if (pt_in_rect(px, py, r)) {
                        new_hover_card = g->visible_indices[static_cast<size_t>(vi)];
                        const alg_rect st = stage_rect_for(r);
                        const auto& card = g->cards[static_cast<size_t>(new_hover_card)];
                        hit_nx = card.normalized_x(px, st);
                        hit_ny = card.normalized_y(py, st);
                        break;
                    }
                }
            }

            g->hover_cat = new_hover_cat;

            if (g->hover_card != new_hover_card) {
                clear_hover_card(*g);
                g->hover_card = new_hover_card;
                if (new_hover_card >= 0) {
                    Card& nc = g->cards[static_cast<size_t>(new_hover_card)];
                    nc.hovered = true;
                    nc.mx = hit_nx;
                    nc.my = hit_ny;
                    alg_spring_set_target(&nc.hover_lift, 1.0f);
                    if (nc.on_hover != nullptr) {
                        nc.on_hover(nc, true, hit_nx, hit_ny);
                    }
                }
            } else if (new_hover_card >= 0) {
                Card& cur = g->cards[static_cast<size_t>(new_hover_card)];
                cur.mx = hit_nx;
                cur.my = hit_ny;
                if (cur.on_hover != nullptr) {
                    cur.on_hover(cur, true, hit_nx, hit_ny);
                }
            }

            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_LEAVE: {
            g->hover_cat = -1;
            clear_hover_card(*g);
            if (g->pressed_card >= 0 && g->pressed_card < static_cast<int32_t>(g->cards.size())) {
                g->cards[static_cast<size_t>(g->pressed_card)].pressed = false;
                g->pressed_card = -1;
            }
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_DOWN: {
            const float px = info != nullptr ? info->x : -1000.0f;
            const float py = info != nullptr ? info->y : -1000.0f;

            if (py <= kHeaderH) {
                for (int32_t i = 0; i < kCatCount; ++i) {
                    if (pt_in_rect(px, py, g->cat_rects[i])) {
                        select_category(*g, i, false);
                        alg_widget_request_frame(self, 0.0f);
                        alg_widget_invalidate(self);
                        return 1;
                    }
                }
                return 0;
            }

            if (g->max_scroll > 1.0f && px >= bounds.w - 16.0f) {
                const alg_rect thumb = scrollbar_thumb_rect(bounds, g->scroll_y.value, g->max_scroll);
                g->dragging_scrollbar = true;
                if (py >= thumb.y && py <= thumb.y + thumb.h) {
                    g->drag_grab_offset = py - thumb.y;
                } else {
                    g->drag_grab_offset = thumb.h * 0.5f;
                    update_scroll_from_pointer(*g, bounds, py);
                }
                alg_widget_invalidate(self);
                return 1;
            }

            for (int32_t vi = 0; vi < static_cast<int32_t>(g->visible_indices.size()); ++vi) {
                const alg_rect r = card_rect_at(vi, cols, card_w, g->scroll_y.value);
                if (r.y + r.h < kHeaderH || r.y > bounds.h) continue;
                if (pt_in_rect(px, py, r)) {
                    const int32_t idx = g->visible_indices[static_cast<size_t>(vi)];
                    Card& c = g->cards[static_cast<size_t>(idx)];
                    const alg_rect st = stage_rect_for(r);
                    const float nx = c.normalized_x(px, st);
                    const float ny = c.normalized_y(py, st);
                    c.pressed = true;
                    c.mx = nx;
                    c.my = ny;
                    g->pressed_card = idx;
                    g->pressed_stage = st;
                    if (c.on_click != nullptr) {
                        c.on_click(c, nx, ny);
                    }
                    alg_widget_request_frame(self, 0.0f);
                    alg_widget_invalidate(self);
                    return 1;
                }
            }
            return 0;
        }

        case ALG_WE_POINTER_UP: {
            g->dragging_scrollbar = false;
            if (g->pressed_card >= 0 && g->pressed_card < static_cast<int32_t>(g->cards.size())) {
                g->cards[static_cast<size_t>(g->pressed_card)].pressed = false;
                g->pressed_card = -1;
            }
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_PAINT: {
            if (info == nullptr || info->canvas == nullptr) return 0;
            alg_canvas* cv = info->canvas;
            const Theme th = make_theme(clampf(g->night_t.value, 0.0f, 1.0f));

            // 1. 整体背景
            alg_canvas_fill_rect(cv, &bounds, th.bg);

            // 2. 卡片滚动网格（严格视口裁剪，180 张卡稳 60fps）
            const alg_rect body{0.0f, kHeaderH, bounds.w, std::max(0.0f, bounds.h - kHeaderH)};
            alg_canvas_push_clip_rect(cv, &body);

            const float sy = g->scroll_y.value;
            for (int32_t vi = 0; vi < static_cast<int32_t>(g->visible_indices.size()); ++vi) {
                const alg_rect r = card_rect_at(vi, cols, card_w, sy);
                if (r.y + r.h < kHeaderH - 16.0f || r.y > bounds.h + 16.0f) continue;

                const Card& c = g->cards[static_cast<size_t>(g->visible_indices[static_cast<size_t>(vi)])];
                const float lift = clampf(c.hover_lift.value, 0.0f, 1.0f);
                const alg_rect cr{r.x, r.y - lift * 2.5f, r.w, r.h};

                // 卡片柔和投影（浅色常态微影 + 悬停抬升深影）
                if (!th.dark || lift > 0.02f) {
                    const float sh_a = th.dark ? (96.0f * lift) : (14.0f + 26.0f * lift);
                    alg_canvas_draw_round_rect_shadow(
                        cv, &cr, 14.0f, 0.0f, 2.5f + lift * 6.5f,
                        5.0f + lift * 7.0f, 0.0f,
                        rgba(0, 0, 0, static_cast<uint8_t>(clampf(sh_a, 0.0f, 255.0f))));
                }
                alg_canvas_fill_round_rect(cv, &cr, 14.0f,
                                           lerp_color(th.card_bg, th.card_hover_bg, lift));
                alg_canvas_stroke_round_rect(cv, &cr, 14.0f,
                                             lerp_color(th.card_border, th.card_hover_border, lift),
                                             1.0f);

                // 上半微交互舞台（裁剪在卡片上半内腔，避免溢出邻卡或覆盖页脚）
                const alg_rect stage = stage_rect_for(cr);
                const alg_rect stage_clip{cr.x + 1.0f, cr.y + 1.0f,
                                          std::max(1.0f, cr.w - 2.0f),
                                          std::max(1.0f, cr.h - kFooterH - 1.0f)};
                alg_canvas_push_clip_round_rect(cv, &cr, 14.0f);
                alg_canvas_push_clip_rect(cv, &stage_clip);
                if (c.on_paint != nullptr) {
                    c.on_paint(cv, self, c, stage, th, g->time_s);
                }
                alg_canvas_pop_clip(cv);
                alg_canvas_pop_clip(cv);

                // 页脚分隔线与中英文标签
                const alg_rect sep{cr.x + 12.0f, cr.y + cr.h - kFooterH, cr.w - 24.0f, 1.0f};
                alg_canvas_fill_rect(cv, &sep, with_alpha(th.card_border, 0.70f));

                char id_buf[12];
                std::snprintf(id_buf, sizeof(id_buf), "#%02d", static_cast<int>(c.id));
                const int32_t set_idx = std::clamp(c.set_id - 1, 0, 5);
                const alg_color id_col = lerp_color(th.subtext, kSetAccents[set_idx], 0.45f);

                const alg_rect title_r{cr.x + 12.0f, cr.y + cr.h - 40.0f,
                                       std::max(1.0f, cr.w - 58.0f), 18.0f};
                const alg_rect id_r{cr.x + cr.w - 46.0f, cr.y + cr.h - 40.0f, 34.0f, 18.0f};
                const alg_rect hint_r{cr.x + 12.0f, cr.y + cr.h - 21.0f,
                                      std::max(1.0f, cr.w - 24.0f), 15.0f};

                alg_canvas_push_clip_rect(cv, &title_r);
                alg_canvas_draw_text_sized(cv, self, c.zh != nullptr ? c.zh : "", &title_r, th.text,
                                           ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 12.0f);
                alg_canvas_pop_clip(cv);

                alg_canvas_draw_text_sized(cv, self, id_buf, &id_r, with_alpha(id_col, 0.85f),
                                           ALG_ALIGN_RIGHT, ALG_VALIGN_MIDDLE, 9.5f);

                const char* sub_txt = (c.hint != nullptr && c.hint[0] != '\0')
                                          ? c.hint
                                          : (c.en != nullptr ? c.en : "");
                alg_canvas_push_clip_rect(cv, &hint_r);
                alg_canvas_draw_text_sized(cv, self, sub_txt, &hint_r, th.subtext,
                                           ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 10.5f);
                alg_canvas_pop_clip(cv);
            }

            // 细长悬浮滚动条（支持鼠标拖拽与滚轮）
            if (g->max_scroll > 1.0f) {
                const alg_rect thumb = scrollbar_thumb_rect(bounds, sy, g->max_scroll);
                const float thumb_a = g->dragging_scrollbar ? 0.85f : 0.48f;
                alg_canvas_fill_round_rect(cv, &thumb, 2.5f,
                                           with_alpha(g->dragging_scrollbar ? th.accent : th.subtext, thumb_a));
            }
            alg_canvas_pop_clip(cv);

            // 3. 顶部 64px 导航栏（7 分类弹性胶囊 + 状态提示 + 右上角日夜开关）
            const alg_rect hdr{0.0f, 0.0f, bounds.w, kHeaderH};
            alg_canvas_fill_rect(cv, &hdr, th.header_bg);
            const alg_rect hsep{0.0f, kHeaderH - 1.0f, bounds.w, 1.0f};
            alg_canvas_fill_rect(cv, &hsep, th.header_sep);

            // 分类胶囊轨道
            alg_canvas_fill_round_rect(cv, &g->rail_rect, 19.0f, th.surface);
            alg_canvas_stroke_round_rect(cv, &g->rail_rect, 19.0f, with_alpha(th.header_sep, 0.9f), 1.0f);

            // 悬停胶囊淡底
            if (g->hover_cat >= 0 && g->hover_cat < kCatCount && g->hover_cat != g->active_set) {
                alg_canvas_fill_round_rect(cv, &g->cat_rects[g->hover_cat], 16.0f,
                                           with_alpha(th.text, th.dark ? 0.08f : 0.06f));
            }

            // 弹性滑块指示器
            const alg_rect active_pill{g->cat_pill_x.value, 16.0f, g->cat_pill_w.value, 32.0f};
            alg_canvas_draw_round_rect_shadow(cv, &active_pill, 16.0f, 0.0f, 2.0f, 6.0f, 0.0f,
                                              with_alpha(th.accent, th.dark ? 0.40f : 0.25f));
            alg_canvas_fill_round_rect_gradient(
                cv, &active_pill, 16.0f,
                th.accent,
                lerp_color(rgba(0x7C, 0x3A, 0xED), rgba(0x81, 0x8C, 0xF8), th.dark ? 0.45f : 0.15f),
                1);

            for (int32_t i = 0; i < kCatCount; ++i) {
                const bool sel = (g->active_set == i);
                alg_canvas_draw_text_sized(cv, self, kCatNames[i], &g->cat_rects[i],
                                           sel ? rgba(255, 255, 255) : th.text,
                                           ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
            }

            // 右侧紧凑状态提示
            const float tip_x = g->rail_rect.x + g->rail_rect.w + 14.0f;
            const float tip_right = std::max(tip_x, bounds.w - kPadX - 72.0f);
            const alg_rect tip_r{tip_x, 0.0f, std::max(0.0f, tip_right - tip_x), kHeaderH};
            if (tip_r.w > 86.0f) {
                char status_buf[96];
                const int vis_n = static_cast<int>(g->visible_indices.size());
                if (tip_r.w >= 230.0f) {
                    std::snprintf(status_buf, sizeof(status_buf),
                                  "共 %d 项 · 点击 / 悬停交互 · 滚轮翻页", vis_n);
                } else {
                    std::snprintf(status_buf, sizeof(status_buf), "共 %d 项", vis_n);
                }
                alg_canvas_draw_text_sized(cv, self, status_buf, &tip_r, th.subtext,
                                           ALG_ALIGN_RIGHT, ALG_VALIGN_MIDDLE, 11.5f);
            }
            return 1;
        }

        default:
            return 0;
    }
}

void ALG_CALL on_theme_switch_click(alg_widget sw, void* user) {
    const alg_widget gallery = alg_widget_from_user(user);
    if (gallery == 0) return;
    auto** slot = static_cast<GalleryState**>(alg_widget_user_data(gallery));
    if (slot == nullptr || *slot == nullptr) return;
    const bool night = algui_switch_is_on(sw) != 0;
    alg_spring_set_target(&(*slot)->night_t, night ? 1.0f : 0.0f);
    alg_widget_request_frame(gallery, 0.0f);
    alg_widget_invalidate(gallery);
}

void ALG_CALL on_window_resize(alg_window /*win*/, float width, float height, void* user) {
    const alg_widget gallery = alg_widget_from_user(user);
    if (gallery == 0) return;
    const alg_rect r{0.0f, 0.0f, width, height};
    alg_widget_set_bounds(gallery, &r);
    alg_widget_notify_resize(gallery);
}

void simulate_click_visible(GalleryState& g, const alg_rect& bounds, int32_t click_n, alg_window win) {
    if (click_n <= 0) return;
    int32_t cols = 5;
    float card_w = 228.0f;
    float content_h = 800.0f;
    compute_grid(bounds, static_cast<int32_t>(g.visible_indices.size()), cols, card_w, content_h);

    std::vector<int32_t> targets;
    targets.reserve(static_cast<size_t>(click_n));
    const float sy = g.scroll_y.value;
    for (int32_t vi = 0; vi < static_cast<int32_t>(g.visible_indices.size()); ++vi) {
        const alg_rect r = card_rect_at(vi, cols, card_w, sy);
        if (r.y + r.h <= kHeaderH + 4.0f || r.y >= bounds.h - 4.0f) continue;
        targets.push_back(g.visible_indices[static_cast<size_t>(vi)]);
        if (static_cast<int32_t>(targets.size()) >= click_n) break;
    }

    // 分两批触发点击并推进弹簧，确保截图中既有峰值动作态又有充分展开态
    const size_t split = targets.size() / 2;
    for (size_t k = 0; k < targets.size(); ++k) {
        Card& c = g.cards[static_cast<size_t>(targets[k])];
        const float nx = 0.35f + 0.30f * static_cast<float>(k % 3) * 0.5f;
        const float ny = 0.45f;
        c.mx = nx;
        c.my = ny;
        if (c.on_click != nullptr) {
            c.on_click(c, nx, ny);
        }
        if (k + 1 == split && split > 0) {
            for (int t = 0; t < 4; ++t) alg_window_inject_tick(win, 16.0f);
        }
    }
    for (int t = 0; t < 7; ++t) {
        alg_window_inject_tick(win, 16.0f);
    }
}

}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    const char* shot_path = nullptr;
    const char* frames_dir = nullptr;
    int32_t rows = 0;
    int32_t initial_set = 0;
    bool light_mode = false;
    float initial_scroll = 0.0f;
    int32_t click_visible = 0;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
            shot_path = argv[++i];
        } else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--rows") == 0 && i + 1 < argc) {
            rows = std::clamp(static_cast<int32_t>(std::strtol(argv[++i], nullptr, 10)), 1, 6);
        } else if (std::strcmp(argv[i], "--set") == 0 && i + 1 < argc) {
            initial_set = std::clamp(static_cast<int32_t>(std::strtol(argv[++i], nullptr, 10)), 0, kCatCount - 1);
        } else if (std::strcmp(argv[i], "--light") == 0) {
            light_mode = true;
        } else if (std::strcmp(argv[i], "--scroll") == 0 && i + 1 < argc) {
            initial_scroll = std::max(0.0f, std::strtof(argv[++i], nullptr));
        } else if (std::strcmp(argv[i], "--click-visible") == 0 && i + 1 < argc) {
            click_visible = std::max(0, static_cast<int32_t>(std::strtol(argv[++i], nullptr, 10)));
        }
    }

    alg_engine_desc ed{};
    ed.struct_size = sizeof(ed);
#ifdef _WIN32
    ed.default_font_utf8 = "Microsoft YaHei UI";
#else
    ed.default_font_utf8 = "Noto Sans CJK SC";
#endif
    ed.default_font_size = 13.0f;

    const alg_engine engine = alg_engine_create(&ed);
    if (engine == 0) return 1;
    algui_extras_register(engine);

    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = "algui.micro_gallery";
    cls.user_data_size = sizeof(GalleryState*);
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = gallery_proc;
    alg_widget_class_register(engine, &cls);

    alg_window_desc wd{};
    wd.struct_size = sizeof(wd);
    wd.title_utf8 = "AlGUI · 微交互";
    wd.width = kWinW;
    wd.height = rows > 0 ? static_cast<int32_t>(kHeaderH + kPadTop + rows * (kCardH + kGap))
                         : kWinH;
    wd.flags = ALG_WINDOW_RESIZABLE;

    const alg_window win = alg_window_create(engine, &wd);
    if (win == 0) {
        alg_engine_destroy(engine);
        return 1;
    }

    const Theme init_th = make_theme(light_mode ? 0.0f : 1.0f);
    alg_window_set_background_color(win, init_th.bg);

    const alg_widget root = alg_window_root(win);
    const alg_rect full_r{0.0f, 0.0f, static_cast<float>(kWinW), static_cast<float>(wd.height)};
    const alg_widget gallery = alg_widget_create_ex(root, "algui.micro_gallery", &full_r);
    alg_window_on_resize(win, on_window_resize, alg_widget_to_user(gallery));

    // 右上角挂载原生 ALGUI_SWITCH_DAY_NIGHT 控件切换整窗日夜主题
    const alg_rect sw_r{static_cast<float>(kWinW) - kPadX - 60.0f, 18.0f, 60.0f, 28.0f};
    const alg_widget sw = alg_widget_create_ex(gallery, ALGUI_CLASS_SWITCH, &sw_r);
    algui_switch_set_variant(sw, ALGUI_SWITCH_DAY_NIGHT);
    algui_switch_snap_on(sw, light_mode ? 0 : 1);
    alg_widget_on_click(sw, on_theme_switch_click, alg_widget_to_user(gallery));

    GalleryState* g = nullptr;
    if (auto** slot = static_cast<GalleryState**>(alg_widget_user_data(gallery));
        slot != nullptr && *slot != nullptr) {
        g = *slot;
        g->theme_switch = sw;
        layout_header_widgets(*g, full_r);
        select_category(*g, initial_set, true);
        alg_spring_snap(&g->night_t, light_mode ? 0.0f : 1.0f);

        int32_t cols = 5;
        float card_w = 228.0f;
        float content_h = 800.0f;
        compute_grid(full_r, static_cast<int32_t>(g->visible_indices.size()), cols, card_w, content_h);
        g->max_scroll = std::max(0.0f, content_h - (full_r.h - kHeaderH));
        if (initial_scroll > 0.0f) {
            alg_spring_snap(&g->scroll_y, clampf(initial_scroll, 0.0f, g->max_scroll));
        }
    }

    int rc = 0;
    if (frames_dir != nullptr) {
        // 每秒 25 帧。按从左到右的顺序触发鼠标事件，用同一个窗口连续绘制 4 秒。
        int32_t cols = 0;
        float card_w = 0, content_h = 0;
        if (g) compute_grid(full_r, static_cast<int32_t>(g->visible_indices.size()), cols, card_w, content_h);
        for (int f = 0; g && f < 100; ++f) {
            const int phase = f % 50;
            const int index = phase / 4;
            if (phase < 40 && index < click_visible && phase % 4 < 2) {
                const auto r = card_rect_at(index, cols, card_w, 0.0f);
                if (r.y + r.h <= full_r.h) {
                    alg_window_inject_mouse(win, phase % 4 == 0 ? 1 : 2, r.x + r.w / 2, r.y + r.h / 2);
                }
            }
            alg_window_inject_tick(win, 20.0f);
            alg_window_inject_tick(win, 20.0f);
            char name[16];
            std::snprintf(name, sizeof(name), "/%03d.png", f);
            const std::string path = std::string(frames_dir) + name;
            if (!alg_window_render_to_png(win, path.c_str(), 0, 0)) {
                std::fprintf(stderr, "Cannot write %s\n", path.c_str());
                rc = 1;
                break;
            }
        }
        if (!g) rc = 1;
    } else if (shot_path != nullptr) {
        // 先推进约 0.32s 让持续动效（流光/波形/液滴/雷达等）离开 t=0 初帧
        for (int t = 0; t < 20; ++t) {
            alg_window_inject_tick(win, 16.0f);
        }
        if (g != nullptr && click_visible > 0) {
            simulate_click_visible(*g, full_r, click_visible, win);
        }
        if (alg_window_render_to_png(win, shot_path, 0, 0) != 1) {
            std::fprintf(stderr, "[micro_demo] 截图失败: %s\n", shot_path);
            rc = 1;
        } else {
            std::printf("[micro_demo] 已截图 %s (set=%d, light=%d, cards=%zu, click=%d)\n",
                        shot_path, static_cast<int>(initial_set), light_mode ? 1 : 0,
                        g != nullptr ? g->visible_indices.size() : size_t{0},
                        static_cast<int>(click_visible));
        }
    } else {
        alg_window_show(win);
        rc = alg_run(engine);
    }

    alg_window_destroy(win);
    alg_engine_destroy(engine);
    return rc;
}

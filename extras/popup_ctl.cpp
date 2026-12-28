#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/abi_size.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"
#include "shared/popup_layer.h"
#include "shared/surface_color.h"
#include "shared/utf8.h"
#include "shared/window_services.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr const char* kPopupClass = "algui.popup";

// 多层弹出面板共享底层遮罩。
alg_widget g_open_catcher =  0;
/// Esc 只关闭最上层弹层。
alg_widget g_top_panel =  0;
/// 宿主销毁后隐藏的弹层，等待再次打开时回收。
alg_widget g_orphan_catcher =  0;
// 由独立原生窗口承载的面板单独记录。
std::vector<alg_widget> g_os_panels;

void popup_destroy_panel(alg_widget panel) {
    if (panel == 0) return;
    g_os_panels.erase(std::remove(g_os_panels.begin(), g_os_panels.end(), panel), g_os_panels.end());
    PopupState* ps = popup_state(panel);
    alg_window os_win = (ps != 0) ? ps->os_window : 0;
    if (ps != 0) ps->os_window = 0;
    alg_widget_destroy(panel);
    if (os_win != 0) algui_popup_close_os_window(os_win);
}

/// owner 还活着吗。用 alg_widget_kind_of 判：销毁后的句柄会失效（返回 -1），
/// 句柄含世代号，旧句柄不会命中复用槽位的新控件。
/// 为什么要它：extras 没法给"任意控件"挂销毁回调（那要开内核 ABI），
/// 所以改成弹层每次被触碰时自己验一眼 owner（查询/点击/绘制三条路都验）。
bool popup_owner_alive(const PopupState& s) {
    return s.owner != 0 && alg_widget_kind_of(s.owner) >= 0;
}

/// 宿主销毁时先隐藏弹层。绘制可能与控件树析构交错，延迟到下次打开时回收。
void popup_orphan(alg_widget catcher) {
    if (g_open_catcher == catcher) g_open_catcher = 0;
    if (g_orphan_catcher == 0) g_orphan_catcher = catcher;
    alg_widget_set_visible(catcher, 0);
}

/// 在下一个弹层打开时回收失去宿主的弹层。
void popup_reap() {
    if (g_orphan_catcher == 0) return;
    if (popup_state(g_orphan_catcher) != nullptr) alg_widget_destroy(g_orphan_catcher);
    g_orphan_catcher = 0;
}

/// 窗内弹层绘制阴影、圆角底和边框。
void paint_popup_panel(alg_widget self, const PopupState& state, alg_canvas* canvas) {
    const alg_rect body = alg_widget_get_bounds(self);
    const alg_color bg = alg_widget_style_color(self, ALGUI_STYLE_POPUP_BG, kPopupBg,
                                                ALG_STYLE_ANY_STATE);
    const float radius = style_num(self, ALGUI_STYLE_POPUP_RADIUS, 8.0f);
    // 阴影向两侧最多延伸 5px，向下最多延伸 6px，不改变面板几何。
    if (state.os_window == 0 && bg.a > 0 && body.w > 2.0f && body.h > 2.0f) {
        const bool dark = algui::extras::is_dark_surface(bg);
        const float expand[3] = {5.0f, 3.0f, 1.0f};
        const float dy[3]     = {4.0f, 2.0f, 1.0f};
        const uint8_t alpha[3] = {
            dark ? uint8_t{14} : uint8_t{7},
            dark ? uint8_t{26} : uint8_t{14},
            dark ? uint8_t{42} : uint8_t{24},
        };
        for (int i = 0; i < 3; ++i) {
            const alg_rect sr{body.x - expand[i], body.y - expand[i] * 0.4f + dy[i],
                              body.w + expand[i] * 2.0f, body.h + expand[i] * 1.4f};
            alg_canvas_fill_round_rect(canvas, &sr, radius + expand[i] * 0.6f,
                                       alg_color{0, 0, 0, alpha[i]});
        }
    }
    if (bg.a > 0) alg_canvas_fill_round_rect(canvas, &body, radius, bg);
    const auto colors = algui::extras::semantic_colors(self, bg);
    const alg_color border = alg_widget_style_color(self, ALGUI_STYLE_POPUP_BORDER,
                                                    algui::extras::is_dark_surface(colors.surface) ? colors.border : kPopupBorder,
                                                    ALG_STYLE_ANY_STATE);
    const float bw = style_num(self, ALG_STYLE_BORDER_WIDTH, 1.0f);
    if (border.a > 0 && bw > 0.0f && body.w > bw && body.h > bw) {
        const float ins = bw * 0.5f;
        const alg_rect br{body.x + ins, body.y + ins, body.w - bw, body.h - bw};
        alg_canvas_stroke_round_rect(canvas, &br, std::max(0.0f, radius - ins), border, bw);
    }
}

int32_t ALG_CALL popup_proc(alg_widget self, int32_t event,
                            const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<PopupState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            // user_data 是零初始化原始内存：真成员都得在这里写实
            state->magic = kPopupMagic;
            state->kind = 0;             // 由 algui_popup_open 紧接着按角色改写
            state->owner = 0;
            state->catcher = 0;
            state->panel = 0;
            state->close_on_outside = 1;
            state->os_window = 0;
            return 1;

        case ALG_WE_PAINT:
            // owner 先死了：这一层就成了"没有主人的挡板"，藏掉（不在这里销毁，见 popup_orphan）
            if (!popup_owner_alive(*state)) {
                popup_orphan(state->kind == 0 ? self : state->catcher);
                return 1;
            }
            if (state->kind == 1) {
                paint_popup_panel(self, *state, info->canvas);
            } else if (alg_widget parent = alg_widget_parent(self)) {
                // 底板每次绘制都对齐到父（根）的矩形：开着弹层时窗口被改尺寸/最大化
                // 也不会露出一条点不到的缝。set_bounds 不触发重绘，所以不会自激。
                const alg_rect want = alg_widget_get_bounds(parent);
                const alg_rect have = alg_widget_get_bounds(self);
                if (want.w != have.w || want.h != have.h || want.x != have.x || want.y != have.y) {
                    alg_widget_set_bounds(self, &want);
                }
            }
            return 1;

        case ALG_WE_POINTER_DOWN:
            if (!popup_owner_alive(*state)) {          // 主人没了：点一下就把这一层收掉
                algui_popup_close(self);
                return 1;
            }
            if (state->kind == 0 && state->close_on_outside) {
                algui_popup_close(self);      // 点到底板 = 轻关闭
            }
            return 1;

        case ALG_WE_DESTROY:
            if (state->kind == 0 && g_open_catcher == self) g_open_catcher = 0;
            if (state->kind == 1) {
                g_os_panels.erase(std::remove(g_os_panels.begin(), g_os_panels.end(), self),
                                  g_os_panels.end());
            }
            return 0;

        default:
            return 0;
    }
}

/// 一条链上所有"层"（窗内层为底板孩子，跨窗口 OS 弹层登记在 g_os_panels；按添加顺序 = 由下到上）
std::vector<alg_widget> popup_levels() {
    std::vector<alg_widget> out;
    if (popup_state(g_open_catcher) != nullptr) {
        const int32_t n = alg_widget_child_count(g_open_catcher);
        for (int32_t i = 0; i < n; ++i) {
            alg_widget child = alg_widget_child_at(g_open_catcher, i);
            PopupState* cs = popup_state(child);
            if (cs != nullptr && cs->kind == 1) out.push_back(child);
        }
    }
    for (auto it = g_os_panels.begin(); it != g_os_panels.end(); ) {
        PopupState* ps = popup_state(*it);
        if (ps != nullptr && ps->kind == 1) {
            out.push_back(*it);
            ++it;
        } else {
            it = g_os_panels.erase(it);
        }
    }
    return out;
}

/// 这一层在第几层（顶层 = 0）；父层被人销毁了就当作顶层
int32_t popup_depth(alg_widget panel) {
    int32_t d = 0;
    PopupState* s = popup_state(panel);
    while (s != 0 && s->parent_popup != 0) {
        PopupState* p = popup_state(s->parent_popup);
        if (p == nullptr) break;
        ++d;
        s = p;
    }
    return d;
}

/// 关闭弹层后重新确定顶层。
void popup_refresh_top() {
    alg_widget best =  0;
    int32_t best_d = -1;
    for (alg_widget lv : popup_levels()) {
        const int32_t d = popup_depth(lv);
        if (d > best_d) {
            best_d = d;
            best = lv;
        }
    }
    g_top_panel = best;
}

} // namespace

alg_widget ALG_CALL algui_popup_open(const alg_popup_desc* desc) {
    alg_popup_desc fields{};
    if (!algui::abi::read_prefix(desc, fields, {
            offsetof(alg_popup_desc, close_on_outside) + sizeof(fields.close_on_outside),
            offsetof(alg_popup_desc, flags),
            offsetof(alg_popup_desc, flags) + sizeof(fields.flags)}) || !fields.owner) return 0;
    desc = &fields;
    alg_widget root = top_ancestor(desc->owner);
    if (root == 0) return 0;

    popup_reap();                                  // 回收失去宿主的弹层。
    // 需要的话先清出位置：
    // * 顶层新开 → 整条链都关（顶层只有一个）
    // * 子层新开 → 只关"同一个父层下的兄弟"和比它更深的层（父层与更上的层留着）
    alg_widget parent_popup =  0;
    {
        PopupState* pp = popup_state(desc->parent_popup);
        if (pp != nullptr && pp->kind == 1) parent_popup = desc->parent_popup;
    }
    if (parent_popup == 0) {
        if (g_open_catcher != 0) algui_popup_close(g_open_catcher);
        g_open_catcher = 0;
        g_top_panel = 0;
    } else {
        const int32_t pd = popup_depth(parent_popup);
        for (alg_widget lv : popup_levels()) {
            PopupState* ls = popup_state(lv);
            if (ls == nullptr) continue;
            if (ls->parent_popup == parent_popup || popup_depth(lv) > pd) algui_popup_close(lv);
        }
    }

    // 底板只在顶层建一次；子层直接挂在同一个底板上（越晚添加越在上面）
    alg_widget catcher = g_open_catcher;
    if (catcher == 0) {
        alg_window root_win = alg_widget_window(root);
        alg_widget prev_focus = root_win != 0 ? alg_window_focused_widget(root_win) : 0;
        const alg_rect root_rect = alg_widget_get_bounds(root);
        catcher = alg_widget_create_ex(root, kPopupClass, &root_rect);
        if (catcher == 0) return 0;
        PopupState* cs = static_cast<PopupState*>(alg_widget_user_data(catcher));
        if (cs == 0) { alg_widget_destroy(catcher); return 0; }
        cs->kind = 0;
        cs->owner = desc->owner;
        cs->catcher = catcher;
        cs->panel = 0;
        cs->parent_popup = 0;
        cs->close_on_outside = desc->close_on_outside != 0 ? 1 : 0;
        cs->prev_focus = prev_focus;
        // 底板本身是全窗透明点外关闭层，不能把底下的 NativeHost 整块挖空；
        // 只有实际内容面板（kind == 1）作为不透明遮挡体参与原生视口裁剪。
        alg_widget_set_style_number(catcher, "native-occlude-transparent", 1.0f,
                                    ALG_STYLE_ANY_STATE);
        g_open_catcher = catcher;
    }

    const uint32_t flags = desc->flags;
    const alg_rect root_rect = alg_widget_get_bounds(root);
    bool want_os = (flags & ALGUI_POPUP_OS_WINDOW) != 0u;
    if (!want_os && (flags & ALGUI_POPUP_AUTO_OS) != 0u) {
        if (desc->x < root_rect.x || desc->y < root_rect.y ||
            desc->x + desc->w > root_rect.x + root_rect.w ||
            desc->y + desc->h > root_rect.y + root_rect.h) {
            want_os = true;
        }
    }

    alg_widget panel =  0;
    alg_window os_win =  0;
    if (want_os) {
        alg_engine engine = alg_widget_engine(desc->owner);
        alg_window owner_win = alg_widget_window(desc->owner);
        if (engine != 0 && owner_win != 0) {
            alg_window_desc wd{};
            wd.struct_size = sizeof(wd);
            wd.title_utf8 = "";
            wd.width = std::max(1, static_cast<int32_t>(std::ceil(desc->w)));
            wd.height = std::max(1, static_cast<int32_t>(std::ceil(desc->h)));
            wd.flags = ALG_WINDOW_FRAMELESS | ALG_WINDOW_POPUP;
            os_win = alg_window_create(engine, &wd);
            if (os_win != 0) {
                alg_window_set_background_color(os_win, alg_color{0, 0, 0, 0});
                const alg_point screen_pt = algui_dock_client_to_screen(owner_win, {desc->x, desc->y});
                algui_dock_move_window(os_win, screen_pt);
                const alg_rect local_rect{0.0f, 0.0f, desc->w, desc->h};
                panel = alg_widget_create_ex(alg_window_root(os_win), kPopupClass, &local_rect);
                if (panel == 0) {
                    algui_popup_close_os_window(os_win);
                    os_win = 0;
                }
            }
        }
    }
    if (panel == 0) {
        const alg_rect panel_rect{desc->x, desc->y, desc->w, desc->h};
        panel = alg_widget_create_ex(catcher, kPopupClass, &panel_rect);
        if (panel == 0) return 0;
    }
    auto* ps = static_cast<PopupState*>(alg_widget_user_data(panel));
    if (ps == nullptr) {
        alg_widget_destroy(panel);
        if (os_win != 0) algui_popup_close_os_window(os_win);
        return 0;
    }

    ps->kind = 1;
    ps->owner = desc->owner;
    ps->catcher = catcher;
    ps->panel = panel;
    ps->parent_popup = parent_popup;
    ps->close_on_outside = desc->close_on_outside != 0 ? 1 : 0;
    ps->os_window = os_win;
    if (os_win != 0) g_os_panels.push_back(panel);

    g_top_panel = panel;
    alg_widget_set_style_number(panel, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
    alg_widget_invalidate(catcher);
    if (os_win != 0) {
        alg_widget_invalidate(panel);
        algui_dock_show_drag_window(os_win);
    }
    if (alg_window win = alg_widget_window(catcher)) alg_window_sync_native_hosts(win);
    return panel;
}

bool widget_in_subtree(alg_widget w, alg_widget root) {
    for (alg_widget it = w; it != 0; it = alg_widget_parent(it)) {
        if (it == root) return true;
    }
    return false;
}

bool should_restore_owner_focus(alg_widget owner, alg_widget closing_root) {
    if (owner == 0) return false;
    alg_window win = alg_widget_window(owner);
    alg_widget cur = win != 0 ? alg_window_focused_widget(win) : 0;
    // 只有当前无焦点、或焦点仍在即将关闭的弹层子树内时才归还焦点给 owner；
    // 若焦点已主动迁往窗口内其他控件（如 Tab 导航、点击别处触发失焦关闭），不抢回焦点。
    return cur == 0 || (closing_root != 0 && widget_in_subtree(cur, closing_root));
}

void ALG_CALL algui_popup_close(alg_widget popup) {
    PopupState* s = popup_state(popup);
    if (s == nullptr) return;

    // 顶层（底板或顶层面板）→ 整条链一起走（子层都是底板的孩子或登记在 g_os_panels）
    if (popup == s->catcher || s->parent_popup == 0) {
        alg_widget catcher = s->catcher;
        alg_widget owner = s->owner;
        PopupState* cs = popup_state(catcher);
        alg_widget prev_focus = cs != nullptr ? cs->prev_focus : 0;
        alg_window win = alg_widget_window(catcher ? catcher : popup);
        const bool restore = should_restore_owner_focus(owner, catcher);
        if (g_open_catcher == catcher) {
            g_open_catcher = 0;
            g_top_panel = 0;
        }
        const std::vector<alg_widget> os_copy = g_os_panels;
        g_os_panels.clear();
        for (alg_widget lv : os_copy) popup_destroy_panel(lv);
        if (catcher != 0) alg_widget_destroy(catcher);
        if (win != 0) alg_window_sync_native_hosts(win);
        // 关闭时清除菜单定义中指向此弹层的引用。
        if (owner != 0 && algui_menu_popup_widget(owner) != 0) {
            algui_menu_close(owner);
        }
        if (restore) {
            if (owner != 0 && alg_widget_is_visible(owner) != 0) {
                alg_widget_set_focus(owner);
            } else if (prev_focus != 0 && alg_widget_kind_of(prev_focus) >= 0 &&
                       alg_widget_window(prev_focus) == win &&
                       alg_widget_is_visible(prev_focus) != 0) {
                alg_widget_set_focus(prev_focus);
            } else if (owner != 0) {
                alg_widget_set_focus(owner);
            }
        }
        return;
    }

    // 子层：只关它自己 + 比它更深的层（"没有父亲的子菜单"不能留），父层留着
    const int32_t my_depth = popup_depth(popup);
    alg_widget owner = s->owner;
    alg_window win = alg_widget_window(s->catcher ? s->catcher : popup);
    const bool restore = should_restore_owner_focus(owner, popup);
    for (alg_widget lv : popup_levels()) {
        if (lv == popup || popup_depth(lv) > my_depth) popup_destroy_panel(lv);
    }
    popup_refresh_top();
    if (win != 0) alg_window_sync_native_hosts(win);
    if (restore) alg_widget_set_focus(owner);
}

int32_t ALG_CALL algui_popup_is_open(alg_widget owner) {
    if (owner == 0) return 0;
    for (alg_widget lv : popup_levels()) {
        PopupState* ls = popup_state(lv);
        if (ls == nullptr) continue;
        if (ls->owner == owner) return 1;
    }
    PopupState* cs = popup_state(g_open_catcher);
    if (cs != nullptr && cs->owner == owner) return 1;
    return 0;
}

alg_widget ALG_CALL algui_popup_top(void) {
    PopupState* s = popup_state(g_top_panel);
    if (s == 0) return 0;
    if (!popup_owner_alive(*s)) {               // 查询路径可安全回收失去宿主的弹层。
        algui_popup_close(s->catcher);
        return 0;
    }
    return g_top_panel;
}

alg_widget ALG_CALL algui_popup_parent(alg_widget popup) {
    PopupState* s = popup_state(popup);
    return s != 0 ? s->parent_popup : 0;
}

alg_window ALG_CALL algui_popup_window(alg_widget popup) {
    PopupState* s = popup_state(popup);
    if (s == 0) return 0;
    if (s->os_window != 0) return s->os_window;
    return alg_widget_window(popup);
}

int32_t ALG_CALL algui_popup_is_os_window(alg_widget popup) {
    PopupState* s = popup_state(popup);
    return (s != 0 && s->os_window != 0) ? 1 : 0;
}

int32_t algui_popup_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = kPopupClass;
    cls.user_data_size = static_cast<uint32_t>(sizeof(PopupState));
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &popup_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
